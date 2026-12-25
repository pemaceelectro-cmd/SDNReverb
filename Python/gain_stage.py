"""Conservative factory master-gain staging; not a limiter or loudness normalization."""
import json, math, ast
from pathlib import Path
import numpy as np
from dsp import SDN
from preset_library import load_presets,engine_settings,ROOT

def main():
    report={}; log=Path('v7_gain_staging.log')
    if log.exists():
        for line in log.read_text().splitlines():
            if ' {' in line:
                name,value=line.split(' {',1); report[name]=ast.literal_eval('{'+value)
    fs=48000; rng=np.random.default_rng(763)
    t=np.arange(fs,dtype=float)/fs
    for name,p in load_presets().items():
        if name in report:
            rng.normal(0,.15,fs); rng.normal(0,.15,fs)
            continue
        peak=0.
        for ns in (1,2):
            cfg=engine_settings(p,fs=fs,ns=ns); cfg.update(output_db=0,spatial_dry=True)
            # Both coherent channels are driven in these conservative sample-peak tests.
            signals=(np.full(fs,.8,np.float32),(.8*np.sin(2*np.pi*110*t)).astype(np.float32),np.clip(rng.normal(0,.15,fs),-.8,.8).astype(np.float32))
            for s in signals:
                x=np.repeat(s[:,None],ns,axis=1); x=np.concatenate((x,np.zeros_like(x)),axis=0); e=SDN(**cfg); y=e.run(x); peak=max(peak,float(np.max(np.abs(y))))
        # Aim at -8 dBFS on these tests, never exceed the existing +12 dB master range.
        gain=float(np.clip(-8-20*math.log10(max(peak,1e-12)),-36,12)); gain=math.floor(gain*2)/2
        p['output_db']=gain
        path=ROOT/(p['family'].lower().replace(' ','_')+'_'+p['character'].lower()+'.json'); path.write_text(json.dumps(p,indent=2)+'\n')
        report[name]=dict(output_db=gain,reference_peak_unity=peak,reference_peak_with_gain=peak*10**(gain/20)); print(name,report[name],flush=True)
    Path('gain_staging.json').write_text(json.dumps(report,indent=2))
if __name__=='__main__': main()
