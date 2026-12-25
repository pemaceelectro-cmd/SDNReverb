"""Spatial fixed-node Scattering Delay Network, Python/Numba prototype."""
import math
import numpy as np
from numba import njit

C = 343.0

BANDS = np.array([63,125,250,500,1000,2000,4000,8000], dtype=float)
WALLS = ('Left','Right','Front','Back','Floor','Ceiling')

@njit(cache=True, nogil=True, inline='always')
def tap(buf, cursor, delay, cubic):
    mask = len(buf)-1; k=int(delay); f=delay-k; pos=cursor-k
    b=buf[pos&mask]; c=buf[(pos-1)&mask]
    if not cubic: return b+f*(c-b)
    a=buf[(pos+1)&mask]; d=buf[(pos-2)&mask]
    return b+f*((-a/3-b/2+c-d/6)+f*((a/2-b+c/2)+f*(-a/6+b/2-c/2+d/6)))

@njit(cache=True, nogil=True)
def process(x, source_hist, links, node_hist, early_hist, balance, balance_target, ptr, delays, gains, filters, poles,
            ci, ti, co, to, cd, td, wet, wet_target, dry_mix, dry_target, output_gain, output_target, gain_current, smooth,
            incoming, injection, phase, fs, spin, wander, out, starts, dest, reverse,
            norms, mod, steps, clock, period, cubic, static_cubic, flat, weights, peak_state, delay_int, edge_offsets, edge_masks, ap_buffer, ap_lengths, ap_index, ap_gain, filter_moving):
    ns=x.shape[1]; n=len(node_hist); nm=out.shape[1]; mask=source_hist.shape[1]-1
    moving=spin!=0 or wander!=0
    peak=0.
    for t in range(len(x)):
        if moving and clock[0]==0:
            # Calculate oscillator endpoints at control rate; interpolate continuously.
            future=phase[0]+period/fs
            for i in range(n):
                for e in range(starts[i],starts[i+1]):
                    j=dest[e]
                    target=spin*math.sin(2*math.pi*(.31+.013*(i+j))*future+j*2.1+i)+wander*math.sin(2*math.pi*(.071+.003*i)*future+i*1.7)
                    steps[e]=(target-mod[e])/period
            phase[0]=future
        for k in range(ns): source_hist[k,ptr]=x[t,k]
        for i in range(n):
            u=0.
            for k in range(ns):
                ci[k,i,0]+=smooth*(ti[k,i,0]-ci[k,i,0]); ci[k,i,1]+=smooth*(ti[k,i,1]-ci[k,i,1])
                u+=ci[k,i,1]*tap(source_hist[k],ptr,ci[k,i,0],cubic)
            injection[i]=u
        for e in range(len(dest)):
            if moving:
                mod[e]+=steps[e]
                # Linear interpolation inside the feedback loop limits overshoot.
                delay=max(2.,delays[e]+mod[e]); k=int(delay); f=delay-k; pos=ptr-k
                offset=edge_offsets[e]; emask=edge_masks[e]
                a=links[offset+(pos&emask)]; b=links[offset+((pos-1)&emask)]
                incoming[e]=a+f*(b-a)
            else:
                # Fixed fractional delays: precomputed interpolation coefficients.
                k=delay_int[e]; pos=ptr-k
                offset=edge_offsets[e]; emask=edge_masks[e]
                incoming[e]=weights[e,1]*links[offset+(pos&emask)]+weights[e,2]*links[offset+((pos-1)&emask)]
        if moving: clock[0]=(clock[0]+1)%period
        for i in range(n):
            total=0.
            for e in range(starts[i],starts[i+1]): total+=incoming[reverse[e]]
            # Separate the first fixed-junction arrivals from recursive arrivals.
            # Output trims do not alter the feedback loop or its stability.
            node_hist[i,ptr]=total*norms[i]
            early_hist[i,ptr]=injection[i]
            common=2*total/(starts[i+1]-starts[i])+injection[i]*norms[i]
            for e in range(starts[i],starts[i+1]):
                v=common-incoming[reverse[e]]
                # Fixed poles; smooth only feedforward coefficients and trim.
                for b in range(7):
                    if filter_moving:
                        for c in range(3):
                            delta=gains[e,b,c]-gain_current[e,b,c]
                            if abs(delta)<1e-12: gain_current[e,b,c]=gains[e,b,c]
                            else: gain_current[e,b,c]+=smooth*delta
                    b0,b1,b2=gain_current[e,b]
                    a1,a2=poles[b]
                    for stage in range(2):
                        j=4*b+2*stage
                        y=b0*v+filters[e,j]
                        filters[e,j]=b1*v-a1*y+filters[e,j+1]
                        filters[e,j+1]=b2*v-a2*y
                        v=y
                if filter_moving:
                    delta=gains[e,7,0]-gain_current[e,7,0]
                    if abs(delta)<1e-12: gain_current[e,7,0]=gains[e,7,0]
                    else: gain_current[e,7,0]+=smooth*delta
                links[edge_offsets[e]+(ptr&edge_masks[e])]=v*gain_current[e,7,0]
        wet[0]+=smooth*(wet_target-wet[0])
        # Complementary linear-amplitude crossfade; 0 dB wet is fully wet.
        dry_gain=max(0.,1.-wet[0])
        dry_mix[0]+=smooth*(dry_target-dry_mix[0])
        output_gain[0]+=smooth*(output_target-output_gain[0])
        # Smooth independent first-reflection, recursive and geometric-direct gains.
        for b in range(3):
            balance[b]+=smooth*(balance_target[b]-balance[b])
        for m in range(nm):
            w=0.; late=0.; d=0.
            for i in range(n):
                co[m,i,0]+=smooth*(to[m,i,0]-co[m,i,0]); co[m,i,1]+=smooth*(to[m,i,1]-co[m,i,1])
                w+=co[m,i,1]*tap(early_hist[i],ptr,co[m,i,0],cubic)
                late+=co[m,i,1]*tap(node_hist[i],ptr,co[m,i,0],cubic)
            # Output-only all-pass cascade, outside the feedback network.
            for a in range(ap_lengths.shape[1]):
                k=ap_index[m,a]; delayed=ap_buffer[m,a,k]
                v=late+ap_gain*delayed; late=delayed-ap_gain*v
                ap_buffer[m,a,k]=v; ap_index[m,a]=0 if k+1==ap_lengths[m,a] else k+1
            w=balance[0]*w+balance[1]*late
            for k in range(ns):
                cd[m,k,0]+=smooth*(td[m,k,0]-cd[m,k,0]); cd[m,k,1]+=smooth*(td[m,k,1]-cd[m,k,1])
                if dry_mix[0]>1e-7: d+=cd[m,k,1]*tap(source_hist[k],ptr,cd[m,k,0],cubic)
            dry=x[t,0] if ns==1 and m<2 else (x[t,m] if m<ns else 0.)
            out[t,m]=output_gain[0]*(dry_gain*((1-dry_mix[0])*dry+dry_mix[0]*balance[2]*d)+wet[0]*w)
            sample=abs(out[t,m])
            if not math.isfinite(sample): peak=np.inf
            elif sample>peak: peak=sample
        ptr=(ptr+1)&mask
    peak_state[0]=peak
    return ptr


def graph(n, quality):
    # Symmetric connected ring, with diametrically opposed links.
    degree=min(n-1, {'Eco':5,'Standard':7,'High':n-1}[quality])
    pairs=[]; starts=[0]
    for i in range(n):
        neighbors=sorted({(i+k)%n for k in range(1,degree//2+1)} | {(i-k)%n for k in range(1,degree//2+1)} | ({(i+n//2)%n} if degree%2 else set()))
        pairs.extend((i,j) for j in neighbors); starts.append(len(pairs))
    lookup={p:e for e,p in enumerate(pairs)}
    return np.array(starts,np.int32), np.array([j for i,j in pairs],np.int32), np.array([lookup[j,i] for i,j in pairs],np.int32), np.array([i for i,j in pairs],np.int32)


def junctions(room,n):
    w,d,h=room
    nodes=[[0,d/2,h/2],[w,d/2,h/2],[w/2,0,h/2],[w/2,d,h/2],[w/2,d/2,0],[w/2,d/2,h]]
    walls=list(range(6))
    for i in range(n-6):
        face=i%6; a=np.array(nodes[face]); axes=[k for k in range(3) if k!=face//2]; a[axes[0]]*=.5; a[axes[1]]*=1.5; nodes.append(a.tolist()); walls.append(face)
    return np.array(nodes),np.array(walls)


def geometry(room,sources,listener,angle,mic_width,fs,n=6,channels=2,pattern='Omni'):
    nodes,_=junctions(room,n); a=math.radians(angle); axis=np.array([math.cos(a),math.sin(a),0.]); forward=np.array([-math.sin(a),math.cos(a),0.])
    microphones=[listener-axis*mic_width/2,listener+axis*mic_width/2]; directions=[forward,forward]
    if channels>2:
        # WAV channel order: FL FR FC LFE BL BR [SL SR]. LFE silent.
        for deg in ([0,0,-110,110] if channels==6 else [0,0,-150,150,-90,90]):
            r=math.radians(deg); v=forward*math.cos(r)+axis*math.sin(r); microphones.append(listener+v*mic_width/2); directions.append(v)
    microphones=np.clip(microphones,.01,np.array(room)-.01)
    def paths(a,b,scale,receiver=False):
        delta=np.asarray(b)[None,:,:]-np.asarray(a)[:,None,:]; dist=np.linalg.norm(delta,axis=2); gain=scale/np.maximum(1.,dist)
        if receiver and pattern=='Cardioid': gain*=.5*(1+np.clip(np.sum(delta*np.array(directions)[:,None,:],axis=2)/np.maximum(dist,1e-9),-1,1))
        if receiver and channels>2: gain[3]=0
        return np.stack((np.maximum(2,dist*fs/C),gain),axis=-1).astype(np.float32)
    # Preserve geometric attenuation, but bound each injection and receiver vector.
    ref=np.prod(room)**(1/3)/2
    injection=paths(sources,nodes,ref/math.sqrt(n))
    reception=paths(microphones,nodes,ref/math.sqrt(n),True)
    for a in (injection,reception):
        a[:,:,1]/=np.maximum(1.,np.linalg.norm(a[:,:,1],axis=1,keepdims=True))
    injection[:,:,1]/=math.sqrt(len(sources))
    reception[:,:,1]*=.25
    return nodes,microphones,injection,reception,paths(microphones,sources,1.,True)


class SDN:
    def __init__(self,fs,ns,room,sources,listener,angle=0,mic_width=.3,rt60=2.5,wet_db=-6,spatial_dry=False,nodes=6,channels=2,pattern='Omni',absorption=None,spin=0.,wander=0.,band_scale=None,quality="High",output_db=-6.,air=True,early_db=0.,late_db=0.,direct_db=0.,diffusion_ms=(),diffusion_gain=.6):
        from acoustics import validate_config
        validate_config(fs,ns,room,sources,listener,angle,mic_width,rt60,wet_db,nodes,channels,pattern,absorption,spin,wander,band_scale,output_db)
        # Separate preallocated state per output and stage.
        ms=np.asarray(diffusion_ms,dtype=float)
        if ms.ndim!=1 or len(ms)>4 or not np.isfinite(ms).all() or np.any((ms<.5)|(ms>80)) or not math.isfinite(diffusion_gain) or not 0<=diffusion_gain<=.85: raise ValueError('Invalid diffusion settings')
        self.ap_gain=float(diffusion_gain)
        self.ap_lengths=np.array([[max(1,round(fs*d*.001*(1+.037*m+.009*m*a))) for a,d in enumerate(ms)] for m in range(channels)],np.int32)
        self.ap_index=np.zeros_like(self.ap_lengths)
        self.ap_buffer=np.zeros((channels,len(ms),int(self.ap_lengths.max()) if len(ms) else 1),np.float32)
        self.balance_target=self._balance(early_db,late_db,direct_db); self.balance_current=self.balance_target.copy()
        self.air=air; self.output_target=10**(output_db/20); self.output_current=np.array([self.output_target],np.float32); self.peak=0.; self.peak_state=np.zeros(1,np.float64)
        self.distances=None
        self.fs,self.ns,self.room=fs,ns,tuple(room); self.n=nodes; self.channels=channels; self.pattern=pattern
        if nodes not in (6,8,12) or quality not in ('Eco','Standard','High'): raise ValueError('Invalid network quality or node count')
        self.quality=quality; self.starts,self.dest,self.reverse,self.orig=graph(nodes,quality)
        self.norms=(1/np.sqrt(np.diff(self.starts))).astype(np.float32)
        self.ptr=0; self.size=1 << (int(np.linalg.norm(room)*fs/C+abs(spin)+abs(wander))+64).bit_length()
        edges=len(self.dest)
        self.source_hist=np.zeros((ns,self.size),np.float32); self.node_hist=np.zeros((nodes,self.size),np.float32); self.early_hist=np.zeros_like(self.node_hist)
        pos,self.walls=junctions(room,nodes); dist=np.linalg.norm(pos[self.orig]-pos[self.dest],axis=1); self.delays=np.maximum(3,dist*fs/C).astype(np.float32); self.distances=dist; self.delay_int=self.delays.astype(np.int32)
        # Every internal line uses its own power-of-two capacity, packed into one array.
        capacities=np.array([1 << int(d+spin+wander+8).bit_length() for d in self.delays],np.int64)
        self.edge_masks=capacities-1; self.edge_offsets=np.concatenate(([0],np.cumsum(capacities[:-1]))).astype(np.int64)
        self.links=np.zeros(int(capacities.sum()),np.float32)
        self.cubic=quality!='Eco'; self.static_cubic=False; self.period={'Eco':64,'Standard':32,'High':16}[quality]
        f=self.delays-np.floor(self.delays); self.weights=np.zeros((edges,4),np.float32)
        if self.static_cubic:
            self.weights[:,0]=-f*(f-1)*(f-2)/6; self.weights[:,1]=(f+1)*(f-1)*(f-2)/2; self.weights[:,2]=-(f+1)*f*(f-2)/2; self.weights[:,3]=(f+1)*f*(f-1)/6
        else: self.weights[:,1]=1-f; self.weights[:,2]=f
        self.filters=np.zeros((edges,28),np.float64)
        from absorption_filters import design_grid
        self.poles=design_grid(fs,tuple(BANDS))[2]
        self.mod=np.zeros(edges,np.float64); self.steps=np.zeros(edges,np.float64); self.clock=np.zeros(1,np.int32)
        if spin or wander:
            i=self.orig; j=self.dest; self.mod[:]=spin*np.sin(j*2.1+i)+wander*np.sin(i*1.7)
        self.absorption=np.zeros((6,8)) if absorption is None else np.clip(np.asarray(absorption),0,.99); self.band_scale=np.ones(8) if band_scale is None else np.asarray(band_scale)
        self.incoming=np.zeros(edges,np.float32); self.injection=np.zeros(nodes,np.float32); self.phase=np.zeros(1,np.float64); self.spin=spin; self.wander=wander
        i,o,d=geometry(room,sources,listener,angle,mic_width,fs,nodes,channels,pattern)[2:]; self.in_current,self.out_current,self.direct_current=i.copy(),o.copy(),d.copy(); self.targets=i,o,d
        self.wet_current=np.array([10**(wet_db/20)],np.float32); self.wet_target=float(self.wet_current[0]); self.direct_mix=float(spatial_dry); self.dry_current=np.array([self.direct_mix],np.float32); self.smooth=1-math.exp(-1/(.035*fs)); self.set_rt60(rt60); self.gain_current=self.filter_config[0].copy()

    @staticmethod
    def _balance(*values):
        if any(not math.isfinite(v) or not -120<=v<=24 for v in values): raise ValueError("Invalid balance gain")
        return np.array([10**(v/20) for v in values],np.float32)

    def diffusion_tail_samples(self):
        # Conservative padding: each stage's geometric impulse tail below -100 dB.
        if not self.ap_lengths.size: return 0
        repeats=1 if self.ap_gain==0 else 1+math.ceil(math.log(1e-5)/math.log(self.ap_gain))
        return int(self.ap_lengths.sum(axis=1).max())*repeats

    def set_balance(self,early_db,late_db,direct_db):
        self.balance_target=self._balance(early_db,late_db,direct_db)

    def set_rt60(self,rt60):
        from acoustics import air_db_per_m
        from absorption_filters import design, interpolation_loss
        if not math.isfinite(rt60) or not .1<=rt60<=30: raise ValueError('Invalid RT60')
        base=np.power(10.,-3*self.delays[:,None]/(self.fs*rt60*self.band_scale[None,:]))
        attenuation=base*np.sqrt(1-self.absorption[self.walls[self.orig],:])
        if self.air: attenuation*=10**(-self.distances[:,None]*air_db_per_m(BANDS)[None,:]/20)
        # Compensate only numerical interpolation loss. Preserve air/material loss.
        loss=interpolation_loss(self.delays,self.spin,self.wander,self.fs,BANDS)
        attenuation=np.minimum(.995,attenuation/loss)
        attenuation,_=design(attenuation,self.fs,BANDS)
        # Always update filter states, even while coefficients are transitioning.
        self.filter_config=(attenuation,np.zeros(len(attenuation),dtype=np.bool_))

    def set_geometry(self,sources,listener,angle,mic_width):
        from acoustics import validate_positions
        validate_positions(self.room,sources,listener,self.ns,angle,mic_width)
        self.targets=geometry(self.room,sources,listener,angle,mic_width,self.fs,self.n,self.channels,self.pattern)[2:]

    def run_into(self,x,out):
        if x.ndim!=2 or out.ndim!=2 or x.shape!=(len(out),self.ns) or out.shape[1]!=self.channels: raise ValueError('Invalid audio shape')
        if x.dtype!=np.float32 or out.dtype!=np.float32 or not x.flags.c_contiguous or not out.flags.c_contiguous or not out.flags.writeable: raise ValueError('Expected contiguous float32 buffers')
        if np.shares_memory(x,out) or not np.isfinite(x).all(): raise ValueError('Invalid input buffer')
        self._run_into(x,out)

    def _run_into(self,x,out):
        i,o,d=self.targets
        attenuation,flat=self.filter_config
        self.ptr=process(x,self.source_hist,self.links,self.node_hist,self.early_hist,self.balance_current,self.balance_target,self.ptr,self.delays,attenuation,self.filters,self.poles,self.in_current,i,self.out_current,o,self.direct_current,d,self.wet_current,self.wet_target,self.dry_current,self.direct_mix,self.output_current,self.output_target,self.gain_current,self.smooth,self.incoming,self.injection,self.phase,self.fs,self.spin,self.wander,out,self.starts,self.dest,self.reverse,self.norms,self.mod,self.steps,self.clock,self.period,self.cubic,self.static_cubic,flat,self.weights,self.peak_state,self.delay_int,self.edge_offsets,self.edge_masks,self.ap_buffer,self.ap_lengths,self.ap_index,self.ap_gain,not np.array_equal(self.gain_current,attenuation))
        self.peak=float(self.peak_state[0])

    def run(self,x):
        x=np.ascontiguousarray(x,dtype=np.float32); out=np.empty((len(x),self.channels),np.float32); self.run_into(x,out); return out


