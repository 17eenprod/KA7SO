#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>

struct Spec { const char* id; const char* name; float lo, hi, step; };
static const Spec specs[] = {
  {"drive","Tape drive",1,8,0.01f}, {"tone","Vintage tone",800,18000,1},
  {"harm1","Harmony 1 (st)",-12,12,1}, {"harm2","Harmony 2 (st)",-12,12,1},
  {"harmMix","Harmony mix",0,1,0.01f}, {"width","Double / width",0,1,0.01f},
  {"div","Delay time",0,3,1}, {"feedback","Echo repeats",0,0.85f,0.01f},
  {"delayMix","Echo mix",0,1,0.01f}, {"size","Room size",0,1,0.01f},
  {"reverb","Reverb mix",0,1,0.01f}, {"output","Output (dB)",-18,12,0.1f}, {"mix","Mix",0,1,0.01f}};
constexpr int numParams = 13, numPresets = 7;
static const char* presetNames[numPresets] = {"17een Dream","MAWA Vibes","Melodic Rap",
  "Dark Cinema","Soca Energy","Vintage Soul","Radio Ready"};
static const float presets[numPresets][numParams] = {
  {1.4f,16000, 7,12,0.20f,0.70f,0,0.45f,0.25f,0.85f,0.45f,-1,1},
  {3.5f, 4500,-12,0,0.30f,0.20f,1,0.40f,0.18f,0.70f,0.25f,-2,1},
  {2.0f,14000, 0,12,0.12f,0.35f,0,0.30f,0.20f,0.45f,0.20f,0,1},
  {1.8f, 9000,-12,7,0.30f,0.60f,0,0.60f,0.30f,0.95f,0.55f,-3,1},
  {1.8f,15000, 4,7,0.35f,0.45f,2,0.40f,0.28f,0.40f,0.18f,-1,1},
  {3.0f, 6000, 0,0,0.00f,0.25f,1,0.20f,0.10f,0.35f,0.15f,0,1},
  {1.6f,17000, 0,0,0.00f,0.15f,1,0.15f,0.08f,0.25f,0.10f,1,1}};
static const juce::StringArray divisions {"1/4","1/8","3/16 (soca)","1/16"};
static const float divisionBeats[] = {1.0f, 0.5f, 0.75f, 0.25f};

static juce::AudioProcessorValueTreeState::ParameterLayout layout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    for (int i = 0; i < numParams; ++i)
    {
        auto& s = specs[i];
        juce::ParameterID id { s.id, 1 };
        if (juce::String(s.id) == "div")
            l.add(std::make_unique<juce::AudioParameterChoice>(id, s.name, divisions, 0));
        else
            l.add(std::make_unique<juce::AudioParameterFloat>(id, s.name,
                  juce::NormalisableRange<float>(s.lo, s.hi, s.step), presets[0][i]));
    }
    return l;
}

// Two-tap delay-line pitch shifter used for the harmony voices
struct Shifter
{
    std::vector<float> buf = std::vector<float>(1 << 15, 0.0f);
    int w = 0; float phase = 0, window = 2000;
    float process(float in, float semitones)
    {
        const int mask = (int) buf.size() - 1;
        buf[(size_t) w] = in;
        phase += (1.0f - std::pow(2.0f, semitones / 12.0f)) / window;
        phase -= std::floor(phase);
        float out = 0;
        for (int t = 0; t < 2; ++t)
        {
            float p = std::fmod(phase + 0.5f * (float) t, 1.0f);
            float r = (float) w - (p * window + 2.0f) + (float) buf.size();
            int i = (int) r; float f = r - (float) i;
            out += std::sin(juce::MathConstants<float>::pi * p)
                 * (buf[(size_t)(i & mask)] * (1 - f) + buf[(size_t)((i + 1) & mask)] * f);
        }
        w = (w + 1) & mask;
        return out;
    }
};

class WavyLab : public juce::AudioProcessor
{
public:
    juce::AudioProcessorValueTreeState state { *this, nullptr, "WAVYLAB", layout() };
    std::atomic<float> levelL { 0 }, levelR { 0 }, levelIn { 0 };
    std::atomic<double> hostBpm { 120.0 };

    WavyLab() : AudioProcessor(BusesProperties()
        .withInput("In", juce::AudioChannelSet::stereo()).withOutput("Out", juce::AudioChannelSet::stereo())) {}

    bool isBusesLayoutSupported(const BusesLayout& b) const override
    {
        return b.getMainInputChannelSet() == juce::AudioChannelSet::stereo()
            && b.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
    }
    void prepareToPlay(double sr, int block) override
    {
        rate = sr;
        juce::dsp::ProcessSpec ps { sr, (juce::uint32) block, 2 };
        filter.prepare(ps); chorus.prepare(ps); reverb.prepare(ps);
        dry.setSize(2, block);
        delay.setMaximumDelayInSamples((int)(sr * 4.0)); delay.prepare(ps);
        for (auto& s : shifters) { s = Shifter(); s.window = (float)(sr * 0.045); }
    }
    void releaseResources() override {}

    void processBlock(juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi) override
    {
        juce::ScopedNoDenormals noDenormals;
        // MIDI CC 20-32 control the thirteen parameters, in list order
        for (const auto meta : midi)
        {
            auto m = meta.getMessage();
            int i = m.isController() ? m.getControllerNumber() - 20 : -1;
            if (i >= 0 && i < numParams)
                state.getParameter(specs[i].id)->setValueNotifyingHost((float) m.getControllerValue() / 127.0f);
        }
        auto v = [this](const char* id) { return state.getRawParameterValue(id)->load(); };

        double bpm = 120.0;
        if (auto* head = getPlayHead())
            if (auto pos = head->getPosition())
                if (auto b = pos->getBpm()) bpm = juce::jmax(20.0, *b);

        hostBpm = bpm;
        const int n = audio.getNumSamples();
        dry.makeCopyOf(audio, true);
        levelIn = audio.getMagnitude(0, n);
        auto* L = audio.getWritePointer(0);
        auto* R = audio.getWritePointer(1);
        const float drive = v("drive"), h1 = v("harm1"), h2 = v("harm2"), hm = v("harmMix");

        filter.setCutoffFrequency(juce::jmin(v("tone"), (float)(rate * 0.45)));
        for (int i = 0; i < n; ++i)
        {
            const float mono = 0.5f * (L[i] + R[i]);
            const float a = shifters[0].process(mono, h1) * hm, b = shifters[1].process(mono, h2) * hm;
            L[i] = filter.processSample(0, std::tanh((L[i] + a) * drive) / std::sqrt(drive));
            R[i] = filter.processSample(1, std::tanh((R[i] + b) * drive) / std::sqrt(drive));
        }

        juce::dsp::AudioBlock<float> block(audio);
        juce::dsp::ProcessContextReplacing<float> context(block);
        chorus.setRate(0.6f); chorus.setDepth(0.25f); chorus.setCentreDelay(14.0f);
        chorus.setFeedback(0.0f); chorus.setMix(v("width") * 0.5f);
        chorus.process(context);

        const float beats = divisionBeats[juce::jlimit(0, 3, (int) v("div"))];
        delay.setDelay(juce::jmin((float)(rate * 3.9), (float)(rate * 60.0 / bpm) * beats));
        const float fb = v("feedback"), dm = v("delayMix");
        for (int ch = 0; ch < 2; ++ch)
        {
            auto* d = audio.getWritePointer(ch);
            for (int i = 0; i < n; ++i)
            {
                const float echo = delay.popSample(ch);
                delay.pushSample(ch, d[i] + echo * fb);
                d[i] += echo * dm;
            }
        }

        juce::dsp::Reverb::Parameters rp;
        rp.roomSize = v("size"); rp.damping = 0.4f; rp.width = 1.0f;
        rp.wetLevel = v("reverb") * 0.4f; rp.dryLevel = 0.5f * (1.0f - v("reverb") * 0.5f);
        reverb.setParameters(rp);
        reverb.process(context);

        const float mix = v("mix");
        audio.applyGain(mix);
        for (int ch = 0; ch < 2; ++ch) audio.addFrom(ch, 0, dry, ch, 0, n, 1.0f - mix);
        audio.applyGain(juce::Decibels::decibelsToGain(v("output")));
        levelL = audio.getMagnitude(0, 0, n);
        levelR = audio.getMagnitude(1, 0, n);
    }

    void loadPreset(int p)
    {
        current = p;
        for (int i = 0; i < numParams; ++i)
        {
            auto* param = state.getParameter(specs[i].id);
            param->setValueNotifyingHost(param->convertTo0to1(presets[p][i]));
        }
    }
    int getNumPrograms() override { return numPresets; }
    int getCurrentProgram() override { return current; }
    void setCurrentProgram(int p) override { if (p != current && p >= 0 && p < numPresets) loadPreset(p); }
    const juce::String getProgramName(int p) override { return presetNames[juce::jlimit(0, numPresets - 1, p)]; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& out) override
    {
        auto tree = state.copyState();
        tree.setProperty("preset", current, nullptr);
        if (auto xml = tree.createXml()) copyXmlToBinary(*xml, out);
    }
    void setStateInformation(const void* data, int size) override
    {
        if (auto xml = getXmlFromBinary(data, size))
        {
            auto tree = juce::ValueTree::fromXml(*xml);
            current = juce::jlimit(0, numPresets - 1, (int) tree.getProperty("preset", 0));
            state.replaceState(tree);
        }
    }
    const juce::String getName() const override { return "KAISO"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;

private:
    int current = 0; double rate = 44100;
    juce::AudioBuffer<float> dry;
    Shifter shifters[2];
    juce::dsp::StateVariableTPTFilter<float> filter;
    juce::dsp::Chorus<float> chorus;
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> delay;
    juce::dsp::Reverb reverb;
};

#include "Editor.h"

juce::AudioProcessorEditor* WavyLab::createEditor() { return new Editor(*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new WavyLab(); }
