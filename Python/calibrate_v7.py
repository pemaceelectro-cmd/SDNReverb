"""Fit C80 with the actual diffused late response; retain measured RT and NED.
Resume completed presets; independent workers do not mutate shared DSP state.
"""
import json, argparse
from pathlib import Path
from concurrent.futures import ProcessPoolExecutor
from preset_library import load_presets,ROOT
from calibrate_c80 import matrices,fit
from check_c80 import measure
import numpy as np

def work(p):
    fit(p,matrices(p)); r=measure(p); r['target_c80_db']=p['c80_target_db']; r['target_rt60_s']=(p['rt60']*np.array(p['target_ratios'])).tolist()
    return p,r

if __name__=='__main__':
    parser=argparse.ArgumentParser(); parser.add_argument('--workers',type=int,default=2); parser.add_argument('--restart',action='store_true'); args=parser.parse_args()
    report=Path('v7_validation.json'); out=json.loads(report.read_text()) if report.exists() and not args.restart else {}
    pending=[p for name,p in load_presets().items() if name not in out]
    with ProcessPoolExecutor(max_workers=args.workers) as pool:
        for p,r in pool.map(work,pending):
            path=next(q for q in ROOT.glob('*.json') if json.loads(q.read_text())['name']==p['name'])
            path.write_text(json.dumps(p,indent=2)+'\n'); out[p['name']]=r; report.write_text(json.dumps(out,indent=2)); print(p['name'],round(r['c80_db'],2),r['ned_500ms'],flush=True)
