#!/bin/bash
set -eu
cd "$(dirname "$0")"
folder="$HOME/Library/Audio/Plug-Ins/VST3"
name="Tone Lab One.vst3"
mkdir -p "$folder"
if [ -e "$folder/$name" ];then
 mkdir -p "$HOME/Library/Application Support/Tone Lab/Backups"
 mv "$folder/$name" "$HOME/Library/Application Support/Tone Lab/Backups/$(date +%Y%m%d-%H%M%S)-$name"
fi
ditto "$name" "$folder/$name"
echo "Tone Lab One installed. Rescan VST3 in your DAW."
