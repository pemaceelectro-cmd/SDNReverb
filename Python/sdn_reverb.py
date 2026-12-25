"""Spatial SDN Reverb V8.3 GUI and backwards-compatible entry point."""
import math
import threading
import queue
from pathlib import Path
import tkinter as tk
from tkinter import ttk, filedialog, messagebox
import numpy as np
import soundfile as sf
from preset_library import load_presets
from dsp import SDN, graph, geometry, junctions, tap, process, C, BANDS, WALLS
from audio_io import render_file
from calibration import measure_rt, calibrate_rt
from numeric_control import NumericControl

class App:
    def __init__(self,root):
        self.root=root; self.events=queue.SimpleQueue(); root.title('Spatial SDN Reverb V8.3'); root.geometry('920x640'); root.minsize(720,520)
        self.diffusion_ms=[5.,9.,14.]; self.diffusion_gain=.65; self.room=(12.,16.,6.); self.sources=np.array([[4.,4.,1.5],[8.,4.,1.5]])
        self.listener=np.array([6.,12.,1.6]); self.audio=None; self.fs=48000; self.stream=None; self.engine=None
        self.pos=0; self.path=None; self.drag=None; self.tail=0; self.exporting=False
        self.early_db=tk.DoubleVar(value=0); self.late_db=tk.DoubleVar(value=0); self.direct_db=tk.DoubleVar(value=0); self.output_db=tk.DoubleVar(value=-6); self.meter=tk.StringVar(value='Peak: —'); self.wet=tk.DoubleVar(value=-6); self.rt=tk.DoubleVar(value=2.5); self.angle=tk.DoubleVar(value=0); self.width=tk.DoubleVar(value=.3)
        self.quality=tk.StringVar(value="Standard"); self.nodes=tk.IntVar(value=6); self.channels=tk.IntVar(value=2); self.pattern=tk.StringVar(value='Omni'); self.spin=tk.DoubleVar(value=0); self.wander=tk.DoubleVar(value=0); self.absorption=np.zeros((6,8)); self.band_scale=np.ones(8); self.target_ratios=np.ones(8); self.spatial=tk.BooleanVar(value=False); self.status=tk.StringVar(value='Open a mono or stereo WAV file.'); self.filename=tk.StringVar(value='No audio loaded')
        bar=ttk.Frame(root,padding=8); bar.pack(fill='x')
        for label,fn in [('Open WAV',self.open),('Play',self.play),('Stop',self.stop),('Export WAV 24-bit',self.export)]:
            ttk.Button(bar,text=label,command=fn).pack(side='left',padx=3)
        presetbar=ttk.Frame(root,padding=(10,2)); presetbar.pack(fill='x')
        self.presets=load_presets(); self.preset_name=tk.StringVar(value='Custom')
        ttk.Label(presetbar,text='Factory preset').pack(side='left')
        combo=ttk.Combobox(presetbar,textvariable=self.preset_name,values=list(self.presets),state='readonly',width=32); combo.pack(side='left',padx=6)
        combo.bind('<<ComboboxSelected>>',lambda e:self.apply_preset(self.presets[self.preset_name.get()]))
        volume = ttk.LabelFrame(root, text='MASTER VOLUME (dB)', padding=(10, 4))
        volume.pack(fill='x', padx=10, pady=(4, 2))
        self.output_db.trace_add('write', self.update_volume)
        self.volume_control = NumericControl(volume,self.output_db,-60,12,2,length=220)
        self.volume_control.pack(side='left',fill='x',expand=True,padx=8)
        ttk.Button(volume, text='0 dB', command=lambda: self.output_db.set(0)).pack(side='left', padx=4)
        ttk.Label(volume, textvariable=self.meter, width=26).pack(side='right')
        self.update_volume()
        ttk.Label(root,textvariable=self.filename,padding=(10,0)).pack(anchor='w')
        body=ttk.Frame(root,padding=10); body.pack(fill='both',expand=True)
        self.canvas=tk.Canvas(body,bg='#171b22',highlightthickness=0); self.canvas.pack(side='left',fill='both',expand=True)
        self.canvas.bind('<Configure>',lambda e:self.draw()); self.canvas.bind('<Button-1>',self.press); self.canvas.bind('<B1-Motion>',self.move); self.canvas.bind('<ButtonRelease-1>',lambda e:setattr(self,'drag',None))
        controls=ttk.Frame(body,padding=(12,0)); controls.pack(side='right',fill='y')
        ttk.Label(controls,text='ACOUSTICS',font=('TkDefaultFont',11,'bold')).pack(anchor='w',pady=(0,12))
        self.slider(controls,'Wet / Dry mix (dB)' ,self.wet,-60,12,'%.1f dB',self.update)
        self.slider(controls,'Decay / RT60 target (s)',self.rt,.2,12,'%.2f s',self.update)
        self.slider(controls,'Microphone orientation (degrees)',self.angle,-180,180,'%.0f°',self.update)
        self.slider(controls,'Microphone spacing (m)',self.width,0,3,'%.2f m',self.update)
        ttk.Checkbutton(controls,text='Spatialize dry signal',variable=self.spatial,command=self.update).pack(anchor='w',pady=8)
        ttk.Button(bar,text='Energy balance',command=self.balance_dialog).pack(side='left',padx=3)
        ttk.Button(bar,text='Advanced acoustics',command=self.advanced).pack(side='left',padx=3)
        ttk.Button(controls,text='Room dimensions…',command=self.room_dialog).pack(fill='x',pady=4)
        ttk.Label(controls,text='Drag L / R or the listener.\nTeal dots: wall junctions.\n0 dB Wet = fully wet.\nFactory presets spatialize dry.',justify='left').pack(anchor='w',pady=15)
        ttk.Label(root,textvariable=self.status,padding=8).pack(fill='x'); root.protocol('WM_DELETE_WINDOW',self.close)
        self.draw(); self.root.after(50,self.drain_events)

    def drain_events(self):
        while not self.events.empty():
            self.events.get_nowait()()
        self.root.after(50,self.drain_events)

    def apply_preset(self,p):
        self.stop(); self.diffusion_ms=p.get('diffusion_ms',[]); self.diffusion_gain=p.get('diffusion_gain',.6); self.room=tuple(p['room']); self.sources=np.array(p['sources'],float); self.listener=np.array(p['listener'],float)
        self.absorption=np.array(p['absorption']); self.band_scale=np.array(p['band_scale']); self.target_ratios=np.array(p['target_ratios'])
        for var,key in [(self.rt,'rt60'),(self.wet,'wet_db'),(self.angle,'angle'),(self.width,'mic_width'),(self.nodes,'nodes'),(self.quality,'quality'),(self.pattern,'pattern'),(self.spin,'spin'),(self.wander,'wander')]: var.set(p[key])
        self.output_db.set(p.get('output_db',-6)); self.early_db.set(p.get('early_db',0)); self.late_db.set(p.get('late_db',0)); self.direct_db.set(p.get('direct_db',0)); self.spatial.set(p.get('spatial_dry',False))
        self.draw(); self.status.set(p['name']+' | '+p['description'])

    def slider(self,p,label,var,lo,hi,fmt,fn):
        ttk.Label(p,text=label).pack(anchor='w')
        control=NumericControl(p,var,lo,hi,2,fn)
        control.pack(fill='x',pady=(0,12))
        return control

    def update_volume(self, *_):
        # Master gain is smoothed by the DSP; avoid rebuilding geometry on drag.
        db = self.output_db.get()
        if self.engine is not None:
            self.engine.output_target = 10 ** (db / 20)

    def active_sources(self):
        if self.audio is not None and self.audio.shape[1]==1: return self.sources.mean(axis=0,keepdims=True)
        return self.sources.copy()

    def settings(self):
        return dict(diffusion_ms=self.diffusion_ms.copy(),diffusion_gain=self.diffusion_gain,early_db=self.early_db.get(),late_db=self.late_db.get(),direct_db=self.direct_db.get(),fs=self.fs,ns=self.audio.shape[1],room=self.room,sources=self.active_sources(),listener=self.listener.copy(),angle=self.angle.get(),mic_width=self.width.get(),rt60=self.rt.get(),wet_db=self.wet.get(),spatial_dry=self.spatial.get(),nodes=self.nodes.get(),channels=self.channels.get(),pattern=self.pattern.get(),absorption=self.absorption.copy(),spin=self.spin.get(),wander=self.wander.get(),band_scale=self.band_scale.copy(),quality=self.quality.get(),output_db=self.output_db.get())

    def update(self):
        if self.engine is not None:
            self.engine.set_geometry(self.active_sources(),self.listener,self.angle.get(),self.width.get())
            
            if getattr(self.engine,"last_rt",None)!=self.rt.get():
                self.engine.set_rt60(self.rt.get()); self.engine.last_rt=self.rt.get()
            self.engine.set_balance(self.early_db.get(),self.late_db.get(),self.direct_db.get()); self.engine.wet_target=10**(self.wet.get()/20); self.engine.direct_mix=float(self.spatial.get()); self.engine.output_target=10**(self.output_db.get()/20)
        self.draw()

    def balance_dialog(self):
        win=tk.Toplevel(self.root); win.title("Energy balance")
        for label,var in [("First reflections",self.early_db),("Recursive reflections",self.late_db),("Geometric direct",self.direct_db)]:
            self.slider(win,label,var,-60,12,"%.1f dB",self.update)

    def bounds(self):
        w,h=max(100,self.canvas.winfo_width()),max(100,self.canvas.winfo_height()); scale=min((w-70)/self.room[0],(h-100)/self.room[1]); scale=max(1,scale)
        return (w-self.room[0]*scale)/2,(h-self.room[1]*scale)/2,scale

    def xy(self,p):
        x,y,s=self.bounds(); return x+p[0]*s,y+p[1]*s

    def draw(self):
        c=self.canvas; c.delete('all'); x,y,s=self.bounds(); w,d,h=self.room
        c.create_rectangle(x,y,x+w*s,y+d*s,outline='#8491a4',width=2,fill='#232a35')
        for j in range(1,10):
            c.create_line(x+j*w*s/10,y,x+j*w*s/10,y+d*s,fill='#303946'); c.create_line(x,y+j*d*s/10,x+w*s,y+j*d*s/10,fill='#303946')
        src=self.active_sources(); nodes,mics,*_=geometry(self.room,src,self.listener,self.angle.get(),self.width.get(),self.fs,self.nodes.get(),self.channels.get(),self.pattern.get())
        for p in nodes:
            a,b=self.xy(p); c.create_oval(a-5,b-5,a+5,b+5,fill='#42b6a8',outline='')
        for i,p in enumerate(src):
            a,b=self.xy(p); color=('#6aa9ff','#f2ad62')[i]
            for node in nodes: c.create_line(a,b,*self.xy(node),fill=color,dash=(2,6))
            c.create_oval(a-11,b-11,a+11,b+11,fill=color,outline=''); c.create_text(a,b,text=('M' if len(src)==1 else 'LR'[i]),fill='#101722',font=('TkDefaultFont',10,'bold'))
        a,b=self.xy(self.listener); c.create_oval(a-10,b-10,a+10,b+10,outline='#e3e7ed',width=2)
        c.create_line(*self.xy(mics[0]),*self.xy(mics[1]),fill='white',width=2)
        for p in mics:
            u,v=self.xy(p); c.create_oval(u-4,v-4,u+4,v+4,fill='white',outline='')
        c.create_text(a,b+23,text='Listener',fill='white'); c.create_text(x,y-20,anchor='w',text=f'{w:g} × {d:g} × {h:g} m | top view',fill='#dce4ef')
        c.create_text(x,y+d*s+20,anchor='w',text='Floor / ceiling nodes at room centre',fill='#a8b5c5')

    def press(self,e):
        points=list(self.active_sources())+[self.listener]; distances=[math.hypot(e.x-self.xy(p)[0],e.y-self.xy(p)[1]) for p in points]; i=int(np.argmin(distances))
        self.drag=i if distances[i]<25 else None

    def move(self,e):
        if self.drag is None:return
        x,y,s=self.bounds(); p=np.clip([(e.x-x)/s,(e.y-y)/s],[.05,.05],np.array(self.room[:2])-.05); ns=len(self.active_sources())
        if self.drag==ns:self.listener[:2]=p
        elif ns==1:self.sources[:,:2]=p
        else:self.sources[self.drag,:2]=p
        self.update()

    def advanced(self):
        win=tk.Toplevel(self.root); win.title('Advanced acoustics'); win.transient(self.root); win.grab_set()
        options=ttk.Frame(win,padding=10); options.pack(fill='x')
        nodes=tk.IntVar(value=self.nodes.get()); channels=tk.IntVar(value=self.channels.get()); pattern=tk.StringVar(value=self.pattern.get()); quality=tk.StringVar(value=self.quality.get())
        choices=[('Junctions',nodes,[6,8,12]),('Output channels',channels,[2,6,8]),('Microphones',pattern,['Omni','Cardioid']),('Quality',quality,['Eco','Standard','High'])]
        for i,(label,var,values) in enumerate(choices):
            ttk.Label(options,text=label).grid(row=0,column=i); ttk.Combobox(options,textvariable=var,values=values,state='readonly',width=12).grid(row=1,column=i)
        spin=tk.DoubleVar(value=self.spin.get()); wander=tk.DoubleVar(value=self.wander.get())
        ttk.Label(options,text='Spin depth (samples)').grid(row=2,column=0); NumericControl(options,spin,0,2,3,length=70).grid(row=3,column=0)
        ttk.Label(options,text='Wander depth (samples)').grid(row=2,column=1); NumericControl(options,wander,0,2,3,length=70).grid(row=3,column=1)
        ttk.Label(options,text='Diffusion feedback (0–0.85)').grid(row=4,column=2,columnspan=2)
        diffusion_gain=tk.DoubleVar(value=self.diffusion_gain)
        NumericControl(options,diffusion_gain,0,.85,3).grid(row=5,column=2,columnspan=2)
        delays=ttk.LabelFrame(win,text='Diffusion delays (ms)',padding=6); delays.pack(fill='x')
        count=tk.IntVar(value=len(self.diffusion_ms))
        ttk.Label(delays,text='Active stages').grid(row=0,column=0)
        ttk.Combobox(delays,textvariable=count,values=list(range(5)),state='readonly',width=5).grid(row=1,column=0)
        diffusion=[tk.DoubleVar(value=self.diffusion_ms[i] if i<len(self.diffusion_ms) else [5,9,14,23][i]) for i in range(4)]
        for i,v in enumerate(diffusion):
            ttk.Label(delays,text=f'Stage {i+1}').grid(row=0,column=i+1)
            NumericControl(delays,v,.5,80,3,length=65).grid(row=1,column=i+1,padx=3)
        grid=ttk.Frame(win,padding=10); grid.pack(); ttk.Label(grid,text='Energy absorption (0–0.99)').grid(row=0,column=0)
        vals=[]
        for b,f in enumerate(BANDS): ttk.Label(grid,text=str(int(f))).grid(row=0,column=b+1)
        for i,wall in enumerate(WALLS):
            ttk.Label(grid,text=wall).grid(row=i+1,column=0,sticky='w'); row=[]
            for b in range(8):
                v=tk.DoubleVar(value=self.absorption[i,b]); NumericControl(grid,v,0,.99,4,length=44, vertical=True).grid(row=i+1,column=b+1,padx=2,pady=2); row.append(v)
            vals.append(row)
        def apply():
            self.commit_controls(win)
            try:
                a=np.array([[float(v.get()) for v in row] for row in vals]); assert np.isfinite(a).all() and np.all((a>=0)&(a<=.99)); assert 0<=spin.get()<=2 and 0<=wander.get()<=2
                ms=[v.get() for v in diffusion[:count.get()]]; g=float(diffusion_gain.get()); assert len(ms)<=4 and all(math.isfinite(v) and .5<=v<=80 for v in ms) and math.isfinite(g) and 0<=g<=.85
            except Exception: messagebox.showerror('Invalid values','Absorption: 0–0.99; modulation: 0–2 samples; diffusion: 0–4 delays of 0.5–80 ms, feedback 0–0.85.',parent=win); return False
            self.stop(); self.nodes.set(nodes.get()); self.channels.set(channels.get()); self.pattern.set(pattern.get()); self.quality.set(quality.get()); self.spin.set(spin.get()); self.wander.set(wander.get()); self.absorption=a; self.diffusion_ms=ms; self.diffusion_gain=g; self.draw(); return True
        def calibrate():
            if not apply(): return
            if self.audio is None: messagebox.showinfo('Calibration','Open a WAV first.',parent=win); return
            settings=self.settings(); target_ratios=self.target_ratios.copy(); preset_at_start=self.preset_name.get(); signature=repr(settings); win.destroy(); self.status.set('Calibrating…')
            def worker():
                try:
                    scale,measured=calibrate_rt(settings,target_ratios); self.events.put(lambda:done(scale,measured))
                except Exception as e: self.events.put(lambda msg=str(e):self.status.set('Calibration failed: '+msg))
            def done(scale,measured):
                if self.preset_name.get()!=preset_at_start or not np.array_equal(self.target_ratios,target_ratios) or repr(self.settings())!=signature:
                    self.status.set("Calibration discarded: settings changed"); return
                self.band_scale=scale
                if self.engine is not None:
                    self.engine.band_scale=scale.copy(); self.engine.set_rt60(self.rt.get())
                self.status.set('Calibration complete'); messagebox.showinfo('Measured RT60 (s)',', '.join(f'{f:g} Hz: {r:.2f}' for f,r in zip(BANDS,measured)))
            threading.Thread(target=worker,daemon=True).start()
        ttk.Button(win,text='Apply (stops playback)',command=lambda:win.destroy() if apply() else None).pack(side='left',padx=10,pady=10)
        ttk.Button(win,text='Calibrate RT60',command=calibrate).pack(side='left',padx=10)

    @staticmethod
    def commit_controls(parent):
        for child in parent.winfo_children():
            if isinstance(child,NumericControl): child.commit()
            else: App.commit_controls(child)

    def room_dialog(self):
        win=tk.Toplevel(self.root); win.title('Room dimensions'); win.transient(self.root); win.grab_set()
        values=[tk.DoubleVar(value=v) for v in self.room]
        for label,var in zip(('Width (m)','Depth (m)','Height (m)'),values):
            self.slider(win,label,var,2,100,'%.2f m',lambda:None)
        def apply():
            self.commit_controls(win)
            r=tuple(v.get() for v in values)
            self.stop(); ratio=np.array(r)/np.array(self.room); self.sources*=ratio; self.listener*=ratio; self.room=r; self.draw(); win.destroy()
        ttk.Button(win,text='Apply (stops playback)',command=apply).pack(pady=8)

    def open(self):
        p=filedialog.askopenfilename(filetypes=[('WAV audio','*.wav'),('All files','*.*')]);
        if not p:return
        try:
            audio,fs=sf.read(p,dtype='float32',always_2d=True)
            if audio.shape[1] not in (1,2) or not len(audio):raise ValueError('A non-empty mono or stereo WAV is required.')
            if not np.isfinite(audio).all():raise ValueError('Audio contains non-finite samples.')
        except Exception as e:messagebox.showerror('Open failed',str(e));return
        self.stop(); self.audio,self.fs,self.path=audio,fs,p; self.filename.set(f'{Path(p).name} | {fs} Hz | {audio.shape[1]} ch | {len(audio)/fs:.1f} s'); self.status.set('Ready'); self.draw()

    def play(self):
        if self.audio is None:return
        self.stop()
        try:
            import sounddevice as sd
            self.engine=SDN(**self.settings()); self.engine.run(np.zeros((1,self.audio.shape[1]),np.float32)); self.pos=0; self.tail=int((1.5*self.rt.get()*max(1.,float(np.max(self.band_scale)))+2*np.linalg.norm(self.room)/C)*self.fs)+self.engine.diffusion_tail_samples()
            audio=self.audio; engine=self.engine; end=len(audio)+self.tail; self.underruns=0; self.callback_failed=False; self.clip_seen=False; self.peak_hold=0.; block=np.zeros((512,audio.shape[1]),np.float32)
            def callback(outdata,frames,time,status):
                if status.output_underflow:self.underruns+=1
                if frames!=len(block): outdata.fill(0); raise sd.CallbackAbort
                block.fill(0); count=max(0,min(frames,len(audio)-self.pos)); block[:count]=audio[self.pos:self.pos+count]
                try:
                    engine._run_into(block,outdata)
                    if not math.isfinite(engine.peak): raise ValueError('Non-finite DSP output')
                    self.peak_hold=max(self.peak_hold,engine.peak); self.clip_seen=self.clip_seen or engine.peak>1
                    np.clip(outdata,-1,1,out=outdata)
                except Exception:
                    outdata.fill(0); self.callback_failed=True; raise sd.CallbackAbort
                self.pos+=frames
                if self.pos>=end:raise sd.CallbackStop
            self.stream=sd.OutputStream(samplerate=self.fs,channels=engine.channels,dtype='float32',blocksize=512,callback=callback); self.stream.start(); self.status.set('Playing…'); self.poll()
        except Exception as e:self.stop(); messagebox.showerror('Playback failed',str(e))

    def poll(self):
        if self.stream is None:return
        if not self.stream.active:self.stop();self.status.set('Playback failed' if self.callback_failed else 'Playback complete');return
        peak=self.peak_hold; self.meter.set(f'Peak: {20*math.log10(max(peak,1e-12)):.1f} dBFS'+(' | CLIP' if self.clip_seen else ''))
        self.status.set(f'Playing {min(self.pos,len(self.audio))/self.fs:.1f} / {len(self.audio)/self.fs:.1f} s | underruns: {self.underruns}'); self.root.after(200,self.poll)

    def stop(self):
        if self.stream is not None:
            try:self.stream.abort();self.stream.close()
            except Exception:pass
        self.stream=None; self.engine=None; self.status.set('Stopped')

    def export(self):
        if self.audio is None or self.exporting:return
        p=filedialog.asksaveasfilename(defaultextension='.wav',filetypes=[('24-bit WAV','*.wav')]);
        if not p:return
        if Path(p).resolve()==Path(self.path).resolve():messagebox.showerror('Export','Choose a different file from the original.');return
        settings=self.settings(); audio=self.audio; self.exporting=True; self.status.set('Exporting…')
        def worker():
            try:
                peak=render_file(p,audio,settings)
                self.events.put(lambda:self.export_done(f'Exported 24-bit WAV | peak {peak:.3f}'+(' | clipping occurred' if peak>1 else '')))
            except Exception as e:self.events.put(lambda msg=str(e):self.export_done('Export failed: '+msg))
        threading.Thread(target=worker,daemon=True).start()

    def export_done(self,msg):self.exporting=False;self.status.set(msg)
    def close(self):
        if self.exporting:messagebox.showinfo('Export','Export is still running.');return
        self.stop();self.root.destroy()


if __name__=='__main__':
    root=tk.Tk(); App(root); root.mainloop()
