#pragma once

#include "MusicTheory.h"
#include <cctype>

// Reads a chord grid such as "Am F C G" and finds its key. No JUCE here, so it can be
// tested alone. Texts are UTF-8.
namespace Theory
{
    constexpr int beatsPerBar = 4;
    constexpr int maxBars = 64;

    struct Quality
    {
        const char* suffix;                 // As written after the root
        std::vector<std::string> aliases;
        Shape shape;                        // Its notes
        bool has(int semitones) const { return findDegree(shape, 0, semitones) >= 0; }
        bool isMinor() const { return has(3) && !has(4); }
        bool isDominant() const { return has(4) && has(10); }
    };

    inline const std::vector<Quality>& qualities()
    {
        const auto chord = [](std::vector<Degree> degrees) { return Shape { "", true, std::move(degrees), 0, "" }; };
        static const std::vector<Quality> all
        {
            { "",      { "maj", "M" },                         chord({ {0,1}, {4,3}, {7,5} }) },
            { "m",     { "min", "-" },                         chord({ {0,1}, {3,3}, {7,5} }) },
            { "7",     { "dom7" },                             chord({ {0,1}, {4,3}, {7,5}, {10,7} }) },
            { "maj7",  { "M7", "7M", "Maj7", "\xce\x94", "\xce\x94" "7" }, chord({ {0,1}, {4,3}, {7,5}, {11,7} }) },
            { "m7",    { "min7", "-7" },                       chord({ {0,1}, {3,3}, {7,5}, {10,7} }) },
            { "m7b5",  { "min7b5", "-7b5", "\xc3\xb8", "\xc3\xb8" "7" }, chord({ {0,1}, {3,3}, {6,5}, {10,7} }) },
            { "dim",   { "o", "\xc2\xb0" },                    chord({ {0,1}, {3,3}, {6,5} }) },
            { "dim7",  { "o7", "\xc2\xb0" "7" },               chord({ {0,1}, {3,3}, {6,5}, {9,7} }) },
            { "aug",   { "+", "5+" },                          chord({ {0,1}, {4,3}, {8,5} }) },
            { "sus2",  {},                                     chord({ {0,1}, {2,2}, {7,5} }) },
            { "sus4",  { "sus" },                              chord({ {0,1}, {5,4}, {7,5} }) },
            { "7sus4", { "7sus" },                             chord({ {0,1}, {5,4}, {7,5}, {10,7} }) },
            { "6",     {},                                     chord({ {0,1}, {4,3}, {7,5}, {9,6} }) },
            { "m6",    { "min6", "-6" },                       chord({ {0,1}, {3,3}, {7,5}, {9,6} }) },
            { "9",     {},                                     chord({ {0,1}, {4,3}, {7,5}, {10,7}, {14,9} }) },
            { "m9",    { "min9", "-9" },                       chord({ {0,1}, {3,3}, {7,5}, {10,7}, {14,9} }) },
            { "maj9",  { "M9", "Maj9" },                       chord({ {0,1}, {4,3}, {7,5}, {11,7}, {14,9} }) },
            { "add9",  {},                                     chord({ {0,1}, {4,3}, {7,5}, {14,9} }) },
            { "mMaj7", { "mM7", "m7M", "mmaj7" },              chord({ {0,1}, {3,3}, {7,5}, {11,7} }) },
            { "5",     {},                                     chord({ {0,1}, {7,5} }) },
        };
        return all;
    }

    inline int pitchOf(Note note) { return mod12(letterPitch[note.letter] + note.accidental); }

    struct Chord
    {
        Note root;
        int quality = 0;
        bool hasBass = false;
        Note bass;                          // C/E: the E
        int low = 0;                        // C5@8: the MIDI note at fret 8 of the low E string. 0 when not chosen

        const Quality& kind() const { return qualities()[(size_t) quality]; }
        int pitch() const { return pitchOf(root); }
        std::string name(Naming naming) const
        {
            return noteName(root, naming) + kind().suffix + (hasBass ? "/" + noteName(bass, naming) : std::string());
        }

        // With its position, as it is typed in a grid
        std::string typedName(Naming naming) const
        {
            return name(naming) + (low > 0 ? "@" + std::to_string(low - openMidi[0]) : std::string());
        }

        // The lowest place of the neck for this chord
        int lowestMidi() const { return openMidi[0] + mod12((hasBass ? pitchOf(bass) : pitch()) - openMidi[0]); }
        bool isPowerChord() const { return kind().shape.degrees.size() == 2; }
    };

    // A chord and the beats it lasts, counted from the start of the grid
    struct Span { Chord chord; int start = 0; int beats = 0; };

    struct Grid
    {
        std::vector<Span> spans;
        int bars = 0;
        std::string error;                  // Empty when the text was understood

        int spanAt(int beat) const
        {
            for (size_t i = 0; i < spans.size(); ++i)
                if (beat >= spans[i].start && beat < spans[i].start + spans[i].beats)
                    return (int) i;
            return -1;
        }
    };

    namespace Parsing
    {
        // Reads a note name at the start of the text and removes it.
        inline bool takeNote(std::string& text, Naming naming, Note& note)
        {
            static const std::vector<std::pair<std::string, int>> solfege
                { { "do", 0 }, { "r\xc3\xa9", 1 }, { "re", 1 }, { "mi", 2 }, { "fa", 3 }, { "sol", 4 }, { "la", 5 }, { "si", 6 } };

            size_t length = 0;
            if (naming == Naming::letters)
            {
                const auto at = std::string("CDEFGAB").find(text.empty() ? '?' : (char) std::toupper((unsigned char) text[0]));
                if (at == std::string::npos)
                    return false;
                note = { (int) at, 0 };
                length = 1;
            }
            else
            {
                for (const auto& [name, letter] : solfege)
                {
                    if (text.size() < name.size())
                        continue;
                    bool same = true;
                    for (size_t i = 0; i < name.size(); ++i)
                    {
                        const auto c = (unsigned char) text[i];
                        same = same && (char) (c < 128 ? std::tolower(c) : c) == name[i];
                    }
                    if (same)
                    {
                        note = { letter, 0 };
                        length = name.size();
                        break;
                    }
                }
                if (length == 0)
                    return false;
            }

            text.erase(0, length);
            if (!text.empty() && (text[0] == '#' || text[0] == 'b'))
            {
                note.accidental = text[0] == '#' ? 1 : -1;
                text.erase(0, 1);
            }
            return true;
        }

        inline bool parseChord(const std::string& text, Naming naming, Chord& chord)
        {
            std::string rest = text;
            Chord result;
            if (!takeNote(rest, naming, result.root))
                return false;

            const auto slash = rest.find('/');
            if (slash != std::string::npos)
            {
                std::string bass = rest.substr(slash + 1);
                rest.erase(slash);
                result.hasBass = true;
                if (!takeNote(bass, naming, result.bass) || !bass.empty())
                    return false;
            }

            const auto& all = qualities();
            for (size_t i = 0; i < all.size(); ++i)
                if (rest == all[i].suffix || std::find(all[i].aliases.begin(), all[i].aliases.end(), rest) != all[i].aliases.end())
                {
                    result.quality = (int) i;
                    chord = result;
                    return true;
                }
            return false;
        }

        inline void replaceAll(std::string& text, const std::string& from, const std::string& to)
        {
            for (size_t at = 0; (at = text.find(from, at)) != std::string::npos; at += to.size())
                text.replace(at, from.size(), to);
        }
    }

    // C D E and Do Re Mi are both understood. "Fadd9" is F, so letters are tried when Fa fails.
    // "E5@12" gives the fret of the lowest note, on the low E string or else on the A or D string.
    inline bool parseChord(const std::string& text, Chord& chord)
    {
        const auto at = text.find('@');
        const auto name = text.substr(0, at);
        if (!Parsing::parseChord(name, Naming::solfege, chord) && !Parsing::parseChord(name, Naming::letters, chord))
            return false;
        if (at == std::string::npos)
            return true;

        const auto digits = text.substr(at + 1);
        if (digits.empty() || digits.size() > 2 || digits.find_first_not_of("0123456789") != std::string::npos)
            return false;
        const int fret = std::stoi(digits);
        for (int string = 0; string < 3 && fret <= numFrets; ++string)
        {
            const int midi = midiAt(string, fret);
            if (mod12(midi - chord.lowestMidi()) == 0 && midi <= midiAt(0, numFrets))
            {
                chord.low = midi;
                return true;
            }
        }
        return false;
    }

    // "Am F C G": one bar each. With bar lines, "Am | F G | C", the chords of a bar share it.
    // "%" repeats the last chord.
    inline Grid parseGrid(std::string text)
    {
        using Parsing::replaceAll;
        replaceAll(text, "\xe2\x99\xaf", "#");
        replaceAll(text, "\xe2\x99\xad", "b");
        replaceAll(text, "|", " | ");
        for (auto& c : text)
            if (c == ',' || c == '\t' || c == '\n' || c == '\r')
                c = ' ';

        std::vector<std::vector<std::string>> bars(1);
        const bool hasLines = text.find('|') != std::string::npos;
        for (size_t at = 0; at < text.size();)
        {
            const size_t end = std::min(text.find(' ', at), text.size());
            const std::string token = text.substr(at, end - at);
            at = end + 1;
            if (token.empty() || token == "-")
                continue;
            if (token == "|")
                bars.emplace_back();
            else
            {
                if (!hasLines && !bars.back().empty())
                    bars.emplace_back();
                bars.back().push_back(token);
            }
        }

        Grid grid;
        for (const auto& bar : bars)
        {
            if (bar.empty())
                continue;
            if (bar.size() > (size_t) beatsPerBar)
            {
                grid.error = "At most 4 chords in one bar";
                return grid;
            }
            if (grid.bars == maxBars)
            {
                grid.error = "At most " + std::to_string(maxBars) + " bars";
                return grid;
            }

            static constexpr int lengths[4][4] = { { 4 }, { 2, 2 }, { 2, 1, 1 }, { 1, 1, 1, 1 } };
            int beat = grid.bars * beatsPerBar;
            for (size_t i = 0; i < bar.size(); ++i)
            {
                Chord chord;
                if (bar[i] == "%" && !grid.spans.empty())
                    chord = grid.spans.back().chord;
                else if (!parseChord(bar[i], chord))
                {
                    const auto at = bar[i].find('@');
                    grid.error = at != std::string::npos && parseChord(bar[i].substr(0, at), chord)
                               ? bar[i].substr(0, at) + " is not at that fret. Its lowest note is at fret "
                                     + std::to_string(chord.lowestMidi() - openMidi[0]) + " of the low E string"
                               : "Unknown chord: " + bar[i];
                    return grid;
                }
                const int beats = lengths[bar.size() - 1][i];
                grid.spans.push_back({ chord, beat, beats });
                beat += beats;
            }
            ++grid.bars;
        }
        if (grid.bars == 0)
            grid.error = "Type some chords, such as Am F C G";
        return grid;
    }

    // The text that gives this grid again
    inline std::string gridText(const Grid& grid, Naming naming)
    {
        const bool shared = (int) grid.spans.size() > grid.bars;    // Several chords in some bar
        std::string text;
        for (const auto& span : grid.spans)
        {
            if (!text.empty())
                text += shared && span.start % beatsPerBar == 0 ? " | " : " ";
            text += span.chord.typedName(naming);
        }
        return shared && grid.bars == 1 ? text + " |" : text;
    }

    //==============================================================================
    struct Key { Note root; bool minor = false; bool blues = false; int pitch() const { return pitchOf(root); } };

    inline const Shape& shapeNamed(const std::string& name)
    {
        for (const auto& shape : shapes())
            if (name == shape.name)
                return shape;
        return shapes().front();
    }

    inline const Shape& keyScale(const Key& key)
    {
        return shapeNamed(key.blues ? "Blues" : key.minor ? "Natural minor" : "Major");
    }

    inline const Shape& keyPentatonic(const Key& key)
    {
        return shapeNamed(key.blues || key.minor ? "Minor pentatonic" : "Major pentatonic");
    }

    // The V of a minor key is usually major, with a note from outside the scale.
    inline bool isMinorKeyDominant(const Chord& chord, int keyPitch)
    {
        const int distance = mod12(chord.pitch() - keyPitch);
        return (distance == 7 && chord.kind().has(4)) || (distance == 11 && chord.kind().has(3) && chord.kind().has(6));
    }

    inline Key makeKey(const Grid& grid, int pitch, bool minor)
    {
        Key key;
        key.minor = minor;
        key.root = chooseRoot(pitch, shapeNamed(minor ? "Natural minor" : "Major"));
        bool tonicSeven = false, fourthSeven = false;
        for (const auto& span : grid.spans)
        {
            if (span.chord.pitch() == mod12(pitch))
                key.root = span.chord.root;     // As the user wrote it
            if (span.chord.kind().isDominant())
            {
                tonicSeven = tonicSeven || span.chord.pitch() == mod12(pitch);
                fourthSeven = fourthSeven || span.chord.pitch() == mod12(pitch + 5);
            }
        }
        key.blues = !minor && tonicSeven && fourthSeven;
        return key;
    }

    // The key whose scale holds the chords best. The first, last and most used chords
    // decide between a major key and its relative minor.
    inline Key findKey(const Grid& grid)
    {
        double bestScore = -1.0;
        int bestPitch = 0;
        bool bestMinor = false;
        const double total = grid.bars * beatsPerBar;

        for (const bool minor : { false, true })
            for (int pitch = 0; pitch < 12; ++pitch)
            {
                const auto& scale = shapeNamed(minor ? "Natural minor" : "Major");
                const auto isTonic = [&](const Chord& chord)
                {
                    const bool noThird = !chord.kind().has(3) && !chord.kind().has(4);
                    return chord.pitch() == pitch && (noThird || chord.kind().isMinor() == minor);
                };

                double score = 0.0;
                for (const auto& span : grid.spans)
                {
                    const auto& degrees = span.chord.kind().shape.degrees;
                    int inside = 0;
                    for (const auto& degree : degrees)
                        inside += findDegree(scale, pitch, span.chord.pitch() + degree.semitones) >= 0 ? 1 : 0;
                    const bool fits = minor && isMinorKeyDominant(span.chord, pitch);
                    score += span.beats * (fits ? 1.0 : (double) inside / (double) degrees.size());
                    if (isTonic(span.chord))
                        score += 0.1 * span.beats;
                }
                if (!grid.spans.empty())
                {
                    score += isTonic(grid.spans.front().chord) ? 0.15 * total : 0.0;
                    score += isTonic(grid.spans.back().chord) ? 0.1 * total : 0.0;
                }
                if (score > bestScore + 1.0e-9)
                {
                    bestScore = score;
                    bestPitch = pitch;
                    bestMinor = minor;
                }
            }
        return makeKey(grid, bestPitch, bestMinor);
    }

    // i, VI, V7... Counted from the scale of the key: in A minor, F is VI.
    inline std::string romanNumeral(const Chord& chord, const Key& key)
    {
        static const char* const major[] = { "I", "bII", "II", "bIII", "III", "IV", "#IV", "V", "bVI", "VI", "bVII", "VII" };
        static const char* const minor[] = { "I", "bII", "II", "III", "#III", "IV", "#IV", "V", "VI", "#VI", "VII", "#VII" };
        std::string numeral = (key.minor ? minor : major)[mod12(chord.pitch() - key.pitch())];
        std::string suffix = chord.kind().suffix;
        if (chord.kind().isMinor())
        {
            for (auto& c : numeral)
                if (c != 'b' && c != '#')
                    c = (char) std::tolower((unsigned char) c);
            if (suffix[0] == 'm')
                suffix.erase(0, 1);
        }
        return numeral + suffix;
    }

    // What to play over a chord: its own notes, and the notes of the key around them.
    // strength: 0 not shown, 1 scale, 2 chord note, 3 root of the chord
    struct NeckNote { int strength = 0; Note note; std::string interval; };

    // scale may be null: the chord notes only
    inline std::array<NeckNote, 12> notesOver(const Chord& chord, const Key& key, const Shape* scale)
    {
        std::array<NeckNote, 12> result {};
        const auto& degrees = chord.kind().shape.degrees;
        for (const auto& degree : degrees)
            result[(size_t) mod12(chord.pitch() + degree.semitones)]
                = { degree.semitones == 0 ? 3 : 2, spell(chord.root, degree), degreeName(degree) };

        if (scale == nullptr)
            return result;
        for (const auto& degree : scale->degrees)
        {
            const Note note = spell(key.root, degree);
            auto& place = result[(size_t) pitchOf(note)];
            if (place.strength > 0)
                continue;
            // Over E7 in A minor, G# replaces G. In a five or six note scale the clash is
            // part of the style, so it stays.
            bool replaced = false;
            if (scale->degrees.size() == 7)
                for (const auto& chordDegree : degrees)
                    replaced = replaced || spell(chord.root, chordDegree).letter == note.letter;
            if (!replaced)
                place = { 1, note, intervalName(pitchOf(note) - chord.pitch()) };
        }
        return result;
    }
}
