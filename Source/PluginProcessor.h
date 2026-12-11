#pragma once
#include <juce_audio_utils/juce_audio_utils.h>

class HennyMoodAudioProcessor : public juce::AudioProcessor
{
public:
    HennyMoodAudioProcessor();
    ~HennyMoodAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "HENNYMOOD"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::StringArray getKeyNames();

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    // ---- Cambiador de tono (dos lecturas con fundido) ----
    struct Shifter
    {
        static constexpr int size = 8192;
        static constexpr int mask = size - 1;
        std::vector<float> buf;
        int w = 0;
        float d = 0.0f;

        void reset() { buf.assign ((size_t) size, 0.0f); w = 0; d = 0.0f; }
        float read (float delay) const;
        float process (float in, float ratio, float winLen);
    };

    // ---- Detector de tono (YIN) ----
    void pushToDetector (float monoSample);
    float detectPitchHz();
    void updateTarget (float hz);

    static constexpr int ringSize = 4096;
    static constexpr int ringMask = ringSize - 1;
    static constexpr int analysisWindow = 512;
    static constexpr int hopSize = 128;

    double sr = 44100.0;
    int decim = 4;
    double dsRate = 11025.0;
    int tauMin = 11, tauMax = 157;

    std::vector<float> dsRing, analysis, diffv, cmnd;
    int dsPos = 0, dsCount = 0, hopCounter = 0, unvoicedCount = 0;
    float dsAccum = 0.0f;

    int keyIdx = 0, scaleIdx = 0;
    float targetShift = 0.0f, shiftSemis = 0.0f;

    // ---- Cambiador por canal + retardo del audio seco ----
    Shifter shifters[2];
    std::vector<float> dryBuf[2];
    int dryW = 0, dryDelay = 0;
    float winLen = 1000.0f;

    std::atomic<float>* mixParam = nullptr;
    std::atomic<float>* tuneParam = nullptr;
    std::atomic<float>* keyParam = nullptr;
    std::atomic<float>* scaleParam = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HennyMoodAudioProcessor)
};
