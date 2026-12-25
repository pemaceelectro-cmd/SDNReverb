"""V5 safety, stability and gain regression checks."""
import numpy as np
from dsp import SDN, BANDS
from acoustics import air_db_per_m
from absorption_filters import response
from preset_library import load_presets, engine_settings

def main():
    p=load_presets(); assert len(p)==24
    for name,preset in p.items():
        for ns in (1,2):
            c=engine_settings(preset,ns=ns); e=SDN(**c)
            x=np.zeros((48000,ns),np.float32); x[:24000]=.8
            y=e.run(x); assert np.isfinite(y).all()
            assert np.max(np.abs(response(e.filter_config[0],e.poles,e.fs,np.linspace(0,e.fs/2,4097))))<1.
            if ns==2: print(name, 'peak',round(float(np.max(np.abs(y))),4),flush=True)
    c=engine_settings(p['Studio - Neutral']); e=SDN(**c)
    for key,value in [('fs',0),('room',(1,2,3)),('sources',[[1,2,3]]),('absorption',np.zeros((2,8))),('band_scale',np.zeros(8)),('spin',float('nan'))]:
        try: SDN(**dict(c,**{key:value}))
        except ValueError: pass
        else: raise AssertionError(key)
    for x,y in [(np.zeros((4,1),np.float32),np.zeros((4,2),np.float32)),(np.full((4,2),np.nan,np.float32),np.zeros((4,2),np.float32))]:
        try:e.run_into(x,y)
        except ValueError:pass
        else:raise AssertionError('Invalid buffer accepted')
    assert np.all(np.diff(air_db_per_m(BANDS))>0)
    for n in (6,8,12):
        for q in ('Eco','Standard','High'):
            cfg=dict(c,nodes=n,quality=q,rt60=12,spin=2,wander=2,absorption=np.zeros((6,8)),band_scale=np.full(8,4.))
            e=SDN(**cfg); x=np.zeros((48000*3,2),np.float32); x[:24000]=.8; y=e.run(x)
            assert np.isfinite(y).all() and np.max(np.abs(y))<20
            print('Stress',n,q,float(np.max(np.abs(y))),flush=True)
    print('V5 validation and stress tests passed')
if __name__=='__main__':main()
