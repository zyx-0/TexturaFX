#include "PluginProcessor.h"
#include "PluginEditor.h"

using APVTS = juce::AudioProcessorValueTreeState;

//==============================================================================
APVTS::ParameterLayout TexturaProcessor::createLayout()
{
    using F    = juce::AudioParameterFloat;
    using R    = juce::NormalisableRange<float>;
    using Attr = juce::AudioParameterFloatAttributes;
    using Fmt  = std::function<juce::String (float, int)>;

    const Fmt hz  = [] (float v, int) { return v >= 1000.f ? juce::String (v / 1000.f, 2) + " kHz"
                                                           : juce::String (juce::roundToInt (v)) + " Hz"; };
    const Fmt pct = [] (float v, int) { return juce::String (juce::roundToInt (v * 100.f)) + " %"; };
    const Fmt ms  = [] (float v, int) { return juce::String (juce::roundToInt (v)) + " ms"; };
    const Fmt ms1 = [] (float v, int) { return juce::String (v, 1) + " ms"; };
    const Fmt hz2 = [] (float v, int) { return juce::String (v, 2) + " Hz"; };

    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;
    auto addF = [&] (const char* id, const char* name, R range, float def, const Fmt& fmt)
    {
        p.push_back (std::make_unique<F> (juce::ParameterID { id, 1 }, name, range, def, Attr().withStringFromValueFunction (fmt)));
    };
    auto addC = [&] (const char* id, const char* name, juce::StringArray items, int def)
    {
        p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id, 1 }, name, items, def));
    };

    const juce::StringArray divs { "1/4", "1/8", "1/16", "1/32" };

    // Filter
    addF ("cutoff", "Filter Cutoff", R (20.f, 20000.f, 0.01f, 0.3f), 900.f, hz);
    addF ("res",    "Filter Resonance", R (0.f, 1.f, 0.001f), 0.3f, pct);
    addC ("filterType", "Filter Type", { "Low-pass", "Band-pass", "High-pass" }, 0);
    // Stutter
    addC ("stutterRate", "Stutter Rate", divs, 2);
    addC ("stutterDir",  "Stutter Direction", { "Forward", "Reverse" }, 0);
    // Pulsar
    addC ("pulsarRate",  "Pulsar Rate", divs, 2);
    addF ("pulsarDepth", "Pulsar Depth", R (0.f, 1.f, 0.001f), 0.8f, pct);
    addF ("pulsarShape", "Pulsar Shape", R (0.f, 1.f, 0.001f), 0.5f, pct);
    // Tape / Vinyl
    addF ("drive",    "Vinyl Drive", R (0.f, 1.f, 0.001f), 0.4f, pct);
    addF ("tapeStop", "Tape Stop",   R (0.f, 1.f, 0.001f), 0.6f, pct);
    addF ("wow",      "Wow",         R (0.f, 1.f, 0.001f), 0.5f, pct);
    addF ("dust",     "Dust",        R (0.f, 1.f, 0.001f), 0.3f, pct);
    // Chorus
    addF ("chorusRate",  "Chorus Rate",  R (0.05f, 4.f, 0.01f, 0.5f), 0.5f, hz2);
    addF ("chorusDepth", "Chorus Depth", R (0.f, 10.f, 0.01f), 4.f, ms1);
    addF ("chorusMix",   "Chorus Mix",   R (0.f, 1.f, 0.001f), 0.6f, pct);
    // Resonator
    addC ("resKey",   "Resonator Key",   { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 9);
    addC ("resChord", "Resonator Chord", { "Minor", "Major", "Min 7", "Maj 7", "Sus 2", "Sus 4", "Power", "Octaves" }, 0);
    addC ("resOct",   "Resonator Octave", { "-1", "0", "+1", "+2" }, 1);
    addF ("resDecay", "Resonator Decay", R (0.f, 1.f, 0.001f), 0.75f, pct);
    addF ("resTone",  "Resonator Tone",  R (0.f, 1.f, 0.001f), 0.6f, pct);
    // Delay
    addF ("delayTime", "Delay Time", R (10.f, 1000.f, 0.01f, 0.4f), 375.f, ms);
    addF ("feedback",  "Feedback", R (0.f, 0.95f, 0.001f), 0.45f, pct);
    addF ("modRate",   "Mod Rate", R (0.05f, 10.f, 0.01f, 0.4f), 0.4f, hz2);
    addF ("modDepth",  "Mod Depth", R (0.f, 20.f, 0.01f, 0.5f), 3.f, ms1);
    addF ("tone",      "Delay Tone", R (400.f, 16000.f, 0.01f, 0.35f), 4500.f, hz);
    // Nebula
    addF ("nebSize",  "Nebula Size",  R (0.f, 1.f, 0.001f), 0.75f, pct);
    addF ("nebDamp",  "Nebula Damp",  R (0.f, 1.f, 0.001f), 0.5f, pct);
    addF ("nebLevel", "Nebula Level", R (0.f, 1.f, 0.001f), 0.7f, pct);
    // Global
    addF ("mix",    "Dry/Wet", R (0.f, 1.f, 0.001f), 1.0f, pct);
    addF ("modAmt", "Mod Amount", R (0.f, 1.f, 0.001f), 0.6f, pct);
    addC ("modTarget", "Mod Target", { "Filter", "Delay Tone", "Both" }, 0);

    return { p.begin(), p.end() };
}

//==============================================================================
TexturaProcessor::TexturaProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    for (auto& c : grid)     c.store (0);
    for (auto& m : modTrack) m.store (0.5f);

    auto g = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    pr = { g ("cutoff"), g ("res"), g ("filterType"), g ("stutterRate"), g ("stutterDir"), g ("pulsarRate"),
           g ("pulsarDepth"), g ("pulsarShape"), g ("drive"), g ("tapeStop"), g ("wow"), g ("dust"),
           g ("chorusRate"), g ("chorusDepth"), g ("chorusMix"), g ("resKey"), g ("resChord"), g ("resOct"),
           g ("resDecay"), g ("resTone"), g ("delayTime"), g ("feedback"), g ("modRate"), g ("modDepth"),
           g ("tone"), g ("nebSize"), g ("nebDamp"), g ("nebLevel"), g ("mix"), g ("modAmt"), g ("modTarget") };

    presets = makeFactoryPresets();
    factoryCount = (int) presets.size();
    scanUserPresets();

    for (int i = 0; i < factoryCount; ++i)                 // preset inicial
        if (presets[(size_t) i].name == "Wobble Lane") { loadPreset (i); break; }
}

bool TexturaProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        && l.getMainInputChannelSet()  == juce::AudioChannelSet::stereo();
}

//==============================================================================
void TexturaProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    const int maxBlock = juce::jmax (1, samplesPerBlock);

    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) maxBlock, 2 };
    filter.prepare (spec);
    filter.reset();
    lastFilterType = -1;

    const int big = (int) (sampleRate * 4.0) + 16;
    for (size_t ch = 0; ch < 2; ++ch)
    {
        stutRing[ch].init (big);
        tapeRing[ch].init (big);
        delayRing[ch].init ((int) (sampleRate * 1.5) + 16);
        chorusRing[ch].init ((int) (sampleRate * 0.08) + 16);
        for (auto& c : combs[ch]) { c.ring.init ((int) (sampleRate / 25.0) + 16); c.lp = 0.f; }
        dryBuf[ch].assign ((size_t) maxBlock, 0.f);
        wetBuf[ch].assign ((size_t) maxBlock, 0.f);
        nebBuf[ch].assign ((size_t) maxBlock, 0.f);
    }
    mixBuf.assign ((size_t) maxBlock, 0.f);
    for (auto& c : combCur) c = -1.f;

    capSize = (int) (sampleRate * 2.0);
    for (auto& c : cap) c.assign ((size_t) capSize, 0.f);
    capLen = 0; stutPos = 0; hasCapture = false;

    reverb.setSampleRate (sampleRate);
    reverb.reset();

    for (auto& g : rowGain) { g.reset (sampleRate, 0.005); g.setCurrentAndTargetValue (0.f); }   // rampa de 5 ms
    smMod.reset (sampleRate, 0.015);      smMod.setCurrentAndTargetValue (0.5f);
    smTime.reset (sampleRate, 0.05);      smTime.setCurrentAndTargetValue (pr.delayTime->load());
    smFeedback.reset (sampleRate, 0.02);  smFeedback.setCurrentAndTargetValue (pr.feedback->load());
    smMix.reset (sampleRate, 0.02);       smMix.setCurrentAndTargetValue (pr.mix->load());
    smTone.reset (sampleRate, 0.02);      smTone.setCurrentAndTargetValue (pr.tone->load());
    smNeb.reset (sampleRate, 0.03);       smNeb.setCurrentAndTargetValue (pr.nebLevel->load());
    smCutoff.reset (sampleRate, 0.02);    smCutoff.setCurrentAndTargetValue (pr.cutoff->load());

    lastStep = -1;
    prevOn.fill (false);
    tapeDelay = 0.f; tapeSpeed = 1.f; wowPhase = flutterPhase = 0.f; crackleEnv = 0.f;
    lpState[0] = lpState[1] = 0.f;
    lfoPhase = chorusPhase = 0.f; pulsarGain = 1.f;
}

//==============================================================================
void TexturaProcessor::triggerStutter (int rateIdx, double beatSamples)
{
    static const double divisions[4] = { 1.0, 0.5, 0.25, 0.125 };       // 1/4, 1/8, 1/16, 1/32 (en negras)
    int len = (int) std::round (beatSamples * divisions[juce::jlimit (0, 3, rateIdx)]);
    len = juce::jlimit (32, juce::jmin (capSize, stutRing[0].size - 4), len);

    for (size_t ch = 0; ch < 2; ++ch)
        for (int k = 0; k < len; ++k)
            cap[ch][(size_t) k] = stutRing[ch].at (len - k);       // los ultimos 'len' samples, en orden

    capLen = len;
    stutPos = 0;
    hasCapture = true;
}

//==============================================================================
void TexturaProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numCh      = juce::jmin (buffer.getNumChannels(), 2);
    const int numSamples = buffer.getNumSamples();
    for (int c = numCh; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, numSamples);
    if (numCh < 2) return;

    if ((int) mixBuf.size() < numSamples)                    // host con bloque mayor al anunciado (raro)
    {
        mixBuf.resize ((size_t) numSamples);
        for (size_t ch = 0; ch < 2; ++ch)
        { dryBuf[ch].resize ((size_t) numSamples); wetBuf[ch].resize ((size_t) numSamples); nebBuf[ch].resize ((size_t) numSamples); }
    }

    // ---------- sincronizacion con el DAW ----------
    double bpm = lastBpm, ppq = 0.0;
    bool playing = false, havePpq = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm())         bpm = *b;
            playing = pos->getIsPlaying();
            if (auto p = pos->getPpqPosition()) { ppq = *p; havePpq = true; }
        }
    bpm = juce::jlimit (20.0, 400.0, bpm);
    lastBpm = bpm;

    const bool useHost = playing && havePpq;
    if (! useHost) ppq = freeRunPpq;           // parado: reloj interno para poder probar el efecto
    hostPlaying.store (useHost);

    const double ppqPerSample = bpm / 60.0 / sr;
    const double beatSamples  = sr * 60.0 / bpm;
    const float  fsr          = (float) sr;
    const float  twoPi        = juce::MathConstants<float>::twoPi;

    // ---------- parametros del bloque ----------
    smCutoff.setTargetValue (juce::jmax (20.f, pr.cutoff->load()));
    smTone.setTargetValue (pr.tone->load());
    smTime.setTargetValue (pr.delayTime->load());
    smFeedback.setTargetValue (pr.feedback->load());
    smMix.setTargetValue (pr.mix->load());
    smNeb.setTargetValue (pr.nebLevel->load());

    // filtro
    const int ftype = juce::jlimit (0, 2, (int) pr.filterType->load());
    if (ftype != lastFilterType)
    {
        lastFilterType = ftype;
        filter.setType (ftype == 0 ? juce::dsp::StateVariableTPTFilterType::lowpass
                      : ftype == 1 ? juce::dsp::StateVariableTPTFilterType::bandpass
                                   : juce::dsp::StateVariableTPTFilterType::highpass);
    }
    const float res = pr.res->load();
    filter.setResonance (0.6f + res * res * 9.4f);

    const float modAmt  = pr.modAmt->load();
    const int   modTgt  = (int) pr.modTarget->load();          // 0 filtro, 1 tono delay, 2 ambos
    const int   rateIdx = juce::jlimit (0, 3, (int) pr.stutterRate->load());
    const bool  reverse = pr.stutterDir->load() > 0.5f;

    // pulsar
    static const double pulsarMult[4] = { 1.0, 2.0, 4.0, 8.0 };
    const double pMult   = pulsarMult[juce::jlimit (0, 3, (int) pr.pulsarRate->load())];
    const float  pDepth  = pr.pulsarDepth->load();
    const float  pShape  = pr.pulsarShape->load();

    // tape
    const float drive    = pr.drive->load();
    const float tapeAmt  = pr.tapeStop->load();
    const float dust     = pr.dust->load();
    const float k        = 1.f + drive * 4.f;
    const float invSqrtK = 1.f / std::sqrt (k);
    const float tau      = (float) juce::jlimit (0.05, 0.6, 60.0 / bpm * 0.6);
    const float fallCoef = 1.f - std::exp (-1.f / (tau * fsr));
    const float riseCoef = 1.f - std::exp (-1.f / (0.04f * fsr));
    const float maxTape  = (float) tapeRing[0].size - 8.f;
    const float wowInc   = twoPi * 0.6f / fsr, flutInc = twoPi * 7.5f / fsr;
    const float wowDepth = 0.0025f * fsr * pr.wow->load();
    const float flutDepth = 0.00006f * fsr * pr.wow->load();

    // chorus
    const float chRate  = pr.chorusRate->load() / fsr;
    const float chDepth = pr.chorusDepth->load();
    const float chMix   = pr.chorusMix->load();

    // resonator: combs afinados a una tonalidad + acorde
    static const int chordTable[8][4] = { { 0, 3, 7, 12 }, { 0, 4, 7, 12 }, { 0, 3, 7, 10 }, { 0, 4, 7, 11 },
                                          { 0, 2, 7, 12 }, { 0, 5, 7, 12 }, { 0, 7, 12, 19 }, { 0, 12, 19, 24 } };
    const int   chord    = juce::jlimit (0, 7, (int) pr.resChord->load());
    const float rootMidi = 48.f + (float) (int) pr.resKey->load() + 12.f * (float) ((int) pr.resOct->load() - 1);
    const float maxComb  = (float) combs[0][0].ring.size - 6.f;
    float combTarget[4];
    for (int c = 0; c < 4; ++c)
    {
        const float f = 440.f * std::exp2 ((rootMidi + (float) chordTable[chord][c] - 69.f) / 12.f);
        combTarget[c] = juce::jlimit (6.f, maxComb, fsr / f);
        if (combCur[c] < 0.f) combCur[c] = combTarget[c];
    }
    const float resFb   = 0.55f + 0.43f * pr.resDecay->load();
    const float resDamp = 1.f - std::exp (-twoPi * (1500.f * std::exp2 (pr.resTone->load() * 3.f)) / fsr);

    // delay
    const float depthMs   = pr.modDepth->load();
    const float lfoInc    = pr.modRate->load() / fsr;
    const float maxDelay  = (float) delayRing[0].size - 8.f;
    const float maxCut    = 0.45f * fsr;

    // nebula
    {
        juce::Reverb::Parameters rp;
        rp.roomSize = 0.3f + 0.68f * pr.nebSize->load();
        rp.damping = pr.nebDamp->load(); rp.wetLevel = 0.33f; rp.dryLevel = 0.f; rp.width = 1.f; rp.freezeMode = 0.f;
        reverb.setParameters (rp);
    }

    auto onStep = [&] (int step)
    {
        for (int r = 0; r < numRows; ++r)
        {
            const bool on = getCell (r, step);
            rowGain[r].setTargetValue (on ? 1.f : 0.f);
            if (r == rowStutter && on && ! prevOn[(size_t) r])
                triggerStutter (rateIdx, beatSamples);
            prevOn[(size_t) r] = on;
        }
        smMod.setTargetValue (getMod (step));
    };

    // ---------- bucle por muestra ----------
    for (int i = 0; i < numSamples; ++i)
    {
        double pos = std::fmod (ppq, 8.0);                    // 8 negras = 2 compases = 32 semicorcheas
        if (pos < 0.0) pos += 8.0;
        ppq += ppqPerSample;
        const int step = juce::jlimit (0, numSteps - 1, (int) (pos * 4.0));
        if (step != lastStep) { lastStep = step; onStep (step); }

        const float gF = rowGain[rowFilter].getNextValue();
        const float gS = rowGain[rowStutter].getNextValue();
        const float gP = rowGain[rowPulsar].getNextValue();
        const float gT = rowGain[rowTape].getNextValue();
        const float gC = rowGain[rowChorus].getNextValue();
        const float gR = rowGain[rowResonator].getNextValue();
        const float gD = rowGain[rowDelay].getNextValue();
        const float gN = rowGain[rowNebula].getNextValue();

        // modulacion por paso
        const float modOct = (smMod.getNextValue() - 0.5f) * 2.f * modAmt * 4.f;      // +-4 octavas
        float cutoff = smCutoff.getNextValue();
        float tone   = smTone.getNextValue();
        if (modTgt != 1) cutoff *= std::exp2 (modOct);
        if (modTgt != 0) tone   *= std::exp2 (modOct);
        cutoff = juce::jlimit (20.f, maxCut, cutoff);
        tone   = juce::jlimit (100.f, maxCut, tone);
        filter.setCutoffFrequency (cutoff);
        const float toneCoef = 1.f - std::exp (-twoPi * tone / fsr);

        const float timeMs = smTime.getNextValue();
        const float fb     = smFeedback.getNextValue();
        const float mix    = smMix.getNextValue();
        const float nebLvl = smNeb.getNextValue();
        mixBuf[(size_t) i] = mix;

        // ---- pulsar (tremolo/gate sincronizado al tempo)
        {
            const float ph = (float) std::fmod (pos * pMult, 1.0);
            const float c  = 0.5f + 0.5f * std::cos (twoPi * ph);
            const float sq = c > 0.5f ? 1.f : 0.f;
            const float sh = c + (sq - c) * pShape;
            const float target = 1.f - pDepth * (1.f - sh);
            pulsarGain += (target - pulsarGain) * 0.03f;              // suaviza bordes duros (~0.7 ms)
        }
        const float pulsarMul = 1.f + gP * (pulsarGain - 1.f);

        // ---- estado del Tape Stop (compartido por ambos canales)
        const bool tapeOn = prevOn[rowTape];
        if (! tapeOn && tapeDelay <= 0.5f)
        {
            tapeDelay = 0.f; tapeSpeed = 1.f;
        }
        else
        {
            const float target = tapeOn ? 1.f - tapeAmt : 2.f;                      // al soltar: "arranque" de cinta
            tapeSpeed += (target - tapeSpeed) * (tapeOn ? fallCoef : riseCoef);
            tapeDelay  = juce::jlimit (0.f, maxTape, tapeDelay + (1.f - tapeSpeed));
        }
        wowPhase += wowInc;      if (wowPhase > twoPi)     wowPhase -= twoPi;
        flutterPhase += flutInc; if (flutterPhase > twoPi) flutterPhase -= twoPi;
        const float wowOff = gT * (wowDepth * (0.5f + 0.5f * std::sin (wowPhase))
                                   + flutDepth * (0.5f + 0.5f * std::sin (flutterPhase)));

        // ---- polvo / crujido de vinilo
        if (audioRandom.nextFloat() < dust * 0.00015f)
            crackleEnv = (audioRandom.nextFloat() * 2.f - 1.f) * 0.3f;
        crackleEnv *= 0.985f;
        const float crackle = crackleEnv + (audioRandom.nextFloat() - 0.5f) * 0.0015f * dust;

        // ---- ventana de los bordes del bucle del stutter
        float stutWin = 0.f;
        int   readIdx = stutPos;
        if (hasCapture)
        {
            const int fade = juce::jmax (1, juce::jmin (96, capLen / 4));
            const int e    = juce::jmin (stutPos, capLen - 1 - stutPos);
            stutWin = e >= fade ? 1.f : (float) e / (float) fade;
            if (reverse) readIdx = capLen - 1 - stutPos;
        }

        // ---- afinacion suavizada de los combs
        for (int c = 0; c < 4; ++c) combCur[c] += (combTarget[c] - combCur[c]) * 0.002f;

        // ---- LFO del chorus
        chorusPhase += chRate;  if (chorusPhase >= 1.f) chorusPhase -= 1.f;

        for (int ch = 0; ch < 2; ++ch)
        {
            auto* data = buffer.getWritePointer (ch);
            const size_t c = (size_t) ch;
            const float in = data[i];
            dryBuf[c][(size_t) i] = in;

            // 1) FILTER (siempre corriendo; se mezcla con rampa de 5 ms)
            const float filtered = filter.processSample (ch, in);
            const float s1 = in + gF * (filtered - in);

            // 2) STUTTER
            stutRing[c].push (s1);
            const float st = hasCapture ? cap[c][(size_t) readIdx] * stutWin : s1;
            const float s2 = s1 + gS * (st - s1);

            // 3) PULSAR
            const float s3 = s2 * pulsarMul;

            // 4) TAPE / VINYL
            tapeRing[c].push (s3);
            const float y    = tapeRing[c].read (1.f + tapeDelay + wowOff);
            const float sat  = std::tanh (y * k) * invSqrtK;
            const float s4   = y + gT * (sat - y + crackle);

            // 5) CHORUS (3 voces)
            chorusRing[c].push (s4);
            float cw = 0.f;
            for (int v = 0; v < 3; ++v)
            {
                const float ph  = chorusPhase + (float) v * 0.3333f + (ch == 1 ? 0.17f : 0.f);
                const float dms = 14.f + 5.f * (float) v + chDepth * std::sin (twoPi * ph);
                cw += chorusRing[c].read (dms * fsr * 0.001f);
            }
            const float s5 = s4 + gC * chMix * 0.5f * (cw * 0.3333f - s4);

            // 6) RESONATOR (combs afinados; la excitacion la gobierna el carril, la cola suena sola)
            float rsum = 0.f;
            for (int cb = 0; cb < 4; ++cb)
            {
                auto& comb = combs[c][(size_t) cb];
                const float d = comb.ring.read (combCur[cb]);
                comb.lp += resDamp * (d - comb.lp);
                const float yy = s5 * gR + resFb * comb.lp;
                comb.ring.push (yy);
                rsum += yy * (1.f - resFb);
            }
            const float s6 = s5 + rsum * 0.9f;

            // 7) MOD DELAY  (envio paralelo)
            const float lfo = std::sin (twoPi * (lfoPhase + (ch == 1 ? 0.25f : 0.f))) * depthMs;
            const float dSamp = juce::jlimit (2.f, maxDelay, (timeMs + lfo) * fsr * 0.001f);
            const float delayed = delayRing[c].read (dSamp);
            lpState[ch] += toneCoef * (delayed - lpState[ch]);
            const float wetD = lpState[ch];
            const float v = s6 * gD + wetD * fb;
            delayRing[c].push (v / (1.f + 0.15f * std::abs (v)));                   // limitador suave en el lazo

            // 8) NEBULA (envio paralelo; la reverb se procesa por bloque despues)
            wetBuf[c][(size_t) i] = s6 + wetD;
            nebBuf[c][(size_t) i] = s6 * gN * nebLvl;
        }

        if (hasCapture && ++stutPos >= capLen) stutPos = 0;
        lfoPhase += lfoInc;
        if (lfoPhase >= 1.f) lfoPhase -= 1.f;
    }

    // reverb de la Nebula y mezcla final (latencia 0)
    reverb.processStereo (nebBuf[0].data(), nebBuf[1].data(), numSamples);
    for (size_t ch = 0; ch < 2; ++ch)
    {
        auto* data = buffer.getWritePointer ((int) ch);
        for (int i = 0; i < numSamples; ++i)
        {
            const float mix = mixBuf[(size_t) i];
            data[i] = dryBuf[ch][(size_t) i] * (1.f - mix) + (wetBuf[ch][(size_t) i] + nebBuf[ch][(size_t) i]) * mix;
        }
    }

    freeRunPpq = std::fmod (ppq, 8.0);
    playPos.store ((float) (std::fmod (ppq < 0.0 ? ppq + 8.0 : ppq, 8.0) * 4.0));
}

//==============================================================================
//  Patron
//==============================================================================
void TexturaProcessor::clearPattern()
{
    for (auto& c : grid)     c.store (0);
    for (auto& m : modTrack) m.store (0.5f);
}

void TexturaProcessor::randomizePattern()
{
    juce::Random rng;
    clearPattern();

    auto fillBlocks = [&] (int row, float prob, std::initializer_list<int> lens, int hop, int gap)
    {
        int s = 0;
        while (s < numSteps)
        {
            if (rng.nextFloat() < prob)
            {
                const int len = *(lens.begin() + rng.nextInt ((int) lens.size()));
                for (int k = 0; k < len && s + k < numSteps; ++k) setCell (row, s + k, true);
                s += len + gap;
            }
            else s += hop;
        }
    };

    fillBlocks (rowFilter,    0.40f, { 2, 4, 4, 8 }, 4, 0);
    fillBlocks (rowStutter,   0.12f, { 1, 2, 2, 4 }, 2, 1);
    fillBlocks (rowPulsar,    0.12f, { 4, 8 },       4, 4);
    fillBlocks (rowTape,      0.06f, { 2, 3, 4 },    4, 2);
    fillBlocks (rowChorus,    0.15f, { 4, 8, 8 },    4, 0);
    fillBlocks (rowResonator, 0.22f, { 2, 4, 8 },    4, 0);
    fillBlocks (rowDelay,     0.32f, { 1, 1, 2 },    2, 1);
    fillBlocks (rowNebula,    0.15f, { 4, 8 },       4, 2);

    for (int bar = 0; bar < 2; ++bar)                            // "fills" musicales al final de cada compas
        if (rng.nextFloat() < 0.55f)
            for (int k = 14; k < 16; ++k) setCell (rowStutter, bar * 16 + k, true);
    if (rng.nextFloat() < 0.35f)
        for (int k = 30; k < 32; ++k) setCell (rowTape, k, true);

    const float periods[] = { 8.f, 16.f, 32.f };
    const float period = periods[rng.nextInt (3)];
    const float phase  = rng.nextFloat();
    float walk = 0.f;
    for (int i = 0; i < numSteps; ++i)
    {
        walk = juce::jlimit (-0.25f, 0.25f, walk + (rng.nextFloat() - 0.5f) * 0.3f);
        setMod (i, 0.5f + 0.32f * std::sin (juce::MathConstants<float>::twoPi * ((float) i / period + phase)) + walk);
    }
    currentName = "Random"; currentStyle = "Chaos"; currentPreset = -1;
}

//==============================================================================
//  Presets
//==============================================================================
void TexturaProcessor::setRealValue (const juce::String& id, float value)
{
    if (auto* p = apvts.getParameter (id))
        p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void TexturaProcessor::loadPreset (int index)
{
    if (index < 0 || index >= (int) presets.size()) return;
    const auto& pr0 = presets[(size_t) index];

    if (pr0.isUser)
    {
        const auto state = pr0.userState.createCopy();
        apvts.replaceState (state);
        loadPatternFromState (state);
    }
    else
    {
        for (auto* p : getParameters())
            if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (p))
                r->setValueNotifyingHost (r->getDefaultValue());
        for (auto& kv : pr0.params) setRealValue (kv.first, kv.second);

        for (int r = 0; r < numRows; ++r)
            for (int c = 0; c < numSteps; ++c)
                setCell (r, c, (pr0.rows[(size_t) r] >> c) & 1u);
        for (int c = 0; c < numSteps; ++c) setMod (c, pr0.mod[(size_t) c]);
    }
    currentPreset = index;
    currentName = pr0.name;
    currentStyle = pr0.style;
}

void TexturaProcessor::stepPreset (int delta)
{
    const int n = (int) presets.size();
    if (n == 0) return;
    int idx = currentPreset < 0 ? (delta > 0 ? 0 : n - 1) : (currentPreset + delta + n) % n;
    loadPreset (idx);
}

juce::String TexturaProcessor::getCurrentPresetLabel() const
{
    return currentName.isEmpty() ? juce::String ("Init") : currentName;
}

juce::StringArray TexturaProcessor::getStyles() const
{
    juce::StringArray s;
    for (auto& p : presets) s.addIfNotAlreadyThere (p.style);
    s.addIfNotAlreadyThere ("User");
    return s;
}

juce::File TexturaProcessor::getUserPresetDir()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
               .getChildFile ("TexturaFX").getChildFile ("Presets");
}

bool TexturaProcessor::saveUserPreset (const juce::String& name, const juce::String& style)
{
    auto cleanName = juce::File::createLegalFileName (name.trim());
    if (cleanName.isEmpty()) return false;

    auto state = apvts.copyState();
    state.setProperty ("grid", gridToString(), nullptr);
    state.setProperty ("mod",  modToString(),  nullptr);
    state.setProperty ("presetName",  name.trim(), nullptr);
    state.setProperty ("presetStyle", style.isEmpty() ? "User" : style, nullptr);

    auto dir = getUserPresetDir();
    dir.createDirectory();
    if (auto xml = state.createXml())
        if (xml->writeTo (dir.getChildFile (cleanName + ".texpreset")))
        {
            scanUserPresets();
            currentName = name.trim(); currentStyle = style;
            for (int i = factoryCount; i < (int) presets.size(); ++i)
                if (presets[(size_t) i].name == currentName) currentPreset = i;
            return true;
        }
    return false;
}

void TexturaProcessor::scanUserPresets()
{
    presets.resize ((size_t) factoryCount);
    auto files = getUserPresetDir().findChildFiles (juce::File::findFiles, false, "*.texpreset");
    files.sort();
    for (auto& f : files)
        if (auto xml = juce::XmlDocument::parse (f))
        {
            Preset p;
            p.isUser = true;
            p.userState = juce::ValueTree::fromXml (*xml);
            p.name  = p.userState.getProperty ("presetName", f.getFileNameWithoutExtension()).toString();
            p.style = p.userState.getProperty ("presetStyle", "User").toString();
            const auto g = p.userState.getProperty ("grid").toString();
            if (g.length() == numRows * numSteps)
                for (int r = 0; r < numRows; ++r)
                    for (int c = 0; c < numSteps; ++c)
                        if (g[r * numSteps + c] == '1') p.rows[(size_t) r] |= (1u << c);
            const auto m = juce::StringArray::fromTokens (p.userState.getProperty ("mod").toString(), ",", "");
            for (int c = 0; c < numSteps; ++c) p.mod[(size_t) c] = (m.size() == numSteps) ? m[c].getFloatValue() : 0.5f;
            presets.push_back (std::move (p));
        }
}

//==============================================================================
//  Estado (FL Studio guarda esto dentro del proyecto)
//==============================================================================
juce::String TexturaProcessor::gridToString() const
{
    juce::String s;
    for (int i = 0; i < numRows * numSteps; ++i)
        s << (grid[(size_t) i].load() != 0 ? '1' : '0');
    return s;
}

juce::String TexturaProcessor::modToString() const
{
    juce::StringArray a;
    for (int i = 0; i < numSteps; ++i) a.add (juce::String (getMod (i), 3));
    return a.joinIntoString (",");
}

void TexturaProcessor::loadPatternFromState (const juce::ValueTree& state)
{
    const auto g = state.getProperty ("grid").toString();
    if (g.length() == numRows * numSteps)
        for (int i = 0; i < numRows * numSteps; ++i)
            grid[(size_t) i].store (g[i] == '1' ? 1 : 0);

    const auto m = juce::StringArray::fromTokens (state.getProperty ("mod").toString(), ",", "");
    if (m.size() == numSteps)
        for (int i = 0; i < numSteps; ++i) setMod (i, m[i].getFloatValue());

    currentName  = state.getProperty ("presetName",  currentName).toString();
    currentStyle = state.getProperty ("presetStyle", currentStyle).toString();
}

void TexturaProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("grid", gridToString(), nullptr);
    state.setProperty ("mod",  modToString(),  nullptr);
    state.setProperty ("presetName",  currentName,  nullptr);
    state.setProperty ("presetStyle", currentStyle, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void TexturaProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            const auto tree = juce::ValueTree::fromXml (*xml);
            apvts.replaceState (tree);
            loadPatternFromState (tree);
            currentPreset = -1;
        }
}

//==============================================================================
juce::AudioProcessorEditor* TexturaProcessor::createEditor()
{
    return new TexturaEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new TexturaProcessor();
}
