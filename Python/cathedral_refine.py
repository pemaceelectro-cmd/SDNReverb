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
 best=p; br=r; t=p['rt60']*np.array(p['target_ratios']); ratio=t/np.asarray(r['rt60_s'])
 for strength in (.6,1.2):
    c=copy.deepcopy(p); a=np.array(c['absorption']); a[:,6:]=1-(1-a[:,6:])*np.minimum(1,ratio[6:]**strength); c['absorption']=np.clip(a,0,.98).tolist()
    fit(c,matrices(c)); m=measure(c); m.update(target_c80_db=p['c80_target_db'],target_rt60_s=t.tolist()); print(p['name'],strength,score(c,m),m['c80_db'],m['rt60_s'][-2:],flush=True)
    if score(c,m)<score(best,br) and abs(m['c80_db']-p['c80_target_db'])<.2: best,br=c,m
 return best,dict(br,score_before=r['score_before'],score_after=score(best,br),candidate_accepted=best is not p)
if __name__=='__main__':
 out=json.loads(Path('v71_validation.json').read_text()); ps=load_presets()
 with ProcessPoolExecutor(max_workers=3) as pool:
    for p,r in pool.map(work,[ps[n] for n in ps if n.startswith('Cathedral')],[out[n] for n in ps if n.startswith('Cathedral')]):
      (ROOT/(p['family'].lower()+'_'+p['character'].lower()+'.json')).write_text(json.dumps(p,indent=2)+'\n');out[p['name']]=r;Path('v71_validation.json').write_text(json.dumps(out,indent=2))
