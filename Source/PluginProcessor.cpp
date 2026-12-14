#include "PluginProcessor.h"
#include "PluginEditor.h"

using APVTS = juce::AudioProcessorValueTreeState;

//==============================================================================
APVTS::ParameterLayout TexturaProcessor::createLayout()
{
    using F    = juce::AudioParameterFloat;
    using R    = juce::NormalisableRange<float>;
    using Attr = juce::AudioParameterFloatAttributes;

    auto hz  = [] (float v, int) { return v >= 1000.f ? juce::String (v / 1000.f, 2) + " kHz"
                                                      : juce::String (juce::roundToInt (v)) + " Hz"; };
    auto pct = [] (float v, int) { return juce::String (juce::roundToInt (v * 100.f)) + " %"; };
    auto ms  = [] (float v, int) { return juce::String (juce::roundToInt (v)) + " ms"; };
    auto ms1 = [] (float v, int) { return juce::String (v, 1) + " ms"; };
    auto hz2 = [] (float v, int) { return juce::String (v, 2) + " Hz"; };

    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;

    p.push_back (std::make_unique<F> (juce::ParameterID { "cutoff", 1 },     "Filter Cutoff", R (20.f, 20000.f, 0.01f, 0.3f), 900.f,
                                      Attr().withStringFromValueFunction (hz)));
    p.push_back (std::make_unique<F> (juce::ParameterID { "res", 1 },        "Filter Resonance", R (0.f, 1.f, 0.001f), 0.3f,
                                      Attr().withStringFromValueFunction (pct)));
    p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "stutterRate", 1 }, "Stutter Rate",
                                      juce::StringArray { "1/8", "1/16", "1/32" }, 1));
    p.push_back (std::make_unique<F> (juce::ParameterID { "drive", 1 },      "Vinyl Drive", R (0.f, 1.f, 0.001f), 0.4f,
                                      Attr().withStringFromValueFunction (pct)));
    p.push_back (std::make_unique<F> (juce::ParameterID { "tapeStop", 1 },   "Tape Stop", R (0.f, 1.f, 0.001f), 0.6f,
                                      Attr().withStringFromValueFunction (pct)));
    p.push_back (std::make_unique<F> (juce::ParameterID { "delayTime", 1 },  "Delay Time", R (10.f, 1000.f, 0.01f, 0.4f), 375.f,
                                      Attr().withStringFromValueFunction (ms)));
    p.push_back (std::make_unique<F> (juce::ParameterID { "feedback", 1 },   "Feedback", R (0.f, 0.95f, 0.001f), 0.45f,
                                      Attr().withStringFromValueFunction (pct)));
    p.push_back (std::make_unique<F> (juce::ParameterID { "modRate", 1 },    "Mod Rate", R (0.05f, 10.f, 0.01f, 0.4f), 0.4f,
                                      Attr().withStringFromValueFunction (hz2)));
    p.push_back (std::make_unique<F> (juce::ParameterID { "modDepth", 1 },   "Mod Depth", R (0.f, 20.f, 0.01f, 0.5f), 3.f,
                                      Attr().withStringFromValueFunction (ms1)));
    p.push_back (std::make_unique<F> (juce::ParameterID { "tone", 1 },       "Delay Tone", R (400.f, 16000.f, 0.01f, 0.35f), 4500.f,
                                      Attr().withStringFromValueFunction (hz)));
    p.push_back (std::make_unique<F> (juce::ParameterID { "modAmt", 1 },     "Mod Amount", R (0.f, 1.f, 0.001f), 0.6f,
                                      Attr().withStringFromValueFunction (pct)));
    p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "modTarget", 1 }, "Mod Target",
                                      juce::StringArray { "Filter", "Delay Tone", "Both" }, 0));
    p.push_back (std::make_unique<F> (juce::ParameterID { "mix", 1 },        "Dry/Wet", R (0.f, 1.f, 0.001f), 1.0f,
                                      Attr().withStringFromValueFunction (pct)));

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

    pCutoff      = apvts.getRawParameterValue ("cutoff");
    pRes         = apvts.getRawParameterValue ("res");
    pStutterRate = apvts.getRawParameterValue ("stutterRate");
    pDrive       = apvts.getRawParameterValue ("drive");
    pTapeStop    = apvts.getRawParameterValue ("tapeStop");
    pDelayTime   = apvts.getRawParameterValue ("delayTime");
    pFeedback    = apvts.getRawParameterValue ("feedback");
    pModRate     = apvts.getRawParameterValue ("modRate");
    pModDepth    = apvts.getRawParameterValue ("modDepth");
    pTone        = apvts.getRawParameterValue ("tone");
    pModAmt      = apvts.getRawParameterValue ("modAmt");
    pModTarget   = apvts.getRawParameterValue ("modTarget");
    pMix         = apvts.getRawParameterValue ("mix");

    loadDefaultPattern();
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

    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) juce::jmax (1, samplesPerBlock), 2 };
    filter.prepare (spec);
    filter.setType (juce::dsp::StateVariableTPTFilterType::lowpass);
    filter.reset();

    const int big = (int) (sampleRate * 4.0) + 16;
    for (int ch = 0; ch < 2; ++ch)
    {
        stutRing[(size_t) ch].init (big);
        tapeRing[(size_t) ch].init (big);
        delayRing[(size_t) ch].init ((int) (sampleRate * 1.5) + 16);
    }
    capSize = (int) (sampleRate * 2.0);
    for (auto& c : cap) c.assign ((size_t) capSize, 0.f);
    capLen = 0; stutPos = 0; hasCapture = false;

    for (auto& g : rowGain) { g.reset (sampleRate, 0.005); g.setCurrentAndTargetValue (0.f); }   // rampa de 5 ms
    smMod.reset (sampleRate, 0.015);      smMod.setCurrentAndTargetValue (0.5f);
    smTime.reset (sampleRate, 0.05);      smTime.setCurrentAndTargetValue (pDelayTime->load());
    smFeedback.reset (sampleRate, 0.02);  smFeedback.setCurrentAndTargetValue (pFeedback->load());
    smMix.reset (sampleRate, 0.02);       smMix.setCurrentAndTargetValue (pMix->load());
    smTone.reset (sampleRate, 0.02);      smTone.setCurrentAndTargetValue (pTone->load());
    smCutoff.reset (sampleRate, 0.02);    smCutoff.setCurrentAndTargetValue (pCutoff->load());

    lastStep = -1;
    prevOn.fill (false);
    tapeDelay = 0.f; tapeSpeed = 1.f; wowPhase = flutterPhase = 0.f; crackleEnv = 0.f;
    lpState[0] = lpState[1] = 0.f;
    lfoPhase = 0.f;
}

//==============================================================================
void TexturaProcessor::triggerStutter (int rateIdx, double beatSamples)
{
    static const double divisions[3] = { 0.5, 0.25, 0.125 };       // 1/8, 1/16, 1/32 (en negras)
    int len = (int) std::round (beatSamples * divisions[juce::jlimit (0, 2, rateIdx)]);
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
    if (numCh == 0) return;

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

    // ---------- parametros del bloque ----------
    smCutoff.setTargetValue (juce::jmax (20.f, pCutoff->load()));
    smTone.setTargetValue (pTone->load());
    smTime.setTargetValue (pDelayTime->load());
    smFeedback.setTargetValue (pFeedback->load());
    smMix.setTargetValue (pMix->load());

    const float res      = pRes->load();
    filter.setResonance (0.6f + res * res * 9.4f);
    const float drive    = pDrive->load();
    const float tapeAmt  = pTapeStop->load();
    const float depthMs  = pModDepth->load();
    const float lfoInc   = pModRate->load() / (float) sr;
    const float modAmt   = pModAmt->load();
    const int   modTgt   = (int) pModTarget->load();          // 0 filtro, 1 tono delay, 2 ambos
    const int   rateIdx  = juce::jlimit (0, 2, (int) pStutterRate->load());

    const float k          = 1.f + drive * 4.f;
    const float invSqrtK   = 1.f / std::sqrt (k);
    const float tau        = (float) juce::jlimit (0.05, 0.6, 60.0 / bpm * 0.6);
    const float fallCoef   = 1.f - std::exp (-1.f / (tau * (float) sr));
    const float riseCoef   = 1.f - std::exp (-1.f / (0.04f * (float) sr));
    const float maxTape    = (float) tapeRing[0].size - 8.f;
    const float maxDelay   = (float) delayRing[0].size - 8.f;
    const float twoPi      = juce::MathConstants<float>::twoPi;
    const float wowInc     = twoPi * 0.6f / (float) sr;
    const float flutInc    = twoPi * 7.5f / (float) sr;
    const float wowDepth   = 0.0012f * (float) sr;
    const float flutDepth  = 0.00004f * (float) sr;
    const float maxCut     = 0.45f * (float) sr;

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
        const float gT = rowGain[rowTape].getNextValue();
        const float gD = rowGain[rowDelay].getNextValue();

        // modulacion por paso
        const float modOct = (smMod.getNextValue() - 0.5f) * 2.f * modAmt * 4.f;      // +-4 octavas
        float cutoff = smCutoff.getNextValue();
        float tone   = smTone.getNextValue();
        if (modTgt != 1) cutoff *= std::exp2 (modOct);
        if (modTgt != 0) tone   *= std::exp2 (modOct);
        cutoff = juce::jlimit (20.f, maxCut, cutoff);
        tone   = juce::jlimit (100.f, maxCut, tone);
        filter.setCutoffFrequency (cutoff);
        const float toneCoef = 1.f - std::exp (-twoPi * tone / (float) sr);

        const float timeMs = smTime.getNextValue();
        const float fb     = smFeedback.getNextValue();
        const float mix    = smMix.getNextValue();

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
        wowPhase += wowInc;     if (wowPhase > twoPi)     wowPhase -= twoPi;
        flutterPhase += flutInc; if (flutterPhase > twoPi) flutterPhase -= twoPi;
        const float wowOff = gT * (wowDepth * (0.5f + 0.5f * std::sin (wowPhase))
                                   + flutDepth * (0.5f + 0.5f * std::sin (flutterPhase)));

        // ---- crujido de vinilo (solo audible con el bloque Tape activo)
        if (audioRandom.nextFloat() < drive * 0.00012f)
            crackleEnv = (audioRandom.nextFloat() * 2.f - 1.f) * 0.3f;
        crackleEnv *= 0.985f;
        const float crackle = crackleEnv + (audioRandom.nextFloat() - 0.5f) * 0.0015f * drive;

        // ---- ventana de los bordes del bucle del stutter
        float stutWin = 0.f;
        if (hasCapture)
        {
            const int fade = juce::jmax (1, juce::jmin (96, capLen / 4));
            const int e    = juce::jmin (stutPos, capLen - 1 - stutPos);
            stutWin = e >= fade ? 1.f : (float) e / (float) fade;
        }

        for (int ch = 0; ch < numCh; ++ch)
        {
            auto* data = buffer.getWritePointer (ch);
            const size_t c = (size_t) ch;
            const float in = data[i];

            // 1) FILTER (siempre corriendo; se mezcla con rampa de 5 ms)
            const float filtered = filter.processSample (ch, in);
            const float s1 = in + gF * (filtered - in);

            // 2) STUTTER
            stutRing[c].push (s1);
            const float st = hasCapture ? cap[c][(size_t) stutPos] * stutWin : s1;
            const float s2 = s1 + gS * (st - s1);

            // 3) TAPE / VINYL
            tapeRing[c].push (s2);
            const float y   = tapeRing[c].read (1.f + tapeDelay + wowOff);
            const float sat = std::tanh (y * k) * invSqrtK;
            const float s3  = y + gT * (sat - y + crackle);

            // 4) MOD DELAY  (envio paralelo: su cola sigue sonando aunque gD baje a 0)
            const float lfo = std::sin (twoPi * (lfoPhase + (ch == 1 ? 0.25f : 0.f))) * depthMs;
            const float dSamp = juce::jlimit (2.f, maxDelay, (timeMs + lfo) * (float) sr * 0.001f);
            const float delayed = delayRing[c].read (dSamp);
            lpState[ch] += toneCoef * (delayed - lpState[ch]);
            const float wetD = lpState[ch];
            const float v = s3 * gD + wetD * fb;
            delayRing[c].push (v / (1.f + 0.15f * std::abs (v)));                   // limitador suave en el lazo

            // mezcla final (latencia 0)
            data[i] = in * (1.f - mix) + (s3 + wetD) * mix;
        }

        if (hasCapture && ++stutPos >= capLen) stutPos = 0;
        lfoPhase += lfoInc;
        if (lfoPhase >= 1.f) lfoPhase -= 1.f;
    }

    freeRunPpq = std::fmod (ppq, 8.0);
    playPos.store ((float) (std::fmod (ppq < 0.0 ? ppq + 8.0 : ppq, 8.0) * 4.0));
}

//==============================================================================
//  Patron: limpiar, por defecto, aleatorio
//==============================================================================
void TexturaProcessor::clearPattern()
{
    for (auto& c : grid)     c.store (0);
    for (auto& m : modTrack) m.store (0.5f);
}

void TexturaProcessor::loadDefaultPattern()
{
    clearPattern();
    const int f[] = { 4, 5, 6, 7, 12, 13, 14, 15, 20, 21, 22, 23, 28, 29, 30 };
    const int s[] = { 12, 13, 28, 29 };
    const int t[] = { 30, 31 };
    const int d[] = { 0, 6, 10, 16, 22, 26 };
    for (int v : f) setCell (rowFilter,  v, true);
    for (int v : s) setCell (rowStutter, v, true);
    for (int v : t) setCell (rowTape,    v, true);
    for (int v : d) setCell (rowDelay,   v, true);
    for (int i = 0; i < numSteps; ++i)
        setMod (i, 0.5f + 0.38f * std::sin (juce::MathConstants<float>::twoPi * (float) i / 16.f));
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

    fillBlocks (rowFilter,  0.50f, { 2, 4, 4, 8 }, 4, 0);      // bloques largos, alineados a negras
    fillBlocks (rowStutter, 0.14f, { 1, 2, 2, 4 }, 2, 1);      // rafagas cortas y escasas
    fillBlocks (rowTape,    0.07f, { 2, 3, 4 },    4, 2);      // muy ocasional
    fillBlocks (rowDelay,   0.35f, { 1, 1, 2 },    2, 1);      // golpes sueltos

    // "fills" musicales al final de cada compas
    for (int bar = 0; bar < 2; ++bar)
        if (rng.nextFloat() < 0.55f)
            for (int k = 14; k < 16; ++k) setCell (rowStutter, bar * 16 + k, true);
    if (rng.nextFloat() < 0.35f)
        for (int k = 30; k < 32; ++k) setCell (rowTape, k, true);

    // curva de modulacion suave
    const float periods[] = { 8.f, 16.f, 32.f };
    const float period = periods[rng.nextInt (3)];
    const float phase  = rng.nextFloat();
    float walk = 0.f;
    for (int i = 0; i < numSteps; ++i)
    {
        walk = juce::jlimit (-0.25f, 0.25f, walk + (rng.nextFloat() - 0.5f) * 0.3f);
        setMod (i, 0.5f + 0.32f * std::sin (juce::MathConstants<float>::twoPi * ((float) i / period + phase)) + walk);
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
}

void TexturaProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("grid", gridToString(), nullptr);
    state.setProperty ("mod",  modToString(),  nullptr);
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
