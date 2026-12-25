"""Exercise live RT60 changes and the compensated filter's fixed poles."""
import numpy as np
from dsp import SDN
from absorption_filters import response
from preset_library import load_presets,engine_settings

def main():
    p=load_presets()['Concert Hall - Neutral']; rng=np.random.default_rng(42)
    x=rng.uniform(-.2,.2,(48000,2)).astype(np.float32)
    for fs in (44100,48000,96000):
        e=SDN(**engine_settings(p,fs=fs)); poles=e.poles.copy(); peak=0
        for rt in (.2,12.,.1,30.,1.85):
            e.set_rt60(rt); assert np.array_equal(e.poles,poles)
            assert np.max(np.abs(response(e.filter_config[0],e.poles,fs,np.linspace(0,fs/2,4097))))<1
            for i in range(0,len(x),512):
                y=e.run(x[i:i+512]); assert np.isfinite(y).all(); peak=max(peak,float(np.max(abs(y))))
            assert peak<10
        print(fs,'Hz: five live decay transitions, finite output, peak',peak)
if __name__=='__main__':main()
