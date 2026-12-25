"""Selective-filter numerical regression and comparison with V7.1."""
import numpy as np
from absorption_filters import design,response
from acoustics import bounded_filter_gains,filter_basis
from dsp import BANDS,SDN
from preset_library import load_presets,engine_settings

def main():
    rng=np.random.default_rng(42)
    targets=np.vstack([np.ones(8)*.8,np.linspace(.98,.2,8),[.96,.97,.96,.96,.96,.96,.96,.4],rng.uniform(.4,.98,(32,8))])
    for fs in (8000,44100,48000,96000,192000):
        c,p=design(targets,fs,BANDS)
        assert np.isfinite(c).all() and np.max(np.abs([np.roots([1,*row]) for row in p]))<1
        freq=np.unique(np.r_[np.linspace(0,fs/2,12001),np.geomspace(1,fs/2,12001)])
        peak=np.abs(response(c,p,fs,freq)).max()
        assert peak<1, (fs,peak)
        assert np.max(np.abs(np.abs(response(c[:1],p,fs,freq))-.8))<1e-8
        print(fs,'Hz: stationary maximum',round(float(peak),6),flush=True)
    fs=48000; p=load_presets(); old=[]; new=[]
    for name,preset in p.items():
        e=SDN(**engine_settings(preset)); from acoustics import air_db_per_m
        g=10**(-3*e.delays[:,None]/(fs*preset['rt60']*e.band_scale[None,:]))*np.sqrt(1-e.absorption[e.walls[e.orig]])
        if e.air:g*=10**(-e.distances[:,None]*air_db_per_m(BANDS)[None,:]/20)
        poles=1-np.exp(-2*np.pi*np.sqrt(BANDS[:-1]*BANDS[1:])/fs)
        z=np.exp(-2j*np.pi*BANDS/fs); residual=np.ones(8,complex); basis=[]
        for k in poles:
            lp=k/(1-(1-k)*z); basis.append(residual*lp); residual*=1-lp
        basis=np.array(basis+[residual]); before=bounded_filter_gains(g,poles)@basis
        c,a=design(g,fs,BANDS); after=response(c,a,fs,BANDS)
        old.extend(np.abs(20*np.log10(np.maximum(np.abs(before),1e-12)/g)).ravel()); new.extend(np.abs(20*np.log10(np.maximum(np.abs(after),1e-12)/g)).ravel())
    print('Octave center absolute error (dB), median V7.1 design / V8 design on same gains:',np.median(old),np.median(new),flush=True)
    print('95th percentile:',np.percentile(old,95),np.percentile(new,95),flush=True)
    # High-band-only loss: check spill into lower octave centers.
    g=np.array([[.9]*7+[.3]]); c,a=design(g,fs,BANDS)
    print('High-band attenuation test, target/actual:',g.tolist(),np.abs(response(c,a,fs,BANDS)).tolist(),flush=True)
    print('Selective absorption filter regression passed.',flush=True)
if __name__=='__main__':main()
