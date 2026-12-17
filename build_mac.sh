#!/bin/bash
set -eu
cd "$(dirname "$0")"
cmake -B build-mac -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0
cmake --build build-mac --config Release --parallel 3 --target ToneLab_VST3
dest=build-mac/ToneLab_artefacts/Release/VST3
codesign --force --deep --sign - "$dest/Tone Lab One.vst3"
cp Install.command "$dest/"
bash "$dest/Install.command"
