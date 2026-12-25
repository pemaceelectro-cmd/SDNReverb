"""Fast library regression and validation report consistency checks."""
import json
from pathlib import Path
import numpy as np
from preset_library import load_presets, engine_settings
from sdn_reverb import SDN

def main():
    p=load_presets(); report=json.loads(Path(__file__).with_name('preset_validation.json').read_text())
    assert len(p)==24 and set(report)<=set(p)
    for name,preset in p.items():
        room=np.array(preset['room']); assert np.all(room>=2)
        assert np.all(np.array(preset['sources'])>0) and np.all(np.array(preset['sources'])<room)
        assert np.all(np.array(preset['listener'])>0) and np.all(np.array(preset['listener'])<room)
        assert np.all(np.isfinite(preset['band_scale'])) and min(preset['band_scale'])>0
        if name in report:
            assert np.allclose(report[name]['target'],np.array(preset['target_ratios'])*preset['rt60'],atol=.00051)
        for ns in (1,2):
            x=np.zeros((4096,ns),np.float32); x[0,0]=.5
            engine=SDN(**engine_settings(preset,ns=ns)); y=engine.run(x)
            assert np.isfinite(y).all() and y.shape==(4096,2)
    for family in {a['family'] for a in p.values()}:
        c,n,w=[np.array(p[family+' - '+x]['target_ratios']) for x in ('Clear','Neutral','Warm')]
        assert c[1:3].mean()<n[1:3].mean()<w[1:3].mean(),family
        assert c[6:8].mean()>n[6:8].mean()>w[6:8].mean(),family
    print(f'24 presets: schema, positions, mono/stereo DSP and target tonal ordering OK; {len(report)} presets with fresh measured report')
if __name__=='__main__': main()
