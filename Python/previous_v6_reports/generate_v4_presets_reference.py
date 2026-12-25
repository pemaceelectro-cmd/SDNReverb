"""Reproducible, original acoustic designs informed by public references."""
import json
from pathlib import Path
import numpy as np
from preset_library import ROOT
# Effective boundary absorption, not exact laboratory material measurements.
materials={
 'stone':[.025,.025,.025,.03,.035,.045,.06,.09],
 'plaster':[.035,.035,.04,.045,.05,.06,.075,.105],
 'wood':[.17,.15,.11,.10,.07,.06,.07,.09],
 'carpet':[.05,.08,.23,.5,.65,.7,.73,.75],
 'curtain':[.08,.14,.35,.55,.72,.7,.65,.65],
 'panel':[.22,.35,.48,.62,.68,.7,.72,.72],
 'seating':[.12,.22,.38,.55,.65,.70,.70,.72],
 'glass':[.23,.18,.06,.04,.03,.02,.025,.04],
}
# room, midband target, six (base material, treated area fraction), nodes, wet
families=[
 ('Studio',(6,5,3),.32,[('plaster',.42),('plaster',.42),('wood',.25),('plaster',.58),('wood',.35),('plaster',.6)],6,-16),
 ('Small Room',(5,7,3),.55,[('plaster',.16),('plaster',.18),('wood',.10),('plaster',.24),('wood',.20),('plaster',.18)],6,-13),
 ('Chamber',(10,14,6),1.25,[('wood',.10),('wood',.10),('plaster',.06),('wood',.18),('wood',.10),('plaster',.12)],8,-10),
 ('Concert Hall',(20,32,14),1.85,[('wood',.12),('wood',.12),('plaster',.07),('wood',.28),('wood',.28),('plaster',.08)],12,-8),
 ('Large Hall',(28,42,18),2.6,[('plaster',.11),('plaster',.11),('wood',.06),('wood',.18),('wood',.22),('plaster',.08)],12,-7),
 ('Chapel',(9,19,8),2.2,[('stone',.025),('stone',.025),('stone',.02),('wood',.08),('stone',.04),('plaster',.025)],8,-8),
 ('Church',(18,35,16),4.0,[('stone',.018),('stone',.018),('stone',.01),('wood',.06),('stone',.05),('stone',.018)],12,-6),
 ('Cathedral',(28,60,28),6.0,[('stone',.012),('stone',.012),('stone',.008),('wood',.035),('stone',.035),('stone',.012)],12,-5),
]
ratios={'Neutral':[1.03,1.04,1.02,1,1,.95,.79,.55], 'Clear':[.78,.83,.9,1,1,.99,.92,.73], 'Warm':[1.22,1.28,1.17,1,1,.82,.59,.35]}

def generate(only=None):
 ROOT.mkdir(exist_ok=True)
 for family,room,rt,walls,n,wet in families:
  if only is not None and family not in only: continue
  w,d,h=room
  for character,ratio0 in ratios.items():
   ratio=np.array(ratio0); caps=({'Clear':[3.5,2.1],'Neutral':[3.2,1.8],'Warm':[2.6,1.25]}[character] if family=='Cathedral' else [3.5,2.1]); ratio[-2:]=np.minimum(ratio[-2:],np.array(caps)/rt)
   # Keep physical materials as baseline and vary effective boundary treatment.
   a=[]
   for i,(base,fraction) in enumerate(walls):
    if family=='Studio': fraction*=.60
    treatment='carpet' if i==4 else ('panel' if family=='Studio' else ('seating' if i==3 else 'curtain'))
    v=(1-fraction)*np.array(materials[base])+fraction*np.array(materials[treatment])
    # Effective damping spectrum; clear limits bass persistence, warm preserves it.
    v=np.clip(1-(1-v)**(1/ratio),.001,.98); a.append(v.round(5).tolist())
   p=dict(name=f'{family} - {character}',family=family,character=character,room=room,rt60=rt,target_ratios=ratio.round(5).tolist(),band_scale=ratio.round(5).tolist(),absorption=a,nodes=n,quality='Standard',pattern='Omni',wet_db=wet,angle=0,mic_width=.3,spin=.10,wander=.15,sources=[[w*.37,d*.23,min(1.5,h*.45)],[w*.63,d*.23,min(1.5,h*.45)]],listener=[w*.5,d*.63,min(1.6,h*.5)],description={'Neutral':'Balanced midband with natural high-frequency loss.','Clear':'Less bass persistence, more open upper bands.','Warm':'Moderate bass support and softer high-frequency decay.'}[character])
   (ROOT/(family.lower().replace(' ','_')+'_'+character.lower()+'.json')).write_text(json.dumps(p,indent=2)+'\n')
if __name__=='__main__':generate()
