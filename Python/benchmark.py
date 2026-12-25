"""Benchmark and regression checks. Optional baseline is not used for V5 acoustic regression."""
import importlib.util, sys, time
import numpy as np
from sdn_reverb import SDN, graph
cfg=dict(fs=48000,ns=2,room=(12,16,6),sources=np.array([[4,4,1.5],[8,4,1.5]]),listener=np.array([6,12,1.6]),rt60=2.5,absorption=np.tile(np.linspace(.02,.2,8),(6,1)),spin=.1,wander=.2)
x=np.random.default_rng(42).normal(0,.02,(48000,2)).astype(np.float32)
old=None
if len(sys.argv)>1:
    spec=importlib.util.spec_from_file_location('sdn_reverb_v2_baseline',sys.argv[1]); old=importlib.util.module_from_spec(spec); sys.modules[spec.name]=old; spec.loader.exec_module(old)
def speed(cls,settings):
    e=cls(**settings); e.run(x[:512]); times=[]
    for _ in range(3):
        t=time.perf_counter(); e.run(x); times.append(time.perf_counter()-t)
    return 1/np.median(times)
for n in (6,8,12):
    c=dict(cfg,nodes=n)
    baseline=speed(old.SDN,c) if old else None
    for q in ('Eco','Standard','High'):
        settings=dict(c,quality=q); a=SDN(**settings); b=SDN(**settings)
        y=a.run(x); z=np.concatenate([b.run(x[i:i+511]) for i in range(0,len(x),511)])
        assert np.array_equal(y,z) and np.isfinite(y).all() and np.max(np.abs(y))<10
        assert np.array_equal(a.reverse[a.reverse],np.arange(len(a.dest))) and a.size&(a.size-1)==0
        v=speed(SDN,settings)
        print(f'{n:2} {q:8} {len(a.dest):3} links {v:6.2f}x'+(f' | V2 {baseline:.2f}x | gain {v/baseline:.2f}x' if baseline else ''),flush=True)
print('All quality modes: finite, block invariant, symmetric topology.',flush=True)
