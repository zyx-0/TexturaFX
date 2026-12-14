#include "PluginProcessor.h"

using APVTS = juce::AudioProcessorValueTreeState;

APVTS::ParameterLayout TexturaProcessor::createLayout()
{
    using F = juce::AudioParameterFloat;
    using R = juce::NormalisableRange<float>;
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;

    p.push_back (std::make_unique<F> (juce::ParameterID { "time", 1 },     "Time (ms)",    R (5.f, 1000.f, 0.01f, 0.4f), 250.f));
    p.push_back (std::make_unique<F> (juce::ParameterID { "feedback", 1 }, "Feedback",     R (0.f, 0.95f, 0.001f), 0.45f));
    p.push_back (std::make_unique<F> (juce::ParameterID { "lfoRate", 1 },  "Mod Rate (Hz)",R (0.02f, 20.f, 0.01f, 0.4f), 0.5f));
    p.push_back (std::make_unique<F> (juce::ParameterID { "lfoDepth", 1 }, "Mod Depth (ms)",R (0.f, 30.f, 0.01f, 0.5f), 4.f));
    p.push_back (std::make_unique<F> (juce::ParameterID { "cutoff", 1 },   "Tone (Hz)",    R (200.f, 20000.f, 1.f, 0.3f), 5000.f));
    p.push_back (std::make_unique<F> (juce::ParameterID { "drive", 1 },    "Drive",        R (0.f, 1.f, 0.001f), 0.2f));
    p.push_back (std::make_unique<F> (juce::ParameterID { "mix", 1 },      "Mix",          R (0.f, 1.f, 0.001f), 0.35f));

    return { p.begin(), p.end() };
}

TexturaProcessor::TexturaProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
}

void TexturaProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) samplesPerBlock, 2 };
    delay.prepare (spec);
    delay.reset();

    auto get = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    smTime.reset (sampleRate, 0.05);     smTime.setCurrentAndTargetValue (get ("time"));
    smMix.reset (sampleRate, 0.02);      smMix.setCurrentAndTargetValue (get ("mix"));
    smFeedback.reset (sampleRate, 0.02); smFeedback.setCurrentAndTargetValue (get ("feedback"));
    smCutoff.reset (sampleRate, 0.02);   smCutoff.setCurrentAndTargetValue (get ("cutoff"));
    smDrive.reset (sampleRate, 0.02);    smDrive.setCurrentAndTargetValue (get ("drive"));

    lpState[0] = lpState[1] = 0.f;
    lfoPhase = 0.f;
}

bool TexturaProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        && l.getMainInputChannelSet()  == juce::AudioChannelSet::stereo();
}

void TexturaProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numCh = juce::jmin (buffer.getNumChannels(), 2);
    const int numSamples = buffer.getNumSamples();

    auto get = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    smTime.setTargetValue (get ("time"));
    smMix.setTargetValue (get ("mix"));
    smFeedback.setTargetValue (get ("feedback"));
    smCutoff.setTargetValue (get ("cutoff"));
    smDrive.setTargetValue (get ("drive"));
    const float lfoInc   = get ("lfoRate") / (float) sr;
    const float depthMs  = get ("lfoDepth");
    const float maxDelay = 384000.f - 2.f;

    for (int i = 0; i < numSamples; ++i)
    {
        const float timeMs = smTime.getNextValue();
        const float mix    = smMix.getNextValue();
        const float fb     = smFeedback.getNextValue();
        const float cutoff = smCutoff.getNextValue();
        const float drive  = smDrive.getNextValue();
        const float a      = 1.f - std::exp (-juce::MathConstants<float>::twoPi * cutoff / (float) sr);
        const float gain   = 1.f + drive * 8.f;

        for (int ch = 0; ch < numCh; ++ch)
        {
            // LFO desfasado entre canales = movimiento estereo
            const float ph  = lfoPhase + (ch == 1 ? 0.25f : 0.f);
            const float mod = std::sin (juce::MathConstants<float>::twoPi * ph) * depthMs;
            const float dSamples = juce::jlimit (1.f, maxDelay, (timeMs + mod) * (float) sr * 0.001f);

            auto* data = buffer.getWritePointer (ch);
            const float in = data[i];

            float wet = delay.popSample (ch, dSamples, ch == numCh - 1);
            lpState[ch] += a * (wet - lpState[ch]);          // filtro en el feedback
            wet = lpState[ch];

            // saturacion en el lazo de feedback (textura)
            const float fbSig = std::tanh ((in + wet * fb) * gain) / std::tanh (gain);
            delay.pushSample (ch, fbSig);

            data[i] = in * (1.f - mix) + wet * mix;
        }

        lfoPhase += lfoInc;
        if (lfoPhase >= 1.f) lfoPhase -= 1.f;
    }
}

juce::AudioProcessorEditor* TexturaProcessor::createEditor()
{
    return new juce::GenericAudioProcessorEditor (*this);   // GUI propia mas adelante
}

void TexturaProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void TexturaProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new TexturaProcessor();
}
