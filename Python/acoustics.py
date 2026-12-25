"""Input validation and atmospheric / feedback filter models."""
import numpy as np
import math
from functools import lru_cache

def array(value,shape,name):
    a=np.asarray(value,dtype=float)
    if a.shape!=shape or not np.isfinite(a).all(): raise ValueError('Invalid '+name)
    return a

def validate_positions(room,sources,listener,ns,angle,width):
    r=array(room,(3,),'room'); s=array(sources,(ns,3),'sources'); l=array(listener,(3,),'listener')
    if np.any(s<0) or np.any(s>r) or np.any(l<0) or np.any(l>r): raise ValueError('Positions outside room')
    if not math.isfinite(angle) or not math.isfinite(width) or not 0<=width<=3: raise ValueError('Invalid microphone geometry')

def validate_config(fs,ns,room,sources,listener,angle,width,rt,wet,n,ch,pattern,absorption,spin,wander,scale,output):
    r=array(room,(3,),'room')
    if not isinstance(fs,(int,np.integer)) or not 8000<=fs<=192000 or ns not in (1,2) or ch not in (2,6,8) or n not in (6,8,12) or pattern not in ('Omni','Cardioid'): raise ValueError('Unsupported audio configuration')
    if np.any(r<2) or np.any(r>100): raise ValueError('Room dimensions must be 2–100 m')
    validate_positions(r,sources,listener,ns,angle,width)
    for value,lo,hi in [(rt,.1,30),(wet,-120,12),(output,-60,12),(spin,0,2),(wander,0,2)]:
        if not math.isfinite(value) or not lo<=value<=hi: raise ValueError('Parameter out of range')
    if absorption is not None:
        a=array(absorption,(6,8),'absorption')
        if np.any(a<0) or np.any(a>.99): raise ValueError('Absorption out of range')
    if scale is not None:
        a=array(scale,(8,),'band scale')
        if np.any(a<.2) or np.any(a>4): raise ValueError('Band scale out of range')

def air_db_per_m(f):
    """ISO 9613-1 formula at 20 C, 50% RH, 101.325 kPa."""
    f=np.asarray(f,float); T=293.15; tr=T/293.15
    h=50*10**(-6.8346*(273.16/T)**1.261+4.6151)
    frO=24+40400*h*(.02+h)/(.391+h)
    frN=tr**(-.5)*(9+280*h*np.exp(-4.17*(tr**(-1/3)-1)))
    return 8.686*f*f*(1.84e-11*np.sqrt(tr)+tr**(-2.5)*(.01275*np.exp(-2239.1/T)/(frO+f*f/frO)+.1068*np.exp(-3352/T)/(frN+f*f/frN)))

@lru_cache(maxsize=16)
def filter_basis(poles):
    z=np.exp(-1j*np.linspace(0,np.pi,2049)); residual=np.ones_like(z); basis=[]
    for p in poles:
        low=p/(1-(1-p)*z); basis.append(residual*low); residual=residual*(1-low)
    return np.array(basis+[residual])

def bounded_filter_gains(gains,poles):
    """Constrain sampled stationary filter magnitude, not a proof for modulation."""
    basis=filter_basis(tuple(float(p) for p in poles))
    response=np.max(np.abs(gains@basis),axis=1)
    return gains*np.minimum(1,.999/np.maximum(response,1e-12))[:,None]
