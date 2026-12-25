"""DSP benchmark on a common geometry; run under either V7.1 or V8."""
import time,json,sys
import numpy as np
from dsp import SDN

def main():
    cfg=dict(fs=48000,ns=2,room=(12,16,6),sources=np.array([[4,4,1.5],[8,4,1.5]]),listener=np.array([6,12,1.6]),rt60=2.5,absorption=np.tile(np.linspace(.02,.2,8),(6,1)),spin=.1,wander=.2,diffusion_ms=[5.3,8.7,14.1],diffusion_gain=.65)
    x=np.random.default_rng(42).normal(0,.02,(48000,2)).astype(np.float32); report={}
    for n in (6,8,12):
        for q in ('Eco','Standard','High'):
            e=SDN(**dict(cfg,nodes=n,quality=q)); e.run(x[:512]); times=[]
            for _ in range(5):
                start=time.perf_counter(); e.run(x); times.append(time.perf_counter()-start)
            report[f'{n} {q}']=dict(links=len(e.dest),realtime=float(1/np.median(times)),median_s=float(np.median(times)))
    print(json.dumps(report,indent=2))
if __name__=='__main__':main()
