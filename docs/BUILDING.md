# Building GuitarFX

[Back to the README](../README.md)

## Requirements

- Windows 10 or later
- Visual Studio 2022 with:
  - Desktop development with C++
  - MSVC v143 build tools
  - Windows 10 SDK
- JUCE with Projucer

## Steps

1. Install JUCE and note the path to its `modules` directory.
2. Open [GuitarFX.jucer](../GuitarFX.jucer) in Projucer.
3. Update the JUCE module paths if they do not match your installation.
4. Save or re-export the Visual Studio 2022 project.
5. Open `Builds/VisualStudio2022/GuitarFX.sln` in Visual Studio.
6. Select `Debug` or `Release` and the `x64` platform.
7. Build and run the `GuitarFX` application.

The generated Visual Studio project currently contains machine-specific JUCE paths from the original development environment. Re-exporting from Projucer is the recommended way to update them for another machine.

For more information on building JUCE applications, see the [JUCE Tutorials](https://juce.com/learn/tutorials/).

Only x64 Windows builds with the Visual Studio 2022 exporter are currently set up.

## Test runs

For a test run that leaves the real settings and the sound card alone, start with `--no-audio --state-dir=<absolute folder>`.

## Repository layout

```text
Source/                 Application and effect source code
Source/Effects/         Built-in audio effects
Source/Tracks/          Track engine and Tracks page
Source/Looper/          Multi-lane looper
Source/Practice/        Fretboard, chords, quiz and Jam
Source/VST/             VST3 discovery and hosting
JuceLibraryCode/        JUCE generated project glue
Builds/VisualStudio2022 Visual Studio solution and project files
GuitarFX.jucer          Projucer project definition
```

Build products, Visual Studio caches, and user-specific settings are excluded by [.gitignore](../.gitignore).
