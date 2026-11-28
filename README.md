# loxi-vst

Audio plugins by Loxive, built with [JUCE](https://juce.com) 8 and C++20. Windows x64, VST3 and standalone.

| Plugin | What it is | Status |
| --- | --- | --- |
| [loxivision](loxivision/README.md) | Spectrogram and true-waveform analyser that locks to your song's bar loop | v0.16.0, working, not formally validated |
| [loxisatu](loxisatu/README.md) | Saturation and distortion with oversampling, anti-aliasing and filters | v0.3.0, first milestone (one band, five styles) |

Both plugins share a look: near-black with neon purple. The design and behaviour rules are in [docs/UI-GUIDELINES.md](docs/UI-GUIDELINES.md).

## Build

See [BUILDING.md](BUILDING.md) for the full steps. The short version, from a Visual Studio developer shell:

```powershell
cmake -S loxivision -B build/loxivision -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/loxivision --target vst1_VST3 vst1_Standalone

cmake -S loxisatu -B build/loxisatu -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/loxisatu --target loxisatu_VST3 loxisatu_Standalone
```

JUCE is downloaded automatically the first time.

## Repository layout

```
loxi-vst/
  README.md        this file
  BUILDING.md      prerequisites, build, install, troubleshooting
  CHANGELOG.md     every version and what changed in it
  LICENSE          GNU AGPL v3
  NOTICE.md        third-party notices (JUCE, VST trademark, fonts)
  docs/            UI-GUIDELINES.md: the shared design and behaviour rules
  loxivision/      CMakeLists.txt, src/, README.md
  loxisatu/        CMakeLists.txt, src/, README.md
```

Each plugin is an independent CMake project. Build output (`build/`, `.vst3`, `.exe`) is git-ignored; build in a folder your DAW does not scan.

## Licensing

Licensed under the **GNU Affero General Public License v3.0 or later** (AGPL-3.0-or-later). See [LICENSE](LICENSE) and [NOTICE.md](NOTICE.md).

The plugins are built with [JUCE](https://juce.com) under JUCE's AGPLv3 open-source licence, which is why this code is AGPL too. If you distribute a plugin built from this code, or a modified version, you must offer the corresponding source under the same licence. If you want to use this code in a closed-source product, you would need a JUCE commercial licence and a separate licence from the author.

Copyright (C) 2026 Loxive.

