"""Verify rendered C80, wet RT60 and echo density without altering presets.
Broadband C80 is an engineering diagnostic; octave-band C80 is also reported.
Each source is excited independently. Energies are summed across receivers.
"""
import argparse,json,math
from pathlib import Path
import numpy as np
from scipy.signal import butter,sosfilt
from dsp import SDN,C,BANDS
from preset_library import load_presets,engine_settings

def direct_response(e,src,length):
    out=np.zeros((length,e.channels),np.float64)
    for m in range(e.channels):
        delay,gain=e.direct_current[m,src]; k=int(delay); f=float(delay-k)
        if e.cubic:
            out[k-1:k+3,m]=gain*np.array([-f*(f-1)*(f-2)/6,(f+1)*(f-1)*(f-2)/2,-(f+1)*f*(f-2)/2,(f+1)*f*(f-1)/6])
        else: out[k:k+2,m]=gain*np.array([1-f,f])
    return out*float(e.balance_current[2])*float(e.output_current[0])*max(0.,1.-float(e.wet_current[0]))

def ratio(E):
    return float(10*np.log10(max(E[0],1e-30)/max(E[1],1e-30)))

def measure(p,listener=None,fs=48000,full=True):
    cfg=engine_settings(p,fs=fs); cfg.update(spatial_dry=True,output_db=0)
    if listener is not None: cfg['listener']=np.asarray(listener,dtype=float)
    length=int(fs*max(2,2.5*p['rt60']*max(p['target_ratios'])+2*np.linalg.norm(p['room'])/C))
    E=np.zeros(2); W=np.zeros(2); BE=np.zeros((8,2)); wet_responses=[]; pairs=[]
    bands=[butter(3,[f/np.sqrt(2),f*np.sqrt(2)],btype='bandpass',fs=fs,output='sos') if f*np.sqrt(2)<fs*.48 else None for f in BANDS]
    for src in range(2):
        e=SDN(**cfg); x=np.zeros((length,2),np.float32); x[0,src]=1; y=e.run(x).astype(float); wet=y-direct_response(e,src,length); wet_responses.append(wet)
        for m in range(2):
            end=int(np.floor(e.direct_current[m,src,0]))+round(.08*fs)
            a=y[:,m]; b=wet[:,m]; z=np.array([np.dot(a[:end],a[:end]),np.dot(a[end:],a[end:])]); E+=z; W+=[np.dot(b[:end],b[:end]),np.dot(b[end:],b[end:])]; pairs.append(ratio(z))
        if full:
            for i,sos in enumerate(bands):
                if sos is None: continue
                z=sosfilt(sos,y,axis=0)
                for m in range(2):
                    end=int(np.floor(e.direct_current[m,src,0]))+round(.08*fs); BE[i]+=[np.dot(z[:end,m],z[:end,m]),np.dot(z[end:,m],z[end:,m])]
    report=dict(c80_db=ratio(E),wet_c80_db=ratio(W),pair_c80_db=pairs,listener=list(cfg['listener']),duration_s=length/fs)
    if full:
        y=np.concatenate(wet_responses,axis=1); rt=[]; r2s=[]
        for sos in bands:
            if sos is None: rt.append(None); r2s.append(None); continue
            z=sosfilt(sos,y,axis=0); energy=np.cumsum(np.sum(z*z,axis=1)[::-1])[::-1]; db=10*np.log10(np.maximum(energy,1e-30)/max(energy[0],1e-30)); idx=np.flatnonzero((db<=-5)&(db>=-25))
            if len(idx)<20: rt.append(None); r2s.append(None); continue
            slope,intercept=np.polyfit(idx/fs,db[idx],1); r2=1-np.sum((db[idx]-(slope*idx/fs+intercept))**2)/max(1e-30,np.sum((db[idx]-db[idx].mean())**2)); r2s.append(float(r2)); rt.append(float(-60/slope) if slope<0 and r2>.90 else None)
        report.update(rt60_s=rt,rt_fit_r2=r2s,c80_octaves_db=[ratio(a) if sos is not None else None for a,sos in zip(BE,bands)])
        # Non-overlapping windows, normalized by Gaussian probability |X|>sigma.
        win=round(.02*fs); ned=[]
        for col in y.T:
            blocks=col[:len(col)//win*win].reshape(-1,win); rms=np.sqrt(np.mean(blocks**2,axis=1)); density=np.mean(np.abs(blocks)>rms[:,None],axis=1)/math.erfc(1/math.sqrt(2)); density[rms<1e-10]=np.nan; ned.append(density)
        density=np.asarray(ned); count=np.sum(np.isfinite(density),axis=0); mean=np.nansum(density,axis=0)/np.maximum(count,1); mean[count==0]=np.nan
        # First of five successive 20 ms windows above 0.9; not a standardized mixing-time metric.
        hit=np.flatnonzero(np.convolve(np.nan_to_num(mean>=.9).astype(int),np.ones(5,dtype=int),mode='valid')==5) if len(mean)>=5 else []
        report['ned_mixing_time_s']=float((hit[0]+.5)*win/fs) if len(hit) else None
        report['ned_500ms']=float(mean[min(len(mean)-1,int(.5*fs/win))]) if np.isfinite(mean[min(len(mean)-1,int(.5*fs/win))]) else None
    return report

if __name__=='__main__':
    parser=argparse.ArgumentParser(); parser.add_argument('--name',action='append'); parser.add_argument('--positions',action='store_true'); parser.add_argument('--out',default='render_validation.json'); args=parser.parse_args(); result={}
    for name,p in load_presets().items():
        if args.name and name not in args.name: continue
        r=measure(p); r['target_c80_db']=p.get('c80_target_db'); r['target_rt60_s']=(p['rt60']*np.array(p['target_ratios'])).tolist()
        if args.positions:
            pos=np.array(p['listener']); source=np.mean(p['sources'],axis=0); room=np.array(p['room']); near=np.clip(source+.5*(pos-source),.05,room-.05); far=np.clip(source+1.4*(pos-source),.05,room-.05)
            r['near']=measure(p,near,full=False); r['far']=measure(p,far,full=False)
        result[name]=r; Path(args.out).write_text(json.dumps(result,indent=2)); print(name,round(r['c80_db'],3),r['rt60_s'],flush=True)
