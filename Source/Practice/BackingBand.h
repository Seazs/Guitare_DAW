#pragma once

#include "ChordGrid.h"
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>

// Drums, bass and electric piano that play a chord grid along with the tempo clock.
// All sounds are computed; there are no samples. No JUCE here, so it can be tested alone.
class BackingBand
{
public:
    enum Style { rock, ballad, shuffle, bossa, numStyles };
    enum Part { drums, bass, chords, numParts };

    static constexpr int stopped = -2, countingIn = -1;

    // Any thread
    std::atomic<int> style { rock };
    std::atomic<float> level { 0.4f };
    std::array<std::atomic<bool>, numParts> partOn { true, true, true };

    void start() { wanted.store(true); }        // The clock must run
    void stop() { wanted.store(false); }
    bool isPlaying() const { return wanted.load(); }
    int getBeat() const { return shownBeat.load(); }    // In the grid, or stopped, or countingIn

    // Message thread
    void setGrid(const Theory::Grid& grid)
    {
        if (!grid.error.empty() || grid.bars == 0)
            return;
        Song next;
        next.bars = grid.bars;
        for (size_t s = 0; s < grid.spans.size(); ++s)
        {
            const auto& span = grid.spans[s];
            auto& chord = next.chords[s];
            const int low = span.chord.low > 0 ? span.chord.low : span.chord.lowestMidi();
            const bool asPlayed = span.chord.low > 0 || span.chord.isPowerChord();
            chord.count = 0;
            for (const auto& degree : span.chord.kind().shape.degrees)
            {
                // As on the guitar, from the lowest note up: C5 is then above Bb5. The other
                // chords stay between G3 and F#4, to follow each other without jumps.
                const int pitch = span.chord.pitch() + degree.semitones, i = chord.count++;
                chord.piano[(size_t) i] = asPlayed ? low + 12 + Theory::mod12(pitch - low) : 55 + Theory::mod12(pitch - 55);
                // The bass plays one octave under the guitar
                chord.bassNotes[(size_t) i] = span.chord.low > 0 ? low - 12 + Theory::mod12(pitch - low) : 28 + Theory::mod12(pitch - 28);
            }
            chord.bass = low - 12;
            for (int b = 0; b < span.beats; ++b)
                next.chordAt[(size_t) (span.start + b)] = (std::uint8_t) s;
        }

        while (songLock.test_and_set(std::memory_order_acquire)) {}
        pendingSong = next;
        songChanged = true;
        songLock.clear(std::memory_order_release);
    }

    // Audio thread. Adds the band to the buffers. ppq is the position of the clock at the
    // start of the block, in beats.
    void render(float* left, float* right, int numSamples, double sampleRate,
                double ppq, double samplesPerBeat, bool clockRunning)
    {
        if (!songLock.test_and_set(std::memory_order_acquire))
        {
            if (songChanged)
                song = pendingSong;
            songChanged = false;
            songLock.clear(std::memory_order_release);
        }

        rate = sampleRate;
        if (active && !clockRunning)
            wanted.store(false);        // Stopped from the header

        const bool play = wanted.load() && clockRunning && song.bars > 0;
        if (!play)
        {
            if (active)
                for (auto& voice : voices)
                    voice.samplesLeft = std::min(voice.samplesLeft, 0);
            active = false;
            shownBeat.store(stopped);
        }
        else
        {
            const double end = ppq + numSamples / samplesPerBeat;
            if (!active)
            {
                // Count in for 2 to 5 beats, up to the next bar of the clock
                gridStart = ppq < 0.0 ? 0.0 : std::ceil((ppq + 2.0) / Theory::beatsPerBar - 1.0e-9) * Theory::beatsPerBar;
                cursor = ppq;
                countClicks = ppq >= 0.0;
                active = true;
            }
            else if (ppq < cursor - 0.05)
            {
                // The looper went back to its start: begin the grid with it
                gridStart = std::max(0.0, std::ceil((ppq - 1.0e-3) / Theory::beatsPerBar) * Theory::beatsPerBar);
                cursor = ppq;
                countClicks = false;
            }
            else if (ppq > cursor + 0.05)
                cursor = ppq;

            // "cursor" is where the last block ended, so no note is missed or played twice
            // when a loop nudges the clock by a fraction of a sample.
            schedule(cursor, end, ppq, samplesPerBeat, numSamples);
            cursor = std::max(cursor, end);

            const double position = ppq - gridStart;
            shownBeat.store(position < -1.0e-6 ? countingIn
                                               : (int) std::floor(position + 1.0e-6) % (song.bars * Theory::beatsPerBar));
        }

        const float target = level.load();
        if (std::all_of(voices.begin(), voices.end(), [](const Voice& voice) { return voice.sound == Sound::none; }))
        {
            gain = target;
            return;
        }
        const float gainStep = (target - gain) / (float) std::max(1, numSamples);
        for (int i = 0; i < numSamples; ++i)
            mixLeft = mixRight = 0.0f, renderSample(left[i], right[i], gain += gainStep);
        gain = target;
    }

private:
    struct SongChord { std::array<int, 6> piano {}, bassNotes {}; int count = 0, bass = 0; };     // MIDI notes
    struct Song
    {
        int bars = 0;
        std::array<std::uint8_t, Theory::maxBars * Theory::beatsPerBar> chordAt {};
        std::array<SongChord, Theory::maxBars * Theory::beatsPerBar> chords {};
    };

    enum class Sound { none, kick, snare, hat, rim, stick, bass, piano };

    struct Voice
    {
        Sound sound = Sound::none;
        int delay = 0;              // Samples before it starts
        int samplesLeft = 0;        // Then the note is released
        double time = 0.0, phase = 0.0, frequency = 0.0;
        float velocity = 0.0f, release = 1.0f, pan = 0.5f, memory = 0.0f;
    };

    // What to play for a bass note: the root, the fifth or another chord note
    enum BassNote { rootNote, secondNote, thirdNote };
    struct Hit { Sound sound; double beat; float velocity; double length = 0.0; int note = rootNote; };

    static const std::vector<Hit>& pattern(int style)
    {
        using S = Sound;
        constexpr double t = 2.0 / 3.0;
        static const std::array<std::vector<Hit>, numStyles> all
        { {
            { // rock
                { S::kick, 0, 1.0f }, { S::kick, 2, 0.9f }, { S::kick, 2.5, 0.8f }, { S::snare, 1, 0.9f }, { S::snare, 3, 0.9f },
                { S::hat, 0, 0.8f }, { S::hat, 0.5, 0.5f }, { S::hat, 1, 0.8f }, { S::hat, 1.5, 0.5f },
                { S::hat, 2, 0.8f }, { S::hat, 2.5, 0.5f }, { S::hat, 3, 0.8f }, { S::hat, 3.5, 0.5f },
                { S::bass, 0, 1.0f, 0.45 }, { S::bass, 0.5, 0.75f, 0.4 }, { S::bass, 1, 0.85f, 0.45 }, { S::bass, 1.5, 0.75f, 0.4 },
                { S::bass, 2, 0.95f, 0.45 }, { S::bass, 2.5, 0.75f, 0.4 }, { S::bass, 3, 0.85f, 0.45 }, { S::bass, 3.5, 0.75f, 0.4 },
                { S::piano, 0, 0.9f, 1.3 }, { S::piano, 1.5, 0.6f, 0.4 }, { S::piano, 2, 0.8f, 1.8 } },
            { // ballad
                { S::kick, 0, 0.9f }, { S::kick, 2.5, 0.5f }, { S::snare, 2, 0.6f },
                { S::hat, 0, 0.5f }, { S::hat, 0.5, 0.3f }, { S::hat, 1, 0.5f }, { S::hat, 1.5, 0.3f },
                { S::hat, 2, 0.5f }, { S::hat, 2.5, 0.3f }, { S::hat, 3, 0.5f }, { S::hat, 3.5, 0.3f },
                { S::bass, 0, 0.9f, 1.9 }, { S::bass, 2, 0.8f, 1.8 },
                { S::piano, 0, 0.8f, 1.95 }, { S::piano, 2, 0.6f, 1.9 } },
            { // shuffle
                { S::kick, 0, 1.0f }, { S::kick, 2, 0.9f }, { S::snare, 1, 0.85f }, { S::snare, 3, 0.85f },
                { S::hat, 0, 0.8f }, { S::hat, t, 0.5f }, { S::hat, 1, 0.8f }, { S::hat, 1 + t, 0.5f },
                { S::hat, 2, 0.8f }, { S::hat, 2 + t, 0.5f }, { S::hat, 3, 0.8f }, { S::hat, 3 + t, 0.5f },
                { S::bass, 0, 1.0f, 0.9 }, { S::bass, 1, 0.8f, 0.9, secondNote }, { S::bass, 2, 0.9f, 0.9, thirdNote },
                { S::bass, 3, 0.8f, 0.9, secondNote },
                { S::piano, 0, 0.8f, 0.6 }, { S::piano, 1 + t, 0.7f, 0.3 }, { S::piano, 3 + t, 0.6f, 0.25 } },
            { // bossa
                { S::kick, 0, 0.7f }, { S::kick, 1.5, 0.45f }, { S::kick, 2, 0.7f }, { S::kick, 3.5, 0.45f },
                { S::rim, 0, 0.8f }, { S::rim, 1.5, 0.8f }, { S::rim, 3, 0.8f },
                { S::hat, 0, 0.4f }, { S::hat, 0.5, 0.3f }, { S::hat, 1, 0.4f }, { S::hat, 1.5, 0.3f },
                { S::hat, 2, 0.4f }, { S::hat, 2.5, 0.3f }, { S::hat, 3, 0.4f }, { S::hat, 3.5, 0.3f },
                { S::bass, 0, 0.95f, 1.4 }, { S::bass, 1.5, 0.7f, 0.45, thirdNote }, { S::bass, 2, 0.9f, 1.4, thirdNote },
                { S::bass, 3.5, 0.7f, 0.45 },
                { S::piano, 0, 0.75f, 0.9 }, { S::piano, 1.5, 0.65f, 0.8 }, { S::piano, 3, 0.65f, 0.4 } },
        } };
        return all[(size_t) std::clamp(style, 0, (int) numStyles - 1)];
    }

    void schedule(double from, double to, double blockStart, double samplesPerBeat, int numSamples)
    {
        const auto offsetOf = [&](double beat)
        {
            return std::clamp((int) std::lround((beat - blockStart) * samplesPerBeat), 0, std::max(0, numSamples - 1));
        };
        const auto isDue = [&](double beat) { return beat >= from && beat < to; };

        if (countClicks)
            for (double beat = std::ceil(from); beat < to && beat < gridStart; beat += 1.0)
                trigger(Sound::stick, offsetOf(beat), 0.8f, 0.0, 0.05);

        const auto& hits = pattern(style.load());
        const int gridBeats = song.bars * Theory::beatsPerBar;
        for (auto bar = (long long) std::floor((from - gridStart) / Theory::beatsPerBar); ; ++bar)
        {
            const double barStart = gridStart + (double) (bar * Theory::beatsPerBar);
            if (barStart >= to)
                break;
            if (bar < 0)
                continue;
            const int firstBeat = (int) (bar % song.bars) * Theory::beatsPerBar;

            for (const auto& hit : hits)
                if (isDue(barStart + hit.beat))
                    play(hit, song.chords[song.chordAt[(size_t) (firstBeat + (int) hit.beat)]],
                         offsetOf(barStart + hit.beat), samplesPerBeat);

            // A chord that changes where the pattern is silent, or on a bass note other than its root
            for (int beat = 1; beat < Theory::beatsPerBar; ++beat)
            {
                const int now = firstBeat + beat;
                if (!isDue(barStart + beat) || now >= gridBeats || song.chordAt[(size_t) now] == song.chordAt[(size_t) now - 1])
                    continue;
                const auto& chord = song.chords[song.chordAt[(size_t) now]];
                const auto covers = [&](Sound sound)
                {
                    return std::any_of(hits.begin(), hits.end(), [&](const Hit& hit)
                        { return hit.sound == sound && hit.beat == beat && hit.note == rootNote; });
                };
                if (!covers(Sound::piano))
                    play({ Sound::piano, (double) beat, 0.75f, 0.9 }, chord, offsetOf(barStart + beat), samplesPerBeat);
                if (!covers(Sound::bass))
                    play({ Sound::bass, (double) beat, 0.9f, 0.9 }, chord, offsetOf(barStart + beat), samplesPerBeat);
            }
        }
    }

    void play(const Hit& hit, const SongChord& chord, int offset, double samplesPerBeat)
    {
        const double seconds = hit.length * samplesPerBeat / rate;
        if (hit.sound == Sound::piano)
        {
            if (!partOn[chords].load())
                return;
            cut(Sound::piano, offset);
            for (int i = 0; i < chord.count; ++i)
            {
                trigger(Sound::piano, offset, hit.velocity / std::sqrt((float) chord.count), frequencyOf(chord.piano[(size_t) i]), seconds,
                        0.35f + 0.3f * (float) i / (float) std::max(1, chord.count - 1));
            }
        }
        else if (hit.sound == Sound::bass)
        {
            if (!partOn[bass].load())
                return;
            cut(Sound::bass, offset);
            const int midi = hit.note == rootNote ? chord.bass : chord.bassNotes[(size_t) std::min(hit.note == secondNote ? 1 : 2, chord.count - 1)];
            trigger(Sound::bass, offset, hit.velocity, frequencyOf(midi), seconds);
        }
        else if (partOn[drums].load())
            trigger(hit.sound, offset, hit.velocity, 0.0, 0.5);
    }

    static double frequencyOf(int midi) { return 440.0 * std::pow(2.0, (midi - 69) / 12.0); }

    void cut(Sound sound, int offset)
    {
        for (auto& voice : voices)
            if (voice.sound == sound)
                voice.samplesLeft = std::min(voice.samplesLeft, std::max(0, offset - voice.delay));
    }

    void trigger(Sound sound, int offset, float velocity, double frequency, double seconds, float pan = 0.5f)
    {
        Voice* chosen = &voices[0];
        for (auto& voice : voices)
        {
            if (voice.sound == Sound::none)
            {
                chosen = &voice;
                break;
            }
            if (voice.time > chosen->time)
                chosen = &voice;
        }
        *chosen = Voice {};
        chosen->sound = sound;
        chosen->delay = offset;
        chosen->velocity = velocity;
        chosen->frequency = frequency;
        chosen->samplesLeft = std::max(1, (int) (seconds * rate));
        chosen->pan = sound == Sound::hat ? 0.62f : pan;
    }

    float noise()
    {
        seed = seed * 1664525u + 1013904223u;
        return (float) (std::int32_t) seed / 2147483648.0f;
    }

    void renderSample(float& left, float& right, float currentGain)
    {
        for (auto& voice : voices)
        {
            if (voice.sound == Sound::none)
                continue;
            if (voice.delay > 0)
            {
                --voice.delay;
                continue;
            }
            const float value = nextValue(voice) * voice.velocity * voice.release;
            mixLeft += value * (1.0f - voice.pan) * 2.0f;
            mixRight += value * voice.pan * 2.0f;

            voice.time += 1.0 / rate;
            if (voice.samplesLeft > 0)
                --voice.samplesLeft;
            else
                voice.release *= (float) (1.0 - std::min(0.5, 60.0 / rate));     // About 40 ms to fade
            if (voice.release < 0.001f || voice.time > 6.0)
                voice.sound = Sound::none;
        }
        left += mixLeft * currentGain;
        right += mixRight * currentGain;
    }

    float nextValue(Voice& v)
    {
        constexpr double twoPi = 6.283185307179586;
        const double t = v.time;
        const auto advance = [&](double frequency) { v.phase += twoPi * frequency / rate; return v.phase; };
        const float attack = (float) std::min(1.0, t * 400.0);

        switch (v.sound)
        {
            case Sound::kick:
                return (float) (0.75 * std::sin(advance(48.0 + 110.0 * std::exp(-t * 35.0))) * std::exp(-t * 9.0));
            case Sound::snare:
                return (float) ((0.32 * noise() * std::exp(-t * 18.0) + 0.25 * std::sin(advance(185.0)) * std::exp(-t * 25.0)));
            case Sound::hat:
            {
                const float n = noise(), high = n - v.memory;      // Keeps the high part only
                v.memory = n;
                return 0.10f * high * (float) std::exp(-t * 45.0);
            }
            case Sound::rim:
                return (float) (0.3 * std::sin(advance(1700.0)) * std::exp(-t * 90.0));
            case Sound::stick:
                return (float) (0.4 * std::sin(advance(2300.0)) * std::exp(-t * 70.0));
            case Sound::bass:
            {
                const double p = advance(v.frequency);
                // The upper harmonics make it audible on small speakers
                return attack * (float) ((0.42 * std::sin(p) + 0.20 * std::sin(2.0 * p) * std::exp(-t * 3.0)
                                          + 0.10 * std::sin(3.0 * p) * std::exp(-t * 6.0)) * std::exp(-t * 1.2));
            }
            case Sound::piano:
            {
                const double p = advance(v.frequency);
                return attack * (float) (0.20 * std::sin(p + 1.1 * std::exp(-t * 4.0) * std::sin(p)) * std::exp(-t * 1.5));
            }
            case Sound::none: break;
        }
        return 0.0f;
    }

    std::atomic<bool> wanted { false };
    std::atomic<int> shownBeat { stopped };

    std::atomic_flag songLock = ATOMIC_FLAG_INIT;      // The audio thread only tries it
    Song pendingSong;
    bool songChanged = false;

    // Audio thread
    Song song;
    double rate = 44100.0, gridStart = 0.0, cursor = 0.0;
    bool active = false, countClicks = false;
    float gain = 0.0f, mixLeft = 0.0f, mixRight = 0.0f;
    std::uint32_t seed = 12345;
    std::array<Voice, 40> voices {};
};
