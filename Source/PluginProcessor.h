#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <vector>

//==============================================================================
//  TexturaFX - secuenciador de efectos de 32 pasos
//  Cadena en serie:  Filter -> Stutter -> Tape/Vinyl  ->  (+ Mod Delay en paralelo)
//==============================================================================
class TexturaProcessor : public juce::AudioProcessor
{
public:
    static constexpr int numRows  = 4;
    static constexpr int numSteps = 32;
    enum Row { rowFilter = 0, rowStutter, rowTape, rowDelay };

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
    double getTailLengthSeconds() const override { return 4.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // ---- Patron (lo usan GUI y audio; atomicos => sin bloqueos) ----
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
    void loadDefaultPattern();

    // ---- Info para la GUI ----
    std::atomic<float> playPos     { 0.f };     // posicion en pasos, 0..32 (fraccionaria)
    std::atomic<bool>  hostPlaying { false };

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    juce::String gridToString() const;
    juce::String modToString() const;
    void loadPatternFromState (const juce::ValueTree& state);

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

    // patron
    std::array<std::atomic<uint8_t>, numRows * numSteps> grid;
    std::array<std::atomic<float>, numSteps> modTrack;

    // parametros (punteros cacheados)
    std::atomic<float> *pCutoff, *pRes, *pStutterRate, *pDrive, *pTapeStop, *pDelayTime, *pFeedback,
                       *pModRate, *pModDepth, *pTone, *pModAmt, *pModTarget, *pMix;

    // DSP
    double sr = 44100.0;
    double lastBpm = 120.0;
    double freeRunPpq = 0.0;
    int    lastStep = -1;
    std::array<bool, numRows> prevOn { { false, false, false, false } };

    juce::dsp::StateVariableTPTFilter<float> filter;

    std::array<Ring, 2> stutRing, tapeRing, delayRing;
    std::array<std::vector<float>, 2> cap;
    int capSize = 0, capLen = 0, stutPos = 0;
    bool hasCapture = false;

    float tapeDelay = 0.f, tapeSpeed = 1.f, wowPhase = 0.f, flutterPhase = 0.f;
    float crackleEnv = 0.f;
    float lpState[2] { 0.f, 0.f };
    float lfoPhase = 0.f;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> rowGain[numRows];
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smMod, smTime, smFeedback, smMix, smTone;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> smCutoff;

    juce::Random audioRandom;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TexturaProcessor)
};
