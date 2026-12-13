#include "PluginProcessor.h"
#include "PluginEditor.h"

DoublerProcessor::DoublerProcessor()
    : AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true)
                                      .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      state(*this, nullptr, "SwellVocalDoubler", layout()) {}

juce::AudioProcessorValueTreeState::ParameterLayout DoublerProcessor::layout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout result;
    const auto& d = doublerPresets[0];
    auto unit = [](const char* label) { return juce::AudioParameterFloatAttributes().withLabel(label); };
    result.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{"voices", 1}, swell::tr("Voices", "Voix", "Voces"), 1, DoublerDSP::maxVoices, d.voices));
    result.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"spread", 1}, swell::tr("Width", "Largeur", "Anchura"), juce::NormalisableRange<float>(0, 100, .1f), d.spread, unit("%")));
    result.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"timing", 1}, swell::tr("Timing", "D\xc3\xa9""calage", "Desfase"), juce::NormalisableRange<float>(0, 60, .1f), d.timing, unit("ms")));
    result.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"mix", 1}, "Mix", juce::NormalisableRange<float>(0, 100, .1f), d.mix, unit("%")));
    // Les noms changent, les identifiants restent : les sessions et automations existantes suivent.
    // Sans potard dans l'interface : réglés par les presets, mais automatisables depuis le DAW.
    result.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"pitch", 1}, swell::tr("Detune", "D\xc3\xa9""saccord", "Desafinaci\xc3\xb3n"), juce::NormalisableRange<float>(0, 50, .1f), d.pitch, unit("ct")));
    result.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"rate", 1}, swell::tr("Rate", "Vitesse", "Velocidad"), juce::NormalisableRange<float>(.1f, 3, .01f), d.rate, unit("Hz")));
    result.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"bypass", 1}, "Bypass", false));
    return result;
}

// Sortie toujours stéréo ; l'entrée peut être mono (le cas normal d'une piste voix).
bool DoublerProcessor::isBusesLayoutSupported(const BusesLayout& b) const
{
    const auto in = b.getMainInputChannelSet();
    return b.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        && (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo());
}

void DoublerProcessor::pushSettings(bool forceBypass)
{
    dsp.setVoices(juce::roundToInt(value("voices")));
    dsp.setSpread(value("spread"));
    dsp.setTiming(value("timing"));
    dsp.setMix(value("mix"));
    dsp.setPitch(value("pitch"));
    dsp.setRate(value("rate"));
    dsp.setBypass(forceBypass || value("bypass") > .5f);
}

void DoublerProcessor::prepareToPlay(double sampleRate, int)
{
    pushSettings(false);
    dsp.prepare(sampleRate);
    setLatencySamples(0);
    inputPeak = 0; doublesPeak = 0; outputPeak = 0;
}

void DoublerProcessor::publishPeak(std::atomic<float>& target, float v)
{
    auto previous = target.load(std::memory_order_relaxed);
    while (previous < v && !target.compare_exchange_weak(previous, v, std::memory_order_relaxed)) {}
}

void DoublerProcessor::render(juce::AudioBuffer<float>& b, bool forceBypass)
{
    juce::ScopedNoDenormals noDenormals;
    const int count = b.getNumSamples();
    // Sans licence valide (clé, essai en cours ou pass actif), le plugin ne sort que du silence.
    if (!licence->isUnlocked()) { b.clear(); return; }
    if (count == 0 || b.getNumChannels() < 2) return;
    if (getTotalNumInputChannels() == 1) b.copyFrom(1, 0, b, 0, 0, count);
    pushSettings(forceBypass);

    auto* left = b.getWritePointer(0);
    auto* right = b.getWritePointer(1);
    float in = 0, added = 0, out = 0;
    for (int i = 0; i < count; ++i)
    {
        const float l = left[i], r = right[i];
        in = std::max(in, std::max(std::abs(l), std::abs(r)));
        dsp.tick(left[i], right[i]);
        // ce que les doubles ajoutent à la voix d'origine
        added = std::max(added, std::max(std::abs(left[i] - l), std::abs(right[i] - r)));
        out = std::max(out, std::max(std::abs(left[i]), std::abs(right[i])));
    }
    publishPeak(inputPeak, in); publishPeak(doublesPeak, added); publishPeak(outputPeak, out);
    for (int i = 0; i < DoublerDSP::maxVoices; ++i)
    {
        auto& view = voiceViews[(size_t)i];
        view.cents.store(dsp.voiceCents(i), std::memory_order_relaxed);
        view.delayMs.store(dsp.voiceDelayMs(i), std::memory_order_relaxed);
        view.pan.store(dsp.voicePan(i), std::memory_order_relaxed);
        view.active.store(dsp.voiceActive(i), std::memory_order_relaxed);
    }
}

void DoublerProcessor::processBlock(juce::AudioBuffer<float>& b, juce::MidiBuffer&) { render(b, false); }
void DoublerProcessor::processBlockBypassed(juce::AudioBuffer<float>& b, juce::MidiBuffer&) { render(b, true); }

void DoublerProcessor::getStateInformation(juce::MemoryBlock& out)
{
    auto tree = state.copyState();
    tree.setProperty("preset", currentPreset.load(), nullptr);
    if (auto xml = tree.createXml()) copyXmlToBinary(*xml, out);
}

void DoublerProcessor::setStateInformation(const void* data, int size)
{
    if (auto xml = getXmlFromBinary(data, size); xml && xml->hasTagName("SwellVocalDoubler"))
    {
        const auto tree = juce::ValueTree::fromXml(*xml);
        state.replaceState(tree);
        currentPreset = juce::jlimit(0, (int)doublerPresets.size() - 1, (int)tree.getProperty("preset", 0));
    }
}

void DoublerProcessor::loadPreset(int index)
{
    index = juce::jlimit(0, (int)doublerPresets.size() - 1, index);
    const auto& preset = doublerPresets[(size_t)index];
    const char* ids[]{"voices", "spread", "timing", "mix", "pitch", "rate"};
    const float values[]{(float)preset.voices, preset.spread, preset.timing, preset.mix, preset.pitch, preset.rate};
    for (int i = 0; i < 6; ++i)
    {
        auto* p = state.getParameter(ids[i]);
        p->beginChangeGesture();
        p->setValueNotifyingHost(p->convertTo0to1(values[i]));
        p->endChangeGesture();
    }
    currentPreset = index;
}

bool DoublerProcessor::presetUntouched() const
{
    const auto& preset = doublerPresets[(size_t)currentPreset.load()];
    return juce::roundToInt(value("voices")) == preset.voices && std::abs(value("spread") - preset.spread) < .05f
        && std::abs(value("timing") - preset.timing) < .05f && std::abs(value("mix") - preset.mix) < .05f;
}

juce::AudioProcessorEditor* DoublerProcessor::createEditor() { return swell::LicenceGuard::attach(new DoublerEditor(*this)); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DoublerProcessor(); }
