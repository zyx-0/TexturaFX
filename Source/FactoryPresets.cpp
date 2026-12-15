#include "PluginProcessor.h"

//==============================================================================
//  Presets de fabrica. Patrones de 16 pasos ('x' = activo) que se repiten en los
//  2 compases; usa "bar1|bar2" (16 + 16) para compases distintos.
//  Orden de carriles: F S P T C R D N
//==============================================================================
namespace
{
using Preset = TexturaProcessor::Preset;
constexpr int NS = TexturaProcessor::numSteps;
enum { F = 0, S, P, T, C, R, D, N };

uint32_t parsePattern (juce::String s)
{
    s = s.removeCharacters (" |");
    if (s.length() == 16) s = s + s;
    uint32_t m = 0;
    for (int i = 0; i < NS && i < s.length(); ++i)
        if (s[i] == 'x' || s[i] == 'X') m |= (1u << i);
    return m;
}

struct B
{
    Preset p;

    B (const char* name, const char* style, const char* key = "")
    {
        p.name = name; p.style = style; p.key = key;
        p.mod.fill (0.5f);
    }
    B& r (int row, const char* pat)  { p.rows[(size_t) row] = parsePattern (pat); return *this; }
    B& all (int row)                 { p.rows[(size_t) row] = 0xFFFFFFFFu; return *this; }
    B& v (const char* id, float val) { p.params.emplace_back (id, val); return *this; }

    // curvas de modulacion
    B& sine (float period, float amp, float phase = 0.f)
    {
        for (int i = 0; i < NS; ++i)
            p.mod[(size_t) i] = juce::jlimit (0.f, 1.f, 0.5f + amp * std::sin (juce::MathConstants<float>::twoPi * ((float) i / period + phase)));
        return *this;
    }
    B& ramp (float a, float b)
    {
        for (int i = 0; i < NS; ++i) p.mod[(size_t) i] = a + (b - a) * (float) i / (float) (NS - 1);
        return *this;
    }
    B& digits (const char* d)        // 16 cifras 0-9, se repiten en el 2o compas
    {
        for (int i = 0; i < NS; ++i) p.mod[(size_t) i] = (float) (d[i % 16] - '0') / 9.f;
        return *this;
    }
    B& rnd (int seed, float amp)
    {
        juce::Random rng (seed);
        for (int i = 0; i < NS; ++i) p.mod[(size_t) i] = juce::jlimit (0.f, 1.f, 0.5f + (rng.nextFloat() - 0.5f) * 2.f * amp);
        return *this;
    }
    operator Preset() const { return p; }
};
}

//==============================================================================
std::vector<TexturaProcessor::Preset> TexturaProcessor::makeFactoryPresets()
{
    std::vector<Preset> L;
    auto add = [&L] (const B& b) { L.push_back (b.p); };

    add (B ("Init", "Utility"));

    // ------------------------------------------------------------ FILTER MOTION
    add (B ("Wobble Lane", "Filter Motion").all (F).sine (8.f, 0.45f)
            .v ("cutoff", 700).v ("res", 0.55f).v ("modAmt", 0.9f)
            .r (D, "x.....x.x.......").v ("feedback", 0.4f).v ("tone", 3200).r (N, "x.......x.......").v ("nebLevel", 0.4f));
    add (B ("Opening Night", "Filter Motion").all (F).ramp (0.f, 1.f)
            .v ("cutoff", 250).v ("res", 0.35f).v ("modAmt", 1.f)
            .r (N, "x...............|................").v ("nebSize", 0.85f).v ("nebLevel", 0.6f));
    add (B ("Band Sweep", "Filter Motion").all (F).sine (32.f, 0.5f)
            .v ("filterType", 1).v ("cutoff", 900).v ("res", 0.7f).v ("modAmt", 0.8f).all (C).v ("chorusMix", 0.4f));
    add (B ("Stair Steps", "Filter Motion").all (F).digits ("0246897531024689")
            .v ("cutoff", 600).v ("res", 0.5f).v ("modAmt", 0.8f).r (D, "..x...x...x...x.").v ("feedback", 0.35f));
    add (B ("High Cut Gate", "Filter Motion").r (F, "xxx.xxx.xxx.xxxx").sine (16.f, 0.3f)
            .v ("filterType", 2).v ("cutoff", 1800).v ("res", 0.4f).v ("modAmt", 0.5f));

    // ------------------------------------------------------------ STUTTER
    add (B ("Fill Machine", "Stutter").r (S, "............xx..|..........xxxxxx").v ("stutterRate", 2)
            .r (D, "x.....x.........|x.....x.x.......").v ("feedback", 0.4f));
    add (B ("Roll Call", "Stutter").r (S, "..xx..xx..xx..xx").v ("stutterRate", 3)
            .r (N, "..x.............").v ("nebLevel", 0.5f));
    add (B ("Backspin Fills", "Stutter").r (S, "............xxxx|........xxxxxxxx").v ("stutterRate", 1).v ("stutterDir", 1)
            .r (N, "............xxxx").v ("nebSize", 0.85f).v ("nebLevel", 0.7f));
    add (B ("Machine Gun", "Stutter").r (S, "x.x.x.x.x.x.x.x.").v ("stutterRate", 3)
            .r (P, "............xxxx").v ("pulsarRate", 3).v ("pulsarDepth", 1.f).v ("pulsarShape", 0.9f));

    // ------------------------------------------------------------ PULSAR
    add (B ("Trance Gate", "Pulsar").all (P).v ("pulsarRate", 2).v ("pulsarDepth", 1.f).v ("pulsarShape", 0.95f)
            .r (D, "..x...x...x...x.").v ("feedback", 0.5f).v ("tone", 3500));
    add (B ("Half-Time Pulse", "Pulsar").all (P).v ("pulsarRate", 1).v ("pulsarDepth", 0.85f).v ("pulsarShape", 0.3f)
            .r (N, "x.......x.......").v ("nebSize", 0.8f));
    add (B ("Tremolo Bloom", "Pulsar").all (P).v ("pulsarRate", 0).v ("pulsarDepth", 0.7f).v ("pulsarShape", 0.f)
            .all (C).v ("chorusMix", 0.5f).all (N).v ("nebLevel", 0.5f));

    // ------------------------------------------------------------ TAPE & TIME
    add (B ("Tape Stop Outro", "Tape & Time").r (T, "..............xx|..........xxxxxx")
            .v ("tapeStop", 1.f).v ("drive", 0.3f).v ("wow", 0.3f).v ("dust", 0.2f));
    add (B ("Slow Wobble", "Tape & Time").all (T).v ("drive", 0.25f).v ("wow", 0.9f).v ("dust", 0.1f).v ("tapeStop", 0.f));
    add (B ("Cassette Memory", "Tape & Time").all (T).all (C).all (F)
            .v ("wow", 0.5f).v ("dust", 0.25f).v ("drive", 0.4f).v ("tapeStop", 0.f)
            .v ("chorusRate", 0.25f).v ("chorusDepth", 2.5f).v ("chorusMix", 0.35f).v ("cutoff", 6000).v ("res", 0.1f).v ("modAmt", 0.f));
    add (B ("Vinyl Brake", "Tape & Time").r (T, "xxxx............").v ("tapeStop", 0.85f)
            .v ("drive", 0.5f).v ("dust", 0.7f).v ("wow", 0.6f));

    // ------------------------------------------------------------ LO-FI
    add (B ("Dusty Keys", "Lo-Fi").all (T).all (F).v ("drive", 0.35f).v ("wow", 0.6f).v ("dust", 0.7f).v ("tapeStop", 0.f)
            .v ("cutoff", 4500).v ("res", 0.1f).v ("modAmt", 0.f));
    add (B ("Old Radio", "Lo-Fi").all (F).all (T).v ("filterType", 1).v ("cutoff", 1800).v ("res", 0.5f).v ("modAmt", 0.f)
            .v ("drive", 0.6f).v ("dust", 0.4f).v ("wow", 0.2f).v ("tapeStop", 0.f));
    add (B ("Basement Loop", "Lo-Fi").all (F).all (T).r (D, "x.......x.......")
            .v ("cutoff", 2200).v ("res", 0.2f).v ("modAmt", 0.f).v ("wow", 0.8f).v ("dust", 0.5f).v ("drive", 0.3f)
            .v ("tapeStop", 0.f).v ("delayTime", 500).v ("feedback", 0.5f).v ("tone", 1800));

    // ------------------------------------------------------------ RESONATORS
    add (B ("Minor Haze", "Resonators", "A MIN").all (R).v ("resKey", 9).v ("resChord", 0).v ("resOct", 2)
            .v ("resDecay", 0.8f).v ("resTone", 0.55f).r (N, "x...............").v ("nebSize", 0.8f).v ("nebLevel", 0.5f));
    add (B ("Major Glow", "Resonators", "C MAJ").all (R).v ("resKey", 0).v ("resChord", 1).v ("resOct", 2)
            .v ("resDecay", 0.85f).v ("resTone", 0.7f).all (N).v ("nebLevel", 0.5f));
    add (B ("Floating Sevenths", "Resonators", "F MAJ7").all (R).all (F).sine (32.f, 0.4f)
            .v ("resKey", 5).v ("resChord", 3).v ("resOct", 2).v ("resDecay", 0.88f).v ("cutoff", 2500).v ("modAmt", 0.6f));
    add (B ("Hollow Fifths", "Resonators", "E 5TH").all (R).v ("resKey", 4).v ("resChord", 6).v ("resOct", 1)
            .v ("resDecay", 0.9f).v ("resTone", 0.4f));
    add (B ("Sus Chimes", "Resonators", "D SUS2").r (R, "x.x.x.x.x.x.x.x.").v ("resKey", 2).v ("resChord", 4).v ("resOct", 3)
            .v ("resDecay", 0.93f).v ("resTone", 0.85f).r (D, "..x...x...x...x."));
    add (B ("Rhythm Resonator", "Resonators", "G MIN7").r (R, "x..x..x.x..x..x.").v ("resKey", 7).v ("resChord", 2).v ("resOct", 2)
            .v ("resDecay", 0.7f).v ("resTone", 0.6f).r (S, "............xx.."));

    // ------------------------------------------------------------ CHORUS
    add (B ("Lush Ensemble", "Chorus").all (C).all (N).v ("chorusRate", 0.4f).v ("chorusDepth", 6.f).v ("chorusMix", 0.8f)
            .v ("nebSize", 0.7f).v ("nebLevel", 0.4f));
    add (B ("Seasick", "Chorus").all (C).all (T).v ("chorusRate", 1.6f).v ("chorusDepth", 9.f).v ("chorusMix", 0.9f)
            .v ("wow", 0.9f).v ("dust", 0.f).v ("drive", 0.1f).v ("tapeStop", 0.f));

    // ------------------------------------------------------------ ECHOES
    add (B ("Dub Throws", "Echoes").r (D, "x.......x.......").r (N, "x.......x.......")
            .v ("delayTime", 375).v ("feedback", 0.7f).v ("tone", 2200).v ("modDepth", 2.f).v ("nebSize", 0.6f));
    add (B ("Slap Back", "Echoes").all (D).v ("delayTime", 95).v ("feedback", 0.2f).v ("tone", 5000).v ("modDepth", 0.5f));
    add (B ("Ping Rhythm", "Echoes").r (D, "x..x..x.x..x..x.").r (F, "xxxx............|............xxxx")
            .v ("delayTime", 250).v ("feedback", 0.55f).v ("modDepth", 2.f).v ("tone", 3500).v ("cutoff", 1200).v ("modAmt", 0.f));

    // ------------------------------------------------------------ SPACE
    add (B ("Nebula Drift", "Space").all (N).all (C).v ("nebSize", 0.92f).v ("nebDamp", 0.45f).v ("nebLevel", 0.9f).v ("chorusMix", 0.25f));
    add (B ("Cathedral Pulse", "Space").r (N, "xxxx............").r (P, "....xxxxxxxx....")
            .v ("nebSize", 0.97f).v ("nebDamp", 0.3f).v ("nebLevel", 1.f).v ("pulsarRate", 1).v ("pulsarDepth", 0.6f));
    add (B ("Frozen Room", "Space").all (N).all (F).sine (32.f, 0.35f)
            .v ("nebSize", 0.98f).v ("nebDamp", 0.2f).v ("nebLevel", 0.9f).v ("cutoff", 3000).v ("modAmt", 0.6f));

    // ------------------------------------------------------------ CHAOS
    add (B ("Everything Machine", "Chaos", "D# MIN7").rnd (7, 0.35f)
            .r (F, "xx..xx..xx..xx.x").r (S, "...x...x...x..x.").r (P, "..xx..xx........").r (T, "..............xx")
            .r (C, "x..x..x.........").r (R, "....xxxx....xxxx").r (D, "x.....x.x...x...").r (N, "........xxxx....")
            .v ("resKey", 3).v ("resChord", 2).v ("resOct", 2).v ("stutterRate", 3).v ("pulsarRate", 3));
    add (B ("Glitch Garden", "Chaos").r (S, "x.x..x.xx..x.x..").v ("stutterRate", 3)
            .r (P, "xx..xx..xxxx..xx").v ("pulsarRate", 3).v ("pulsarDepth", 1.f).v ("pulsarShape", 1.f)
            .r (T, "..........xx....").r (D, "..x...x...x...x.").rnd (21, 0.3f));

    // ------------------------------------------------------------ BUILDS
    add (B ("Riser (2 bars)", "Builds").all (F).ramp (0.f, 1.f).v ("cutoff", 250).v ("res", 0.5f).v ("modAmt", 1.f)
            .r (P, "xxxxxxxxxxxxxxxx|xxxxxxxxxxxxxxxx").v ("pulsarRate", 1).v ("pulsarDepth", 0.6f)
            .r (S, "................|............xxxx").v ("stutterRate", 3).all (N).v ("nebLevel", 0.5f).v ("nebSize", 0.85f));
    add (B ("Drop Prep", "Builds").r (T, "................|..............xx").v ("tapeStop", 1.f)
            .r (S, "..........xxxxxx|................").v ("stutterRate", 2)
            .r (N, "..........xxxx..|................").v ("nebLevel", 0.7f));

    return L;
}
