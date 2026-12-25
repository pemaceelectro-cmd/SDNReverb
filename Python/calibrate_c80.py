"""Calibrate broadband energy balance, using independent source impulses."""
import json
from pathlib import Path
import numpy as np
from scipy.optimize import least_squares
from dsp import SDN,C
from preset_library import load_presets,engine_settings
TARGETS={'Studio':18,'Small Room':12,'Chamber':5,'Concert Hall':1,'Large Hall':-1,'Chapel':0,'Church':-3,'Cathedral':-5}
def impulse_tap(delay,cubic):
    """Integer offset and exact impulse coefficients of the DSP tap."""
    k=int(delay); f=float(delay-k)
    if cubic:
        return k-1,np.array([-f*(f-1)*(f-2)/6,(f+1)*(f-1)*(f-2)/2,-(f+1)*f*(f-2)/2,(f+1)*f*(f-1)/6])
    return k,np.array([1-f,f])


def matrices(p,listener=None,fs=48000):
    """Measure recursive response once per source. Reconstruct static first/direct taps.

    This is equivalent to three independent renders because output gains do not
    participate in the feedback network. Preserve cross terms in energy matrices.
    """
    cfg=engine_settings(p,fs=fs); cfg.update(spatial_dry=True,output_db=0,wet_db=0)
    if listener is not None: cfg['listener']=np.asarray(listener)
    length=int(fs*max(2,2*p['rt60']*max(p['target_ratios'])+2*np.linalg.norm(p['room'])/C)); E=np.zeros((2,3,3))
    for src in range(2):
        x=np.zeros((length,2),np.float32); x[0,src]=1
        e=SDN(**dict(cfg,early_db=0,late_db=0,direct_db=0))
        e.balance_target[:]=[0,1,0]; e.balance_current[:]=e.balance_target
        late=e.run(x)
        for m in range(2):
            y=np.zeros((length,3),float); y[:,1]=late[:,m]
            for i in range(e.n):
                d,g=e.in_current[src,i]; k,a=impulse_tap(d,e.cubic)
                d,g2=e.out_current[m,i]; l,b=impulse_tap(d,e.cubic)
                h=np.convolve(a,b)*float(g)*float(g2); y[k+l:k+l+len(h),0]+=h
            d,g=e.direct_current[m,src]; k,a=impulse_tap(d,e.cubic); y[k:k+len(a),2]=float(g)*a
            end=int(np.floor(d))+round(.08*fs)
            for k,z in enumerate((y[:end],y[end:])): E[k]+=z.T@z
    return E

def c80(E,g):
 a=np.einsum('i,kij,j->k',g,E,g); return float(10*np.log10(max(a[0],1e-30)/max(a[1],1e-30)))
def fit(p,E):
 target=TARGETS[p['family']]+{'Clear':2,'Neutral':0,'Warm':-2}[p['character']]; wet=10**(p['wet_db']/20); dry=max(0.,1.-wet)
 def residual(v):
  a,b=10**(v/20); return [c80(E,[wet*a,wet,dry*b])-target,.025*(v[0]+6),.015*v[1]]
 a,b=least_squares(residual,[-8,-15],bounds=([-60,-60],[12,12])).x
 p.update(early_db=float(a),late_db=0.,direct_db=float(b),spatial_dry=True,c80_target_db=target)
 g=np.array([wet*10**(a/20),wet,dry*10**(b/20)])
 return dict(target=target,before=c80(E,[wet,wet,dry]),after=c80(E,g),wet_only=c80(E,g*np.array([1,1,0])),early_db=float(a),direct_db=float(b))
if __name__=='__main__':
 report={}
 for name,p in load_presets().items():
  E=matrices(p); r=fit(p,E); report[name]=r
  path=next(q for q in Path('presets').glob('*.json') if json.loads(q.read_text())['name']==name)
  path.write_text(json.dumps(p,indent=2)+'\n'); Path('c80_validation.json').write_text(json.dumps(report,indent=2)); print(name,r,flush=True)
