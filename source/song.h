#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include "learned_style.h"

namespace song
{
    inline constexpr int majorScale[7] = { 0, 2, 4, 5, 7, 9, 11 };
    inline constexpr int minorScale[7] = { 0, 2, 3, 5, 7, 8, 10 };

    inline constexpr float majorProfile[12] = { 6.35f, 2.23f, 3.48f, 2.33f, 4.38f, 4.09f, 2.52f, 5.19f, 2.39f, 3.66f, 2.29f, 2.88f };
    inline constexpr float minorProfile[12] = { 6.33f, 2.68f, 3.52f, 5.38f, 2.60f, 3.53f, 2.54f, 4.75f, 3.98f, 2.69f, 3.34f, 3.17f };

    inline int detectKey(const std::array<float, 12>& weights)
    {
        float mean = 0.0f;
        for (float w : weights)
            mean += w / 12.0f;
        if (mean <= 0.0f)
            return 0;
        int best = 0;
        float bestScore = -2.0f;
        for (int key = 0; key < 24; ++key)
        {
            const float* profile = key < 12 ? majorProfile : minorProfile;
            float pm = 0.0f;
            for (int i = 0; i < 12; ++i)
                pm += profile[i] / 12.0f;
            float num = 0.0f, a = 0.0f, b = 0.0f;
            for (int i = 0; i < 12; ++i)
            {
                const float x = weights[(size_t) ((i + key) % 12)] - mean, y = profile[i] - pm;
                num += x * y, a += x * x, b += y * y;
            }
            const float score = num / std::sqrt(a * b + 1.0e-9f);
            if (score > bestScore)
                bestScore = score, best = key;
        }
        return best;
    }

    enum Feel { calm, synth, cinematic, lofi, numFeels };

    enum Kind { intro, verse, chorus, bridge, breakdown, outro, numKinds };
    inline constexpr const char* kindNames[numKinds + 1] = { "INTRO", "VERSE", "CHORUS", "BRIDGE", "BREAK", "OUTRO", "END" };
    struct KindStyle { bool arp, bass, pad, bells; float melody; };
    inline constexpr KindStyle kindStyles[numKinds] = {
        { true,  false, true, false, 0.35f },
        { true,  true,  true, false, 0.5f },
        { true,  true,  true, true,  1.0f },
        { false, true,  true, true,  0.7f },
        { false, false, true, true,  0.6f },
        { true,  false, true, false, 0.25f },
    };

    inline constexpr int numProgressions = 8;
    inline constexpr int progressions[2][numProgressions][4] = {
        { { 0, 5, 3, 4 }, { 3, 0, 4, 5 }, { 5, 3, 0, 4 }, { 0, 2, 3, 3 }, { 1, 4, 0, 5 }, { 3, 4, 2, 5 }, { 0, 3, 0, 4 }, { 3, 3, 0, 0 } },
        { { 0, 5, 2, 6 }, { 5, 6, 0, 4 }, { 3, 0, 6, 5 }, { 0, 3, 5, 4 }, { 0, 6, 5, 6 }, { 5, 3, 0, 4 }, { 0, 0, 5, 5 }, { 0, 5, 3, 6 } },
    };
    inline constexpr int arpPatterns[4][8] = { { 0, 2, 1, 3, 2, 4, 3, 1 }, { 0, 1, 2, 3, 4, 3, 2, 1 },
                                               { 0, 2, 4, 2, 1, 3, 5, 3 }, { 0, 3, 1, 4, 2, 5, 3, 6 } };

    inline unsigned hash(unsigned a, unsigned b)
    {
        unsigned h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u + (a << 6) + (a >> 2));
        h ^= h >> 16, h *= 0x85EBCA6Bu, h ^= h >> 13, h *= 0xC2B2AE35u, h ^= h >> 16;
        return h;
    }
    struct Rng
    {
        unsigned s;
        unsigned next() { s ^= s << 13, s ^= s >> 17, s ^= s << 5; return s; }
        int below(int n) { return (int) (next() % (unsigned) n); }
        float unit() { return (float) (next() >> 8) / 16777216.0f; }
    };

    inline int floorDiv(int a, int b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }
    inline int mod(int a, int b) { return ((a % b) + b) % b; }

    struct Tune { int numNotes = 0; int onset[8] {}, length[8] {}, a[8] {}, b[8] {}; };

    struct Part { int kind, startBar, bars, progression, arpPattern, transpose; float melody; bool motif; int redstone, redstoneFrom, redstoneBars;
                  float energy = 1.0f; };
    struct Plan
    {
        std::array<Part, 96> parts {};
        int numParts = 0, totalBars = 0;
        unsigned seed = 0;
        double bpm = 120.0, stepBeats = 0.5;
        int key = 0, feel = calm, motif[8] {}, motifLen = 0;
        int progs[4][4] {};
        int disc = -1;
        int arpStyle = calm;
        int bassStyle = 0;
        int voicing = 0;
        int octave = 0;
        float busy = 1.0f;
        float legato = 1.0f;
        Tune tune;
        double seconds() const { return totalBars * 8 * stepBeats * 60.0 / bpm; }
    };

    inline int degreeNote(int key, int degree, int base)
    {
        const int* scale = key >= 12 ? minorScale : majorScale;
        return base + key % 12 + scale[mod(degree, 7)] + 12 * floorDiv(degree, 7);
    }

    inline bool learnedChords(bool minor)
    {
        float total = 0.0f;
        for (const auto& row : learned::chordMoves[minor])
            for (float v : row)
                total += v;
        return total > 0.0f;
    }

    inline float onsetChance(int eighth, float builtIn)
    {
        float any = 0.0f;
        for (float v : learned::onsets)
            any += v;
        return any > 0.0f ? 0.7f * learned::onsets[eighth] + 0.3f * builtIn : builtIn;
    }

    inline int melodyMove(Rng& rng)
    {
        float total = 0.0f;
        for (float v : learned::melodySteps)
            total += v;
        if (total > 0.0f && rng.below(2) == 0)
        {
            float r = rng.unit() * total;
            for (int i = 0; i < 15; ++i)
                if ((r -= learned::melodySteps[i]) <= 0.0f)
                    return i - 7;
            return 0;
        }
        const float r = rng.unit();
        const int move = r < 0.6f ? 1 : r < 0.85f ? 2 : r < 0.95f ? 0 : 4;
        return rng.below(2) ? move : -move;
    }

    inline void learnedProgression(int* out, bool minor, int first, Rng& rng)
    {
        out[0] = first;
        for (int i = 1; i < 4; ++i)
        {
            float row[7] {}, total = 0.0f;
            for (int d = 0; d < 7; ++d)
            {
                row[d] = std::pow(learned::chordMoves[minor][out[i - 1]][d], 0.6f);
                total += d == out[i - 1] ? 0.0f : row[d];
            }
            int next = (out[i - 1] + 3) % 7;
            if (total > 0.0f)
            {
                float r = rng.unit() * total;
                for (int d = 0; d < 7; ++d)
                    if (d != out[i - 1] && (r -= row[d]) <= 0.0f)
                    {
                        next = d;
                        break;
                    }
            }
            out[i] = next;
        }
    }

    inline void composeTune(Plan& plan, Rng& rng)
    {
        auto& t = plan.tune;
        const float onBeat = plan.feel == synth ? 0.6f : 0.5f;
        const float half = (plan.feel == lofi ? 0.4f : 0.28f) * plan.busy, off = (plan.feel == lofi ? 0.22f : 0.1f) * plan.busy;
        t.numNotes = 0;
        for (int p = 0; p < 14 && t.numNotes < 8; ++p)
            if (p == 0 || rng.unit() < onsetChance(p % 8, p % 4 == 0 ? onBeat : p % 2 == 0 ? half : off))
                t.onset[t.numNotes++] = p;
        if (t.numNotes < 3)
            t.onset[1] = 4, t.onset[2] = 8, t.numNotes = 3;
        for (int i = 0; i < t.numNotes; ++i)
            t.length[i] = std::min(6, (i + 1 < t.numNotes ? t.onset[i + 1] : 15) - t.onset[i]);

        auto walk = [&](int* out, int start)
        {
            int d = start;
            for (int i = 0; i < t.numNotes; ++i)
            {
                out[i] = d;
                d = std::clamp(d + melodyMove(rng), -2, 9);
            }
        };
        if (plan.motifLen > 0)
        {
            const int tonic = 60 + plan.key % 12;
            const int* scale = plan.key >= 12 ? minorScale : majorScale;
            for (int i = 0; i < t.numNotes; ++i)
            {
                const int n = plan.motif[i % plan.motifLen];
                const int octave = floorDiv(n - tonic, 12), pc = mod(n - tonic, 12);
                int best = 0;
                for (int s = 1; s < 7; ++s)
                    if (std::abs(scale[s] - pc) < std::abs(scale[best] - pc))
                        best = s;
                t.a[i] = std::clamp(best + 7 * octave, -2, 9);
            }
            for (int i = 0; i < t.numNotes; ++i)
                t.b[i] = std::clamp(2 * t.a[0] - t.a[i] + 2, -2, 9);
        }
        else
        {
            walk(t.a, rng.below(2) ? 2 : 4);
            walk(t.b, t.a[t.numNotes - 1]);
        }
    }

    inline Plan compose(unsigned seed, double bpm, int key, int feel = calm, const int* motif = nullptr, int motifLen = 0)
    {
        Plan plan;
        plan.seed = seed;
        plan.bpm = bpm;
        plan.stepBeats = bpm > 110.0 ? 1.0 : 0.5;
        plan.key = key;
        plan.feel = std::clamp(feel, 0, numFeels - 1);
        plan.motifLen = std::clamp(motifLen, 0, 8);
        for (int i = 0; i < plan.motifLen; ++i)
            plan.motif[i] = motif[i];
        Rng rng { hash(seed, 0x51EDu) | 1u };
        plan.arpStyle = rng.below(3) == 0 ? rng.below(numFeels) : plan.feel;
        plan.bassStyle = rng.below(3);
        plan.voicing = rng.below(3);
        plan.octave = rng.below(4) == 0 ? 12 : rng.below(5) == 0 ? -12 : 0;
        plan.busy = 0.6f + 0.8f * rng.unit();
        plan.legato = rng.below(3) == 0 ? 0.5f : 1.0f;
        composeTune(plan, rng);

        const double barSeconds = 8.0 * plan.stepBeats * 60.0 / bpm;
        const int minBars = (int) std::ceil(120.0 / barSeconds) + 8;
        const int target = std::max({ 24, minBars, (int) ((120 + rng.below(181)) / barSeconds) });
        const bool minor = key >= 12;
        if (learnedChords(minor))
        {
            learnedProgression(plan.progs[0], minor, 0, rng);
            learnedProgression(plan.progs[1], minor, rng.below(2) ? 0 : plan.progs[0][1], rng);
            learnedProgression(plan.progs[2], minor, minor ? 5 : 3, rng);
            learnedProgression(plan.progs[3], minor, 0, rng);
        }
        else
        {
            const int verse = rng.below(numProgressions);
            const int picks[4] = { verse, (verse + 1 + rng.below(numProgressions - 1)) % numProgressions, 0, rng.below(numProgressions) };
            for (int p = 0; p < 4; ++p)
            {
                const int which = p == 2 ? (picks[1] + 1 + rng.below(numProgressions - 1)) % numProgressions : picks[p];
                for (int b = 0; b < 4; ++b)
                    plan.progs[p][b] = progressions[minor][which][b];
            }
        }
        constexpr int verseProg = 0, chorusProg = 1, bridgeProg = 2;
        auto add = [&](int kind, int bars, int progression, int transpose = 0)
        {
            if (plan.numParts >= (int) plan.parts.size())
                return;
            const float melody = std::clamp(kindStyles[kind].melody + (rng.unit() - 0.5f) * 0.2f, 0.0f, 1.0f);
            plan.parts[(size_t) plan.numParts++] = { kind, plan.totalBars, bars, progression, rng.below(4), transpose, melody, kind == chorus, -1, 0, 0 };
            plan.totalBars += bars;
        };
        add(intro, rng.below(3) == 0 ? 4 : 8, verseProg);
        int choruses = 0;
        bool chorusNext = false;
        while (plan.totalBars + 8 + 12 <= target)
        {
            if (chorusNext)
            {
                add(chorus, 8, chorusProg);
                if (++choruses >= 2 && plan.totalBars + 8 + 12 <= target && rng.below(2) == 0)
                    add(rng.below(2) ? bridge : breakdown, rng.below(2) ? 8 : 4, bridgeProg);
            }
            else
                add(verse, plan.totalBars + 16 + 12 <= target && rng.below(3) == 0 ? 16 : 8,
                    rng.below(4) == 0 ? 3 : verseProg);
            chorusNext = ! chorusNext;
        }
        add(chorus, 8, chorusProg, rng.below(3) == 0 ? 2 : 0);
        add(outro, 4, verseProg);

        const int peak = plan.numParts - 2;
        for (int i = 0; i < plan.numParts; ++i)
        {
            auto& part = plan.parts[(size_t) i];
            const float rise = 0.3f + 0.7f * std::pow((float) part.startBar / (float) std::max(1, plan.parts[(size_t) peak].startBar), 1.5f);
            const float shape = part.kind == verse ? 0.75f : part.kind == breakdown ? 0.5f : part.kind == bridge ? 0.85f : 1.0f;
            part.energy = part.kind == intro ? 0.1f : part.kind == outro ? 0.35f : i == peak ? 1.0f : std::min(0.95f, rise * shape);
        }

        const float r = rng.unit();
        int uses = plan.feel == synth ? (r < 0.25f ? 0 : r < 0.7f ? 1 : 2) : (r < 0.45f ? 0 : r < 0.85f ? 1 : 2);
        for (int tries = 0; uses > 0 && tries < 32; ++tries)
        {
            const int i = 1 + rng.below(plan.numParts - 2);
            auto& part = plan.parts[(size_t) i];
            const bool nextToOne = plan.parts[(size_t) i - 1].redstone >= 0 || plan.parts[(size_t) i + 1].redstone >= 0;
            if ((part.kind != chorus && part.kind != bridge && part.kind != breakdown) || part.redstone >= 0 || nextToOne)
                continue;
            part.redstone = plan.stepBeats >= 1.0 || rng.below(2) ? 0 : 1;
            const int maxBars = std::max(1, (int) (10.0 / barSeconds));
            part.redstoneBars = std::min({ part.bars, 4, maxBars });
            part.redstoneFrom = part.bars - part.redstoneBars;
            --uses;
        }
        return plan;
    }

    inline int partAt(const Plan& plan, int bar)
    {
        for (int i = 0; i < plan.numParts; ++i)
            if (bar >= plan.parts[(size_t) i].startBar && bar < plan.parts[(size_t) i].startBar + plan.parts[(size_t) i].bars)
                return i;
        return -1;
    }

    inline int redstoneAt(const Plan& plan, int step)
    {
        const int bar = floorDiv(step, 8), i = partAt(plan, bar);
        if (i < 0)
            return -1;
        const auto& part = plan.parts[(size_t) i];
        const int at = bar - part.startBar;
        return part.redstone >= 0 && at >= part.redstoneFrom && at < part.redstoneFrom + part.redstoneBars ? part.redstone : -1;
    }

    inline int chordDegree(const Plan& plan, int progression, int bar) { return plan.progs[progression][mod(bar, 4)]; }

    inline std::array<int, 4> chordFor(const Plan& plan, int progression, int bar, int transpose = 0)
    {
        const int key = plan.key, degree = chordDegree(plan, progression, bar);
        const int base = (key % 12 > 4 ? 36 : 48) + transpose;
        static constexpr int voicings[3][4] = { { 0, 4, 8, 9 }, { 0, 2, 4, 7 }, { 0, 4, 7, 8 } };
        const int* v = voicings[std::clamp(plan.voicing, 0, 2)];
        return { degreeNote(key, degree + v[0], base), degreeNote(key, degree + v[1], base), degreeNote(key, degree + v[2], base),
                 degreeNote(key, degree + v[3], base) };
    }

    inline constexpr int bellsChannel = 11, redstoneChannel = 12, padChannel = 13, melodyChannel = 14, bassChannel = 15, arpChannel = 16;
    inline constexpr int firstSongChannel = bellsChannel;
    inline constexpr int songMarkerNote = 7;
    inline constexpr bool isControlNote(int note) { return note < 8; }

    template <typename Emit>
    int playStep(const Plan& plan, int step, bool playing, const int* held, int heldNotes, int& lastMelody, Emit&& emit)
    {
        const int bar = floorDiv(step, 8), s = mod(step, 8);
        Rng rng { hash(plan.seed, (unsigned) step) | 1u };
        if (! playing)
        {
            if (heldNotes <= 0)
            {
                lastMelody = -1;
                return -1;
            }
            int pool[8] {}, poolSize = 0;
            for (int octave : { 12, 24 })
                for (int i = 0; i < heldNotes && poolSize < 8; ++i)
                    pool[poolSize++] = held[i] + octave;
            emit(arpChannel, pool[arpPatterns[0][s] % poolSize], 0.42f, 1.8);
            if (s == 0)
                emit(bassChannel, held[0] - 12, 0.5f, 7.5);
            if (heldNotes < 3 || s % 2 != 0 || rng.unit() >= 0.4f)
                return -1;
            const int idx = lastMelody < 0 ? heldNotes / 2 : std::clamp(lastMelody + rng.below(5) - 2, 0, heldNotes - 1);
            lastMelody = idx;
            emit(melodyChannel, held[idx] + 24, 0.55f, 3.0 + rng.below(4));
            return -1;
        }

        const int partIndex = partAt(plan, bar);
        if (partIndex < 0)
        {
            lastMelody = -1;
            return numKinds;
        }
        const Part& part = plan.parts[(size_t) partIndex];
        const KindStyle style = kindStyles[part.kind];
        const int barInPart = bar - part.startBar, stepInPart = step - part.startBar * 8;
        const bool lastBar = part.kind == outro && barInPart == part.bars - 1;
        const float fade = part.kind == outro ? 1.0f - 0.6f * (float) stepInPart / (float) (part.bars * 8) : 1.0f;
        const float energy = part.kind == intro ? part.energy + 0.25f * (float) stepInPart / (float) (part.bars * 8) : part.energy;
        const bool hard = energy >= 0.8f;
        const float loud = 0.6f + 0.4f * energy;
        auto play = [&](int channel, int note, float velocity, double steps)
        {
            while (note > 100)
                note -= 12;
            emit(channel, note, velocity * fade * loud, steps);
        };

        const int redstoneBar = barInPart - part.redstoneFrom;
        if (part.redstone >= 0 && s == 0 && redstoneBar >= 0 && redstoneBar < part.redstoneBars)
            emit(redstoneChannel, part.redstone, 0.5f, redstoneBar == part.redstoneBars - 1 ? 7.95 : 8.5);

        const bool userChord = heldNotes >= 3, userMelody = heldNotes > 0 && ! userChord;
        std::array<int, 4> songChord = chordFor(plan, part.progression, barInPart, part.transpose);
        const int* chord = userChord ? held : songChord.data();
        const int notes = userChord ? std::min(heldNotes, 8) : 4;
        int pool[16] {}, poolSize = 0;
        for (int octave : { 12, 24 })
            for (int i = 0; i < notes && poolSize < 16; ++i)
                pool[poolSize++] = chord[i] + octave;

        const int arpEvery = energy < 0.5f ? 2 : 1;
        if (style.arp && ! (lastBar && s >= 4) && s % arpEvery == 0)
        {
            switch (plan.arpStyle)
            {
                case synth:
                    play(arpChannel, pool[arpPatterns[part.arpPattern][s] % poolSize], 0.4f, 0.9);
                    break;
                case cinematic:
                    play(arpChannel, pool[s % poolSize], 0.34f, 3.0);
                    break;
                case lofi:
                    if (s % 2 == 0)
                        play(arpChannel, pool[(size_t) (s / 2 == 0 ? 0 : s / 2 == 1 ? 1 : s / 2 == 2 ? 3 : 2) % (size_t) poolSize] - 12, 0.38f, 2.2);
                    break;
                default:
                    play(arpChannel, pool[arpPatterns[part.arpPattern][s] % poolSize], 0.38f, 1.8);
                    break;
            }
        }

        if (style.bass && energy >= 0.3f)
        {
            const int root = chord[0] - 12;
            if (plan.feel == synth)
            {
                if (s % 2 == 0)
                    play(bassChannel, root, 0.45f, 1.95);
            }
            else if (hard || plan.bassStyle == 1)
            {
                if (s % 4 == 0)
                    play(bassChannel, s == 0 ? root : chord[1] - 12, 0.48f, 3.9);
            }
            else if (s == 0)
                play(bassChannel, root, 0.5f, plan.bassStyle == 2 ? 7.8 : plan.feel == lofi || rng.unit() < 0.3f ? 3.6 : 7.6);
            else if (s == 4 && plan.bassStyle != 2 && (plan.feel == lofi || hash(plan.seed, (unsigned) bar) % 10 < 3))
                play(bassChannel, chord[1] - 12, 0.42f, 3.6);
        }

        if (s == 0 && ! userChord && style.pad && (plan.feel != lofi || part.kind == breakdown || part.kind == intro || lastBar))
            for (int i = 0; i < notes; ++i)
                play(padChannel, chord[i], 0.26f, 7.8);

        if (style.bells && energy >= 0.5f && s == 4 && barInPart % 2 == 1)
            play(bellsChannel, pool[poolSize - 2] + 12, 0.3f, 6.0);

        if (userMelody || style.melody <= 0.0f || lastBar)
            return part.kind;
        const auto& tune = plan.tune;
        const int phraseStep = mod(stepInPart, 16), phrase = mod(stepInPart / 16, 4);
        for (int i = 0; i < tune.numNotes; ++i)
        {
            if (tune.onset[i] != phraseStep)
                continue;
            const bool hook = (phrase != 2) == (part.kind == chorus);
            int degree = (hook ? tune.a : tune.b)[i];
            if (i == tune.numNotes - 1 && phrase % 2 == 1)
                degree = phrase == 3 ? 0 : 2;
            if (part.kind == bridge)
                degree += 2;
            const int cd = chordDegree(plan, part.progression, barInPart);
            if (phraseStep % 4 == 0 && mod(degree - cd, 7) % 2 == 1)
                degree += mod(degree - cd, 7) == 1 ? -1 : 1;
            if (i > 0 && rng.unit() > style.melody * (0.6f + part.melody * 0.6f))
                break;
            const int note = degreeNote(plan.key, degree, 72 + plan.octave + (plan.key % 12 > 6 ? -12 : 0)) + part.transpose;
            const double length = part.kind == intro ? std::min(8.0, tune.length[i] * 2.0)
                                                     : std::max(0.9, tune.length[i] * 0.95 * plan.legato);
            play(melodyChannel, note, (phraseStep % 8 == 0 ? 0.56f : 0.5f), length);
            if (hard)
                play(bellsChannel, note + 12, 0.22f, length);
        }
        return part.kind;
    }

    inline constexpr const char* noteNames[12] = { "C", "C#", "D", "EB", "E", "F", "F#", "G", "AB", "A", "BB", "B" };
}
