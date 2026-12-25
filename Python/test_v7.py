"""V8 diffusion and factory calibration regression."""
import json,time,tempfile
from pathlib import Path
import numpy as np
import soundfile as sf
from dsp import SDN
from preset_library import load_presets,engine_settings
from audio_io import render_file
from check_c80 import measure

def main():
 p=load_presets(); r=json.loads(Path('v8_validation.json').read_text()); assert len(p)==len(r)==24
 for name,c in p.items():
    assert abs(r[name]['c80_db']-c['c80_target_db'])<.2
    for ns in (1,2):
        e=SDN(**engine_settings(c,ns=ns)); x=np.zeros((4096,ns),np.float32); x[0,0]=1; assert np.isfinite(e.run(x)).all()
 for fam in {a['family'] for a in p.values()}:
    rows=[r[fam+' - '+ch] for ch in ('Clear','Neutral','Warm')]; a=np.asarray([v['rt60_s'] for v in rows]); mid=a[:,3:5].mean(axis=1)
    assert np.all(np.diff([v['c80_db'] for v in rows])<0)
    assert np.all(np.diff(a[:,1:3].mean(axis=1)/mid)>0)
    assert np.all(np.diff(a[:,6:8].mean(axis=1)/mid)<0)
 cfg=engine_settings(p['Concert Hall - Neutral']); cfg.update(wet_db=0,output_db=0,spatial_dry=True)
 x=np.zeros((48000*3,2),np.float32); x[0,0]=1; x[100,1]=.5
 def render(g,ap):
    e=SDN(**dict(cfg,diffusion_ms=cfg['diffusion_ms'] if ap else [])); e.balance_target[:]=g; e.balance_current[:]=g; return e.run(x)
 assert np.array_equal(render([1,0,0],True),render([1,0,0],False))
 def direct(ap):
    e=SDN(**dict(cfg,wet_db=-120,diffusion_ms=cfg['diffusion_ms'] if ap else [])); e.balance_target[:]=[0,0,1]; e.balance_current[:]=e.balance_target; return e.run(x)
 assert np.array_equal(direct(True),direct(False))
 wet=render([0,1,0],True); raw=render([0,1,0],False)
 assert np.max(np.abs(wet-raw))>1e-6
 assert abs(np.sum(wet.astype(float)**2)/np.sum(raw.astype(float)**2)-1)<.01
 assert np.allclose(render([1,1,1],True),render([1,0,0],True)+wet+render([0,0,1],True),atol=2e-7)
 print('24 C80 targets, eight spectral orderings, 48 mono/stereo smoke tests; direct/early unchanged, late energy preserved within 1%.',flush=True)
 for n in (6,8,12):
    for ch in (2,6,8):
        c=dict(cfg,nodes=n,channels=ch); a=SDN(**c); b=SDN(**c); y=a.run(x[:48000]); z=np.concatenate([b.run(x[i:min(i+511,48000)]) for i in range(0,48000,511)])
        assert np.array_equal(y,z) and np.isfinite(y).all()
        if ch>2: assert np.all(y[:,3]==0)
 for fs in (44100,48000,96000):
    for ch in (2,6,8):
        with tempfile.TemporaryDirectory() as d:
            path=Path(d)/'test.wav'; render_file(path,x[:512],dict(cfg,fs=fs,channels=ch,rt60=.2)); i=sf.info(path); assert i.samplerate==fs and i.channels==ch and i.subtype=='PCM_24' and i.frames>512
 for key,v in [('diffusion_gain',1),('diffusion_ms',[float('nan')]),('diffusion_ms',[0]),('diffusion_ms',[1]*5)]:
    try: SDN(**dict(cfg,**{key:v}))
    except ValueError: pass
    else: raise AssertionError(key)
 print('9 diffusion block-continuity checks, 9 PCM24 exports, invalid settings rejected.',flush=True)
 for n in (6,8,12):
    c=dict(cfg,nodes=n); a=SDN(**c); b=SDN(**dict(c,diffusion_ms=[])); a.run(x[:512]); b.run(x[:512]); times=[]
    for e in (b,a):
        t=[]
        for _ in range(3):
            start=time.perf_counter(); e.run(x[:48000]); t.append(time.perf_counter()-start)
        times.append(float(np.median(t)))
    print(f'{n} nodes: bypass {1/times[0]:.2f}x, diffusion {1/times[1]:.2f}x, CPU delta {(times[1]/times[0]-1)*100:.1f}%',flush=True)
if __name__=='__main__':main()
