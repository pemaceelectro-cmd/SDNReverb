# SDN Reverb 1.1 for iPlug2

Build from the repository root in an x64 Visual Studio developer shell with
CMake, Ninja, Python 3 and a populated iPlug2 checkout. Set IPLUG2_DIR to
the checkout containing iPlug2.cmake. Install the VST3 SDK, CLAP SDK,
CLAP helpers and graphics dependencies in that checkout first.

```powershell
cmake -S native -B out -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build out
ctest --test-dir out --output-on-failure
out/check_sdn.exe out/ir.raw
python native/compare.py out/ir.raw
python native/smoke.py out/out
```

The Windows targets appear in out/out. Automatic installation is disabled.
CMake generates Bank.cpp from the JSON files in Python/presets. Preserve
filename order for saved room indices. Python is used only at build time
and for testing. The optional numerical comparison requires NumPy.

## Audio architecture

Design.cpp builds the scattering graph and fits paired biquad shelves to
octave targets. Designer.h exchanges requests and results with a worker
thread. Engine.h owns the delay lines and interpolates filter coefficients,
source paths, listener paths and gains. Structural changes fade and reset
the network. Offline rendering uses synchronous design for deterministic
automation. The desktop app uses the multichannel RtAudio host included in
the iPlug2 checkout used for this build.

Editor.inc defines the five pages. Jobs.inc schedules WAV I/O and RT60
calibration. Wave.h accepts PCM and floating-point input and writes PCM24.
Calibration.h fits wet decay from -5 to -25 dB using octave bandpass filters.

## Verification

CTest exercises every factory room, block boundaries, WAV round trips,
calibration, the CLAP editor and six CLAP layouts and three stereo-input VST3 layouts in small test
hosts. compare.py checks 6000 frames of Chamber Neutral at 48 kHz against
Python. smoke.py checks the packaged entry points. Physical playback and
third-party DAW behavior require separate testing.

The Windows resource template and Roboto font are from iPlug2 IPlugEffect.

