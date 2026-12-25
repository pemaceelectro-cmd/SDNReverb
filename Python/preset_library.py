"""Factory preset loading; JSON data are independent of the GUI."""
import json
from pathlib import Path
import numpy as np
ROOT=Path(__file__).parent/'presets'
def load_presets():
    result={}
    for path in sorted(ROOT.glob('*.json')):
        p=json.loads(path.read_text(encoding='utf-8'))
        if p['name'] in result: raise ValueError('Duplicate preset name')
        assert np.asarray(p['absorption']).shape==(6,8)
        assert np.all((np.asarray(p['absorption'])>=0)&(np.asarray(p['absorption'])<=.99))
        assert np.asarray(p['target_ratios']).shape==(8,) and min(p['target_ratios'])>0
        result[p['name']]=p
    return result

def engine_settings(p,fs=48000,ns=2):
    s=np.array(p['sources'],dtype=float)
    return dict(diffusion_ms=p.get('diffusion_ms',[]),diffusion_gain=p.get('diffusion_gain',.6),output_db=p.get('output_db',-6),spatial_dry=p.get('spatial_dry',False),early_db=p.get('early_db',0),late_db=p.get('late_db',0),direct_db=p.get('direct_db',0),fs=fs,ns=ns,room=tuple(p['room']),sources=s if ns==2 else s.mean(axis=0,keepdims=True),listener=np.array(p['listener']),angle=p['angle'],mic_width=p['mic_width'],rt60=p['rt60'],wet_db=p['wet_db'],nodes=p['nodes'],quality=p['quality'],pattern=p['pattern'],absorption=np.array(p['absorption']),band_scale=np.array(p['band_scale']),spin=p['spin'],wander=p['wander'])
