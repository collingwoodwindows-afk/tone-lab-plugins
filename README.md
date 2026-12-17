# Tone Lab One 0.3

One VST3 effect for guitar, with the other Tone Lab processors available in the same window. Back up a session before replacing an earlier build. The Stage signal path has changed. Other individual products are left alone.

## Install
Close your DAW and fully extract the archive. Mac users can run Install.command or copy Tone Lab One.vst3 to ~/Library/Audio/Plug-Ins/VST3. The universal bundle has an ad hoc signature and has not been notarized. Windows x64 users can run install.bat or copy the entire Tone Lab One.vst3 folder to %LOCALAPPDATA%\Programs\Common\VST3. If your DAW only scans the system location, use C:\Program Files\Common Files\VST3 instead. Use one location. The Windows build is unsigned. Rescan VST3 in the host. Logic requires a separate AU build.

## Get the live sound
1. Insert Tone Lab One on a dry mono guitar input. Turn off direct monitoring if it doubles the signal. Start with headphones low. Choose Stage clean and leave the second rig off.
2. Enable monitoring. Click Set input, then play your loudest normal chords for five seconds. This sets IN once. If the interface is clipping, lower its physical gain first.
3. Use your normal tuning or a physically lower-tuned guitar. Try DROP at -5 for an approximation from standard tuning. Leave DROP at zero for the most immediate response.
4. Set TRIM just below the point where medium strokes crackle. Use FADER for loudness. Tune MID HZ and MID dB together. These controls follow overload. The mixer is an original voicing inspired by a four-track channel. The direct sound has no speaker model. Tape at zero bypasses the cassette stage.
5. Use Rainger X or the board switch. Map the host's Rainger X to a footswitch and Rainger send to an expression pedal. SEND feeds the reverb only. RETURN sets the amount heard. DIRT clips the return and GATE follows your mute. The subsequent mixer can break up the combined sound.
6. FLANGER, MOOD, FREEZE, room and echo are optional. Full controls opens the complete Mk.gee preset menu. The board groups controls by purpose. Stage signal order is drop, flange, dirty reverb, mixer, chorus, echo, room, Mood and optional tape. The two top Stage shortcuts preserve Stage edits and turn Print off. They keep the second slot. Use the preset menu to reset.

## Combine sounds
A selects the first rig. SECOND RIG adds a different processor in series. Edit B and Edit A switch the controls without rewiring the chain. Each engine has one shared state. Duplicate choices bypass B. The drum generator follows transport and runs alone. Print adds a learned drive at the input. Start with Print off and lower OUT before stacking. Routing changes can change latency. Use the pedal switch for live transitions.

Try Stage clean into Drift, Rainger into Mood, or Khruangbin into Ocean Alley in the text field. It uses local rules. Names and tone controls work best. Session recall stores both slots and all engines. The earlier browser search and training utilities are separate from the native audio processor.

## Development
Build with CMake 3.22+, C++17 and JUCE 8.0.4. Configure with cmake -S . -B build -DCMAKE_BUILD_TYPE=Release then cmake --build build --config Release --target ToneLab_VST3. Tests/Host.py accepts a VST3 bundle path and needs pedalboard 0.9.26 and NumPy. See JUCE licensing before distribution.
Drift adds eight scenes and a parallel nonlinear FIR model learned from the paired Telecaster / TS9 recordings in https://github.com/GuitarML/GuitarLSTM. No artist recordings are bundled. All hardware and artist references describe inspiration. No endorsement or measured hardware capture is implied.
