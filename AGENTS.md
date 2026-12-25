# Repository Guidelines

## Project Structure

The application lives in `Python/`. Start with `sdn_reverb.py` for the Tkinter interface and `audio_io.py` for audio input and output. The fixed-node Scattering Delay Network runs in `dsp.py`. See `acoustics.py` and `absorption_filters.py` for room acoustics and filtering.

Factory presets live in `presets/` and follow the naming pattern `<room>_<variant>.json`, such as `cathedral_warm.json`. Keep historical results in `previous_v5_reports/` and `previous_v6_reports/` intact. Use a fresh filename for new validation results.

## Local Development

Run `cd Python` from the repository root before using these commands. The application runs directly from Python without a separate build step.

- `python -m pip install -r requirements.txt` installs the numerical and audio dependencies.
- `python sdn_reverb.py` launches the desktop application. Linux systems may also need Tk and PortAudio.
- `python benchmark_v8.py` measures processing performance. Run it when changing the audio processing loop.

## Coding Style

Use four spaces per indentation level, `snake_case` for functions and variables, `PascalCase` for classes, and uppercase names for constants such as `BANDS`. Keep functions decorated with `@njit` compatible with Numba. Follow the surrounding formatting. No formatter or linter is configured.

## Testing

Place standalone `test_<feature>.py` scripts alongside the modules they exercise. Run `python test_sdn.py` for core regression checks. Choose additional checks based on the change.

- Run `python test_wet_mix.py` for gain, smoothing, and continuity across audio blocks.
- Run `python test_absorption.py` and `python test_filter_transitions.py` for filter changes.
- Run `python test_numeric_controls.py` with a graphical display, or use `xvfb-run -a python test_numeric_controls.py` on headless Linux.

No coverage threshold is configured. Add a regression case for each bug fix.

## Commits and Pull Requests

Git history is unavailable in this checkout. Use a short imperative subject such as `Preserve wet gain across block boundaries`. Describe the behavior change, link any related issue, and list the checks run. Include screenshots for interface changes and before-and-after measurements for acoustic changes. State whether you tested physical playback.