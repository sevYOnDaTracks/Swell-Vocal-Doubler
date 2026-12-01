#include "../Source/PluginEditor.h"
#include <iostream>
#include <stdexcept>

// Vérifie le plugin complet tel qu'un DAW l'utilise. Avec un chemin en argument,
// enregistre aussi une capture de l'interface alimentée par un signal.
namespace {
void require(bool condition, const char* message) { if (!condition) throw std::runtime_error(message); }
void set(DoublerProcessor& p, const char* id, float v)
{
    auto* parameter = p.state.getParameter(id);
    parameter->setValueNotifyingHost(parameter->convertTo0to1(v));
}
float get(DoublerProcessor& p, const char* id) { return p.state.getRawParameterValue(id)->load(); }

void fill(juce::AudioBuffer<float>& b, int inputs, double rate, juce::int64 start)
{
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const double t = (double)(start + i) / rate;
        const float x = (float)(.3 * std::sin(2. * 3.14159265 * 220. * t) * (.5 + .5 * std::sin(2. * 3.14159265 * 3. * t)));
        for (int c = 0; c < inputs; ++c) b.setSample(c, i, x);
    }
}

void audioCheck(double rate, int inputs, bool forcedBypass, bool parameterBypass, float mix)
{
    DoublerProcessor p;
    p.setPlayConfigDetails(inputs, 2, rate, 64);
    p.loadPreset(7); // Choeur 12
    set(p, "mix", mix); set(p, "bypass", parameterBypass ? 1.f : 0.f);
    p.prepareToPlay(rate, 64);
    require(p.getLatencySamples() == 0, "Le plugin annonce de la latence");
    juce::MidiBuffer midi;
    const bool dry = forcedBypass || parameterBypass || mix == 0.f;
    const int sizes[]{1, 7, 64, 257, 1024, 4096}; // dont des blocs plus grands qu'annoncé
    juce::int64 done = 0;
    // le bypass demandé par le DAW arrive en fondu : un quart de seconde avant de comparer
    { juce::AudioBuffer<float> warm(2, (int)(rate * .25)); warm.clear(); fill(warm, inputs, rate, done); done += warm.getNumSamples(); if (forcedBypass) p.processBlockBypassed(warm, midi); else p.processBlock(warm, midi); }
    double changed = 0;
    int iteration = 0;
    while (done < (juce::int64)(rate * 1.5))
    {
        const int n = sizes[iteration++ % 6];
        juce::AudioBuffer<float> block(2, n), reference(2, n);
        block.clear(); fill(block, inputs, rate, done);
        reference.makeCopyOf(block);
        if (inputs == 1) reference.copyFrom(1, 0, reference, 0, 0, n);
        if (forcedBypass) p.processBlockBypassed(block, midi); else p.processBlock(block, midi);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < n; ++i)
            {
                const float value = block.getSample(c, i), source = reference.getSample(c, i);
                require(std::isfinite(value), "Audio non fini");
                if (dry) require(std::abs(value - source) < 1e-5f, "Le bypass ou Mix 0 % modifie le signal");
                changed += std::abs(value - source);
            }
        done += n;
    }
    if (!dry)
    {
        require(changed > 1, "Aucun traitement");
        require(p.doublesPeak.load() > .01f, "Niveau des doubles absent");
        int active = 0;
        for (auto& v : p.voiceViews) if (v.active.load() > .5f) ++active;
        require(active == 12, "L'ecran ne voit pas les douze doubles");
    }
    require(p.inputPeak.load() > .1f && p.outputPeak.load() > .05f, "Niveaux absents");
    p.releaseResources();
}

void capture(const juce::String& path)
{
    DoublerProcessor p;
    p.setPlayConfigDetails(1, 2, 48000, 512);
    p.loadPreset(6); // Choeur 6
    p.prepareToPlay(48000, 512);
    std::unique_ptr<juce::AudioProcessorEditor> editor(p.createEditor());
    auto* view = dynamic_cast<DoublerEditor*>(editor.get());
    require(view != nullptr, "Editeur introuvable");
    juce::MidiBuffer midi;
    juce::int64 done = 0;
    for (int i = 0; i < 90; ++i)
    {
        juce::AudioBuffer<float> block(2, 1600);
        block.clear(); fill(block, 1, 48000, done); done += 1600;
        block.applyGain(2.f);
        p.processBlock(block, midi);
        view->refresh();
    }
    const auto image = editor->createComponentSnapshot(editor->getLocalBounds(), true, 1.5f);
    juce::File file(juce::File::getCurrentWorkingDirectory().getChildFile(path));
    file.deleteFile();
    juce::FileOutputStream stream(file);
    require(stream.openedOk() && juce::PNGImageFormat().writeImageToStream(image, stream), "Capture impossible");
}

// Chaque potard, bouton et menu visible explique à quoi il sert, au survol.
void tooltipsCheck()
{
    DoublerProcessor p;
    std::unique_ptr<juce::AudioProcessorEditor> editor(p.createEditor());
    int controls = 0;
    for (auto* child : editor->getChildren())
    {
        if (!child->isVisible() || (dynamic_cast<juce::Slider*>(child) == nullptr && dynamic_cast<juce::Button*>(child) == nullptr && dynamic_cast<juce::ComboBox*>(child) == nullptr)) continue;
        auto* tip = dynamic_cast<juce::SettableTooltipClient*>(child);
        require(tip != nullptr && tip->getTooltip().trim().isNotEmpty(), ("Reglage sans info-bulle : " + child->getTitle()).toRawUTF8());
        ++controls;
    }
    require(controls >= 6, "Reglages introuvables");
}
}

int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    try
    {
        // Sans licence : silence, quel que soit le réglage.
        {
            DoublerProcessor locked;
            locked.setPlayConfigDetails(2, 2, 48000, 512);
            locked.prepareToPlay(48000, 512);
            juce::AudioBuffer<float> block(2, 512);
            fill(block, 2, 48000, 0);
            juce::MidiBuffer midi;
            locked.processBlock(block, midi);
            if (juce::File(swell::Licence::licenceFile()).existsAsFile() == false)
                require(block.getMagnitude(0, 512) == 0.f, "Le plugin sort du son sans licence");
        }
        swell::Licence::unlockForTesting();
        // Presets : chacun règle toutes les commandes, et le choix survit à la session.
        DoublerProcessor p;
        require(p.getNumPrograms() >= 7, "Pas assez de presets");
        for (int i = 0; i < p.getNumPrograms(); ++i)
        {
            p.setCurrentProgram(i);
            const auto& preset = doublerPresets[(size_t)i];
            require(p.getCurrentProgram() == i && juce::roundToInt(get(p, "voices")) == preset.voices && std::abs(get(p, "spread") - preset.spread) < .01f
                 && std::abs(get(p, "timing") - preset.timing) < .01f && std::abs(get(p, "mix") - preset.mix) < .01f
                 && std::abs(get(p, "pitch") - preset.pitch) < .01f && std::abs(get(p, "rate") - preset.rate) < .01f && p.presetUntouched(), "Rappel de preset echoue");
            require(p.getProgramName(i) == juce::String::fromUTF8(preset.name), "Nom de preset incorrect");
        }
        p.loadPreset(7); set(p, "mix", 33);
        require(!p.presetUntouched(), "Un preset modifie doit etre signale");
        juce::MemoryBlock saved;
        p.getStateInformation(saved);
        DoublerProcessor restored;
        restored.setStateInformation(saved.getData(), (int)saved.getSize());
        require(restored.getCurrentProgram() == 7 && juce::roundToInt(get(restored, "voices")) == 12 && std::abs(get(restored, "mix") - 33.f) < .01f, "Restauration de session echouee");

        // Formats de pistes : stéréo et mono → stéréo, rien d'autre.
        using Set = juce::AudioChannelSet;
        auto supports = [&p](Set in, Set out) { juce::AudioProcessor::BusesLayout l; l.inputBuses.add(in); l.outputBuses.add(out); return p.isBusesLayoutSupported(l); };
        require(supports(Set::stereo(), Set::stereo()) && supports(Set::mono(), Set::stereo()) && !supports(Set::mono(), Set::mono()), "Formats de pistes incorrects");

        for (double rate : {44100., 48000., 96000.})
            for (int inputs : {1, 2})
            {
                audioCheck(rate, inputs, false, false, 92);
                audioCheck(rate, inputs, true, false, 92);
                audioCheck(rate, inputs, false, true, 92);
                audioCheck(rate, inputs, false, false, 0);
            }
        tooltipsCheck();
        if (argc > 1) capture(argv[1]);
        std::cout << "PASS: info-bulles, verrou de licence, presets, session, formats de pistes, entree mono et stereo, blocs variables, bypass et Mix 0 % exacts, niveaux et ecran alimentes.\n";
    }
    catch (const std::exception& e) { std::cerr << "FAIL: " << e.what() << '\n'; return 1; }
    return 0;
}
