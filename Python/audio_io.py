"""Offline PCM export."""
import numpy as np
import os
import tempfile
from pathlib import Path
import soundfile as sf
from dsp import SDN, C

def render_file(path,audio,settings):
    engine=SDN(**settings); fs=settings['fs']; tail=int((1.5*settings['rt60']*max(1.,float(np.max(engine.band_scale)))+2*np.linalg.norm(settings['room'])/C)*fs)+engine.diffusion_tail_samples(); peak=0.
    path=Path(path)
    if audio.ndim!=2 or audio.shape[1]!=engine.ns or not np.isfinite(audio).all(): raise ValueError('Invalid export audio')
    fd,temp=tempfile.mkstemp(suffix='.wav',dir=path.parent); os.close(fd)
    try:
        with sf.SoundFile(temp,'w',samplerate=fs,channels=engine.channels,subtype='PCM_24',format='WAVEX' if engine.channels>2 else 'WAV') as f:
            for start in range(0,len(audio)+tail,2048):
                n=min(2048,len(audio)+tail-start); block=np.zeros((n,audio.shape[1]),np.float32)
                count=max(0,min(n,len(audio)-start)); block[:count]=audio[start:start+count]
                y=engine.run(block)
                if not np.isfinite(y).all(): raise ValueError('Non-finite DSP output')
                peak=max(peak,engine.peak); f.write(np.clip(y,-1,1-2**-23))
        os.replace(temp,path)
    finally:
        if os.path.exists(temp): os.unlink(temp)
    return peak
