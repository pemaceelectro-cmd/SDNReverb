"""Energy balance regression, including measured factory C80 and spectral ordering."""
import json
from pathlib import Path
import numpy as np
from dsp import SDN
from preset_library import load_presets,engine_settings
from check_c80 import measure
from calibrate_c80 import matrices,c80

ROOT=Path(__file__).parent

def main():
    p=load_presets(); report=json.loads((ROOT/'joint_validation.json').read_text()); assert len(p)==len(report)==24
    for n,r in report.items():
        assert abs(r['c80_db']-p[n]['c80_target_db'])<.2
        assert np.allclose(r['target_rt60_s'],np.array(p[n]['target_ratios'])*p[n]['rt60'])
        assert len(r['rt60_s'])==8 and np.all(np.isfinite(np.asarray(r['rt60_s'],float)))
        assert r['joint_score_after']<=r['joint_score_before']+1e-10
    for fam in {x['family'] for x in p.values()}:
        names=[fam+' - '+ch for ch in ('Clear','Neutral','Warm')]; r=[report[n] for n in names]; a=np.array([v['rt60_s'] for v in r]); mid=a[:,3:5].mean(axis=1)
        assert np.all(np.diff([v['c80_db'] for v in r])<0),fam
        assert np.all(np.diff(a[:,1:3].mean(axis=1)/mid)>0),fam
        assert np.all(np.diff(a[:,6:8].mean(axis=1)/mid)<0),fam
    cfg=engine_settings(p['Studio - Neutral']); cfg.update(wet_db=0,output_db=0,spatial_dry=True)
    x=np.zeros((48000,2),np.float32); x[0,0]=1; x[100,1]=.5
    def render(g):
        e=SDN(**dict(cfg,early_db=0,late_db=0,direct_db=0)); e.balance_current[:]=g; e.balance_target[:]=g; return e.run(x)
    whole=render([1,1,1]); parts=render([1,0,0])+render([0,1,0])+render([0,0,1]); assert np.allclose(whole,parts,atol=2e-7,rtol=2e-6)
    for key in ('early_db','late_db','direct_db'):
        for v in (float('nan'),25,-121):
            try: SDN(**dict(cfg,**{key:v}))
            except ValueError: pass
            else: raise AssertionError('Invalid balance accepted')
    e=SDN(**cfg); initial=e.balance_current.copy(); e.set_balance(-6,-3,-12); e.run(np.zeros((1,2),np.float32)); assert np.max(abs(e.balance_current-initial))<.01; e.run(np.zeros((48000,2),np.float32)); assert np.allclose(e.balance_current,e.balance_target,atol=1e-4)
    for name in ('Studio - Neutral','Concert Hall - Neutral','Cathedral - Neutral'):
        current=measure(p[name],full=False); assert abs(current['c80_db']-report[name]['c80_db'])<.05
        E=matrices(p[name]); a=p[name]; w=10**(a['wet_db']/20); g=[w*10**(a['early_db']/20),w*10**(a['late_db']/20),10**(a['direct_db']/20)]
        assert abs(c80(E,g)-current['c80_db'])<.05
        print(name,round(current['c80_db'],3),'dB; rendered C80 and component model agree',flush=True)
    print('24 factory targets, 8 spectral/temporal orderings, energy split, parameter validation and smoothing passed.')
if __name__=='__main__':main()
