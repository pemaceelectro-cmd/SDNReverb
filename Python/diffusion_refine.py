"""Explore shorter/lower feedback all-pass cascades without sacrificing diffusion."""
import os
os.environ['OPENBLAS_NUM_THREADS']='1'
import json,copy
from pathlib import Path
from concurrent.futures import ProcessPoolExecutor
import numpy as np
from preset_library import load_presets,ROOT
from refine_presets import score
from calibrate_c80 import fit,matrices
from check_c80 import measure

def work(p,r):
 best=p; br=r; t=p['rt60']*np.array(p['target_ratios'])
 for gain,delay_factor in [(.6,.85),(.5,.75),(.65,.65)]:
    c=copy.deepcopy(p); c['diffusion_gain']=gain; c['diffusion_ms']=[round(x*delay_factor,2) for x in p['diffusion_ms']]
    fit(c,matrices(c)); m=measure(c); m.update(target_c80_db=p['c80_target_db'],target_rt60_s=t.tolist()); print(p['name'],gain,delay_factor,score(c,m),m['c80_db'],m['rt60_s'][-2:],m['ned_500ms'],m['ned_mixing_time_s'],flush=True)
    if score(c,m)<score(best,br) and abs(m['c80_db']-p['c80_target_db'])<.2 and m['ned_500ms']>=.9 and m['ned_mixing_time_s'] is not None and m['ned_mixing_time_s']<=r['ned_mixing_time_s']+.04: best,br=c,m
 return best,dict(br,score_before=r['score_before'],score_after=score(best,br),candidate_accepted=best is not p)
if __name__=='__main__':
 out=json.loads(Path('v71_validation.json').read_text()); ps=load_presets(); names=[n for n in ps if n.startswith('Cathedral')]
 with ProcessPoolExecutor(max_workers=3) as pool:
    for p,r in pool.map(work,[ps[n] for n in names],[out[n] for n in names]):
      (ROOT/(p['family'].lower()+'_'+p['character'].lower()+'.json')).write_text(json.dumps(p,indent=2)+'\n');out[p['name']]=r;Path('v71_validation.json').write_text(json.dumps(out,indent=2))
