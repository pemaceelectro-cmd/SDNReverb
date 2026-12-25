"""Factory calibration, independent stereo source impulses at 48 kHz."""
import json
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
import numpy as np
from preset_library import load_presets, engine_settings, ROOT
from calibration import measure_rt

def calibrate(p):
    cfg=engine_settings(p); target=p['rt60']*np.array(p['target_ratios']); scale=np.array(p['band_scale']); best=None
    for i in range(3):
        cfg['band_scale']=scale.copy(); rt=measure_rt(cfg)
        err=np.where(np.isfinite(rt),np.log(rt/target),2.0); score=float(np.mean(err**2))
        if best is None or score<best[0]: best=(score,scale.copy(),rt.copy(),i+1)
        if np.max(abs(err))<.055: break
        scale=np.clip(scale*np.exp(-.95*err),.2,4)
    _,scale,rt,it=best; p['band_scale']=scale.tolist(); mid=np.nanmean(rt[3:5]); rel=abs(rt/target-1)
    report=dict(target=target.round(4).tolist(),measured=[round(float(v),4) if np.isfinite(v) else None for v in rt],bass_ratio=float(np.mean(rt[1:3])/mid),high_ratio=float(np.mean(rt[6:8])/mid),max_relative_error=float(np.nanmax(rel)),median_relative_error=float(np.nanmedian(rel)),iterations_tested=i+1,selected_iteration=it,valid_bands=int(np.isfinite(rt).sum()),at_scale_limit=bool(np.any((scale<=.200001)|(scale>=3.999999))))
    return p,report

def main():
    report=json.loads(Path('preset_validation.json').read_text()); presets=[p for p in load_presets().values() if p['name'] not in report]
    with ProcessPoolExecutor(max_workers=4) as pool:
        for p,r in pool.map(calibrate,presets):
            path=ROOT/(p['family'].lower().replace(' ','_')+'_'+p['character'].lower()+'.json'); path.write_text(json.dumps(p,indent=2)+'\n'); report[p['name']]=r
            Path('preset_validation.json').write_text(json.dumps(report,indent=2)+'\n'); print(p['name'],r['max_relative_error'],flush=True)
if __name__=='__main__': main()
