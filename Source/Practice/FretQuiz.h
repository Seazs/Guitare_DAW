#pragma once

#include "MusicTheory.h"
#include <random>

// Chooses the questions of the fretboard quiz and remembers how well each fret is known.
// No JUCE here, so it can be tested alone.
class FretQuiz
{
public:
    static constexpr int frets = 12;   // 0 to 11: each note once per string

    struct Question { int string = 0; int fret = 0; int midi() const { return Theory::midiAt(string, fret); } };

    struct Cell
    {
        float mastery = 0.0f;   // 0 to 1
        int asked = 0;
        int missed = 0;
    };

    // Finding a note and naming one are learnt apart, so each has its own results.
    enum Direction { findNote, nameNote };
    using Cells = std::array<std::array<Cell, frets>, Theory::numStrings>;
    std::array<Cells, 2> results {};
    Direction direction = findNote;
    Cells& cells() { return results[(size_t) direction]; }
    const Cells& cells() const { return results[(size_t) direction]; }

    std::array<bool, Theory::numStrings> stringsUsed { true, true, true, true, true, true };
    bool naturalsOnly = true;

    // Weak and new frets come up more often. Never the same pitch twice in a row:
    // the first note would still be ringing.
    Question next(int previousMidi)
    {
        std::vector<Question> candidates;
        std::vector<double> weights;
        for (int s = 0; s < Theory::numStrings; ++s)
            for (int f = 0; f < frets; ++f)
            {
                const Question q { s, f };
                if (!stringsUsed[(size_t) s] || (naturalsOnly && !Theory::isNatural(q.midi())) || q.midi() == previousMidi)
                    continue;
                const auto& cell = cells()[(size_t) s][(size_t) f];
                const double weakness = cell.asked == 0 ? 0.6 : 1.0 - cell.mastery;
                candidates.push_back(q);
                weights.push_back(0.1 + weakness * weakness);
            }
        if (candidates.empty())
            return {};
        std::discrete_distribution<size_t> pick(weights.begin(), weights.end());
        return candidates[pick(random)];
    }

    // The guitar only tells the pitch, so the string cannot be checked. An open string
    // may also be answered at fret 12.
    static bool accepts(const Question& q, int midi) { return midi == q.midi() || (q.fret == 0 && midi == q.midi() + 12); }

    void record(const Question& q, bool correctFirstTime, double seconds)
    {
        auto& cell = cells()[(size_t) q.string][(size_t) q.fret];
        ++cell.asked;
        if (correctFirstTime)
        {
            // Full marks under 2 seconds, falling to 0.3 for a slow answer
            const float quality = (float) std::clamp(1.0 - (seconds - 2.0) / 8.0, 0.3, 1.0);
            cell.mastery += 0.4f * (quality - cell.mastery);
        }
        else
        {
            ++cell.missed;
            cell.mastery *= 0.4f;
        }
    }

private:
    std::mt19937 random { std::random_device {}() };
};
