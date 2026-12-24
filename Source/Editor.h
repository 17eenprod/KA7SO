#pragma once
#include "BinaryData.h"
// The artwork is the interface: live controls sit on top of it at its native 1536 x 1024

struct Metal : juce::LookAndFeel_V4
{
    void drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override
    {
        auto r = juce::Rectangle<int>(x, y, w, h).toFloat();
        auto c = r.getCentre();
        g.setGradientFill({ juce::Colour(0xff555b66), c.x - 10, c.y - 15, juce::Colour(0xff090a0d), c.x + 20, c.y + 25, true });
        g.fillEllipse(r);
        const float a = start + pos * (end - start), rad = r.getWidth() * 0.5f;
        g.setColour(juce::Colour(0xffdff2ff));
        g.drawLine({ c.getPointOnCircumference(rad * 0.3f, a), c.getPointOnCircumference(rad - 3, a) }, 4);
    }
};

struct Spot : juce::Button
{
    Spot() : juce::Button({}) {}
    void paintButton(juce::Graphics& g, bool over, bool) override
    {
        if (getToggleState() || (over && isEnabled()))
        {
            g.setColour(juce::Colour(0xff2aa0ff).withAlpha(getToggleState() ? 1.0f : 0.5f));
            g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(2), 8, 3);
        }
    }
};

class Panel : public juce::Component, private juce::Timer
{
    struct Knob { const char* id; int x, y, r, labelY; };
    static constexpr int numKnobs = 9;
    const Knob layoutOf[numKnobs] = { {"harm1",254,576,34,617}, {"reverb",1175,360,31,407}, {"div",1269,360,31,407},
        {"width",1362,360,31,407}, {"drive",1176,512,30,559}, {"tone",1362,512,30,559}, {"harmMix",617,787,33,838},
        {"feedback",715,787,33,838}, {"output",1344,797,58,869} };
public:
    Panel(WavyLab& p) : plugin(p), skin(juce::ImageCache::getFromMemory(BinaryData::skin_jpg, BinaryData::skin_jpgSize))
    {
        for (int i = 0; i < numKnobs; ++i)
        {
            auto& k = layoutOf[i];
            auto& s = knobs[i];
            s.setLookAndFeel(&metal);
            s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
            s.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
            s.setBounds(k.x - k.r, k.y - k.r, 2 * k.r, 2 * k.r);
            addAndMakeVisible(s);
            attach[i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.state, k.id, s);
        }
        const int rows[] = {719,746,773,800,825,848,872};
        for (int i = 0; i < numPresets; ++i)
        {
            add(presetRows[i], 936, rows[i] - 12, 252, 24);
            presetRows[i].onClick = [this, i] { plugin.loadPreset(i); };
        }
        add(previous, 1415, 142, 37, 33); add(next, 1459, 142, 37, 33);
        previous.onClick = [this] { plugin.loadPreset((plugin.getCurrentProgram() + numPresets - 1) % numPresets); };
        next.onClick = [this] { plugin.loadPreset((plugin.getCurrentProgram() + 1) % numPresets); };
        add(harmony, 26, 453, 122, 45); add(doubler, 26, 504, 122, 45); add(bypass, 1251, 894, 105, 34);
        harmony.onClick = [this] { toggle("harmMix", 0.25f); };
        doubler.onClick = [this] { toggle("width", 0.5f); };
        bypass.onClick = [this] { toggle("mix", 1.0f); };
        add(save, 980, 894, 90, 30); add(load, 1084, 894, 90, 30);
        save.onClick = [this] { choose(true); };
        load.onClick = [this] { choose(false); };
        setSize(1536, 1024);
        startTimerHz(30);
    }
    ~Panel() override { for (auto& k : knobs) k.setLookAndFeel(nullptr); }

    void paint(juce::Graphics& g) override
    {
        g.drawImage(skin, getLocalBounds().toFloat());
        g.setFont(juce::Font(juce::FontOptions(17.0f, juce::Font::bold)));
        for (int i = 0; i < numKnobs; ++i)
        {
            auto& k = layoutOf[i];
            juce::Rectangle<int> box(k.x - 38, k.labelY - 11, 76, 22);
            g.setColour(juce::Colour(0xff07080b)); g.fillRect(box);
            g.setColour(juce::Colours::white);
            g.drawText(plugin.state.getParameter(k.id)->getCurrentValueAsText(), box, juce::Justification::centred);
        }
        // dim what has no processing behind it yet
        const juce::Rectangle<int> dead[] = { {26,302,122,43}, {26,355,122,42}, {26,402,122,45}, {26,555,122,45},
            {200,262,110,120}, {205,405,100,105}, {1222,465,95,108}, {30,780,405,82}, {32,880,385,38},
            {470,745,95,105}, {780,732,128,135}, {1378,894,108,34} };
        g.setColour(juce::Colours::black.withAlpha(0.65f));
        for (auto r : dead) g.fillRoundedRectangle(r.toFloat(), 10);

        g.setColour(juce::Colour(0xff04101f)); g.fillRect(22, 706, 418, 64);
        g.setColour(juce::Colour(0xff4db8ff));
        for (int i = 0; i < 104; ++i)
        {
            const float h = 1 + juce::jmin(1.0f, history[(size_t)((head + i) % 104)]) * 30;
            g.fillRect(22.0f + i * 4, 738 - h, 2.0f, 2 * h);
        }
        const float levels[] = { plugin.levelIn.load(), juce::jmax(plugin.levelL.load(), plugin.levelR.load()) };
        for (int c = 0; c < 2; ++c)
        {
            const int lit = (int) ((juce::Decibels::gainToDecibels(levels[c]) + 48) / 48 * 40);
            for (int i = 0; i < 40; ++i)
            {
                g.setColour(juce::Colour(i < lit ? (i > 34 ? 0xffff8800 : i > 27 ? 0xffffdd00 : 0xff22ee66) : 0xff141821));
                g.fillRect(1431 + c * 45, 567 - i * 8, 20, 6);
            }
        }
    }
private:
    void add(Spot& b, int x, int y, int w, int h) { b.setBounds(x, y, w, h); addAndMakeVisible(b); }
    void toggle(const char* id, float onValue)
    {
        auto* p = plugin.state.getParameter(id);
        p->beginChangeGesture();
        p->setValueNotifyingHost(p->getValue() > 0.001f ? 0.0f : p->convertTo0to1(onValue));
        p->endChangeGesture();
    }
    void choose(bool saving)
    {
        chooser = std::make_unique<juce::FileChooser>(saving ? "Save preset" : "Load preset",
            juce::File::getSpecialLocation(juce::File::userDocumentsDirectory), "*.kaiso");
        const int flags = juce::FileBrowserComponent::canSelectFiles
            | (saving ? juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting
                      : juce::FileBrowserComponent::openMode);
        chooser->launchAsync(flags, [this, saving](const juce::FileChooser& fc) {
            auto file = fc.getResult();
            if (file == juce::File()) return;
            if (saving)
            {
                if (auto xml = plugin.state.copyState().createXml()) xml->writeTo(file.withFileExtension("kaiso"));
            }
            else if (auto xml = juce::XmlDocument::parse(file))
                if (xml->hasTagName(plugin.state.state.getType().toString()))
                    plugin.state.replaceState(juce::ValueTree::fromXml(*xml));
        });
    }
    void timerCallback() override
    {
        history[(size_t) head] = plugin.levelL.load(); head = (head + 1) % 104;
        auto on = [this](const char* id) { return plugin.state.getRawParameterValue(id)->load() > 0.001f; };
        harmony.setToggleState(on("harmMix"), juce::dontSendNotification);
        doubler.setToggleState(on("width"), juce::dontSendNotification);
        bypass.setToggleState(! on("mix"), juce::dontSendNotification);
        for (int i = 0; i < numPresets; ++i)
            presetRows[i].setToggleState(i == plugin.getCurrentProgram(), juce::dontSendNotification);
        repaint();
    }
    WavyLab& plugin; juce::Image skin; Metal metal;
    juce::Slider knobs[numKnobs];
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attach[numKnobs];
    Spot presetRows[numPresets], previous, next, harmony, doubler, bypass, save, load;
    std::unique_ptr<juce::FileChooser> chooser;
    std::array<float, 104> history {}; int head = 0;
};

class Editor : public juce::AudioProcessorEditor
{
public:
    Editor(WavyLab& p) : AudioProcessorEditor(p), panel(p)
    {
        addAndMakeVisible(panel);
        setResizable(true, true);
        setResizeLimits(768, 512, 1536, 1024);
        getConstrainer()->setFixedAspectRatio(1.5);
        setSize(1152, 768);
    }
    void resized() override { panel.setTransform(juce::AffineTransform::scale((float) getWidth() / 1536.0f)); }
private:
    Panel panel;
};
