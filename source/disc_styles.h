#pragma once

enum Instrument { piano, pad, subBass, musicBox, harp, strings, flute, lead, synthPluck, numInstruments };

struct Ensemble { int melody, arp, pad, bass, bells; };

struct DiscStyle
{
    const char* name;
    const char* blurb;
    unsigned colour;
    float ratio, index;
    float indexDecay;
    float decay, sustain;
    float detune;
    float tremRate, tremDepth;
    float wow, flutter;
    int bits;
    float dropouts;
    float cutoff;
    float space;
    int feel;
    Ensemble ensemble;
};

inline constexpr DiscStyle discStyles[] = {
    { "ECHOES",  "far-off chimes, long tail",               0xffffd800, 3.5f, 2.0f, 1.2f, 3.0f, 0.2f,  6.0f, 0.0f, 0.0f,  0.6f, 0.0f, 0, 0.0f, 6000.0f, 0.6f,
      0, { musicBox, piano, pad, subBass, musicBox } },
    { "CRADLE",  "music box lullaby",                       0xff4cff00, 7.0f, 1.2f, 0.25f, 0.9f, 0.0f, 0.0f, 0.0f, 0.0f,  0.3f, 0.0f, 0, 0.0f, 9000.0f, 0.35f,
      0, { musicBox, harp, pad, subBass, musicBox } },
    { "EMBER",   "warm bell keys, slow pulse",              0xffff2020, 2.0f, 2.5f, 0.6f, 1.6f, 0.3f,  4.0f, 2.0f, 0.25f, 0.0f, 0.0f, 0, 0.0f, 5000.0f, 0.3f,
      0, { piano, musicBox, strings, subBass, musicBox } },
    { "VELVET",  "soft chorus pad",                         0xff9a75ff, 1.0f, 0.8f, 2.0f, 2.5f, 0.8f, 12.0f, 0.0f, 0.0f,  0.8f, 0.0f, 0, 0.0f, 3500.0f, 0.5f,
      0, { piano, piano, pad, subBass, musicBox } },
    { "SMOKE",   "muted jazz keys, dark",                   0xff3a3a3a, 1.0f, 1.5f, 0.3f, 0.7f, 0.1f,  0.0f, 0.0f, 0.0f,  0.0f, 0.0f, 0, 0.0f, 1800.0f, 0.2f,
      3, { piano, piano, strings, subBass, piano } },
    { "IVORY",   "bright clean piano",                      0xffffffff, 1.0f, 3.0f, 0.4f, 1.8f, 0.0f,  2.0f, 0.0f, 0.0f,  0.0f, 0.0f, 0, 0.0f, 12000.0f, 0.25f,
      3, { piano, piano, strings, piano, piano } },
    { "CRACKED", "broken record: bitcrush, wow, flutter, dropouts",
                                                            0xffbdbdbd, 1.0f, 2.0f, 0.5f, 1.5f, 0.4f,  0.0f, 0.0f, 0.0f,  2.5f, 0.6f, 6, 1.5f, 5000.0f, 0.2f,
      3, { piano, piano, pad, piano, musicBox } },
    { "LAGOON",  "watery electric piano, tremolo",          0xff628cc9, 1.0f, 1.8f, 0.6f, 2.0f, 0.5f,  5.0f, 5.5f, 0.45f, 0.4f, 0.0f, 0, 0.0f, 6500.0f, 0.4f,
      0, { piano, harp, pad, subBass, musicBox } },
    { "BRICKS",  "punchy chip pluck",                       0xffe2543b, 1.0f, 5.0f, 0.12f, 0.35f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 8, 0.0f, 9000.0f, 0.15f,
      1, { synthPluck, synthPluck, pad, subBass, musicBox } },
    { "NETHER",  "gritty detuned lead",                     0xfff9b122, 0.5f, 4.0f, 1.0f, 1.0f, 0.7f, 18.0f, 0.0f, 0.0f,  0.0f, 0.0f, 10, 0.0f, 4000.0f, 0.2f,
      1, { lead, synthPluck, strings, lead, musicBox } },
    { "DUSK",    "piano, harp and strings, cinematic",      0xffe36bff, 1.0f, 1.6f, 0.5f, 2.2f, 0.3f,  3.0f, 0.0f, 0.0f,  0.0f, 0.0f, 0, 0.0f, 8000.0f, 0.55f,
      2, { piano, harp, strings, subBass, musicBox } },
    { "MEADOW",  "flute over harp, open fields",            0xff8ee53a, 1.0f, 1.4f, 0.5f, 2.0f, 0.3f,  0.0f, 0.0f, 0.0f,  0.0f, 0.0f, 0, 0.0f, 9000.0f, 0.5f,
      2, { flute, harp, strings, subBass, musicBox } },
    { "MOOG",    "warm analog synths",                      0xff2bd9a2, 1.0f, 2.0f, 0.5f, 1.5f, 0.3f,  8.0f, 0.0f, 0.0f,  0.3f, 0.0f, 0, 0.0f, 7000.0f, 0.4f,
      1, { lead, synthPluck, pad, subBass, musicBox } },
    { "SKYLINE", "bright synth arps, upbeat",               0xff58c3d9, 2.0f, 2.5f, 0.4f, 1.2f, 0.2f,  6.0f, 0.0f, 0.0f,  0.0f, 0.0f, 0, 0.0f, 10000.0f, 0.35f,
      1, { piano, synthPluck, strings, lead, musicBox } },
    { "RELIC",   "old felt piano, tape hiss and wobble",    0xffb07a4a, 1.0f, 1.2f, 0.4f, 1.6f, 0.1f,  0.0f, 0.0f, 0.0f,  1.2f, 0.25f, 0, 0.3f, 3200.0f, 0.35f,
      3, { piano, piano, pad, piano, piano } },
    { "AURORA",  "celesta and strings, gentle",             0xfff2c94c, 1.0f, 1.5f, 0.5f, 2.0f, 0.3f,  2.0f, 0.0f, 0.0f,  0.0f, 0.0f, 0, 0.0f, 9000.0f, 0.6f,
      0, { musicBox, piano, strings, subBass, musicBox } },
    { "SUMMIT",  "big piano and strings",                   0xffd0743c, 1.0f, 2.2f, 0.5f, 2.4f, 0.3f,  2.0f, 0.0f, 0.0f,  0.0f, 0.0f, 0, 0.0f, 10000.0f, 0.5f,
      2, { piano, piano, strings, subBass, harp } },
    { "TEARS",   "slow piano, strings, rain-soft",          0xff6b9de0, 1.0f, 1.3f, 0.6f, 2.6f, 0.3f,  0.0f, 0.0f, 0.0f,  0.2f, 0.0f, 0, 0.0f, 6000.0f, 0.6f,
      2, { piano, harp, strings, subBass, musicBox } },
};
inline constexpr int numDiscStyles = (int) (sizeof(discStyles) / sizeof(discStyles[0]));

inline constexpr DiscStyle plainPiano =
    { "PIANO", "plain piano - or drop a disc in for its sound", 0xffffffff, 1.0f, 2.2f, 0.5f, 1.6f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0, 0.0f, 12000.0f, 0.2f,
      0, { piano, piano, pad, subBass, musicBox } };
