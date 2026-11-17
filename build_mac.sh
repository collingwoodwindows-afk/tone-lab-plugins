#!/bin/bash
# One-shot Mac build + install for the all-in-ones (VST3 + AU, Apple Silicon + Intel).
# Needs: Xcode command line tools (xcode-select --install) and CMake (brew install cmake, or cmake.org).
set -e
cd "$(dirname "$0")"
cmake -B build-mac -G Xcode -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0
cmake --build build-mac --config Release --parallel --target MkgeeTone_VST3 MkgeeTone_AU Khruangbin_VST3 Khruangbin_AU OceanAlley_VST3 OceanAlley_AU OldSchoolVox_VST3 OldSchoolVox_AU OliviaDeanVox_VST3 OliviaDeanVox_AU Whitehorse_VST3 Whitehorse_AU
mkdir -p ~/Library/Audio/Plug-Ins/VST3 ~/Library/Audio/Plug-Ins/Components
find build-mac -path "*Release/VST3/*.vst3" -maxdepth 4 -prune -exec cp -R {} ~/Library/Audio/Plug-Ins/VST3/ \;
find build-mac -path "*Release/AU/*.component" -maxdepth 4 -prune -exec cp -R {} ~/Library/Audio/Plug-Ins/Components/ \;
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3 ~/Library/Audio/Plug-Ins/Components 2>/dev/null || true
killall -9 AudioComponentRegistrar 2>/dev/null || true   # make Logic/GarageBand see new AUs
echo "Installed. In Ableton: Settings > Plug-Ins > Rescan."
