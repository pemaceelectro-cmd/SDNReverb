"""GUI regression checks; run with a display or xvfb-run."""
import tkinter as tk
from numeric_control import NumericControl
from sdn_reverb import App
root=tk.Tk(); app=App(root); root.update()
c=app.volume_control
for text,expected in [('−6',-6),(' -12,5 ',-12.5),('nan',-12.5),('inf',-12.5),('99',-12.5),('',-12.5),('0',0)]:
    c.text.set(text); c.commit(); assert app.output_db.get()==expected,(text,app.output_db.get())
c.scale.set(-18.25); root.update(); assert float(c.text.get())==-18.25
app.output_db.set(-3.25); assert float(c.text.get())==-3.25
for _ in range(3):
    app.balance_dialog(); root.update(); w=[w for w in root.winfo_children() if isinstance(w,tk.Toplevel)][0]; w.destroy(); app.early_db.set(-3)
app.advanced(); root.update(); w=[w for w in root.winfo_children() if isinstance(w,tk.Toplevel)][0]; print('Advanced window:',w.winfo_width(),w.winfo_height()); w.destroy()
app.room_dialog(); root.update(); w=[w for w in root.winfo_children() if isinstance(w,tk.Toplevel)][0]; w.destroy()
for p in app.presets.values(): app.apply_preset(p); root.update(); assert float(c.text.get())==round(app.output_db.get(),2)
root.destroy(); print('PASS: numeric validation, decimal comma, bidirectional synchronization, dialog lifecycle, 24 presets')
