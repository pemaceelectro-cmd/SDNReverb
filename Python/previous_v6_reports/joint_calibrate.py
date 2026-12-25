"""Alternating multiband RT60 and C80 refinement, preserving the best candidate.
Calibrate at the factory position, and measure other positions independently.
"""
import argparse,copy,json
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
import numpy as np
from preset_library import load_presets,ROOT
from calibrate_c80 import matrices,fit
from check_c80 import measure

def error(r,p):
    target=p['rt60']*np.array(p['target_ratios']); rt=np.asarray(r['rt60_s'],float)
    err=np.where(np.isfinite(rt)&(rt>0),np.log(rt/target),2.)
    # C80 has a separate tight target; avoid sacrificing it for small RT gains.
    return float(np.mean(err**2)+.04*(r['c80_db']-p['c80_target_db'])**2)

def refine(p,r,iterations):
    best=copy.deepcopy(p); best_r=r; best_score=error(r,p); initial_score=best_score; tried=0
    for _ in range(iterations):
        target=best['rt60']*np.array(best['target_ratios']); measured=np.array(best_r['rt60_s'],float)
        ratio=np.nan_to_num(target/measured,nan=1.,posinf=1.); scale=np.array(best['band_scale']); candidate=copy.deepcopy(best)
        # Bounds preserve the same passive filter design and material coefficients.
        candidate['band_scale']=np.clip(scale*np.clip(ratio,.55,1.8)**.9,.2,4.).tolist()
        if np.max(np.abs(np.array(candidate['band_scale'])-scale))<1e-5: break
        fit(candidate,matrices(candidate)); cr=measure(candidate); tried+=1
        cr['target_c80_db']=candidate['c80_target_db']; cr['target_rt60_s']=target.tolist()
        score=error(cr,candidate)
        if score<best_score: best,best_r,best_score=candidate,cr,score
        else: break
    best_r['joint_iterations_tested']=tried; best_r['joint_score_before']=initial_score; best_r['joint_score_after']=best_score
    return best,best_r

def work(args): return refine(*args)

if __name__=='__main__':
    parser=argparse.ArgumentParser(); parser.add_argument('--iterations',type=int,default=2); parser.add_argument('--workers',type=int,default=2); args=parser.parse_args()
    initial=json.loads(Path('render_validation.json').read_text()); presets=load_presets(); out={}
    with ProcessPoolExecutor(max_workers=args.workers) as pool:
        for p,r in pool.map(work,[(p,initial[name],args.iterations) for name,p in presets.items()]):
            path=ROOT/(p['family'].lower().replace(' ','_')+'_'+p['character'].lower()+'.json'); path.write_text(json.dumps(p,indent=2)+'\n')
            out[p['name']]=r; Path('joint_validation.json').write_text(json.dumps(out,indent=2)); print(p['name'],round(r['c80_db'],3),round(r['joint_score_before'],5),round(r['joint_score_after'],5),flush=True)
