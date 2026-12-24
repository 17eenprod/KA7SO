[README.md](https://github.com/user-attachments/files/36821852/README.md)
[CMakeLists.txt](https://github.com/user-attachments/files/36821817/CMakeLists.txt)
# KAISO 0.1 (17een Productions)
Source only. Not yet compiled or tested.

## Get a compiled Mac build without Xcode
1. Create a private repository on github.com and upload CMakeLists.txt , the Source folder and the Assets folder.
2. Choose Add file > Create new file, name it .github/workflows/build.yml, paste in build-workflow-copy.yml, commit.
3. Open the Actions tab. When the run finishes, download the WavyLab-mac artifact.
If the run fails, copy the red error text back to Claude.

## Or build on your Mac
Install Xcode and CMake, then in this folder:
    cmake -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build
Output is in build/WavyLab_artefacts/Release/

## Install
Copy the .vst3 to ~/Library/Audio/Plug-Ins/VST3/ and the .component to ~/Library/Audio/Plug-Ins/Components/
The build is not notarized. If macOS blocks it, run for each file you built or trust:
    xattr -dr com.apple.quarantine "~/Library/Audio/Plug-Ins/VST3/KAISO.vst3"
(replace ~ with your full home folder path, since it does not expand inside quotes)
Then rescan plugins in FL Studio (Plugin Manager) or Ableton (Settings > Plug-Ins). Use the VST3 for MIDI control.

## In this version
Artwork interface with 9 live knobs, harmony, double, bypass, 7 presets, preset files, meters and waveform.
Audio is 32-bit float.

## Not built yet (dimmed or static on screen)
Pitch correction, formant, male/female, AI vocal, adlibs, tape, Sample Lab, call and response and other soca switches,
limiter, module tabs, reverb type and soca style menus, on-screen piano.

JUCE has its own license terms: check them before selling the plugin.
