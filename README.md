# HitScribe

HitScribe is a drum trigger plug-in (VST3, Windows x64). It turns recorded or live drum performances into MIDI, and it can replace or reinforce the drums with your own multi-velocity, round-robin and multi-microphone samples.

## Install (Windows)

1. Download `HitScribe-Windows-x64.zip` from the repository's **Releases** page ("latest" build) or from the newest run on the **Actions** tab.
2. Unzip it and copy the `HitScribe.vst3` folder to `C:\Program Files\Common Files\VST3`.
3. Rescan plug-ins in your DAW and insert **HitScribe** on a drum audio track (kick, snare, tom...).

`HitScribe Standalone.exe` runs without a DAW, which is useful for trying the detector with a live input.

## Quick start: turn a drum track into MIDI

1. Put HitScribe on the drum track and leave it in **STUDIO** mode.
2. Play the track. Each detected hit shows in the **DETECTOR** scope with its velocity. Adjust:
   - **THRESHOLD**: higher means more sensitive. Hits must rise above the dashed line.
   - **DEPTH**: raise it to catch ghost notes and fast rolls.
   - **HOLD**: the minimum time between hits (red bar). It stops double triggers.
   - **HPF / LPF**: filters that only affect detection. For example, raise HPF on a snare to ignore kick bleed.
3. Open **MIDI CAPTURE**, turn on **CAPTURE**, and play the section.
4. Drag the **DRAG MIDI** box onto a MIDI track in your DAW. Place the clip at the bar shown under the box, or turn on **KEEP SONG POSITION** and drop it at the song start. **SAVE .MID** writes a file instead.

For live MIDI, turn on **MIDI OUT** and route the track's MIDI output to an instrument. Notes are sent in time with the (latency-compensated) audio. Reaper, Cubase, Studio One and Bitwig support MIDI output from VST3 effects. Ableton Live does not, so use MIDI Capture there.

## Features

| Area | What it does |
|---|---|
| Detection | Input gain, threshold, depth (ghost notes), hold 8 to 250 ms, and detector-only HPF and LPF. The scope shows accepted hits (teal), hits rejected by FOCUS (F) and hits rejected by LINK (L). |
| Modes | **LIVE** has about 4.2 ms latency for tracking. **STUDIO** adds look-ahead, which the DAW compensates, and enables FOCUS and LINK. |
| FOCUS | Learns the spectral fingerprint of the drum, either AUTO (from its first strong hits) or MANUAL (press LEARN and play some hits). Hits that don't match are ignored. STRICTNESS sets how close a hit must be. The profile is saved with the project. |
| LINK | Instances on different drum tracks share what they hear. A hit that is much louder on another linked track (by MARGIN dB) is treated as bleed. Give each track a name, then pick which tracks to listen to. Playback must be running (WAIT is shown otherwise). LINK learns each track's level from its loudest hits, so the first bar can still let bleed through. |
| MIDI Capture | Records the note, velocity (input dynamics or after leveling) and position. Drag it to the DAW or save a .mid file. |
| MIDI Out | Single note, or one note per articulation slot. Channel, note length 1 to 200 ms, velocity source, test note and panic. It works without samples, and SAMPLE PLAYBACK can be turned off. |
| Sampler | 4 slots, each with up to 12 velocity layers x 12 round robins. Round robin can be CYCLE, RANDOM or NOREP, and RR RESET can be OFF, HOST or TIMEOUT. Each slot has gain, pan, pitch (+/-6 st), velocity curve, mute and solo. Global LEVELING, MIX, PHASE and OUTPUT. |
| Samples | WAV, AIFF, FLAC and MP3. Files named like `Snare_v03_rr02.wav` are placed exactly. Other files are arranged by loudness, filling velocity layers first (AUTO: V) or round robins first (AUTO: R). TRIM removes leading silence. Click a cell to audition it, and double-click it to disable it. LOCATE FILES finds moved samples. |
| Multi-mic | Load a folder whose sub-folders are microphones (for example `Snare/Top`, `Snare/Bottom`, `Snare/OH`, `Snare/Room`) containing identically named files. Each slot keeps its own mix. |
| Mixer | Per mic: level, pan, polarity, mute, solo, and 3 inserts (EQ, COMP, SAT) that can be bypassed, reordered or copied. Each mic can be routed to MAIN or to one of 10 extra stereo outputs ("!" means that output isn't enabled in the host). BYPASS ALL and RESET are available. |
| EQ | 4 bands (bell, low shelf, high shelf), plus HPF and LPF at 12, 24 or 48 dB/oct, a response display and presets. |
| Compressor | CLEAN, FET and VCA PUNCH modes. Threshold, ratio, attack, release, makeup, input (FET), sidechain low-cut and dry/wet. |
| Saturator | TAPE and TUBE modes. Drive, output, AUTO gain, lo cut, hi cut, tone and mix. |
| Articulations | Choose the slot by velocity zones (ART VEL), by MIDI (CC64, mod wheel, pitch bend, custom CC with learn, pressure, note velocity, or keyboard notes with learn and computer-keyboard input), or by DAW automation ("Articulation Slot"). Settings include latch or hold, invert and hysteresis. |
| CHOKE | A directional matrix where a new hit on one slot fades out earlier tails on other slots (for example, a closed hi-hat stopping an open one). FADE defaults to 8 ms, and RESET restores it. |
| Presets | Open, Save and Save As, stored in `Documents/HitScribe/Presets`. An asterisk marks unsaved changes. Presets store references to sample files, not the audio itself. |

## Building from source

Requirements: CMake 3.22+ and Visual Studio 2022 (Windows), or GCC/Clang (Linux). JUCE 8 is downloaded automatically.

```
cmake -B build -G "Visual Studio 17 2022" -A x64 -DHITSCRIBE_BUILD_TESTS=ON
cmake --build build --config Release --target HitScribe_VST3 HitScribe_Standalone HitScribeTest
build\HitScribeTest_artefacts\Release\HitScribeTest.exe
```

The test program runs the plug-in on synthetic drum recordings. It checks detection, timing, velocity, ghost notes, HOLD, FOCUS, LINK, the sampler, capture and MIDI export, articulations and state recall.

## Licence note

HitScribe uses the JUCE framework, which is dual-licensed under AGPLv3 and a commercial licence. Personal use is fine. Before you distribute or sell HitScribe as closed source, check that your JUCE licence covers it.
