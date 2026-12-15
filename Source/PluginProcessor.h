#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <vector>

//==============================================================================
//  TexturaFX v0.3 - secuenciador de efectos de 32 pasos, 8 carriles
//
//  Serie:  Filter > Stutter > Pulsar > Tape/Vinyl > Chorus > Resonator
//  Envios paralelos (su cola sigue sonando): Resonator (excitacion), Delay, Nebula (reverb)
//==============================================================================
class TexturaProcessor : public juce::AudioProcessor
{
public:
    static constexpr int numRows  = 8;
    static constexpr int numSteps = 32;
    enum Row { rowFilter = 0, rowStutter, rowPulsar, rowTape, rowChorus, rowResonator, rowDelay, rowNebula };

    //--- preset (de fabrica o de usuario)
    struct Preset
    {
        juce::String name, style, key;
        std::array<uint32_t, numRows> rows {};
        std::array<float, numSteps>   mod {};
        std::vector<std::pair<juce::String, float>> params;   // valores reales sobre los defaults (fabrica)
        juce::ValueTree userState;                            // estado completo (usuario)
        bool isUser = false;
    };

    TexturaProcessor();
    ~TexturaProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "TexturaFX"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 6.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // ---- Patron (GUI y audio comparten atomicos: sin bloqueos) ----
    bool  getCell (int row, int col) const noexcept
    {
        return grid[(size_t) (row * numSteps + col)].load (std::memory_order_relaxed) != 0;
    }
    void  setCell (int row, int col, bool on) noexcept
    {
        grid[(size_t) (row * numSteps + col)].store (on ? 1 : 0, std::memory_order_relaxed);
    }
    float getMod (int col) const noexcept { return modTrack[(size_t) col].load (std::memory_order_relaxed); }
    void  setMod (int col, float v) noexcept
    {
        modTrack[(size_t) col].store (juce::jlimit (0.f, 1.f, v), std::memory_order_relaxed);
    }

    void clearPattern();
    void randomizePattern();

    // ---- Presets ----
    int  getNumPresets() const { return (int) presets.size(); }
    const Preset& getPreset (int i) const { return presets[(size_t) i]; }
    void loadPreset (int index);
    void stepPreset (int delta);
    int  getCurrentPresetIndex() const { return currentPreset; }
    juce::String getCurrentPresetLabel() const;
    juce::StringArray getStyles() const;
    bool saveUserPreset (const juce::String& name, const juce::String& style);
    void scanUserPresets();
    static juce::File getUserPresetDir();

    // ---- Info para la GUI ----
    std::atomic<float> playPos     { 0.f };     // posicion en pasos, 0..32 (fraccionaria)
    std::atomic<bool>  hostPlaying { false };

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static std::vector<Preset> makeFactoryPresets();     // FactoryPresets.cpp

    juce::String gridToString() const;
    juce::String modToString() const;
    void loadPatternFromState (const juce::ValueTree& state);
    void setRealValue (const juce::String& id, float value);

    void triggerStutter (int rateIdx, double beatSamples);

    //--- buffer circular con lectura fraccionaria (d = muestras atras; d=1 -> la ultima escrita)
    struct Ring
    {
        std::vector<float> buf;
        int size = 0, w = 0;

        void init (int n) { buf.assign ((size_t) n, 0.f); size = n; w = 0; }
        void push (float x) noexcept { buf[(size_t) w] = x; if (++w >= size) w = 0; }
        float at (int d) const noexcept
        {
            int i = w - d; if (i < 0) i += size;
            return buf[(size_t) i];
        }
        float read (float d) const noexcept
        {
            d = juce::jlimit (1.f, (float) (size - 3), d);
            const int di = (int) d;
            const float fr = d - (float) di;
            return at (di) * (1.f - fr) + at (di + 1) * fr;
        }
    };
    struct Comb { Ring ring; float lp = 0.f; };

    // patron
    std::array<std::atomic<uint8_t>, numRows * numSteps> grid;
    std::array<std::atomic<float>, numSteps> modTrack;

    // presets
    std::vector<Preset> presets;
    int factoryCount = 0, currentPreset = -1;
    juce::String currentName, currentStyle;

    // parametros (punteros cacheados)
    struct Params
    {
        std::atomic<float> *cutoff, *res, *filterType, *stutterRate, *stutterDir, *pulsarRate, *pulsarDepth,
            *pulsarShape, *drive, *tapeStop, *wow, *dust, *chorusRate, *chorusDepth, *chorusMix, *resKey,
            *resChord, *resOct, *resDecay, *resTone, *delayTime, *feedback, *modRate, *modDepth, *tone,
            *nebSize, *nebDamp, *nebLevel, *mix, *modAmt, *modTarget;
    } pr {};

    // DSP
    double sr = 44100.0, lastBpm = 120.0, freeRunPpq = 0.0;
    int    lastStep = -1;
    std::array<bool, numRows> prevOn {};

    juce::dsp::StateVariableTPTFilter<float> filter;
    int lastFilterType = -1;

    std::array<Ring, 2> stutRing, tapeRing, delayRing, chorusRing;
    std::array<std::array<Comb, 4>, 2> combs;
    float combCur[4] { -1.f, -1.f, -1.f, -1.f };
    std::array<std::vector<float>, 2> cap;
    int capSize = 0, capLen = 0, stutPos = 0;
    bool hasCapture = false;

    float tapeDelay = 0.f, tapeSpeed = 1.f, wowPhase = 0.f, flutterPhase = 0.f, crackleEnv = 0.f;
    float lpState[2] { 0.f, 0.f };
    float lfoPhase = 0.f, chorusPhase = 0.f, pulsarGain = 1.f;

    juce::Reverb reverb;
    std::array<std::vector<float>, 2> dryBuf, wetBuf, nebBuf;
    std::vector<float> mixBuf;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> rowGain[numRows];
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smMod, smTime, smFeedback, smMix, smTone, smNeb;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> smCutoff;

    juce::Random audioRandom;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TexturaProcessor)
};
