"""Joint RT/C80 refinement with measured acceptance and unchanged diffusion."""
import os
os.environ['OPENBLAS_NUM_THREADS']='1'
os.environ['OMP_NUM_THREADS']='1'
import json,copy
from concurrent.futures import ProcessPoolExecutor,as_completed
from pathlib import Path
import numpy as np
from preset_library import load_presets,ROOT
from calibrate_c80 import fit,matrices
from check_c80 import measure

def score(p,r):
    a=np.asarray(r['rt60_s'],float); t=p['rt60']*np.array(p['target_ratios'])
    return float(np.mean(np.nan_to_num(np.log(a/t),nan=2.)**2))

def work(p,r):
    t=p['rt60']*np.array(p['target_ratios']); before=score(p,r); best=copy.deepcopy(p); best_r=r
    candidate=copy.deepcopy(p); ratio=np.nan_to_num(t/np.array(r['rt60_s'],float),nan=1.); scale=np.array(p['band_scale']); candidate['band_scale']=np.clip(scale*ratio**.85,.2,4).tolist()
    # Where the minimum decay scale is reached, increase physical surface loss.
    a=np.array(p['absorption']); mask=(scale<=.200001)&(ratio<.95)
    a[:,mask]=1-(1-a[:,mask])*np.clip(ratio[mask]**1.5,.25,1)
    candidate['absorption']=np.clip(a,0,.98).tolist()
    fit(candidate,matrices(candidate)); cr=measure(candidate)
    cr.update(target_c80_db=p['c80_target_db'],target_rt60_s=t.tolist())
    if score(candidate,cr)<before and abs(cr['c80_db']-p['c80_target_db'])<.2:
        best,best_r=candidate,cr
    best_r=dict(best_r,score_before=before,score_after=score(best,best_r),candidate_accepted=best is candidate)
    return best,best_r

if __name__=='__main__':
    baseline=json.loads(Path('v7_baseline.json').read_text()); out={}
    with ProcessPoolExecutor(max_workers=4) as pool:
        futures=[pool.submit(work,p,baseline[n]) for n,p in load_presets().items()]
        for f in as_completed(futures):
            p,r=f.result(); name=p['name']; path=ROOT/(p['family'].lower().replace(' ','_')+'_'+p['character'].lower()+'.json'); path.write_text(json.dumps(p,indent=2)+'\n'); out[name]=r; Path('v71_validation.json').write_text(json.dumps(out,indent=2)); print(name,r['candidate_accepted'],r['score_before'],r['score_after'],flush=True)
