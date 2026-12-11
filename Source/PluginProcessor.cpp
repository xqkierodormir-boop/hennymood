#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

StringArray HennyMoodAudioProcessor::getKeyNames()
{
    return { "C", "C#/Db", "D", "D#/Eb", "E", "F", "F#/Gb", "G", "G#/Ab", "A", "A#/Bb", "B" };
}

AudioProcessorValueTreeState::ParameterLayout HennyMoodAudioProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "mix", 1 }, "Mix",
                                                  NormalisableRange<float> (0.0f, 100.0f, 1.0f), 100.0f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "tune", 1 }, "Tune",
                                                  NormalisableRange<float> (0.0f, 100.0f, 1.0f), 70.0f));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "key", 1 }, "Key", getKeyNames(), 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "scale", 1 }, "Input Type",
                                                   StringArray { "Minor", "Major" }, 0));
    return l;
}

HennyMoodAudioProcessor::HennyMoodAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", AudioChannelSet::stereo(), true)
                          .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    mixParam   = apvts.getRawParameterValue ("mix");
    tuneParam  = apvts.getRawParameterValue ("tune");
    keyParam   = apvts.getRawParameterValue ("key");
    scaleParam = apvts.getRawParameterValue ("scale");
}

bool HennyMoodAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo())
        return false;
    return out == layouts.getMainInputChannelSet();
}

// ---------------------------------------------------------------------------
float HennyMoodAudioProcessor::Shifter::read (float delay) const
{
    const float p = (float) w - delay;
    const float fl = std::floor (p);
    const float frac = p - fl;
    const int i0 = (int) fl;
    const float a = buf[(size_t) (i0 & mask)];
    const float b = buf[(size_t) ((i0 + 1) & mask)];
    return a + frac * (b - a);
}

float HennyMoodAudioProcessor::Shifter::process (float in, float ratio, float L)
{
    buf[(size_t) w] = in;

    d += 1.0f - ratio;
    if (d >= L)  d -= L;
    if (d < 0.0f) d += L;

    float d2 = d + 0.5f * L;
    if (d2 >= L) d2 -= L;

    const float F = 0.25f * L;
    const float x = jmin (1.0f, jmin (d / F, (L - d) / F));
    const float s = std::sin (1.5707963f * jmax (0.0f, x));
    const float g1 = s * s;
    const float g2 = 1.0f - g1;

    const float out = g1 * read (d) + g2 * read (d2);
    w = (w + 1) & mask;
    return out;
}

// ---------------------------------------------------------------------------
void HennyMoodAudioProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    decim = jmax (1, roundToInt (sr / 12000.0));
    dsRate = sr / decim;
    tauMin = jmax (2, (int) (dsRate / 1000.0));
    tauMax = (int) (dsRate / 70.0);

    dsRing.assign ((size_t) ringSize, 0.0f);
    analysis.assign ((size_t) (analysisWindow + tauMax + 2), 0.0f);
    diffv.assign ((size_t) (tauMax + 2), 0.0f);
    cmnd.assign ((size_t) (tauMax + 2), 0.0f);
    dsPos = 0; dsCount = 0; hopCounter = 0; unvoicedCount = 0; dsAccum = 0.0f;

    winLen = jmin (6000.0f, (float) (0.03 * sr));
    for (int c = 0; c < 2; ++c)
    {
        shifters[c].reset();
        dryBuf[c].assign ((size_t) Shifter::size, 0.0f);
    }
    dryW = 0;
    dryDelay = (int) (winLen * 0.5f);
    setLatencySamples (dryDelay);

    shiftSemis = 0.0f;
    targetShift = 0.0f;
}

// ---------------------------------------------------------------------------
void HennyMoodAudioProcessor::pushToDetector (float x)
{
    dsAccum += x;
    if (++dsCount < decim)
        return;

    dsRing[(size_t) dsPos] = dsAccum / (float) decim;
    dsPos = (dsPos + 1) & ringMask;
    dsAccum = 0.0f;
    dsCount = 0;

    if (++hopCounter >= hopSize)
    {
        hopCounter = 0;
        updateTarget (detectPitchHz());
    }
}

float HennyMoodAudioProcessor::detectPitchHz()
{
    const int W = analysisWindow;
    const int N = W + tauMax + 1;

    for (int i = 0; i < N; ++i)
        analysis[(size_t) i] = dsRing[(size_t) ((dsPos - N + i) & ringMask)];

    float energy = 0.0f;
    for (int i = 0; i < W; ++i)
        energy += analysis[(size_t) i] * analysis[(size_t) i];
    if (std::sqrt (energy / (float) W) < 0.004f)
        return 0.0f;

    for (int tau = 1; tau <= tauMax; ++tau)
    {
        float sum = 0.0f;
        for (int j = 0; j < W; ++j)
        {
            const float dd = analysis[(size_t) j] - analysis[(size_t) (j + tau)];
            sum += dd * dd;
        }
        diffv[(size_t) tau] = sum;
    }

    cmnd[0] = 1.0f;
    float running = 0.0f;
    for (int tau = 1; tau <= tauMax; ++tau)
    {
        running += diffv[(size_t) tau];
        cmnd[(size_t) tau] = diffv[(size_t) tau] * (float) tau / jmax (running, 1.0e-9f);
    }

    int found = -1;
    for (int tau = tauMin; tau < tauMax; ++tau)
    {
        if (cmnd[(size_t) tau] < 0.15f)
        {
            while (tau + 1 < tauMax && cmnd[(size_t) (tau + 1)] < cmnd[(size_t) tau])
                ++tau;
            found = tau;
            break;
        }
    }
    if (found < 0)
        return 0.0f;

    float tauF = (float) found;
    if (found > 1 && found < tauMax)
    {
        const float s0 = cmnd[(size_t) (found - 1)];
        const float s1 = cmnd[(size_t) found];
        const float s2 = cmnd[(size_t) (found + 1)];
        const float denom = 2.0f * (2.0f * s1 - s2 - s0);
        if (std::abs (denom) > 1.0e-9f)
            tauF += (s2 - s0) / denom;
    }
    return (float) dsRate / tauF;
}

void HennyMoodAudioProcessor::updateTarget (float hz)
{
    if (hz < 50.0f || hz > 1200.0f)
    {
        if (++unvoicedCount > 4)
            targetShift = 0.0f;
        return;
    }
    unvoicedCount = 0;

    static const bool major[12] = { true, false, true, false, true, true, false, true, false, true, false, true };
    static const bool minor[12] = { true, false, true, true, false, true, false, true, true, false, true, false };
    const bool* scale = (scaleIdx == 1) ? major : minor;

    const float midi = 69.0f + 12.0f * std::log2 (hz / 440.0f);
    const int base = (int) std::floor (midi);

    float bestDist = 1.0e9f;
    int best = base;
    for (int n = base - 2; n <= base + 3; ++n)
    {
        const int pc = (((n - keyIdx) % 12) + 12) % 12;
        if (! scale[pc])
            continue;
        const float dist = std::abs (midi - (float) n);
        if (dist < bestDist) { bestDist = dist; best = n; }
    }
    targetShift = (float) best - midi;
}

// ---------------------------------------------------------------------------
void HennyMoodAudioProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;

    const int numCh = jmin (2, buffer.getNumChannels());
    const int n = buffer.getNumSamples();
    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c)
        buffer.clear (c, 0, n);
    if (numCh == 0)
        return;

    const float mix  = mixParam->load() * 0.01f;
    const float tune = tuneParam->load() * 0.01f;
    keyIdx   = (int) keyParam->load();
    scaleIdx = (int) scaleParam->load();

    // tune 0% = lento y natural (400 ms), tune 100% = instantaneo y robotico (1 ms)
    const float tauMs = 400.0f * std::pow (0.0025f, tune);
    const float coef = 1.0f - std::exp (-1.0f / (tauMs * 0.001f * (float) sr));

    float* ch[2] = { nullptr, nullptr };
    for (int c = 0; c < numCh; ++c)
        ch[c] = buffer.getWritePointer (c);

    for (int i = 0; i < n; ++i)
    {
        float in[2] = { 0.0f, 0.0f };
        float mono = 0.0f;
        for (int c = 0; c < numCh; ++c) { in[c] = ch[c][i]; mono += in[c]; }
        mono /= (float) numCh;

        pushToDetector (mono);

        shiftSemis += coef * (targetShift - shiftSemis);
        const float ratio = std::exp2 (shiftSemis / 12.0f);

        for (int c = 0; c < numCh; ++c)
        {
            const float wet = shifters[c].process (in[c], ratio, winLen);
            dryBuf[c][(size_t) dryW] = in[c];
            const float dry = dryBuf[c][(size_t) ((dryW - dryDelay) & Shifter::mask)];
            ch[c][i] = dry * (1.0f - mix) + wet * mix;
        }
        dryW = (dryW + 1) & Shifter::mask;
    }
}

// ---------------------------------------------------------------------------
AudioProcessorEditor* HennyMoodAudioProcessor::createEditor()
{
    return new HennyMoodAudioProcessorEditor (*this);
}

void HennyMoodAudioProcessor::getStateInformation (MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void HennyMoodAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new HennyMoodAudioProcessor();
}
