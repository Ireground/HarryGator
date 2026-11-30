# HarryGator

A step-sequencer gate and stutter plugin (VST3). Put it straight on any audio track, with no extra tracks or routing. The steps switch the running audio on and off in time with the song, and repeat steps chop and loop it ("I-I-I-I need you").

Harry, the gator in the corner, opens his mouth when audio plays and snaps it shut when the gate closes.

## Using it
- **Steps:** click a step to turn it on or off, and drag up or down to set its level. Hold Shift for fine control, or use the mouse wheel.
- **Repeat (stutter):** right-click a step, or click the small bottom row, to cycle x2 / x3 / x4 / x6 / x8. The step grabs the first slice of the audio and repeats it. The gold marks show the slices.
- **INVERT:** the audio plays all the time and the steps mute it. A step's level sets how deep the mute goes.
- **MIDI mode (Direct):** held MIDI notes open the gate, and velocity sets the level. With INVERT, held notes mute the audio. MIDI can come from your keyboard (track armed with monitoring) or from a MIDI send.
- **Patterns A–H:** click a pattern or automate the "Pattern" parameter. MIDI notes C0–G0 also switch patterns, in either mode.
- **RUN:** keeps the sequencer going while REAPER is stopped. When it's off and REAPER is stopped, audio passes straight through.
- **Pattern tools:** GENERATE, LEVELS (randomizes the levels), CLEAR, UNDO (press again to redo), ◀ ▶ (shift), FLIP, COPY and PASTE (between patterns).
- **Gate shape:** gate length (how much of each step plays), attack, and release. Raise the release for a pumping sound.
- **Mix / Output:** the dry/wet blend and the output level.
- **Presets:** SAVE PRESET / LOAD PRESET open the normal Save As and Open windows (`.harrygator` files).
- The window is resizable and remembers its size.

## Build
GitHub Actions builds the Windows VST3 on every push: **Actions → latest run → HarryGator-VST3-Windows**.
