name: Build Mac plugin
on: [push, workflow_dispatch]
jobs:
  mac:
    runs-on: macos-latest
    steps:
      - uses: actions/checkout@v4
      - run: cmake -B build -DCMAKE_BUILD_TYPE=Release
      - run: cmake --build build -j 4
      - run: |
          cd build/WavyLab_artefacts/Release
          zip -ry "$GITHUB_WORKSPACE/KAISO-mac.zip" VST3 AU
      - uses: actions/upload-artifact@v4
        with:
          name: KAISO-mac
          path: KAISO-mac.zip
