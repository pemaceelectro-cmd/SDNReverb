# Spatial SDN Reverb V8

## Current release: selective feedback attenuation and full factory recalibration

The eight target bands are unchanged (63 Hz to 8 kHz). The V7.1 residual one-pole filter bank is replaced by seven minimum-phase fourth-order shelving stages, each implemented as two identical second-order sections. Fixed Butterworth denominator poles and double-precision states are used; the numerator and broadband gain are smoothed during live RT60 changes. A nonlinear fit matches the eight target magnitudes in log space. The stationary gain is bounded on a dense frequency grid (design cap 0.997; this is not a continuous-frequency or time-varying stability proof). The magnitude of a shelf is `(L + H*t**4)/(1+t**4)` with `t = tan(pi*f/fs)/tan(pi*fc/fs)`. This is a custom shelf, not an eight-output LR4 crossover. A stationary fast path skips unnecessary coefficient smoothing. No explicit SIMD is introduced.

Linear interpolation inside the feedback loop introduces additional frequency-dependent loss. V8 estimates its geometric-mean magnitude over sampled modulation phases and compensates it before shelf design, with an individual target cap of 0.995. The physical wall and atmospheric attenuation remains in the target formula. Compensation is approximate for moving delays. At low sample rates, unavailable bands are clipped to design frequencies below Nyquist; those bands are not independently realizable or calibrated.

All 24 factory presets were recalibrated in two passes at 48 kHz, keeping the previous RT60 and C80 target curves, room dimensions and diffusion settings. The second pass also adjusts surface loss where the global decay scale saturates. RT60 is measured as wet T20-derived decay using independent left/right impulse excitations; C80 is measured on the full spatialized response at the factory position. Final `v8_validation.json` is authoritative. Median / mean / maximum absolute relative error across the 192 RT estimates: 0.55% / 2.14% / 20.73% (V7.1: 3.02% / 5.14% / 74.28%). Maximum broadband C80 error: 0.0176 dB. All eight families retain their measured bass, high and C80 ordering. Cathedral Warm 8 kHz: 1.359 -> 0.882 s (target 0.780 s). Worst remaining relative error: Church Warm at 8 kHz. NED mixing time versus V7.1: five faster, sixteen unchanged, three slower; it is not a standardized mixing-time measurement. Output trims were retained, not newly optimized; the factory sustained-DC tests remain below full scale (worst tested peak 0.5172). Extreme stress settings can still clip; no limiter is imposed.

### Reproduce current numerical tests

```
python test_absorption.py
python test_filter_transitions.py
python test_sdn.py
python test_v5.py
python test_v7.py
python benchmark_v8.py
```

The legacy-named test scripts now exercise the current V8 engine; `test_v7.py` checks the current validation report. See `absorption_test_results.txt`, `v8_transition_results.txt`, `v8_generic_results.txt`, `v8_safety_results.txt`, and `v8_test_results.txt` for actual logs. Benchmark JSON files compare the same 48 kHz geometry, three all-pass stages per output, five one-second trials, after JIT warmup; results depend on hardware. No GUI interaction, audio-device or listening tests have been performed. Long-term stability under every possible time-varying setting is not proven.

`calibrate_v8.py` resumes missing entries of `v8_validation.json`; to refine all presets again, back up the project and remove the report before running it. It rewrites factory JSON files. This is a repeatable refinement procedure starting from the currently installed presets, not a bit-exact replay of the historical two-pass process. `v8_pass1_validation.json`, `v71_validation.json` and all older reports are historical, not measurements of the final V8 engine. The V8 factory gain staging is not represented by the older `gain_staging.json` report. References are in `ACOUSTIC_REFERENCES.md`.

## Installation and existing functionality

Install `pip install -r requirements.txt`, then run `python sdn_reverb.py`. Python/NumPy/Numba, English Tkinter GUI, fixed-node SDN without ISM, mono/stereo WAV import, spatial editor, real-time playback, 24-bit original-rate WAV export, stereo/5.1/7.1 (silent LFE). All-pass diffusion and spatial energy controls retained. Linux may require Tk and PortAudio.

## Historical notes (V7 and V7.1, not current validation)


Python/NumPy/Numba fixed-junction SDN, with no image-source enumeration and no explicit SIMD. Install `pip install -r requirements.txt`, then run `python sdn_reverb.py`. Linux may require Tk and PortAudio. English GUI. Open mono/stereo WAV, drag sources and listener, select a factory preset, play or export PCM 24-bit at original sample rate. Stereo, 5.1 and 7.1 supported; LFE silent.

## Diffusion

V7 adds 2–4 cascaded integer-delay Schroeder all-pass sections per output channel on the recursive (late) path only. Each channel has independent preallocated states and slightly different exact delay lengths. Direct and first-junction paths are unaffected. The all-pass recurrence is `v = x + g * delayed; y = delayed - g * v; buffer[index] = v`, with a ring length equal to the intended delay, not rounded to a power of two. Feedback is limited to 0–0.85; these filters are outside the SDN feedback loop. An empty delay list bypasses diffusion; g=0 with nonempty delays gives pure delay, not bypass. The GUI Advanced acoustics dialog allows up to four comma-separated delays (0.5–80 ms) and a feedback coefficient. Applying stops playback, ensuring safe buffer reallocation. Playback and export tail padding accounts for the added filter tails.

Factory preset delays and g are stored in JSON. The first six walls, absorption filters, geometric routing, modulations, energy balance, output meter and all earlier controls are preserved. Factory presets enable spatialized dry, required to reproduce their calibrated C80. Changing location or any mix parameter alters C80.

## Calibration and limits

`v7_validation.json` contains actual rendered independent L/R impulse responses' energy diagnostics at 48 kHz, with broadband and octave C80, wet T20-derived RT60 and fit quality, and Gaussian-normalized echo density. The calibration refits early/direct gains against the actual diffused late component, retaining the V6 multiband decay scales. All 24 C80 targets are met within 0.018 dB; all eight families retain measured bass/high and C80 ordering. This is a fixed-position broadband engineering target, not ISO certification. The octave-band RT60 was remeasured, not independently reoptimized in V7: median absolute relative error 3.43%, maximum 79.74% (Cathedral Warm, 8 kHz). The severe upper-band discrepancy remains a limitation. No listening validation or real-room replication is claimed.

NED uses non-overlapping 20 ms RMS windows, averaged across wet receiver/source pairs; mixing time is first of five successive windows >=0.9, from excitation. `v7_density_comparison.json` compares the previously recorded V6 results with V7 under the same diagnostic. All 24 improved in this metric; this is not a standardized mixing-time measurement or proof of perceptual quality. A value above 1 is possible; it does not mean greater than 100% physical reflection density. Short-room estimates late in decay can be unreliable. The direct/early gain refit also influences wet density, so these are whole-preset comparisons, not an isolated all-pass effect.

`gain_staging.json` documents new master trims for all 24 presets using the previous test procedure (coherent mono/stereo sustained DC, 110 Hz sinusoid, deterministic noise). Worst reference sample peak 0.398 (about -8 dBFS); arbitrary signals can clip. No limiter imposed.

## Reproduction

```
python test_v7.py
python calibrate_v7.py --restart --workers 2
python check_c80.py --out fresh_validation.json
```

The calibration script resumes completed presets by default. `test_v7.py` checks the current report, 48 mono/stereo smoke tests, direct/early path invariance, late energy, block continuity and 9 PCM24 exports with diffusion active; includes a bypass/diffusion DSP benchmark. `v7_test_results.txt` is the run log. `test_sdn.py`, `test_v5.py` and `benchmark.py` are retained legacy generic tests, not claimed as rerun in V7. Historical V6 reports and helper scripts under `previous_v6_reports` are reference only and are not current measurements. Interactive GUI, real hardware playback and long extreme-condition stress tests with diffusion have not been performed. No explicit SIMD was introduced.

## V7.1 — measured preset refinement

The DSP and GUI are unchanged. All 24 presets were reviewed and tested against the existing design targets at 48 kHz. 22 improved configurations were accepted; two retained their original parameters. The Cathedral presets use adjusted all-pass parameters. Median absolute relative RT error: 3.43% -> 3.02%; worst error: 79.74% -> 74.28% (Cathedral Warm, 8 kHz). Maximum broadband C80 error: 0.0171 dB. All eight families retain their measured bass-ratio, high-ratio and C80 ordering. See `v71_validation.json`, `v7_baseline.json`, and `v71_test_results.txt`. The report `v7_validation.json` is updated for compatibility with the existing regression script. Earlier V7 reports are historical, including gain staging; output gain was not reoptimized in this pass. Tests are numerical, not listening or physical-device tests. Calibration targets are unchanged. Results of rejected candidates are not used in the final presets. `refine_presets.py`, `cathedral_refine.py` and `diffusion_refine.py` are experimental refinement utilities; run on a copy of the project, as they rewrite preset files. Do not treat them as a bit-exact replay of the final optimization selection.

## V8.1 — Master volume

Dedicated top-level MASTER VOLUME fader (-60 to +12 dB), unity reset, peak and clipping display. The existing smoothed output gain is used for playback and export; loading a preset restores its calibrated output gain. No DSP or preset changes.

## V8.2 — Numeric entry and sliders

All continuous scalar acoustic controls now offer synchronized sliders and numeric fields: master volume, wet level, RT60, microphone orientation and spacing, direct/early/late balance, spin, wander, diffusion feedback and individual active-stage delays, 48 absorption coefficients, and room dimensions. Enter or focus loss commits a valid value; Escape restores the current value. Decimal comma and decimal point are accepted. Invalid or out-of-range values are rejected and restored. Advanced settings are staged until Apply, which stops playback as before. Discrete configurations remain dropdowns, and source/listener positions remain draggable on the spatial canvas. DSP and factory preset JSON files are unchanged. GUI regression checks: `python test_numeric_controls.py` (requires a graphical display, or `xvfb-run -a`). Physical audio playback was not tested for this UI-only release.

## V8.3 — Complementary wet/dry mix

The smoothed wet amplitude is `w = 10^(wet_db/20)` and dry amplitude is `max(0, 1-w)`. Both original stereo and spatial direct signals obey this crossfade. At 0 dB the output is fully wet; positive settings boost wet only. At -60 dB the wet amplitude is 0.001 (not a hard mute). Master output remains independent. Factory spatial direct trims are analytically compensated at their saved wet settings to preserve their original default impulse response and C80; the historical V8 calibration reports are retained and were not remeasured in this release. The C80 measurement and fitting code now accounts for the crossfade. The wet-only RT measurement no longer needs to remove a direct impulse (the existing first-sample zeroing is harmless for these delayed paths). `python test_wet_mix.py` verifies the gain law, fully wet endpoints, smoothed transitions, block continuity and all 24 compensated preset gains. Physical audio and listening tests not performed.
