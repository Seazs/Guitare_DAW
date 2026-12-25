# <img src="imgs/logo/GuitarFX-1C.ico" alt="GuitarFX logo" width="30"/> GuitarFX

GuitarFX is a Windows desktop app for playing guitar through effects. It combines built-in pedals, VST3 plugins, a multi-lane looper and practice tools. It is built with [JUCE](https://juce.com/).

**[Download the latest version](https://github.com/Seazs/Guitare_DAW/releases/latest)** | [User guide](docs/USER_GUIDE.md) | [Building from source](docs/BUILDING.md)

![Tracks tab with effect chains](imgs/Tracks.png)

## Features

- **Tracks**: several tracks at once, each with its own input, effect chain and volume.
- **Built-in pedals**: Noise Gate, Compressor, Overdrive, Distortion, Amp, Cabinet, EQ, Transpose, Chorus, Delay and Reverb.
- **VST3 plugins**: use your own effects and instruments, synced to the app's tempo.
- **Looper**: up to ten lanes, free or locked to the tempo, with autosave and a song library.
- **Practice**: scales and chords on the neck, a fretboard quiz, chord recognition and a backing band.
- **MIDI**: play plugins from a keyboard, and link pads, knobs or footswitches to controls.
- **Tuner, metronome and tap tempo**.
- **Colour themes**, with an editor to make your own.

![Looper tab with recorded lanes](imgs/Looper.png)

## Install

You need Windows 10 or later (64-bit). An audio interface is recommended for low latency.

1. Download and extract the zip from the [latest release](https://github.com/Seazs/Guitare_DAW/releases/latest).
2. Run `GuitarFX.exe`.
3. If it does not start, install the [Microsoft Visual C++ Redistributable (x64)](https://aka.ms/vs/17/release/vc_redist.x64.exe).

VST3 plugins are not included.

## Quick start

1. Connect your audio interface, then launch the app. Use headphones or suitable monitoring to avoid feedback.
2. Open **Settings** and choose the input/output device and buffer size.
3. In **Tracks**, press **+** to add a pedal or a VST3 plugin.
4. In **Looper**, press **Space** to record a loop, and again to finish it.

The [user guide](docs/USER_GUIDE.md) explains every page in detail.

## Building

GuitarFX is built with Visual Studio 2022 and JUCE's Projucer. See [Building GuitarFX](docs/BUILDING.md).
