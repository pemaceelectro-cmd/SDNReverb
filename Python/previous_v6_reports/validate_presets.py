import json
from pathlib import Path
import numpy as np
from preset_library import load_presets, engine_settings, ROOT
from sdn_reverb import measure_rt, calibrate_rt

def main(only=None):
    path_report=Path('preset_validation.json')
    report=json.loads(path_report.read_text()) if path_report.exists() else {}
    for name,p in load_presets().items():
        if only is not None and p['family'] not in only: continue
        if name in report: continue
        cfg=engine_settings(p)
        scale,rt=calibrate_rt(cfg,p['target_ratios'],iterations=2)
        # Unreliable decay fits are reported as null.
        p['band_scale']=scale.tolist()
        path=ROOT/(p['family'].lower().replace(' ','_')+'_'+p['character'].lower()+'.json')
        path.write_text(json.dumps(p,indent=2)+'\n')
        target=p['rt60']*np.array(p['target_ratios']); mid=np.nanmean(rt[3:5])
        report[name]={'target':target.round(3).tolist(),'measured':[round(float(v),3) if np.isfinite(v) else None for v in rt],'bass_ratio':round(float(rt[1:3].mean()/mid),3),'high_ratio':round(float(rt[6:8].mean()/mid),3),'max_relative_error':round(float(np.nanmax(abs(rt/target-1))),3)}
        print(name,report[name],flush=True)
        Path('preset_validation.json').write_text(json.dumps(report,indent=2)+'\n')
if __name__=='__main__':main()
