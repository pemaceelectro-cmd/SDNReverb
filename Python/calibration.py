"""Multisource energy decay calibration."""
import numpy as np
from dsp import SDN, BANDS

def measure_rt(settings):
    from scipy.signal import butter,sosfilt
    cfg=dict(settings,wet_db=0,spatial_dry=False,output_db=0); e=SDN(**cfg); fs=e.fs; length=int(fs*min(30,max(2,settings['rt60']*2.5)))
    responses=[]
    for source in range(e.ns):
        e=SDN(**cfg); impulse=np.zeros((length,e.ns),np.float32); impulse[0,source]=1
        y=e.run(impulse); y[0]=0; responses.append(y)
    y=np.concatenate(responses,axis=1); result=[]
    for f in BANDS:
        lo=f/np.sqrt(2); hi=min(f*np.sqrt(2),fs*.48)
        if f*np.sqrt(2)>=fs*.48 or lo>=hi: result.append(np.nan); continue
        z=sosfilt(butter(3,[lo,hi],btype='bandpass',fs=fs,output='sos'),y,axis=0); energy=np.cumsum(np.sum(z*z,axis=1)[::-1])[::-1]; db=10*np.log10(np.maximum(energy,1e-30)/max(energy[0],1e-30)); idx=np.flatnonzero((db<=-5)&(db>=-25))
        if len(idx)<20: result.append(np.nan); continue
        slope,intercept=np.polyfit(idx/fs,db[idx],1); fit=slope*idx/fs+intercept
        r2=1-np.sum((db[idx]-fit)**2)/max(1e-30,np.sum((db[idx]-db[idx].mean())**2))
        result.append(-60/slope if slope<0 and r2>.90 else np.nan)
    return np.array(result)


def calibrate_rt(settings,target_ratios=None,iterations=3):
    target=settings['rt60']*(np.ones(8) if target_ratios is None else np.asarray(target_ratios)); scale=np.array(settings.get('band_scale',np.ones(8)),dtype=float).copy(); cfg=dict(settings)
    for _ in range(iterations):
        cfg['band_scale']=scale.copy(); measured=measure_rt(cfg); ratio=np.nan_to_num(target/measured,nan=1.,posinf=1.); scale=np.clip(scale*np.clip(ratio,.5,2.)**.7,.2,4.)
        if np.any(np.isfinite(measured)) and np.all(np.abs(ratio[np.isfinite(measured)]-1)<.05): break
    cfg['band_scale']=scale; return scale,measure_rt(cfg)

