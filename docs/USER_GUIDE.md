# SDNReverb 2.1 user guide (2.1.0)

SDNReverb by VibeOrgan is a reverb that models a real space. You describe the room, its materials, where the source and the listener stand and which microphones pick up the sound. SDNReverb then computes the early reflections from that geometry and a late reverb tail whose decay matches the room, band by band. The tail is a **scattering delay network** (SDN): one node on each wall, on the ceiling and on the floor, where the first reflection hits it, joined by delay lines as long as the distances between them. The tail therefore comes from the shape of the room: its echoes, its density and its stereo image follow the walls. Everything can also be set by hand, for a purely musical reverb.

This guide follows the plug-in from top to bottom. The technical details and the sources are in [ARCHITECTURE.md](ARCHITECTURE.md).

## Contents

1. [Installation](#1-installation)
2. [Quick start](#2-quick-start)
3. [The header](#3-the-header)
4. [Room tab](#4-room-tab)
5. [Materials tab](#5-materials-tab)
6. [Decay tab](#6-decay-tab)
7. [Microphones tab](#7-microphones-tab)
8. [Equalizer tab](#8-equalizer-tab)
9. [Mix tab](#9-mix-tab)
10. [Engine tab](#10-engine-tab)
11. [Visualize tab](#11-visualize-tab)
12. [Factory presets](#12-factory-presets)
13. [Surround and binaural use](#13-surround-and-binaural-use)
14. [Tips and troubleshooting](#14-tips-and-troubleshooting)

---

## 1. Installation

**With the installer:** run `SDNReverb-2.1.0-Setup.exe` and choose the formats you want. The installer puts:

* the VST3 in `C:\Program Files\Common Files\VST3\SDNReverb.vst3`;
* the CLAP in `C:\Program Files\Common Files\CLAP\SDNReverb.clap`;
* the standalone app in `C:\Program Files\VibeOrgan\SDNReverb`, with a Start menu shortcut, this guide and the licence.

These are the standard folders that every Windows host scans. Rescan your plug-ins in the host after installing. Windows 10 or 11 (64-bit) is required. To uninstall, use *Settings > Apps*.

**By hand:** copy `SDNReverb.vst3` to `C:\Program Files\Common Files\VST3` and `SDNReverb.clap` to `C:\Program Files\Common Files\CLAP`.

**Standalone app:** `SDNReverb.exe` plays your audio input through the reverb to your audio output. Choose the audio device in its settings. The app is stereo; the surround formats are folded down there.

## 2. Quick start

1. Put SDNReverb on an effect (aux) track, or as an insert.
2. Open the **Presets** menu in the header and pick a space, for example *Hall (Neutral)*.
3. Set the amount with the **Dry** and **Wet** knobs, two independent levels in dB. As an **aux send**, turn *Dry* fully left (*-inf*), so that only the reverb comes back. As an **insert**, keep *Dry* at 0 dB and start with *Wet* around -10 to -6 dB.
4. On the Room tab, drag the listener closer to or further from the source: closer gives a drier, more present sound; further gives a more distant, more reverberant one.
5. Open the Visualize tab to see the decay you get.

Every number in the plug-in can be typed: click it, type a value, press Enter. Dragging a number changes it; Shift while dragging gives fine steps; a double-click returns to the default value.

## 3. The header

| Control | What it does |
|---|---|
| **Presets** menu, ◀ ▶ | Loads a factory preset; the arrows step through them. A preset sets the room, the materials, the positions, the pre-delay and the decay. It keeps your levels and engine settings, so browsing does not change the mix or the CPU load. |
| **Undo / Redo** | Up to 50 steps (Ctrl+Z, Ctrl+Y). |
| **A / B**, Copy | Two complete settings to compare. *Copy* copies the current one to the other slot. Both are saved with the session. |
| **Bypass** | Lets the input through unprocessed, with a short fade. The reverb keeps running underneath, so its tail is back as soon as you switch the bypass off. It can be automated. |
| IN / OUT meters | Input and output level (peak and RMS). |
| Zoom | Scales the whole interface (also: drag the lower-right corner of the window). |

**The knob strip** at the bottom is always visible: *Input*, *Dry*, *Wet*, *Early*, *Late*, *Pre-delay*, *Decay* (scales every decay time), *Size* (scales the whole room), *Width* and *Output*.

## 4. Room tab

The plan view shows the room from above, with the **source** (S) and the **listener** with its microphones. The front of the room (where the source usually is) is at the top.

**On the plan:**

* Drag the source or the listener to move them.
* Ctrl+drag the source or the listener, or use the mouse wheel over it, to turn it. The arrow in front of the source grows with its directivity; it is dotted when the source is omnidirectional (its angle then has no effect).
* Drag the right or bottom side of the room to change its width or length.
* The thin lines are the first-order reflections from the walls. Each one hits its wall at the point where the SDN places that wall's node.
* The dots on the walls are the nodes of the scattering delay network; the two rings in the middle are the ceiling node (large) and the floor node (small), under a vault the two halves of the vault. While you move the source or the listener, the faint lines between them show the network's delay lines.

**Shape.** The *Shape* menu offers:

| Shape | Description | Its settings |
|---|---|---|
| Shoebox | A rectangular room. | Width, length, height. |
| Polygon | A free outline of 3 to 16 corners. Choosing it starts from the current outline. | Drag a corner on the plan; double-click a wall to add a corner; double-click a corner to remove it. The corner editor (◀ ▶, X and Y in % of the width and length) types the selected corner. |
| Basilica | Nave and aisles with a semicircular apse at the front. | Nave width (the apse), vault rise. |
| Latin cross | A nave, a choir at the front and a transept across. | Nave width, transept depth, vault rise. |
| Rotunda | A round room of 6 to 16 sides (an oval if width and length differ), with a dome. | Sides, vault rise. |

Every shape fits inside the width × length box, so the box handles still resize it. In an L- or cross-shaped room, the walls hide the reflections they block. *Height* is the height of the walls; *Vault rise* adds a barrel vault or a dome above them, which adds volume and ceiling surface.

**Source and listener.** X runs across the room, Y along it, from the front-left corner. *Stereo width* spreads a stereo source over that width (the left and right channels are two sources). *Facing* turns the listener (0° faces the front).

The source has its own *Facing* (0° faces the back of the room, towards the audience) and a *Directivity*: 0 % is omnidirectional (as in earlier versions), 100 % is cardioid, silent behind. A directional source facing the listener sounds closer and drier; turned away, its direct sound drops and the reflections from the walls behind it come forward. A directional source also sends less energy into the late reverb, as a real one does. A stereo source's left and right turn with it.

**Air.** Temperature and humidity set the speed of sound and the absorption of high frequencies by the air (ISO 9613-1). Dry, warm air absorbs more treble in large rooms.

The line under the plan gives the size, the volume, the mid-frequency RT60 and the mean free path of the room.

## 5. Materials tab

Choose a material for the walls, the ceiling and the floor from a library of 22 (concrete, plaster, stone, wood, glass, carpet, curtains, audience, pews, and so on). Each material is a set of absorption coefficients per frequency. You can also edit the 12 coefficients of a surface by hand. The tab shows the resulting RT60 per band (Eyring or Sabine formula, chosen on the Decay tab), so you can see at once how a material changes the decay.

**Scattering** (0 to 100 %, default 20 %) is the share of the sound that the surfaces scatter at each reflection instead of reflecting it like a mirror. The scattered sound forms the **early diffuse field**: it starts with the direct sound, grows as the reflections pile up, and fades out while the late reverb builds up, so there is no gap between the first reflections and the tail. More scattering gives a smoother, denser start and slightly weaker discrete echoes; 0 % turns the diffuse field off (the reverb of version 1.2).

## 6. Decay tab

The late reverb's decay time (RT60) is set on **12 bands** whose frequencies you can move (Ctrl+drag a band on the graph, or type its frequency).

| Mode | The decay comes from |
|---|---|
| **Physical** | The room, its materials and the air. |
| **Manual** | The curve you draw (drag a band up or down). *RT60 preset* loads a ready-made curve. |
| **Hybrid** | The room's values multiplied by a trim per band: physical, but you can make it warmer or brighter. The factory presets use this mode. |

*Band layout* places the 12 bands without changing the curve. The *Decay* and *Size* knobs of the bottom strip scale every decay time and the whole room.

## 7. Microphones tab

**Output format:** Stereo, 5.1, 7.1 or Binaural (see section 13).

**Stereo arrays:** A/B (spaced omnis), XY, ORTF, NOS, Blumlein, Decca tree and Mid-Side. Choosing an array sets its usual spacing, angle and pattern; you can then change them. The drawing shows the capsules and their patterns from above. The *Pattern* runs from omni through cardioid to figure-8.

**Direct sound.** *Spatialization* sets how the dry signal is treated:

* 0 %: the dry signal keeps its level and has no added delay (classic insert behaviour).
* 100 %: the direct sound reaches each capsule with its real distance delay, level and pattern gain, as in the room.

*Raw input* (Mix tab, *Dry*) bypasses all of this for the dry signal.

## 8. Equalizer tab

Two 12-band parametric equalizers: one on the **dry** path and one on the **wet** (reverb) path. A live spectrum analyzer is drawn behind the curve.

* Double-click the graph to add a band; drag it to move it; use the wheel for its Q; right-click for its type.
* Types: bell, low and high shelf, high-pass and low-pass (12 to 48 dB/oct), notch, band-pass and tilt.
* Alt+click a band, or *Solo*, to hear only that band's region.

## 9. Mix tab

| Control | What it does |
|---|---|
| Dry, Wet | Levels of the dry signal and of the reverb, independent of each other (-70 to +6 dB; fully left is *-inf*, off). Sessions saved with the single *Mix* knob of 1.0.1 to 1.3 open with the same two gains. |
| Early, Diffuse, Late | Levels of the early reflections, of the early diffuse field (see *Scattering*, section 5) and of the late tail, inside the reverb. |
| Pre-delay | Extra delay before the reverb. |
| Spatialization | How much of the room's distance delay and level the dry signal gets (see section 7). |
| Width | Stereo width of the reverb. |
| Dry signal | *Spatialized* or *Raw input*. |
| Direct sound in wet | Also sends the spatialized direct sound through the wet path (with the wet EQ). |

A peak meter per output channel shows every channel of the format.

## 10. Engine tab

The Engine tab sets the scattering delay network (SDN) of the late reverb. The line under its title gives the number of nodes and delay lines of the current room.

* **Wall links:** how many neighbouring walls each wall's node is joined to, from *+/-1 wall* to *All walls*, or **Auto** (the default). The ceiling (or vault) and floor nodes are always joined to every node. *Auto* joins everything in small plans (a shoebox, a hexagon, an octagon) and fewer walls in large polygons, so that the network keeps at most 100 delay lines: this is the CPU-saving mode. Fewer links give a slightly sparser start of the tail; the decay time does not change.
* **Wall filters:** *Decay target* (default): the filters in the network's lines give exactly the decay drawn on the Decay tab. *Materials*: as in the original SDN, each wave loses what the surface it reaches absorbs, plus the air: a curtain wall then sounds different from a stone wall in the tail too, not only in the first reflections, and the decay follows the shape of the room. In a room of one material it stays close to the Eyring value (within about 10 %). Hybrid trims and the *Decay* knob still apply; in *Manual* decay mode the decay target is always used.
* **Vaults:** under a vaulted ceiling (basilica, Latin cross, rotunda) the ceiling node is split into two nodes, one on each half of the vault.
* **First order:** who renders the first reflection from each surface. *Image sources* (default) uses the early reflections, with the exact filter of each material and the head model in binaural; the SDN then gives only the later, scattered sound. *SDN nodes* takes the first reflections from the network's nodes, at the *Early* level, for a more homogeneous, "all SDN" sound.
* **Diffusion, Mod rate and Mod depth:** input diffusion (default 30 %), and a slow modulation of the delays that smooths metallic colorations. Keep the modulation low on sustained notes (piano, organ) if you hear pitch wobble.
* **Scatter mod and Scatter rate:** slow rotations of the sound waves arriving at each node, before they are scattered. They keep the resonances of the tail moving, so that it sounds less "boxy", especially in small rooms. They do not change the pitch or the decay time. 0 % gives a fixed network. Default 80 % at 2 Hz.
* **Line diffusion:** an all-pass filter in each delay line of the network. It makes the echoes denser at the start of the tail. High values make the decay time less exact in the low frequencies of small rooms. Default 17 %.
* **CPU:** the share of the real-time budget used by the plug-in.

Typical CPU use of the whole plug-in, at 48 kHz on one core of the development PC: about 9 to 11 % in stereo in a shoebox (the network alone about 6 %), more in 5.1, 7.1 and binaural. Rooms with many walls cost more: keep *Wall links* on *Auto* there.

## 11. Visualize tab

SDNReverb renders the reverb's impulse response in the background (never on the audio thread) about a third of a second after you stop changing parameters, and only while this tab is open.

* **Waterfall:** time runs from back to front, frequency from left to right, level upwards. Drag to turn the view; use the wheel to zoom in time; double-click to reset. A click selects a band.
* **Decay curves:** the energy decay curve of each band (Schroeder integration), the selected band in dark blue, its target as a dotted line, and the measured **T30**, **T20** and **EDT** (ISO 3382-1) next to the target. Click a chip to choose a band.

The response is analysed before the wet EQ.

## 12. Factory presets

Ten spaces, each in three versions: **Neutral**, **Warm** (longer bass, darker top) and **Bright** (longer treble). That makes 30 presets.

| Space | Based on | Mid RT60 (Neutral) |
|---|---|---|
| Room | Furnished living room | 0.5 s |
| Studio | Live room of a recording studio | 0.5 s |
| Stage | Large scoring stage | 1.3 s |
| Chamber hall | Wigmore Hall, London | 1.4 s |
| Hall | Musikverein, Vienna (occupied) | 1.9 s |
| Church | Stone church of about 7,000 m³ | 3.2 s |
| Cathedral | Large cathedral of about 100,000 m³ | 5.4 s |
| Basilica | Three-aisled basilica with apse, after the Roman basilicas | 4.7 s |
| Baroque church | Latin cross church with vaults | 4.7 s |
| Rotunda | The Pantheon, Rome (computed, not measured) | 7.3 s |

The decay of every space is checked against these values by the tests, on the rendered reverb.

## 13. Surround and binaural use

* **5.1 and 7.1:** put the plug-in on a 5.1 or 7.1 track (or bus) of your host. The array becomes a surround tree: a Decca tree at the front, and cardioids at the back (and at the sides in 7.1). The LFE channel is optional, with its own cut-off and level. On a narrower track, the output is folded down (ITU-R BS.775) and a warning is shown. In CLAP hosts the 6- and 8-channel ports carry no surround type (a limitation of the iPlug2 framework), so prefer the VST3 for surround.
* **Binaural:** for headphones. The listener becomes a head (a sphere of adjustable radius), with an optional torso echo and optional pinna echoes. Every node of the network reaches each ear with its own delay around the head, its own head shadow, and its own torso and pinna echoes, so the reverb tail too comes from the directions of the walls, the ceiling and the floor (the pinna echoes of the tail cost some CPU). This is a generic model, not a personal HRTF: it gives width and envelopment, not precise front-back localization.

## 14. Tips and troubleshooting

* **The reverb sounds metallic, ringing or boxy:** raise *Scatter mod* or *Line diffusion* (Engine tab), add a little modulation, or use a less reflective material.
* **Too much bass in a large stone room:** that is physical (stone absorbs little bass). Use the Warm or Neutral trims in Hybrid mode, or a high-pass on the wet EQ.
* **The first reflections are too loud:** move the source and listener away from the walls, or lower *Early*.
* **Long tails and CPU:** the CPU use does not depend on the decay time, only on the number of walls, *Wall links*, the format and the number of capsules.
* **A cut in the tail when changing preset:** structural changes are crossfaded; very long tails are shortened by the crossfade. This is by design.
* **Report a problem:** [github.com/pemaceelectro-cmd/SDNReverb/issues](https://github.com/pemaceelectro-cmd/SDNReverb/issues).

SDNReverb is free software under the GNU General Public License v3. See [LICENSE](../LICENSE). The scattering delay network method is patented in the United States until about 2032 (US 8,908,875): see [PATENTS.md](PATENTS.md) before distributing it.
