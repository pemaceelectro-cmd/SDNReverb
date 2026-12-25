import tempfile, time
from pathlib import Path
import numpy as np
import soundfile as sf
from sdn_reverb import SDN, render_file, calibrate_rt

def main():
    cfg=dict(fs=48000,ns=2,room=(12,16,6),sources=np.array([[4,4,1.5],[8,4,1.5]]),listener=np.array([6,12,1.6]),rt60=.7)
    x=np.zeros((48000,2),np.float32); x[0,0]=.5; x[100,1]=.3
    for n in (6,8,12):
        for channels in (2,6,8):
            c=dict(cfg,nodes=n,channels=channels,pattern='Cardioid',absorption=np.tile(np.linspace(.02,.2,8),(6,1)),spin=.1,wander=.2)
            a=SDN(**c); a.run(x[:1]); a=SDN(**c); t=time.perf_counter(); y=a.run(x); elapsed=time.perf_counter()-t
            b=SDN(**c); z=np.concatenate([b.run(x[i:i+512]) for i in range(0,len(x),512)])
            assert np.isfinite(y).all() and np.max(np.abs(y))<10 and np.array_equal(y,z)
            assert np.any(y[1000:]!=0)
            if channels>2: assert np.all(y[:,3]==0)
            print(f'{n} nodes / {channels} channels: {1/elapsed:.1f}x realtime; block equivalence OK')
    for fs in (44100,48000,96000):
        for ch in (2,6,8):
            with tempfile.TemporaryDirectory() as d:
                p=Path(d)/'test.wav'; render_file(p,x[:512],dict(cfg,fs=fs,channels=ch)); info=sf.info(p)
                assert info.samplerate==fs and info.channels==ch and info.subtype=='PCM_24' and info.frames>512
    print('24-bit export: 9 combinations OK')
    scale, measured=calibrate_rt(cfg); print('Calibration:',np.round(measured,3)); assert np.isfinite(measured).all()
if __name__=='__main__': main()
