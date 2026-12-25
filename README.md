# SDNReverb

SDNReverb is a room reverb for Windows, as a VST3 and CLAP plug-in and a standalone app, built with iPlug2. You describe a room, its materials, the source, the listener and the microphones. SDNReverb computes the early reflections with image sources and the late reverb with a **scattering delay network** (SDN): one node on each wall, the ceiling and the floor, joined by delay lines as long as the distances between them, with a decay that matches the room band by band.

Its interface and most of its features come from VibeReverb, whose feedback delay network is replaced here by the SDN.

> **Patent notice: the algorithm is patented in the United States.** The scattering delay network method that SDNReverb uses is covered by US patent 8,908,875 (E. De Sena, H. Hacıhabiboğlu, Z. Cvetković), in force until about 2032-11-28. Making, using, selling or distributing SDNReverb in the United States without a licence from the patent holder is therefore probably prohibited. The patent has no counterpart in Europe or elsewhere. This source code is published for study and for use outside the United States; it is not legal advice. Details in [docs/PATENTS.md](docs/PATENTS.md), section 0.
>
> *L'algorithme est breveté aux États-Unis : son utilisation là-bas sans licence du titulaire du brevet est probablement interdite.*

## Documents

* [User guide](docs/USER_GUIDE.md): every control, tab by tab.
* [Architecture](docs/ARCHITECTURE.md): signal flow, the SDN (section 5), the room model, the arrays, the tests.
* [References](docs/REFERENCES.md): each technique, where it is in the code and its sources.
* [Patents](docs/PATENTS.md): the origin of each method and the patent status.

## Layout

| Folder | Contents |
|---|---|
| `src/dsp` | Reverb engine: `Sdn.h/.cpp` (scattering delay network), early reflections, early diffuse field, attenuation filters, EQs |
| `src/acoustics`, `src/spatial` | Room geometry and materials; microphone arrays, surround and the binaural head model |
| `src/state`, `src/ui` | Parameters, factory presets, A/B and undo; the user interface |
| `plugin` | iPlug2 plug-in class, `config.h`, resources |
| `tests` | DSP tests and the CPU benchmark (`SDNReverbTests`) |
| `installer` | Inno Setup script |
| `dependencies/iPlug2` | iPlug2, not in this repository (see below) |
| `Python`, `native` | The earlier Python application and an earlier native build; independent of this plug-in |

## Building (Windows, Visual Studio 2026, CMake ≥ 4.2)

iPlug2 and its SDKs are not part of this repository. Put a copy of [iPlug2](https://github.com/iPlug2/iPlug2) in `dependencies/iPlug2` (or pass `-DIPLUG2_DIR=<path>` to CMake), then fetch the VST3 and CLAP SDKs with the scripts in `dependencies/iPlug2/Dependencies/IPlug` (see iPlug2's own README).

```powershell
cmake --preset vs2026
cmake --build build/vs2026 --config Release
```

The plug-ins and the app are written to `build/vs2026/out` (`SDNReverb.vst3`, `SDNReverb.clap`, `SDNReverb.exe`).

Tests and CPU benchmark:

```powershell
.\build\vs2026\tests\Release\SDNReverbTests.exe
.\build\vs2026\tests\Release\SDNReverbTests.exe --bench
```

Installer (Inno Setup 6), after a Release build:

```powershell
ISCC.exe installer\SDNReverb.iss
```

It writes `build/installer/SDNReverb-<version>-Setup.exe`.

## Licence

GNU General Public License v3, see [LICENSE](LICENSE). The GPL does not grant a licence to the US patent mentioned above.
