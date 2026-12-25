# <img src="imgs/logo/GuitarFX-1C.ico" alt="drawing" width="30"/> GuitarFX

GuitarFX is a JUCE-based Windows desktop guitar effects application. It processes live audio through built-in effects, optional VST3 plugins, and a multi-lane looper.

## Features

### Audio

- Audio input and output device selection.
- Automatic preference for the `Focusrite USB ASIO` device when it is available.
- Audio device settings are restored between runs.
- If the audio device disconnects, the application retries the saved device configuration in the background so it can recover after the interface is reconnected.

### Tracks

![Image: Tracks tab screenshot](imgs/Tracks.png)

Each track has its own input, effect chain and volume. All active tracks play together.

- Choose an input: Auto, one device input, stereo 1+2, or none (for plugins that generate sound).
- Press **+** to add a pedal or a VST3 plugin. The same effect can be used several times.
- Drag effects to reorder them or move them to another track.
- **M** mutes, **S** solos, **Loop** chooses whether the looper records the track.
- A track that is switched off keeps its settings and uses no CPU for its effects.
- Keys **1-9** play one guitar track only. For tracks without input they switch the track on or off.
- The **...** menu duplicates a track, or saves and loads its chain as a preset.

Built-in pedals: Noise Gate, Compressor, Overdrive, Distortion, Amp, Cabinet, EQ, Transpose, Chorus, Delay, Reverb.

- **Amp**: three voices (Clean, Crunch, Lead) with Gain, Bass, Middle, Treble, Presence and Master. Put a Cabinet after it.
- **EQ**: four bands (100 Hz, 400 Hz, 1.6 kHz, 5 kHz), each +/-12 dB, and a level.
- **Compressor**: threshold, ratio, attack, release, makeup gain and a dry/wet mix.
- **Chorus**: rate, depth and mix.

Some pedals show a picture next to their knobs:

- **EQ** and **Amp**: the level of each frequency.
- **Compressor**: input against output level, the current level, and how much is turned down.
- **Noise Gate**: the input level of the last seconds, the threshold, and whether the gate is open.
- **Overdrive** and **Distortion**: the clipping curve; the thick part is what you are playing now.

### Tuner and CPU meter

- The small tuner at the bottom left shows the note you play. Click it, or press **T**, for the full-screen tuner. **Esc** or a click closes it.
- The **CPU** meter in the header shows how much of each audio block is used. It turns red above 70 %, where the sound may crackle.

### Tempo

- The header sets the tempo: drag the **BPM**, double-click it to type, or press **Tap** on the beat.
- **Play/Stop** runs the tempo clock. VST3 plugins receive the BPM, the beat position and the play state, so arpeggiators, sequencers and synced delays follow it. The looper has its own buttons.
- **Click** is the metronome. The looper never records it.
- A recorded loop fixes the tempo until the looper is cleared.

### VST3 plugins

The plugin list is saved after the first scan. Use **Rescan plugins** in the **+** menu to update it.

### MIDI

- MIDI keyboards are detected and opened automatically.
- The **MIDI** button on each track chooses the device and channel that play its plugins. The light next to it blinks when the track receives MIDI.
- **MIDI learn** links a knob, pad or key to an effect control. Click an effect, then **MIDI learn** in its settings. For a VST, first move a control in its window.
- Track volume and "Play this track" can be linked in the **...** menu.
- The last MIDI message is shown at the top of the Tracks page.

On Windows, the default scan locations are:

- `C:\Program Files\Common Files\VST3`
- `C:\Program Files (x86)\Common Files\VST3`
- `%LOCALAPPDATA%\VST3`

### Looper

![Image: Looper tab screenshot](imgs/Looper.png)

The Looper tab supports up to ten lanes:

- Press **Space** or click **Record** to record the first loop, and again to finish it. It sets the loop length.
- **Tempo** chooses how the first loop is made, while the looper is empty:
  - **Free: loop sets the tempo**: record any length. The BPM is worked out from it. If the guess is wrong, change the number of beats.
  - **Grid: tempo sets the loop**: four clicks, then the recording and the plugins that follow the tempo start together, from the beginning of their pattern. Choose a length in bars and the recording stops by itself, or **Manual** and press **Record** again to finish: the loop is rounded to whole bars, so slightly early or late is fine.
- While playing, press **Space** or click **Add layer**: the next free lane records for one loop, starting at the loop start.
- The ring shows the loop position: red while recording, amber while a layer waits for the loop start.
- Press **Esc** or click **Stop** to stop.
- **Undo layer** (Ctrl+Z) deletes the last layer you recorded.
- **Clear all** (Delete) deletes every recording, after a confirmation.
- Use **Clear** to empty a lane, or **Remove** to take it off the page.
- Adjust lane level and mute individual lanes.
- Drag the waveform handles to trim the start and end of the first loop. **Auto-trim first loop** cuts its silence automatically. Layers are never trimmed, so they stay in time.
- Layers are moved earlier by the sound card's delay (as reported by the driver), so they line up with the loop.
- Use **Audition seam** to repeatedly hear the trimmed loop's ending followed by its beginning; choose a 250 ms, 500 ms, 1 second, or 2 second preview.
- Add lanes with **+ Lane**.
- **MIDI** links a pad, key or footswitch to Record, Stop, Undo layer, Clear all, or muting a lane. Choose the control, then press the pad within 20 seconds. Clear all needs two presses within 2 seconds.
- The looper is autosaved about a second after any change (a finished recording, undo, lane removal, level, mute, trim) and when the app closes. A lane still recording is not saved.
- Use **Load autosave** to restore the most recent recovery copy after restarting. The copy from the previous session is kept as `Autosave.previous` and can be opened with **Load set**.
- Use **Save folder** to choose and view the default song library folder.
- **Save set** (Ctrl+S) saves over the set you loaded or saved last; its name is shown next to the title. A new loop asks for a song name first. Each song is stored in its own folder inside the library.
- **Save as** saves under another name. After **Clear all**, the next loop is a new song.
- Use **Load set** to choose from the saved songs in the library.

Loop sets contain a `state.xml` metadata file and one 32-bit floating-point WAV file per populated lane. The automatic recovery copy is stored in an `Autosave` folder inside the selected song library. It is written to a temporary folder first and then swapped in, so a valid copy always exists. **Clear all** does not touch it: the last copy stays until something new is recorded.

### Style

**Settings > Style** changes the colours of the whole app.

- Thirteen themes come with the app.
- **New theme from this one** copies the chosen theme, so that you can change it. The four main colours (background, panels, text, accent) also adjust the shades made from them. Below, each of the 24 colours can be changed alone.
- Changes are seen at once and saved in `themes.xml`, next to the application settings.

The application saves audio-device settings, tracks (effects and their settings), and looper lane settings in a JUCE XML state file under the user application-data directory. It is saved every minute and when the app closes.

### Practice

The Practice tab helps to learn the neck, the scales and the chords. It listens to the guitar input only while it is on screen. Standard tuning, one note at a time.

- **Scales and chords** shows a scale or a chord on the neck, as notes or as intervals, on the whole neck or in one of the five CAGED positions. The note you play is ringed, and the page says which interval it is.
- Click a note on the neck to make it the root.
- **All notes** and **Natural notes**, at the top of the scale list, write every note on the neck, to study it. The chosen note is highlighted wherever it is found.
- **Fretboard quiz** asks for 20 notes, such as "C on the A string". Play the note, or click it on the neck. Choose the strings, and natural notes or all twelve. **Name the note** works the other way: the neck shows a fret, and you choose its name. The two have separate results.
- Weak and slow notes are asked more often. Outside a quiz the neck shows every note, coloured from red to green for those already asked.
- The app hears the pitch, not the string: the same note played on another string is accepted.
- **Name a chord** listens to a chord and gives its name, its notes and its other possible names. The neck shows where its notes are.
  - Strum once and let it ring for about half a second. It listens to the clean input, before the effects.
  - The same chord an octave higher has the same name: E5 is E5 on the open string and at fret 12. The lowest note is ringed on the neck, with the frets where the chord can be played from.
  - The chords are kept in a list. Click one to remove it. **Use in Jam** makes a grid of them, one bar each.
  - A note hidden in the harmonics of a lower one can be missed, such as the high F# of Em9, which is then named Em7.
- **Jam** plays a chord grid with drums, bass and electric piano, to improvise over.
  - Type one chord per bar: `Am F C G`. With bar lines, the chords of a bar share it: `Am | F G | C`. `%` repeats the last chord. `Lam Fa Do Sol` works too.
  - A power chord is played as on the guitar, at its lowest place on the low E string. To move a chord, stop the band, click the chord and choose its fret, or type it: `E5@12`.
  - The key is worked out from the chords, and each chord shows its degree (i, VI, V7...). Choose the key yourself if the guess is wrong.
  - The neck follows the band: bright notes are in the current chord, dim notes are in the scale. While the band is stopped, click a chord to see its notes.
  - The band counts in and follows the tempo of the header. It goes on when you open another tab. The looper does not record it; when the looper restarts its loop from the beginning, the grid restarts with it.
- **Frets 0-24** at the top right shows the whole neck, only frets 0-12, or only frets 12-24.
- **C D E** at the top right changes the note names to Do Re Mi.

Progress is kept in `practice.xml`, next to the application settings.

## Requirements

- Windows 10 or later
- Visual Studio 2022 with:
  - Desktop development with C++
  - MSVC v143 build tools
  - Windows 10 SDK
- JUCE with Projucer
- An audio interface is recommended for low-latency use
- Optional VST3 plugins

## Building

1. Install JUCE and note the path to its `modules` directory.
2. Open [GuitarFX.jucer](GuitarFX.jucer) in Projucer.
3. Update the JUCE module paths if they do not match your installation.
4. Save or re-export the Visual Studio 2022 project.
5. Open `Builds/VisualStudio2022/GuitarFX.sln` in Visual Studio.
6. Select `Debug` or `Release` and the `x64` platform.
7. Build and run the `GuitarFX` application.

The generated Visual Studio project currently contains machine-specific JUCE paths from the original development environment. Re-exporting from Projucer is the recommended way to update them for another machine.

For more information on building JUCE applications, see the [JUCE Tutorials](https://juce.com/learn/tutorials/).

## Running

1. Connect the audio interface before launching the application.
2. Open **Settings** and select the desired input/output device and buffer size.
3. Use **Tracks** to create tracks and add pedals or VST3 plugins.
4. Use **Looper** to record and layer loops.

Use headphones or suitable monitoring to avoid feedback.

For a test run that leaves the real settings and the sound card alone, start with `--no-audio --state-dir=<absolute folder>`.

## Repository layout

```text
Source/                 Application and effect source code
Source/Effects/         Built-in audio effects
Source/Tracks/          Track engine and Tracks page
Source/Looper/          Multi-lane looper
Source/VST/             VST3 discovery and hosting
JuceLibraryCode/        JUCE generated project glue
Builds/VisualStudio2022 Visual Studio solution and project files
GuitarFX.jucer        Projucer project definition
```

Build products, Visual Studio caches, and user-specific settings are excluded by [.gitignore](.gitignore).

## Current limitations

- The project is currently configured around the Visual Studio 2022 exporter and x64 Windows builds.
- VST3 scanning is performed against the built-in default paths.
- Audio state is persisted locally, not committed to the repository.
- Loop audio is resampled to the current audio device sample rate when loaded.
