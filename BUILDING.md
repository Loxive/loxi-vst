# Building the plugins

Tested on Windows 11 x64 with Visual Studio 2022 Build Tools (MSVC 19.44), CMake 4.x, Ninja 1.13 and JUCE 8.0.6. macOS and Linux are not tested.

## 1. Prerequisites

Install with winget (or use the normal installers):

```powershell
winget install --id Git.Git -e
winget install --id Kitware.CMake -e
winget install --id Ninja-build.Ninja -e
winget install --id Microsoft.VisualStudio.2022.BuildTools -e --override "--quiet --wait --norestart --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended"
```

Open a new terminal afterwards so the new `PATH` is picked up. The Build Tools download is several GB.

## 2. Open a compiler environment

The MSVC compiler is only on the path inside a developer environment. Either use the **x64 Native Tools Command Prompt for VS 2022**, or load it into PowerShell:

```powershell
$vs = "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools"
cmd /c "`"$vs\VC\Auxiliary\Build\vcvars64.bat`" && set" | ForEach-Object {
    if ($_ -match '^(.*?)=(.*)$') { Set-Item "env:$($matches[1])" $matches[2] }
}
```

## 3. Configure and build

Run from the repository root. Each plugin is its own project:

```powershell
# loxivision (CMake target names start with "vst1")
cmake -S loxivision -B build/loxivision -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/loxivision --target vst1_VST3 vst1_Standalone

# loxisatu
cmake -S loxisatu -B build/loxisatu -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/loxisatu --target loxisatu_VST3 loxisatu_Standalone
```

The first configure downloads JUCE 8.0.6 from GitHub (a few minutes). To skip the download, point CMake at an existing JUCE 8.0.6 checkout:

```powershell
git clone --depth 1 --branch 8.0.6 https://github.com/juce-framework/JUCE.git C:\libs\JUCE
cmake -S loxivision -B build/loxivision -G Ninja -DCMAKE_BUILD_TYPE=Release -DFETCHCONTENT_SOURCE_DIR_JUCE=C:/libs/JUCE
```

If you change the JUCE location after a build folder exists, delete that build folder and configure again.

### Where the output goes

| Plugin | VST3 bundle | Standalone |
| --- | --- | --- |
| loxivision | `build/loxivision/vst1_artefacts/Release/VST3/loxivision.vst3` | `build/loxivision/vst1_artefacts/Release/Standalone/loxivision.exe` |
| loxisatu | `build/loxisatu/loxisatu_artefacts/Release/VST3/loxisatu.vst3` | `build/loxisatu/loxisatu_artefacts/Release/Standalone/loxisatu.exe` |

A `.vst3` on Windows is a folder (a bundle). Copy the whole folder.

## 4. Install

Copy the bundle's **contents** into a folder your DAW scans, for example `C:\Program Files\Common Files\VST3` (needs admin) or a custom folder you add to the DAW's plugin paths:

```powershell
$dst = "C:\Program Files\Common Files\VST3\loxisatu.vst3"
New-Item -ItemType Directory -Force $dst | Out-Null
Copy-Item "build\loxisatu\loxisatu_artefacts\Release\VST3\loxisatu.vst3\*" $dst -Recurse -Force
```

Note the `\*`: `Copy-Item <bundle> <existing folder>` would nest the bundle inside the destination, and the DAW would keep loading the old copy.

Then rescan plugins in your DAW. If the DAW kept an earlier instance on a track, remove it and add the plugin again.

## Troubleshooting

- **`LNK1104: cannot open file ...\loxivision.vst3`** while building: a DAW has that file loaded. Quit the DAW and build again. Keep your build folders outside any folder the DAW scans, so it never loads build output.
- **Two copies of a plugin show up in the DAW:** it is scanning a build folder as well as the install folder. Delete the build copy or move the build folder elsewhere.
- **`cmake` or `cl` not found:** you are not in a developer environment (step 2), or the terminal was opened before the install finished.
- **`The source ... does not match the source ... used to generate cache`:** the JUCE path changed. Delete the build folder and configure again.
- **Standalone shows no signal:** pick an input device in the standalone's settings dialog. The plugins are analysers or effects and need audio going in.

## Formats

Only VST3 and Standalone are built. AU needs macOS, AAX needs Avid's SDK and CLAP needs `clap-juce-extensions`; none of them are set up.

## Continuous build

A GitHub Actions workflow (.github/workflows/build.yml) builds both plugins on Windows for every push and pull request, using the Visual Studio generator, as a check that the repository builds from a clean checkout.

