"""Fixed-pole, minimum-phase fourth-order shelving cascade for SDN losses.

Each shelf is two identical biquads. Its magnitude is
(L + H*t**4)/(1+t**4), t = tan(pi*f/fs)/tan(pi*fc/fs).
Only numerator coefficients vary with decay settings; poles remain fixed.
"""
import numpy as np
from functools import lru_cache

@lru_cache(maxsize=32)
def design_grid(fs, bands):
    bands=np.asarray(bands,float)
    fc=np.minimum(np.sqrt(bands[:-1]*bands[1:]),fs*.45)
    k=np.tan(np.pi*fc/fs)
    den=1+np.sqrt(2)*k+k*k
    poles=np.column_stack((2*(k*k-1)/den,(1-np.sqrt(2)*k+k*k)/den))
    def weights(freq):
        t=(np.tan(np.pi*np.asarray(freq)/fs)[:,None]/k)**4
        return t/(1+t)
    centers=np.minimum(bands,fs*.47)
    grid=np.unique(np.r_[np.linspace(0,fs*.499999,4097),np.geomspace(1,fs*.499999,2048),centers,fc])
    return k,den,poles,weights(centers),weights(grid)

def design(gains,fs,bands):
    k,den,poles,w,grid=design_grid(fs,tuple(bands))
    # Fit log magnitude at octave centers. Each unknown is the high/low
    # ratio of one shelf; first unknown is the broadband gain.
    logtarget=np.log(np.maximum(gains,1e-8)); u=np.column_stack((logtarget[:,0],np.diff(logtarget,axis=1)))
    for _ in range(7):
        r=np.exp(u[:,1:]); a=1+w[None,:,:]*(r[:,None,:]-1)
        pred=u[:,:1]+np.log(a).sum(axis=2)
        jac=np.concatenate((np.ones((len(u),8,1)),w[None,:,:]*r[:,None,:]/a),axis=2)
        # Regularization also handles unavailable octave centers at low fs.
        jt=jac.transpose(0,2,1); delta=np.linalg.solve(jt@jac+np.eye(8)*1e-5,(jt@(logtarget-pred)[:,:,None]))[:,:,0]
        u=np.clip(u+np.clip(delta,-1,1),-12,8)
    r=np.exp(u[:,1:]); base=np.exp(u[:,0]); response=base[:,None]*np.exp(np.log(1+grid[None,:,:]*(r[:,None,:]-1)).sum(axis=2))
    base*=np.minimum(1,.997/np.maximum(response.max(axis=1),1e-12))
    # Bilinear transform of sqrt(H)*s² + sqrt(2)*sqrt(sqrt(H)*sqrt(L))*s + sqrt(L), L=1.
    h=np.sqrt(r); cross=np.sqrt(2*h)*k; low=k*k
    b=np.stack(((h+cross+low)/den,2*(low-h)/den,(h-cross+low)/den),axis=2)
    return np.concatenate((b,np.column_stack((base,np.zeros_like(base),np.zeros_like(base)))[:,None,:]),axis=1),poles

def response(coeff,poles,fs,freq):
    z=np.exp(-2j*np.pi*np.asarray(freq)/fs); b=coeff[:,:7,:]; a=poles
    h=(b[:,:,0,None]+b[:,:,1,None]*z+b[:,:,2,None]*z*z)/(1+a[:,0,None]*z+a[:,1,None]*z*z)
    return coeff[:,7,0,None]*np.prod(h*h,axis=1)

def interpolation_loss(delays,spin,wander,fs,bands):
    """Estimate mean magnitude loss of the linear internal delay interpolator.

    Average log magnitude over independently sampled oscillator phases.
    For static delays the estimate is exact. This is not air/material loss.
    The compensation cannot request a gain above the stationary safety cap.
    """
    phases=(np.arange(128)+.5)*2*np.pi/128
    d=delays[:,None].astype(float)+spin*np.sin(phases)[None,:]+wander*np.sin(phases*37)[None,:]
    f=d-np.floor(d)
    q=np.sin(np.pi*np.minimum(np.asarray(bands),fs*.47)/fs)**2
    power=1-4*f[:,:,None]*(1-f[:,:,None])*q[None,None,:]
    return np.exp(.5*np.mean(np.log(np.maximum(power,1e-6)),axis=1))
