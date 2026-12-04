# ProgRompler (JUCE skeleton)

A rompler for progressive rock keyboards: up to three MIDI keyboards, each driving its own part.
UI target is an 800x480 Raspberry Pi touchscreen (see `../pi-ui.html`).

## Layout

| Path | What it does |
|---|---|
| `Source/Engine/Instrument.h` | Interface for anything that makes sound. |
| `Source/Engine/SfzInstrument.*` | Plays `.sfz` through sfizz (sine fallback without it). |
| `Source/Engine/Part.*`, `AudioEngine.*` | One part per keyboard, mixed to stereo. |
| `Source/Midi/MidiRouter.*` | Opens up to 3 MIDI inputs, routes notes, runs CCs through the map. |
| `Source/Midi/MappingTable.*` | `data/mappings.json`: CC to `partN.parameter`, with curves and stepped zones with hysteresis (Leslie). |
| `Source/Scenes/SceneManager.*` | `data/scenes.json`: sounds per part, recalled by program change. |
| `data/` | Example mapping and scenes, copied next to the executable on build. |

## Build

Needs CMake 3.22+ and a C++17 compiler (Visual Studio "Desktop development with C++", Xcode, or gcc).
On Linux install `libasound2-dev libfreetype-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev`.

```
cmake -S . -B build
cmake --build build --config Release
```

JUCE 8 is downloaded automatically. Without further options the app builds and plays a placeholder sine.

### Real sampled sounds

```
cmake -S . -B build -DROMPLER_WITH_SFIZZ=ON
```

CMake downloads and builds sfizz 1.2.3 (BSD-2) itself, core library only; the first build takes several minutes.
The app looks for the `sf2_sfz` folder (which must sit next to `sf2_wav`) in its parent folders, or in `ROMPLER_SAMPLES`.
On MSVC the whole project uses the static C runtime, because sfizz does.
`RomplerTest` also loads four converted SFZ files and checks that they produce sound.

### Hammond with Leslie (setBfree)

```
cmake -S . -B build -DROMPLER_WITH_SETBFREE=ON
```

CMake fetches setBfree (pinned commit) and builds its synth core, so the app becomes GPL. A scene part with
`"instrument": "organ"` then plays the Hammond. Parameters: `leslie` (0 stop, 0.5 slow, 1 fast) and `drawbar0`..`drawbar8`.
The default `mappings.json` puts the mod wheel (CC1) on the Leslie and CC70-78 on the drawbars.

setBfree is POSIX C. It builds with gcc (Linux/Pi), clang (macOS) and MSVC. For MSVC, `compat/msvc/` holds tiny stand-ins
for `pthread.h`, `unistd.h`, `strings.h` and friends (the build was verified with Visual Studio 2026).
setBfree's drawbar controllers are inverted (CC 0 = fully out); the wrapper handles that, so `drawbarN` 1.0 means fully out.

### Offline test

`RomplerTest` renders the organ and synth without an audio device and checks for sound, Leslie ripple, drawbars,
presets and filter cutoff. Set `ROMPLER_PROBE=1` for extra diagnostics.

```
cmake --build build --target RomplerTest
build\RomplerTest_artefacts\Release\RomplerTest.exe
```

### Windows with Visual Studio

From a "x64 Native Tools" prompt (or after `vcvars64.bat`) use the CMake and Ninja that ship with Visual Studio:

```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DROMPLER_WITH_SETBFREE=ON
cmake --build build
```

### Mellotron (two layers)

A scene part with `"instrument": "mellotron"` plays two SFZ sounds together (`layerA`, `layerB`, with starting
`levelA` / `levelB`). Both layers get every note. Parameters `layerA` / `layerB` set each level, so by default the
faders on keyboard 2 (CC21 / CC22) blend the two sounds live. The tape samples don't loop, so a held note runs out.

### Analog synth (Obxd)

The Obxd engine (GPL, Oberheim OB-X emulation, 8 voices) is vendored in `third_party/obxd/`, so it needs no extra build option.
A scene part with `"instrument": "synth", "preset": "Poly Pad"` plays it. Presets: Brass, Poly Pad, Strings, Mono Lead,
Sync Bass, Sweep Pad (starting points, not tuned by ear). Parameters: `cutoff`, `resonance`, `envAmount`, `attack`, `decay`,
`sustain`, `release`, `filter*`, `detune`, `fourPole`, `level`. Pitch bend, mod wheel (vibrato) and sustain come in as MIDI.
The discoDSP "OB-Xd 2" on GitHub is binaries only now; this is the original 2DaT source.

## Still to do

1. Organ extras: percussion, vibrato/chorus, overdrive, key click, Farfisa.
2. Tune the synth presets by ear; add the Farfisa.
3. Mellotron: changing a layer's sound at runtime (scenes already pick both layers).
4. Real touch UI from `pi-ui.html`; MIDI learn; save/load scenes.
5. Handle `Part::setParameter` for parts whose instrument is swapped at the same moment.

## Touch UI

`Source/UI/` implements the 800x480 design from `pi-ui.html`: Perform (three part panels: Hammond
drawbars + Leslie buttons, Mellotron layers/faders/blend, piano/synth with level), Sounds (browse the
SFZ library and load to KB1-3), MIDI (CC map, Leslie zones, detected inputs) and Scenes. Screenshots are in
`docs/`. Not yet done: save/duplicate scene.

### MIDI learn

Tap **Learn** (bottom right): the app jumps to Perform and every fader and the Leslie buttons get an outline.
Tap one, then move a knob or fader on any keyboard - that CC (and that keyboard) is bound to the control.
Binding a control replaces its old CC, and binding a CC from the same keyboard replaces its old target.
Mappings are saved to `%APPDATA%\ProgRompler\mappings.json` (that copy wins over `data/mappings.json`; delete it to
go back to the defaults). The MIDI screen lists the mappings, with a **Delete mapping** button.

### Saving scenes

On the Scenes screen: **Save current** stores the sounds *and* every control setting (drawbars, Leslie, faders, tremolo,
drive, octave...) in the selected scene. **Duplicate** copies the selected scene right after it ("... copy", next free
PC number) and selects it. **Delete** needs a second tap within 3 seconds. Scenes are saved to
`%APPDATA%\ProgRompler\scenes.json`, which wins over `data/scenes.json` (delete it to return to the defaults).
**Rename** opens a full-screen on-screen keyboard (a physical keyboard is not needed).

### Hammond percussion and vibrato

The Hammond panel has **Perc** (on/off), **3rd/2nd** harmonic, **Fast/Slow** decay, **Soft/Norm** volume, **Vibrato** (on/off)
and a vibrato type button that cycles V1, C1, V2, C2, V3, C3. Lit buttons show a non-default setting. As on a real B3,
percussion mutes the 1' drawbar. All of them can be MIDI-learned (parameters `percussion`, `percHarmonic`, `percDecay`,
`percVolume`, `vibrato`, `vibratoType`) and are stored in scenes. The **Drive** button switches the tube preamp overdrive (`overdrive`; its tone and gain knobs are not exposed).

### Farfisa Compact

`FarfisaInstrument` is a synthesised transistor combo organ (original DSP, no samples): six voicing tabs (Bass 16', Flute 8',
Flute 4', Strings, Trumpet, Oboe) that can be mixed freely, Vibrato, a Brilliance (tone) fader and Level. Notes ignore velocity and the
sustain pedal (CC64) works. Load it from Sounds > Organs; a scene stores its tabs. The tab and vibrato buttons can be MIDI-learned
(`flute16`, `flute8`, `flute4`, `strings`, `trumpet`, `oboe`, `vibrato`, `brilliance`, `level`). It is a character approximation, not a
sampled or circuit-modelled Farfisa; tune the voicings by ear.
