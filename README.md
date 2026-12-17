# Tone Lab One

One guitar effect for a VST3 track. Use the rig selector at the top, then the preset menu inside the selected rig. Each rig remembers its own controls when you switch. Save the DAW session to keep settings. Existing standalone plugins are untouched.

## Mac
Download the Mac build from the Actions run and extract the ZIP. Copy Tone Lab One.vst3 to ~/Library/Audio/Plug-Ins/VST3 or run Install.command from the extracted folder. Reopen the DAW and rescan VST3. The universal build is ad hoc signed and not notarized. Logic users can build the AU target locally. The DAW must support the installed format.

## Play
Start with Stage clean and a dry guitar on a mono or centered stereo track. Play lightly, then hit a chord hard. Adjust IN for the point where the pick starts to break up. OUT compensates loudness. Use Set input while monitoring a dry, centered guitar. Play strong chords for five seconds. The button sets global IN once, then stops listening. It ignores isolated spikes and keeps your setting on silence or repeated near-clipping. Turn down the interface if the recording itself is clipping.

Stage clean and Rainger X share your Stage edits. The top buttons turn off Print. The inner preset menu reloads defaults. Use the Rainger X automation parameter or X-Verb switch to keep Print active. The new Stage path keeps the attack clear and follows your mute on the distorted return. The input circuit has changed for both Stage sounds, including saved sessions. Keep the earlier installer if you need to reproduce an old mix. The stage settings are provisional interpretations. Low tuning and per-string pickup processing affect what a conventional guitar input can reproduce.

Print adds a learned overdrive before a rig. Print only isolates it. Drum box follows transport and replaces the input. The text field uses local rules. Try Shakey Graves, Lagoon, less drive, or a preset name. The browser's audio search and model adapter are separate research tools. Host automation covers rig, Print, Rainger X and global levels. Automate Rainger X to switch the Mk.gee effect without recalling a preset. Start with hard peaks around -9 to -6 dBFS, then adjust IN by ear. Use DROP only if you need to transpose. Individual rig controls are saved in plugin state.

## Build
Use CMake 3.22 or newer with C++17 and JUCE 8.0.4. Run cmake -S . -B build -DCMAKE_BUILD_TYPE=Release followed by cmake --build build --config Release --target ToneLab_VST3. On macOS ToneLab_AU is optional. The branch replaces the separate build targets. The original product sources remain as internal processors. See JUCE licensing before distribution.

Drift adds eight scenes and a parallel nonlinear FIR model learned from the paired Telecaster / TS9 recordings in https://github.com/GuitarML/GuitarLSTM at 44.1 kHz. No artist recordings are bundled. Artist names describe references only.
