#pragma once
#include "PluginProcessor.h"
#include "SwellNavyUi.h"

class DoublerEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit DoublerEditor(DoublerProcessor&);
    ~DoublerEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    /** Lit l'état des doubles et met l'écran à jour. */
    void refresh();
    /** Taille de l'interface : 75, 100 ou 125 % du repère 1040 × 585, mémorisée pour cette machine. */
    void applyZoom(int percent, bool remember = true);

private:
    struct Dot { float x = 0, y = 0, shown = 0, tail = 0; };

    DoublerProcessor& proc;
    swellui::NavyLook look;
    juce::Image logo;
    juce::Slider spread, timing, mix;
    juce::TextButton bypass{"Bypass"}, previous{"<"}, next{">"}, fewer{"-"}, more{"+"}, gear, zoom;
    juce::ComboBox presets;
    juce::TooltipWindow tips{this, 600}; // une phrase sous chaque réglage, au survol
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> spreadLink, timingLink, mixLink;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassLink;
    std::array<Dot, DoublerDSP::maxVoices> dots;
    float scale = 1, inLevel = 0, doublesLevel = 0, outLevel = 0, pulse = 0;

    void timerCallback() override { refresh(); }
    void changeVoices(int delta);
    void showGearMenu();
    void drawScreen(juce::Graphics&, bool active);
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DoublerEditor)
};
