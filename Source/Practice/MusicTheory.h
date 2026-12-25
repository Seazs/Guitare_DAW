#pragma once

#include <algorithm>
#include <array>
#include <cstdlib>
#include <string>
#include <vector>

// Notes, scales and the guitar neck. No JUCE here, so it can be tested alone.
// String 0 is the low E. Texts are UTF-8.
namespace Theory
{
    constexpr int numStrings = 6;
    constexpr int numFrets = 24;
    constexpr int openMidi[numStrings] = { 40, 45, 50, 55, 59, 64 }; // Standard tuning
    constexpr int letterPitch[7] = { 0, 2, 4, 5, 7, 9, 11 };         // C D E F G A B

    inline int mod12(int value) { return ((value % 12) + 12) % 12; }
    inline int midiAt(int string, int fret) { return openMidi[string] + fret; }
    inline bool isNatural(int pitch)
    {
        return std::find(std::begin(letterPitch), std::end(letterPitch), mod12(pitch)) != std::end(letterPitch);
    }

    enum class Naming { letters, solfege };

    // A written note: Bb is letter B with accidental -1
    struct Note { int letter = 0; int accidental = 0; };

    inline std::string noteName(Note note, Naming naming)
    {
        static const char* const names[2][7] = { { "C", "D", "E", "F", "G", "A", "B" },
                                                 { "Do", "R\xc3\xa9", "Mi", "Fa", "Sol", "La", "Si" } };
        return names[naming == Naming::solfege ? 1 : 0][note.letter]
             + std::string((size_t) std::abs(note.accidental), note.accidental < 0 ? 'b' : '#');
    }

    // Both names of a black key: "C# / Db"
    inline std::string pitchName(int pitch, Naming naming)
    {
        pitch = mod12(pitch);
        for (int i = 0; i < 7; ++i)
            if (letterPitch[i] == pitch)
                return noteName({ i, 0 }, naming);
        for (int i = 0; i < 7; ++i)
            if (letterPitch[i] + 1 == pitch)
                return noteName({ i, 1 }, naming) + " / " + noteName({ i + 1, -1 }, naming);
        return {};
    }

    struct Degree { int semitones; int number; };

    inline std::string degreeName(Degree degree)
    {
        const int accidental = degree.semitones - letterPitch[(degree.number - 1) % 7] - 12 * ((degree.number - 1) / 7);
        return std::string((size_t) std::abs(accidental), accidental < 0 ? 'b' : '#') + std::to_string(degree.number);
    }

    // Name of any distance above the root, inside a scale or not
    inline std::string intervalName(int semitones)
    {
        static const char* const names[] = { "1", "b2", "2", "b3", "3", "4", "b5", "5", "b6", "6", "b7", "7" };
        return names[mod12(semitones)];
    }

    // parentMajor: semitones from the root up to the major scale with the same notes;
    // that scale gives the five hand positions.
    struct Shape
    {
        const char* name;
        bool isChord;
        std::vector<Degree> degrees;
        int parentMajor;
        const char* hint;
    };

    inline const std::vector<Shape>& shapes()
    {
        static const std::vector<Shape> all
        {
            { "Minor pentatonic", false, { {0,1}, {3,3}, {5,4}, {7,5}, {10,7} }, 3,
              "The first scale for improvising in rock and blues. It fits minor chords and the blues." },
            { "Major pentatonic", false, { {0,1}, {2,2}, {4,3}, {7,5}, {9,6} }, 0,
              "A bright, open sound for country, pop and rock in a major key." },
            { "Blues", false, { {0,1}, {3,3}, {5,4}, {6,5}, {7,5}, {10,7} }, 3,
              "The minor pentatonic with the b5, the blue note. Pass through it rather than stopping on it." },
            { "Major", false, { {0,1}, {2,2}, {4,3}, {5,4}, {7,5}, {9,6}, {11,7} }, 0,
              "The reference scale: every interval and chord is named by comparing with it." },
            { "Natural minor", false, { {0,1}, {2,2}, {3,3}, {5,4}, {7,5}, {8,6}, {10,7} }, 3,
              "The usual minor key. It has the same notes as the major scale three frets higher." },
            { "Harmonic minor", false, { {0,1}, {2,2}, {3,3}, {5,4}, {7,5}, {8,6}, {11,7} }, 3,
              "Natural minor with a raised 7. Use it over the V7 chord of a minor key." },
            { "Dorian", false, { {0,1}, {2,2}, {3,3}, {5,4}, {7,5}, {9,6}, {10,7} }, 10,
              "Minor with a natural 6. It works well over a minor 7 chord in funk, jazz and rock." },
            { "Phrygian", false, { {0,1}, {1,2}, {3,3}, {5,4}, {7,5}, {8,6}, {10,7} }, 8,
              "Minor with a b2. A Spanish or metal colour." },
            { "Lydian", false, { {0,1}, {2,2}, {4,3}, {6,4}, {7,5}, {9,6}, {11,7} }, 7,
              "Major with a #4. A floating, dreamy sound over a major 7 chord." },
            { "Mixolydian", false, { {0,1}, {2,2}, {4,3}, {5,4}, {7,5}, {9,6}, {10,7} }, 5,
              "Major with a b7. The scale of the dominant 7 chord." },

            { "Major chord", true, { {0,1}, {4,3}, {7,5} }, 0,
              "Root, major 3 and 5. The 3 makes the chord major." },
            { "Minor chord", true, { {0,1}, {3,3}, {7,5} }, 3,
              "Root, minor 3 and 5. Only the 3 differs from the major chord, one fret lower." },
            { "7 chord", true, { {0,1}, {4,3}, {7,5}, {10,7} }, 5,
              "A major chord with a b7. It pulls towards the chord a fourth higher." },
            { "Major 7 chord", true, { {0,1}, {4,3}, {7,5}, {11,7} }, 0,
              "A major chord with a natural 7. Soft and stable." },
            { "Minor 7 chord", true, { {0,1}, {3,3}, {7,5}, {10,7} }, 3,
              "A minor chord with a b7. Rounder than the plain minor chord." },
            { "Half-diminished chord", true, { {0,1}, {3,3}, {6,5}, {10,7} }, 1,
              "Also written m7b5. The II chord of a minor key." },
            { "Diminished chord", true, { {0,1}, {3,3}, {6,5} }, 1,
              "Two minor thirds. Tense; it is the VII chord of a major key." },
        };
        return all;
    }

    inline Note spell(Note root, Degree degree)
    {
        const int letter = (root.letter + degree.number - 1) % 7;
        const int pitch = letterPitch[root.letter] + root.accidental + degree.semitones;
        return { letter, mod12(pitch - letterPitch[letter] + 6) - 6 };
    }

    // Picks C# or Db, whichever writes the scale with the fewest accidentals.
    inline Note chooseRoot(int pitch, const Shape& shape)
    {
        Note best;
        int bestCost = 1000;
        for (int accidental : { 0, 1, -1 })
            for (int letter = 0; letter < 7; ++letter)
            {
                if (mod12(letterPitch[letter] + accidental) != mod12(pitch) || (accidental != 0 && isNatural(pitch)))
                    continue;
                int cost = 0;
                for (const auto& degree : shape.degrees)
                {
                    const int marks = std::abs(spell({ letter, accidental }, degree).accidental);
                    cost += marks > 1 ? marks * 4 : marks;
                }
                if (cost < bestCost)
                {
                    bestCost = cost;
                    best = { letter, accidental };
                }
            }
        return best;
    }

    // Index of the degree with this pitch, or -1
    inline int findDegree(const Shape& shape, int rootPitch, int pitch)
    {
        for (size_t i = 0; i < shape.degrees.size(); ++i)
            if (mod12(rootPitch + shape.degrees[i].semitones) == mod12(pitch))
                return (int) i;
        return -1;
    }

    // One of the five CAGED hand positions, named after the open chord it is built around
    struct Position
    {
        char letter;
        int firstFret, lastFret;
        // The same hand position is found again 12 frets higher.
        bool contains(int fret) const
        {
            return (fret >= firstFret && fret <= lastFret) || (fret >= firstFret + 12 && fret <= lastFret + 12);
        }
    };

    inline std::array<Position, 5> positions(int rootPitch, const Shape& shape)
    {
        struct Window { int first, last; };
        // From the root on the low E string, for the shapes E D C A G
        constexpr Window major[5] = { { -1, 2 }, { 1, 5 }, { 4, 7 }, { 6, 10 }, { 8, 12 } };
        constexpr char letters[5] = { 'E', 'D', 'C', 'A', 'G' };

        const int parentFret = mod12(rootPitch + shape.parentMajor - openMidi[0]);
        const int rootFret = mod12(rootPitch - openMidi[0]);

        // The windows come from the parent scale; their letters from the root itself.
        int bestShift = 0, bestCost = 1000;
        for (int shift = 0; shift < 5; ++shift)
        {
            int cost = 0;
            for (int i = 0; i < 5; ++i)
            {
                const int distance = mod12(parentFret + major[i].first - rootFret - major[(i + shift) % 5].first);
                cost += std::min(distance, 12 - distance);
            }
            if (cost < bestCost)
            {
                bestCost = cost;
                bestShift = shift;
            }
        }

        std::array<Position, 5> result {};
        for (int i = 0; i < 5; ++i)
        {
            const int first = mod12(parentFret + major[i].first);
            result[(size_t) i] = { letters[(i + bestShift) % 5], first, first + major[i].last - major[i].first };
        }
        std::sort(result.begin(), result.end(), [](const Position& a, const Position& b) { return a.firstFret < b.firstFret; });
        return result;
    }
}
