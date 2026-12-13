#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "DoublerDSP.h"
#include "Licence/SwellLicence.h"
#include "SwellLang.h"

/** Nom affiché d'un preset, dans la langue choisie (le nom français de doublerPresets reste la référence interne). */
inline juce::String doublerPresetName(size_t i)
{
    static const std::array<std::array<const char*, 3>, 14> names{{
        {"Natural Double", "Double naturel", "Doble natural"},
        {"Rap Boost", "Boost rap", "Boost rap"},
        {"Rap Verse", "Couplet rap", "Estrofa rap"},
        {"Thick Lead", "Lead \xc3\xa9pais", "Lead denso"},
        {"Wide Ad-libs", "Ad-libs larges", "Ad-libs amplios"},
        {"Wide Chorus", "Refrain large", "Estribillo amplio"},
        {"Choir 6", "Ch\xc5\x93ur 6", "Coro 6"},
        {"Choir 12", "Ch\xc5\x93ur 12", "Coro 12"},
        {"Whispers", "Chuchotements", "Susurros"},
        {"Crowd", "Foule", "Multitud"},
        {"Tight Doubles Bus", "Bus doublures coll\xc3\xa9""es", "Bus de dobles ajustados"},
        {"Wide Doubles Bus", "Bus doublures larges", "Bus de dobles amplios"},
        {"Ad-libs Bus", "Bus ad-libs", "Bus de ad-libs"},
        {"Dense Choir Bus", "Bus ch\xc5\x93ur dense", "Bus de coro denso"},
    }};
    static_assert(names.size() == doublerPresets.size());
    const auto& n = names[std::min(i, names.size() - 1)];
    return swell::tr(n[0], n[1], n[2]);
}

class DoublerProcessor : public juce::AudioProcessor
{
public:
    DoublerProcessor();
    juce::AudioProcessorValueTreeState state;
    std::atomic<float> inputPeak{0}, doublesPeak{0}, outputPeak{0};
    std::atomic<int> currentPreset{0};
    /** L'état réel de chaque double, pour l'écran. */
    struct VoiceView { std::atomic<float> cents{0}, delayMs{0}, pan{0}, active{0}; };
    std::array<VoiceView, DoublerDSP::maxVoices> voiceViews;

    const juce::String getName() const override { return "Swell Vocal Doubler"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return .16; }
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void prepareToPlay(double, int) override;
    void releaseResources() override {}
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorParameter* getBypassParameter() const override { return state.getParameter("bypass"); }
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    int getNumPrograms() override { return (int)doublerPresets.size(); }
    int getCurrentProgram() override { return currentPreset.load(); }
    void setCurrentProgram(int index) override { loadPreset(index); }
    const juce::String getProgramName(int index) override { return doublerPresetName((size_t)juce::jlimit(0, (int)doublerPresets.size() - 1, index)); }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;
    void loadPreset(int);
    /** Vrai tant que les commandes visibles sont encore sur les valeurs du preset chargé. */
    bool presetUntouched() const;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    void render(juce::AudioBuffer<float>&, bool forceBypass);
    void pushSettings(bool forceBypass);
    static void publishPeak(std::atomic<float>&, float);
    float value(const char* id) const { return state.getRawParameterValue(id)->load(); }
    DoublerDSP dsp;
    juce::SharedResourcePointer<swell::Licence> licence;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DoublerProcessor)
};
