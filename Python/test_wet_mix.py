"""Wet/dry crossfade, legacy preset equivalence and block continuity."""
import numpy as np
from dsp import SDN
from preset_library import load_presets,engine_settings
from pathlib import Path
import json

def main():
 p=load_presets()['Studio - Neutral']; cfg=engine_settings(p); cfg.update(output_db=0,spatial_dry=False)
 x=np.zeros((24000,2),np.float32); x[0]=[.5,.25]
 wet=SDN(**dict(cfg,wet_db=0)).run(x)
 for db in (-60,-20,-6,0,6,12):
  g=10**(db/20); dry=max(0,1-g)
  y=SDN(**dict(cfg,wet_db=db)).run(x)
  assert np.allclose(y,dry*x+g*wet,atol=2e-7,rtol=1e-5),db
  print(f'{db:4} dB: dry {dry:.6f}, wet {g:.6f}')
 for spatial in (False,True):
  c=dict(cfg,spatial_dry=spatial,early_db=-120,late_db=-120,wet_db=0)
  assert np.max(np.abs(SDN(**c).run(x)))<1e-6
  a=SDN(**dict(cfg,spatial_dry=spatial)); b=SDN(**dict(cfg,spatial_dry=spatial)); a.wet_target=b.wet_target=1.
  y=a.run(x); z=np.concatenate([b.run(x[i:i+511]) for i in range(0,len(x),511)])
  assert np.array_equal(y,z)
  assert abs(float(a.wet_current[0])-1)<.001
 print('Full-wet endpoint, smooth transitions and block continuity: OK')
 for f in Path('presets').glob('*.json'):
  old=json.loads(Path('v82_direct_reference.json').read_text())[f.name]; new=json.loads(f.read_text()); g=10**(new['wet_db']/20)
  assert np.isclose((1-g)*10**(new['direct_db']/20),10**(old/20))
 print('24 factory default direct gains analytically preserved.')
if __name__=='__main__': main()
