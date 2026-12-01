#include "../Source/PluginProcessor.h"
#include <iostream>

// Passe un fichier audio dans le plugin, hors DAW.
//   DoublerRender voix.wav sortie.wav "Choeur 6"     un preset
//   DoublerRender voix.wav sortie.wav --tous dossier  tous les presets, un fichier chacun
//   DoublerRender voix.wav sortie.wav --original      la voix seule, au même format (pour comparer)
// Options après le preset : --debut <secondes> --duree <secondes> --marge <dB>
namespace {
double levelDb(const juce::AudioBuffer<float>& b)
{
    double sum = 0;
    for (int c = 0; c < b.getNumChannels(); ++c) for (int i = 0; i < b.getNumSamples(); ++i) sum += (double)b.getSample(c, i) * b.getSample(c, i);
    return 10. * std::log10(std::max(sum / std::max(1, b.getNumSamples() * b.getNumChannels()), 1e-18));
}
bool write(const juce::File& file, const juce::AudioBuffer<float>& b, double rate)
{
    file.deleteFile();
    std::unique_ptr<juce::FileOutputStream> stream(file.createOutputStream());
    if (stream == nullptr) return false;
    std::unique_ptr<juce::AudioFormatWriter> writer(juce::WavAudioFormat().createWriterFor(stream.get(), rate, 2, 24, {}, 0));
    if (writer == nullptr) return false;
    stream.release();
    return writer->writeFromAudioSampleBuffer(b, 0, b.getNumSamples());
}
// Rend une prise avec un preset (index < 0 : la voix d'origine, sans traitement).
juce::AudioBuffer<float> render(const juce::AudioBuffer<float>& source, int inputs, double rate, int preset)
{
    juce::AudioBuffer<float> out(2, source.getNumSamples());
    out.copyFrom(0, 0, source, 0, 0, source.getNumSamples());
    out.copyFrom(1, 0, source, inputs > 1 ? 1 : 0, 0, source.getNumSamples());
    if (preset < 0) return out;
    DoublerProcessor p;
    p.setPlayConfigDetails(2, 2, rate, 512);
    p.loadPreset(preset);
    p.prepareToPlay(rate, 512);
    juce::MidiBuffer midi;
    for (int pos = 0; pos < out.getNumSamples(); pos += 512)
    {
        const int n = std::min(512, out.getNumSamples() - pos);
        juce::AudioBuffer<float> block(out.getArrayOfWritePointers(), 2, pos, n);
        p.processBlock(block, midi);
    }
    return out;
}
juce::String slug(juce::String name) { return name.toLowerCase().replaceCharacter(' ', '-'); }
}

int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    swell::Licence::unlockForTesting(); // outil hors ligne : pas d'activation
    if (argc < 4) { std::cerr << "Usage : DoublerRender entree sortie.wav <preset | --original | --tous dossier> [--debut s] [--duree s] [--marge dB]\n"; return 2; }
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    const auto cwd = juce::File::getCurrentWorkingDirectory();
    std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(cwd.getChildFile(juce::String::fromUTF8(argv[1]))));
    if (reader == nullptr) { std::cerr << "Fichier illisible : " << argv[1] << '\n'; return 1; }

    double begin = 0, duration = 0;
    float headroom = 0; // dB retirés à la source : les doubles s'ajoutent à la voix, il leur faut de la place
    for (int i = 4; i + 1 < argc; ++i)
    {
        if (juce::String(argv[i]) == "--debut") begin = juce::String(argv[i + 1]).getDoubleValue();
        if (juce::String(argv[i]) == "--duree") duration = juce::String(argv[i + 1]).getDoubleValue();
        if (juce::String(argv[i]) == "--marge") headroom = juce::String(argv[i + 1]).getFloatValue();
    }
    const double rate = reader->sampleRate;
    const auto first = (juce::int64)(begin * rate);
    auto length = reader->lengthInSamples - first;
    if (duration > 0) length = std::min(length, (juce::int64)(duration * rate));
    if (length <= 0) { std::cerr << "Extrait vide\n"; return 1; }
    const int inputs = (int)std::min<unsigned>(2u, reader->numChannels);
    juce::AudioBuffer<float> source(inputs, (int)length);
    reader->read(&source, 0, (int)length, first, true, true);
    source.applyGain(juce::Decibels::decibelsToGain(-std::abs(headroom)));
    std::cout << "Source : " << juce::String((double)length / rate, 1) << " s, " << (int)rate << " Hz, " << (inputs == 1 ? "mono" : "stereo") << ", niveau " << juce::String(levelDb(source), 1) << " dB\n";

    const juce::String mode(juce::String::fromUTF8(argv[3]));
    auto one = [&](int preset, const juce::File& file)
    {
        const auto out = render(source, inputs, rate, preset);
        if (!write(file, out, rate)) { std::cerr << "Ecriture impossible : " << file.getFullPathName() << '\n'; return false; }
        std::cout << "  " << file.getFileName() << " : niveau " << juce::String(levelDb(out), 1) << " dB, crete " << juce::String(juce::Decibels::gainToDecibels(out.getMagnitude(0, out.getNumSamples())), 1) << " dB\n";
        return true;
    };
    if (mode == "--tous")
    {
        const auto folder = cwd.getChildFile(juce::String::fromUTF8(argv[2]));
        folder.createDirectory();
        if (!one(-1, folder.getChildFile("00-voix-originale.wav"))) return 1;
        for (int i = 0; i < (int)doublerPresets.size(); ++i)
            if (!one(i, folder.getChildFile(juce::String(i + 1).paddedLeft('0', 2) + "-" + slug(juce::String::fromUTF8(doublerPresets[(size_t)i].name)) + ".wav"))) return 1;
        return 0;
    }
    int preset = -1;
    if (mode != "--original")
    {
        for (int i = 0; i < (int)doublerPresets.size(); ++i) if (mode.equalsIgnoreCase(juce::String::fromUTF8(doublerPresets[(size_t)i].name))) preset = i;
        if (preset < 0) { std::cerr << "Preset inconnu : " << mode << '\n'; return 1; }
    }
    return one(preset, cwd.getChildFile(juce::String::fromUTF8(argv[2]))) ? 0 : 1;
}
