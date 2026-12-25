#pragma once

#include "ChordGrid.h"
#include <cmath>
#include <complex>
#include <functional>
#include <optional>

// Hears the notes of a strummed chord and names it. No JUCE here, so it can be tested alone.
namespace Theory
{
    // Every name for these notes, the most likely first. The lowest note is the bass.
    inline std::vector<Chord> nameChord(const std::vector<int>& midis)
    {
        std::array<bool, 12> played {};
        int bass = 1000, count = 0;
        for (int midi : midis)
        {
            bass = std::min(bass, midi);
            count += played[(size_t) mod12(midi)] ? 0 : 1;
            played[(size_t) mod12(midi)] = true;
        }
        if (count < 2)
            return {};

        std::vector<std::pair<double, Chord>> found;
        for (int root = 0; root < 12; ++root)
            for (size_t q = 0; q < qualities().size(); ++q)
            {
                const auto& kind = qualities()[q];
                int present = 0;
                bool possible = played[(size_t) root], noFifth = false;
                for (const auto& degree : kind.shape.degrees)
                {
                    if (played[(size_t) mod12(root + degree.semitones)])
                        ++present;
                    else if (degree.semitones == 7 && (kind.has(3) || kind.has(4)))
                        noFifth = true;         // Often left out. The 3 still tells the chord.
                    else
                        possible = false;
                }
                if (!possible || present != count)
                    continue;

                Chord chord;
                chord.root = chooseRoot(root, kind.shape);
                chord.quality = (int) q;
                chord.hasBass = mod12(bass) != root;
                if (chord.hasBass)
                    for (const auto& degree : kind.shape.degrees)
                        if (mod12(root + degree.semitones) == mod12(bass))
                            chord.bass = spell(chord.root, degree);
                found.push_back({ (chord.hasBass ? 2.0 : 0.0) + (noFifth ? 2.5 : 0.0) + 0.01 * (double) q, chord });
            }

        std::stable_sort(found.begin(), found.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
        std::vector<Chord> names;
        for (const auto& [cost, chord] : found)
            names.push_back(chord);
        return names;
    }

    struct HeardNote { int midi = 0; double strength = 0.0; };

    // Leaves out the faintest notes, such as a string touched by accident, when they alone
    // prevent the chord from having a name.
    inline std::vector<Chord> nameHeard(std::vector<HeardNote>& notes)
    {
        const auto weaker = [](const HeardNote& a, const HeardNote& b) { return a.strength < b.strength; };
        auto kept = notes;
        while (!kept.empty())
        {
            std::vector<int> midis;
            for (const auto& note : kept)
                midis.push_back(note.midi);
            auto names = nameChord(midis);
            if (!names.empty())
            {
                notes = kept;
                return names;
            }
            const auto weakest = std::min_element(kept.begin(), kept.end(), weaker);
            if (weakest->strength > 0.3 * std::max_element(kept.begin(), kept.end(), weaker)->strength)
                break;
            kept.erase(weakest);
        }
        return {};
    }

    struct Place { int string, fret; };

    // Where the hand can be: every place of the lowest note from which the other notes are
    // in reach. The sound alone cannot tell these places apart.
    inline std::vector<Place> bassPlaces(const std::vector<HeardNote>& notes)
    {
        // Notes and strings both go up. Open strings do not use a finger.
        const std::function<bool(size_t, int, int, int)> reaches = [&](size_t next, int string, int low, int high)
        {
            if (next == notes.size())
                return true;
            for (int s = string; s < numStrings; ++s)
            {
                const int fret = notes[next].midi - openMidi[s];
                if (fret < 0 || fret > numFrets)
                    continue;
                const int newLow = fret == 0 ? low : std::min(low, fret), newHigh = std::max(high, fret);
                if (newHigh - newLow <= 3 || newHigh == 0)
                    if (reaches(next + 1, s + 1, newLow, newHigh))
                        return true;
            }
            return false;
        };

        std::vector<Place> places;
        for (int s = 0; !notes.empty() && s < numStrings; ++s)
        {
            const int fret = notes.front().midi - openMidi[s];
            if (fret >= 0 && fret <= numFrets && reaches(1, s + 1, fret == 0 ? 1000 : fret, fret))
                places.push_back({ s, fret });
        }
        return places;
    }

    inline bool sameChord(const Chord& a, const Chord& b)
    {
        return a.pitch() == b.pitch() && a.quality == b.quality && a.hasBass == b.hasBass
            && a.low == b.low && (!a.hasBass || pitchOf(a.bass) == pitchOf(b.bass));
    }
}

// Finds the notes that ring together. After each pick stroke it starts again, so that two
// chords are never mixed: a chord must ring for about 0.4 s. One thread only.
class ChordDetector
{
public:
    void setSampleRate(double newRate)
    {
        if (newRate == inputRate || newRate <= 0.0)
            return;
        inputRate = newRate;
        step = std::max(1, (int) (inputRate / 22050.0));
        rate = inputRate / step;
        blockSize = (int) (rate * 0.02);
        reset();
    }

    void reset()
    {
        history.assign(size, 0.0f);
        filled = summed = blockCount = 0;
        sum = blockEnergy = 0.0f;
        levels.fill(0.0f);
        level = 0.0f;
    }

    void push(const float* samples, int count)
    {
        for (int i = 0; i < count; ++i)
        {
            sum += samples[i];
            if (++summed < step)
                continue;
            const float value = sum / (float) step;
            sum = 0.0f;
            summed = 0;

            history[(size_t) writeAt] = value;
            writeAt = (writeAt + 1) % size;
            filled = std::min(filled + 1, size);
            blockEnergy += value * value;
            if (++blockCount == blockSize)
                endBlock();
        }
    }

    float getLevel() const { return level; }
    int getStrokes() const { return strokes; }      // Pick strokes heard so far

    // The notes, lowest first. Nothing until the chord has rung long enough.
    std::optional<std::vector<Theory::HeardNote>> detect()
    {
        if (inputRate <= 0.0 || filled < size || level < gate)
            return std::nullopt;

        const double pi = std::acos(-1.0);
        std::vector<std::complex<double>> data((size_t) size);
        for (int i = 0; i < size; ++i)
            data[(size_t) i] = history[(size_t) ((writeAt + i) % size)] * (0.5 - 0.5 * std::cos(2.0 * pi * i / size));
        transform(data);

        std::vector<double> spectrum((size_t) size / 2);
        for (size_t i = 0; i < spectrum.size(); ++i)
            spectrum[i] = std::abs(data[i]);

        struct Peak { double frequency, height; };
        std::vector<Peak> peaks;
        double highest = 0.0;
        const int last = std::min(size / 2 - 2, (int) (4000.0 * size / rate));
        for (int i = (int) (58.0 * size / rate); i <= last; ++i)
        {
            const double before = spectrum[(size_t) i - 1], here = spectrum[(size_t) i], after = spectrum[(size_t) i + 1];
            if (here <= before || here < after || here <= 0.0)
                continue;
            const double a = std::log(before + 1.0e-12), b = std::log(here), c = std::log(after + 1.0e-12);
            const double offset = std::clamp(0.5 * (a - c) / (a - 2.0 * b + c - 1.0e-12), -0.5, 0.5);
            peaks.push_back({ (i + offset) * rate / size, here });
            highest = std::max(highest, here);
        }

        // From the lowest up: a peak is a new note unless it is a harmonic of a lower one.
        std::vector<Peak> notes;
        for (const auto& peak : peaks)
        {
            if (peak.frequency > 1100.0)
                break;
            if (peak.height < 0.08 * highest)
                continue;
            const bool harmonic = std::any_of(notes.begin(), notes.end(), [&](const Peak& note)
            {
                const double ratio = std::round(peak.frequency / note.frequency);
                return ratio >= 2.0 && std::abs(12.0 * std::log2(peak.frequency / (note.frequency * ratio))) < 0.4;
            });
            if (!harmonic)
                notes.push_back(peak);
        }

        std::vector<Theory::HeardNote> result;
        for (const auto& note : notes)
        {
            const int midi = (int) std::lround(69.0 + 12.0 * std::log2(note.frequency / 440.0));
            if (result.empty() || result.back().midi != midi)
                result.push_back({ midi, note.height });
        }
        return result;
    }

private:
    static constexpr int size = 8192;
    static constexpr float gate = 0.004f;

    void endBlock()
    {
        level = std::sqrt(blockEnergy / (float) blockSize);
        // Compared with 60 ms before: the pick stroke, not two strings beating together
        if (level > gate && level > 1.6f * levels[0])
        {
            filled = 0;
            ++strokes;
        }
        std::rotate(levels.begin(), levels.begin() + 1, levels.end());
        levels.back() = level;
        blockEnergy = 0.0f;
        blockCount = 0;
    }

    static void transform(std::vector<std::complex<double>>& data)
    {
        const size_t n = data.size();
        for (size_t i = 1, j = 0; i < n; ++i)
        {
            size_t bit = n >> 1;
            for (; j & bit; bit >>= 1)
                j ^= bit;
            j ^= bit;
            if (i < j)
                std::swap(data[i], data[j]);
        }
        for (size_t length = 2; length <= n; length <<= 1)
        {
            const auto turn = std::polar(1.0, -2.0 * std::acos(-1.0) / (double) length);
            for (size_t i = 0; i < n; i += length)
            {
                std::complex<double> w = 1.0;
                for (size_t k = 0; k < length / 2; ++k, w *= turn)
                {
                    const auto even = data[i + k], odd = data[i + k + length / 2] * w;
                    data[i + k] = even + odd;
                    data[i + k + length / 2] = even - odd;
                }
            }
        }
    }

    double inputRate = 0.0, rate = 0.0;
    int step = 1, blockSize = 1, writeAt = 0, filled = 0, summed = 0, blockCount = 0, strokes = 0;
    float sum = 0.0f, blockEnergy = 0.0f, level = 0.0f;
    std::array<float, 3> levels {};
    std::vector<float> history;
};
