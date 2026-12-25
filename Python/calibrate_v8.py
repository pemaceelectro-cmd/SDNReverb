"""Recalibrate factory presets with the selective absorption cascade."""
import os
os.environ['OPENBLAS_NUM_THREADS']='1'; os.environ['OMP_NUM_THREADS']='1'
import json,copy
from concurrent.futures import ProcessPoolExecutor,as_completed
from pathlib import Path
import numpy as np
from preset_library import load_presets,ROOT
from check_c80 import measure
from calibrate_c80 import fit,matrices

def score(r,t):
    return float(np.mean(np.nan_to_num(np.log(np.asarray(r['rt60_s'],float)/t),nan=2.)**2))

def work(p):
    t=p['rt60']*np.array(p['target_ratios']); r=measure(p); initial=score(r,t); best=copy.deepcopy(p); best_r=r
    for _ in range(3):
        candidate=copy.deepcopy(best); scale=np.array(best['band_scale']); ratio=np.clip(np.nan_to_num(t/np.array(best_r['rt60_s'],float),nan=1),.4,2.5)
        candidate['band_scale']=np.clip(scale*ratio**.85,.2,4).tolist()
        # Adjust surface loss only where the global decay scale has saturated.
        # Estimate a per-bounce gain correction from the measured decay error.
        from dsp import SDN
        from preset_library import engine_settings
        e=SDN(**engine_settings(best)); delay=float(np.mean(e.delays)/e.fs)
        measured=np.array(best_r['rt60_s'],float)
        a=np.array(best['absorption']); mask=((scale<=.200001)&(ratio<.95))|((scale>=3.99999)&(ratio>1.05))
        gain=np.exp(np.clip(3*np.log(10)*delay*(1/measured-1/t),-.7,.7))
        gain=np.nan_to_num(gain,nan=1)
        a[:,mask]=1-(1-a[:,mask])*gain[mask]**2
        candidate['absorption']=np.clip(a,0,.98).tolist()
        cr=measure(candidate)
        if score(cr,t)<score(best_r,t): best,best_r=candidate,cr
        else: break
    fit(best,matrices(best)); r=measure(best)
    r.update(target_c80_db=best['c80_target_db'],target_rt60_s=t.tolist(),initial_v8_score=initial,final_score=score(r,t))
    return best,r

if __name__=='__main__':
    out={}; presets=load_presets(); path_report=Path('v8_validation.json')
    if path_report.exists(): out=json.loads(path_report.read_text())
    with ProcessPoolExecutor(max_workers=4) as pool:
        futures=[pool.submit(work,p) for p in presets.values() if p['name'] not in out]
        for f in as_completed(futures):
            p,r=f.result(); name=p['name']; path=ROOT/(p['family'].lower().replace(' ','_')+'_'+p['character'].lower()+'.json'); path.write_text(json.dumps(p,indent=2)+'\n'); out[name]=r; path_report.write_text(json.dumps(out,indent=2)); print(name,round(r['initial_v8_score'],4),round(r['final_score'],4),round(r['c80_db'],3),flush=True)
