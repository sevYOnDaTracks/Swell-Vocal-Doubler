#pragma once
#include "PluginProcessor.h"

class DoublerLook : public juce::LookAndFeel_V4
{
public:
    DoublerLook();
    void drawRotarySlider(juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawButtonText(juce::Graphics&, juce::TextButton&, bool, bool) override;
    void drawComboBox(juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;
    juce::Font getComboBoxFont(juce::ComboBox&) override;
    void positionComboBoxText(juce::ComboBox&, juce::Label&) override;
    juce::Rectangle<int> getTooltipBounds(const juce::String&, juce::Point<int>, juce::Rectangle<int>) override;
    void drawTooltip(juce::Graphics&, const juce::String&, int, int) override;
};

class DoublerEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit DoublerEditor(DoublerProcessor&);
    ~DoublerEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    /** Lit l'état des doubles et met l'écran à jour. */
    void refresh();

private:
    struct Dot { float x = 0, y = 0, shown = 0, tail = 0; };

    DoublerProcessor& proc;
    DoublerLook look;
    juce::Image logo;
    juce::Slider spread, timing, mix;
    juce::TextButton bypass{"Bypass"}, previous{"<"}, next{">"}, fewer{"-"}, more{"+"};
    juce::ComboBox presets;
    juce::TooltipWindow tips{this, 600}; // une phrase sous chaque réglage, au survol
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> spreadLink, timingLink, mixLink;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassLink;
    std::array<Dot, DoublerDSP::maxVoices> dots;
    float scale = 1, inLevel = 0, doublesLevel = 0, outLevel = 0, pulse = 0;

    void timerCallback() override { refresh(); }
    void changeVoices(int delta);
    void drawScreen(juce::Graphics&, bool active);
    void drawMeters(juce::Graphics&);
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DoublerEditor)
};
