# Acoustic design references

These sources support the design principles. All JSON presets are original synthetic room designs; dimensions, treatment fractions and target curves are authored values, not copied measurements of particular rooms.

- Acoustical Society of America, Michael Fay, Reverberation Time Slope Ratio Thesis: https://acoustics.org/reverberation-time-slope-ratio-thesis-michael-fay/ — bass ratio and longer low-frequency reverberation for musical warmth.
- ODEON, Concert Hall Acoustics: https://odeon.dk/learn/articles/concert-hall-acoustics/ — C80 and early/late sound energy; clarity is distinct from brightness.
- FabFilter, Pro-R 2 main controls: https://prod.fabfilter.com/help/pro-r/using/maincontrols — brightness, spectral balance and clarity in reverb production.
- FabFilter, Decay Rate EQ: https://www.fabfilter.com/help/pro-r/using/decayrateEQ — frequency-dependent decay design.
- Valhalla DSP, FutureVerb controls: https://valhalladsp.com/2025/10/03/valhallafutureverb-the-controls/ — high-frequency damping and realistic treble decay.
- Biamp, Acoustic Parameters of Rooms: https://support.biamp.com/General/Audio/Acoustic_Parameters_of_Rooms — typical RT60 ranges for room types.
- Rational Acoustics, Reverberation Time: https://support.rationalacoustics.com/support/solutions/articles/150000190451-reverberation-time-spilling-the-t-on-rt60 — room-type decay ranges including churches; octave-band energy integration.
- OSHA Technical Manual, Section III Chapter 5: https://www.osha.gov/otm/section-3-health-hazards/chapter-5 — frequency-dependent absorption for common building materials.
- Catto, Sound Absorption and Materials: https://catto.ar/en/publicaciones/mapa-electronica/temas/absorcion-sonora — comparative absorption of masonry, wood, curtains and carpet.
- Acoustics of Notre-Dame cathedral de Paris: https://www.academia.edu/72500775/Acoustics_of_Notre_Dame_cathedral_de_Paris — example of falling mid/high-frequency RT in a large stone cathedral, not a direct preset reconstruction.
- Improving the Acoustics of the Church of Saints Marcellino and Pietro: https://www.mdpi.com/2624-599X/7/3/42 — frequency-dependent decay and bass ratio in church acoustics.

## Design convention

Bass ratio = mean(RT125, RT250)/mean(RT500, RT1000). The additional high ratio used in the validation report = mean(RT4000, RT8000)/mean(RT500, RT1000); it is an internal diagnostic, not a standardized brightness metric. Neutral, Clear and Warm are creative product labels, not standardized acoustic classifications. No target C80 is asserted. Absolute midband targets and all curve values are design choices within plausible room-type ranges.

## V5 atmospheric absorption
- ISO 9613-1 equations: https://gorbatschow.github.io/SonarDocs/sound_absorption_air_iso.en/
- Reference implementation and definitions: https://python-acoustics.github.io/python-acoustics/standards.html

## Recalibration references
- https://www.mdpi.com/2076-3417/15/11/5943 — romantic orchestral RT 1.8–2.2 s.
- https://www.sciencedirect.com/topics/engineering/reverberation-time — chamber music 1.4–1.7 s.
- https://www.mdpi.com/2624-599X/7/3/42 — church warmth and clarity.
- https://www.mdpi.com/2075-5309/12/9/1344/xml — C80 and early/late energy.
- https://zenodo.org/records/20428705 — measured chapel example, 4.6 s; demonstrates variability, not a direct preset target.

## V6 temporal balance
- ODEON, Concert Hall Acoustics: https://odeon.dk/learn/articles/concert-hall-acoustics/ (typical concert-hall C80 -1 to +3 dB).
- Experimental Characterization and Acoustic Correction of a Multipurpose Performance Hall: The Italian Theatre “Cavallino Bianco”, Buildings 12(9), 1344 (2022), https://doi.org/10.3390/buildings12091344 (instrumental music -2 to +2 dB).
- ISO 3382-1: C80 definition; the factory targets are design choices, not normative room classes. The broadband diagnostic sums pair energies; per-octave C80 values are also exported, not presented as standardized spatial averages.
- J. S. Abel and P. Huang, “A Simple, Robust Measure of Reverberation Echo Density,” AES 121st Convention (2006). V6 uses a related non-overlapping 20 ms RMS-window statistic; its five-window crossing time is a project-specific diagnostic measured from excitation, not a standardized mixing time.

## V7.1 reference review (2026-12-11)
- https://www.mdpi.com/2624-599X/2/4/44 — Notre-Dame survey; position-dependent and sometimes double-slope decay, so no universal octave curve.
- https://www.mdpi.com/2624-599X/7/3/49 — St Paul's Cathedral: atmospheric absorption and measurement position affect high-frequency decay.
- https://www.mdpi.com/2624-599X/7/3/42 — bass ratio and clarity in church music.
- https://odeon.dk/learn/articles/concert-hall-acoustics/ — clarity and reverberation time as separate metrics.
- https://www.fabfilter.com/help/pro-r/using/decayrateEQ — frequency-dependent decay as a creative reverb control.
- https://www.fabfilter.com/learn/reverb/basic-reverb-controls — early reflection level and brightness affect perceived distance.

The V7 targets are retained rather than retroactively relabeling measured results. They are original design targets, not measured buildings or normative acoustic classes. The refinement uses measured stereo impulse responses at 48 kHz at the factory position, and retains only candidates with lower mean squared log RT error and C80 within 0.2 dB of target. Cathedral diffusion candidates also require NED at 500 ms >= 0.9 and mixing time within 40 ms of the original. The original C80 is a broadband energy diagnostic, not an ISO spatial average. The 8 kHz Cathedral Warm target is still not achieved; no guarantee of universal stability or perceptual preference is made.

## V8: selective attenuation filter design
- *Improved Reverberation Time Control for Feedback Delay Networks*, DAFx 2019: https://dafx.de/paper-archive/details/JbPmKKJc3yrN_fd36-MBoQ — fitting the attenuation response in octave bands instead of using loosely overlapping one-pole filters.
- Rane, *Linkwitz-Riley Crossovers: A Primer*: https://www.ranecommercial.com/legacy/note160.html — cascade of Butterworth sections, fourth-order transition. V8 uses a custom minimum-phase shelf magnitude with the LR4 transition shape, not a literal crossover bank.
- *Two-Stage Attenuation Filter for Artificial Reverberation*, IEEE SPL 2024: https://acris.aalto.fi/ws/portalfiles/portal/140876460/ELEC_V_lim_ki_etal_Two-Stage_Attenuation_Filter_for_Artificial_Reverberation_2024.pdf — background for frequency-dependent feedback attenuation. V8 is not a reproduction of that algorithm.
