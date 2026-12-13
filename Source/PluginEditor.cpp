#include "PluginEditor.h"
#include "BinaryData.h"

// L'interface « navy » de la gamme Swell : repère fixe de 1040 × 585, mis à l'échelle (zoom 75 / 100 / 125 %).
namespace {
using namespace swellui;
// L'écran : horizontal = gauche/droite, vertical = écart de hauteur, traîne = retard.
const juce::Rectangle<float> screen{30, 73, 979, 280};
constexpr float centreX = 519.5f, centreY = 213.f, panReach = 400.f, pitchReach = 100.f;
constexpr float pi = juce::MathConstants<float>::pi;
// barre du bas
const juce::Rectangle<int> mixBounds{175, 397, 144, 144}, spreadBounds{405, 427, 84, 84}, timingBounds{538, 427, 84, 84};
const juce::Point<float> voicesCentre{713, 469};

float meterPosition(float peak) { return juce::jlimit(0.f, 1.f, (juce::Decibels::gainToDecibels(peak, -60.f) + 48.f) / 48.f); }

// Réglage propre à la machine (pas à la session) : la taille de l'interface.
juce::PropertiesFile::Options settingsLocation()
{
    juce::PropertiesFile::Options o;
    o.applicationName = "Swell Vocal Doubler"; o.folderName = "Swell-audio"; o.filenameSuffix = ".settings";
    o.osxLibrarySubFolder = "Application Support";
    return o;
}
}

DoublerEditor::DoublerEditor(DoublerProcessor& p) : AudioProcessorEditor(p), proc(p)
{
    setLookAndFeel(&look);
    logo = juce::ImageCache::getFromMemory(BinaryData::swellmark_png, BinaryData::swellmark_pngSize);
    for (auto* slider : {&spread, &timing, &mix})
    {
        slider->setSliderStyle(juce::Slider::RotaryVerticalDrag);
        slider->setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        slider->setRotaryParameters(arcStart, arcEnd, true);
        addAndMakeVisible(*slider);
    }
    // le grand potard dose les doubles ; les petits affichent leur valeur au survol
    mix.setName("big"); spread.setName("small"); timing.setName("small");
    mix.getProperties().set("suffix", " %"); spread.getProperties().set("suffix", " %"); timing.getProperties().set("suffix", " ms");
    spread.setTitle(swell::tr("Width", "Largeur", "Anchura")); timing.setTitle(swell::tr("Timing", "D\xc3\xa9""calage", "Desfase")); mix.setTitle("Mix");
    spread.setTooltip(swell::tr("Spreads the doubles between left and right. At 0 %, everything stays in the centre, behind the voice.",
                                "\xc3\x89""carte les doubles entre gauche et droite. \xc3\x80 0 %, tout reste au centre, derri\xc3\xa8re la voix.",
                                "Separa los dobles entre izquierda y derecha. Al 0 %, todo queda en el centro, detr\xc3\xa1s de la voz."));
    timing.setTooltip(swell::tr("Offsets the doubles in time: a little for tight takes, a lot for a looser group. They always land after the voice.",
                                "D\xc3\xa9""cale les doubles dans le temps : peu pour des prises serr\xc3\xa9""es, beaucoup pour un groupe plus l\xc3\xa2""che. Ils arrivent toujours apr\xc3\xa8s la voix.",
                                "Desplaza los dobles en el tiempo: poco para tomas ajustadas, mucho para un grupo m\xc3\xa1s suelto. Siempre llegan despu\xc3\xa9s de la voz."));
    mix.setTooltip(swell::tr("Sets the amount of doubles. At 0 %, the voice comes out untouched; above 50 %, the lead voice steps back a little.",
                             "Dose les doubles. \xc3\x80 0 %, la voix ressort intacte ; au-del\xc3\xa0 de 50 %, la voix principale recule un peu.",
                             "Dosifica los dobles. Al 0 %, la voz sale intacta; por encima del 50 %, la voz principal retrocede un poco."));
    spreadLink = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(proc.state, "spread", spread);
    timingLink = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(proc.state, "timing", timing);
    mixLink = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(proc.state, "mix", mix);

    bypass.setName("Power"); bypass.setClickingTogglesState(true); bypass.setTitle("Bypass");
    bypassLink = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(proc.state, "bypass", bypass);
    fewer.setName("Minus"); more.setName("Plus");
    fewer.setTitle(swell::tr("One voice less", "Une voix de moins", "Una voz menos")); more.setTitle(swell::tr("One voice more", "Une voix de plus", "Una voz m\xc3\xa1s"));
    fewer.setTooltip(swell::tr("One double less.", "Un double de moins.", "Un doble menos."));
    more.setTooltip(swell::tr("One more double (up to 12). The doubles' volume doesn't rise with their number.",
                              "Un double de plus (jusqu'\xc3\xa0 12). Le volume des doubles ne monte pas avec leur nombre.",
                              "Un doble m\xc3\xa1s (hasta 12). El volumen de los dobles no sube con su n\xc3\xbamero."));
    bypass.setTooltip(swell::tr("On: the effect is working. Off: the original voice, to compare.",
                                "Allum\xc3\xa9 : l'effet travaille. \xc3\x89teint : la voix d'origine, pour comparer.",
                                "Encendido: el efecto trabaja. Apagado: la voz original, para comparar."));
    fewer.onClick = [this] { changeVoices(-1); };
    more.onClick = [this] { changeVoices(1); };

    for (size_t i = 0; i < doublerPresets.size(); ++i) presets.addItem(doublerPresetName(i), (int)i + 1);
    presets.setTooltip(swell::tr("A starting point: natural double, rap, chorus, choir... A star appears if you tweak a setting.",
                                 "Un point de d\xc3\xa9part : double naturel, rap, refrain, ch\xc5\x93ur... Une \xc3\xa9toile appara\xc3\xaet si tu retouches un r\xc3\xa9glage.",
                                 "Un punto de partida: doble natural, rap, estribillo, coro... Aparece una estrella si retocas un ajuste."));
    previous.setName("Prev"); next.setName("Next");
    previous.setTooltip(swell::tr("Previous preset", "Preset pr\xc3\xa9""c\xc3\xa9""dent", "Preset anterior")); next.setTooltip(swell::tr("Next preset", "Preset suivant", "Preset siguiente"));
    presets.setTitle("Preset");
    presets.onChange = [this] { if (presets.getSelectedId() > 0) proc.loadPreset(presets.getSelectedId() - 1); };
    const int count = (int)doublerPresets.size();
    previous.onClick = [this, count] { proc.loadPreset((proc.currentPreset.load() + count - 1) % count); };
    next.onClick = [this, count] { proc.loadPreset((proc.currentPreset.load() + 1) % count); };
    previous.setTitle(swell::tr("Previous preset", "Preset pr\xc3\xa9""c\xc3\xa9""dent", "Preset anterior")); next.setTitle(swell::tr("Next preset", "Preset suivant", "Preset siguiente"));

    gear.setName("Gear"); gear.setTitle(swell::tr("Settings", "R\xc3\xa9glages", "Ajustes"));
    gear.setTooltip(swell::tr("Settings: version, interface size.", "R\xc3\xa9glages : version, taille de l'interface.", "Ajustes: versi\xc3\xb3n, tama\xc3\xb1o de la interfaz."));
    zoom.setName("Zoom"); zoom.setTitle(swell::tr("Size", "Taille", "Tama\xc3\xb1o"));
    zoom.setTooltip(swell::tr("Interface size", "Taille de l\xe2\x80\x99interface", "Tama\xc3\xb1o de la interfaz"));
    gear.onClick = [this] { showGearMenu(); };
    // Pointeur sûr pris ici : MSVC refuse `this` dans la capture d'un lambda imbriqué.
    zoom.onClick = [this, safe = juce::Component::SafePointer<DoublerEditor>(this)]
    {
        showHeaderMenu(zoom, zoomMenu(*this, look), 108, [safe](int r)
        {
            if (safe != nullptr && r >= 1 && r <= 3) safe->applyZoom(zoomLevels[r - 1]);
        });
    };
    for (auto* c : std::initializer_list<juce::Component*>{&bypass, &fewer, &more, &presets, &previous, &next, &gear, &zoom}) addAndMakeVisible(*c);
    for (auto& d : dots) { d.x = centreX; d.y = centreY; }

    setResizable(false, false); // la taille vient du zoom
    const int saved = juce::PropertiesFile(settingsLocation()).getIntValue("zoom", 100);
    applyZoom(fittingZoom(*this, std::find(std::begin(zoomLevels), std::end(zoomLevels), saved) != std::end(zoomLevels) ? saved : 100), false);
    refresh();
    startTimerHz(30);
}
DoublerEditor::~DoublerEditor() { stopTimer(); juce::PopupMenu::dismissAllActiveMenus(); setLookAndFeel(nullptr); }

void DoublerEditor::applyZoom(int percent, bool remember)
{
    const auto r = sizeForZoom(percent);
    setSize(r.getWidth(), r.getHeight());
    if (remember && getWidth() == r.getWidth())
    {
        juce::PropertiesFile settings(settingsLocation());
        settings.setValue("zoom", percent);
        settings.saveIfNeeded();
    }
}

void DoublerEditor::showGearMenu()
{
    juce::PopupMenu m;
    m.setLookAndFeel(&look);
    m.addSectionHeader("Swell Vocal Doubler v" JucePlugin_VersionString);
    m.addSubMenu(swell::tr("Interface size", "Taille de l\xe2\x80\x99interface", "Tama\xc3\xb1o de la interfaz"), zoomMenu(*this, look, 100));
    m.addSeparator();
    m.addItem(juce::PopupMenu::Item(swell::tr("by @sevyondatracks", "par @sevyondatracks", "por @sevyondatracks")).setEnabled(false));
    showHeaderMenu(gear, m, 220, [safe = juce::Component::SafePointer<DoublerEditor>(this)](int r)
    {
        if (safe != nullptr && r > 100 && r <= 103) safe->applyZoom(zoomLevels[r - 101]);
    });
}

void DoublerEditor::changeVoices(int delta)
{
    auto* p = proc.state.getParameter("voices");
    const int wanted = juce::jlimit(1, DoublerDSP::maxVoices, juce::roundToInt(proc.state.getRawParameterValue("voices")->load()) + delta);
    p->beginChangeGesture();
    p->setValueNotifyingHost(p->convertTo0to1((float)wanted));
    p->endChangeGesture();
}

void DoublerEditor::resized()
{
    scale = (float)getWidth() / designW;
    auto place = [this](juce::Component& c, juce::Rectangle<int> r)
    {
        c.setTransform(juce::AffineTransform());
        c.setBounds(r);
        c.setTransform(juce::AffineTransform::scale(scale));
    };
    // en-tête : presets au centre, réglages et taille à droite
    place(previous, {376, 9, 28, 28});
    place(presets, {410, 11, 220, 25});
    place(next, {636, 9, 28, 28});
    place(gear, {938, 9, 30, 30});
    place(zoom, {993, 9, 30, 30});
    // barre du bas : Mix, puis Largeur, Décalage et le nombre de voix
    place(mix, mixBounds);
    place(spread, spreadBounds);
    place(timing, timingBounds);
    place(fewer, juce::Rectangle<int>(26, 26).withCentre(voicesCentre.translated(-58, 0).roundToInt()));
    place(more, juce::Rectangle<int>(26, 26).withCentre(voicesCentre.translated(58, 0).roundToInt()));
    place(bypass, {925, 448, 46, 46});
}

void DoublerEditor::refresh()
{
    const bool active = proc.state.getRawParameterValue("bypass")->load() < .5f;
    // l'échelle verticale suit le désaccord réglé par le preset : l'écran reste lisible
    const float range = std::max(6.f, proc.state.getRawParameterValue("pitch")->load() * 1.4f);
    for (size_t i = 0; i < dots.size(); ++i)
    {
        const auto& view = proc.voiceViews[i];
        auto& d = dots[i];
        d.shown += ((active ? view.active.load() : 0.f) - d.shown) * .3f;
        d.x += (centreX + view.pan.load() * panReach - d.x) * .3f;
        d.y += (centreY - juce::jlimit(-1.f, 1.f, view.cents.load() / range) * pitchReach - d.y) * .35f;
        d.tail += (view.delayMs.load() * 1.9f - d.tail) * .3f;
    }
    inLevel = std::max(proc.inputPeak.exchange(0), inLevel * .88f);
    doublesLevel = std::max(proc.doublesPeak.exchange(0), doublesLevel * .88f);
    outLevel = std::max(proc.outputPeak.exchange(0), outLevel * .88f);
    pulse += (meterPosition(inLevel) - pulse) * .5f;
    const juce::String name = doublerPresetName((size_t)proc.currentPreset.load()) + (proc.presetUntouched() ? "" : " *");
    if (presets.getText() != name) presets.setText(name, juce::dontSendNotification);
    repaint();
}

void DoublerEditor::drawScreen(juce::Graphics& g, bool active)
{
    const auto a = screen;
    drawPlotFrame(g, a);
    // repères : gauche, centre, droite ; ligne médiane = juste
    g.setColour(juce::Colours::white.withAlpha(.07f));
    for (float x : {centreX - panReach, centreX + panReach}) g.drawVerticalLine(juce::roundToInt(x), a.getY(), a.getBottom());
    for (float y : {centreY - pitchReach, centreY + pitchReach}) g.drawHorizontalLine(juce::roundToInt(y), a.getX(), a.getRight());
    g.setColour(juce::Colours::white.withAlpha(.12f));
    g.drawVerticalLine(juce::roundToInt(centreX), a.getY(), a.getBottom());
    g.setColour(juce::Colours::white.withAlpha(.42f));
    g.drawHorizontalLine(juce::roundToInt(centreY), a.getX(), a.getRight());

    static const auto sides = swell::tr({{"Left", "Gauche", "Izquierda"}, {"Centre", "Centre", "Centro"}, {"Right", "Droite", "Derecha"}});
    for (auto [s, x] : std::initializer_list<std::pair<juce::String, float>>{{sides[0], centreX - panReach}, {sides[1], centreX}, {sides[2], centreX + panReach}})
    {
        g.setColour(textDim);
        g.drawVerticalLine(juce::roundToInt(x), a.getBottom(), a.getBottom() + 4);
        text1(g, s, {x - 40, a.getBottom() + 7, 80, 18}, font(13), textDim);
    }
    text1(g, swell::tr("high", "aigu", "agudo"), {a.getX() + 10, a.getY() + 6, 120, 16}, font(12), textFaint, juce::Justification::centredLeft);
    text1(g, swell::tr("low", "grave", "grave"), {a.getX() + 10, a.getBottom() - 22, 120, 16}, font(12), textFaint, juce::Justification::centredLeft);
    text1(g, swell::tr("trail = timing", "tra\xc3\xaene = d\xc3\xa9""calage", "estela = desfase"), {a.getRight() - 210, a.getBottom() - 22, 200, 16}, font(12), textFaint, juce::Justification::centredRight);

    juce::Graphics::ScopedSaveState clip(g);
    g.reduceClipRegion(a.toNearestInt());
    // les doubles : points cyan, traîne = leur retard
    const float size = 5.f + 6.f * pulse;
    const float mixAmount = proc.state.getRawParameterValue("mix")->load() / 100.f;
    for (const auto& d : dots)
    {
        if (d.shown < .01f) continue;
        const float alpha = d.shown * (.3f + .7f * mixAmount);
        if (d.tail > 2)
        {
            g.setGradientFill(juce::ColourGradient(look.accent.withAlpha(0.f), d.x - d.tail, d.y, look.accent.withAlpha(.45f * alpha), d.x, d.y, false));
            g.fillRoundedRectangle(d.x - d.tail, d.y - size * .4f, d.tail, size * .8f, size * .4f);
        }
        g.setColour(look.accent.withAlpha(.18f * alpha)); g.fillEllipse(juce::Rectangle<float>(size * 4, size * 4).withCentre({d.x, d.y}));
        g.setColour(look.accent.withAlpha(.45f + .55f * alpha)); g.fillEllipse(juce::Rectangle<float>(size * 2, size * 2).withCentre({d.x, d.y}));
    }
    // la voix principale : au centre, juste, à l'heure
    g.setColour(text.withAlpha(.25f * pulse));
    g.drawEllipse(juce::Rectangle<float>(26 + 22 * pulse, 26 + 22 * pulse).withCentre({centreX, centreY}), 1.5f);
    g.setColour(juce::Colour(0xff0b1420)); g.fillEllipse(juce::Rectangle<float>(16, 16).withCentre({centreX, centreY}));
    g.setColour(active ? text : textDim); g.drawEllipse(juce::Rectangle<float>(16, 16).withCentre({centreX, centreY}), 2);
    g.fillEllipse(juce::Rectangle<float>(6 + 4 * pulse, 6 + 4 * pulse).withCentre({centreX, centreY}));
}

void DoublerEditor::paint(juce::Graphics& g)
{
    g.addTransform(juce::AffineTransform::scale(scale));
    const bool active = proc.state.getRawParameterValue("bypass")->load() < .5f;
    drawBackground(g);
    drawHeader(g, logo, "Vocal Doubler");
    drawScreen(g, active);

    // libellés de la barre du bas
    drawControlLabel(g, "MIX", 247, 547, mix.isMouseOverOrDragging(), 13);
    drawControlLabel(g, swell::tr("WIDTH", "LARGEUR", "ANCHURA"), 447, 517, spread.isMouseOverOrDragging());
    drawControlLabel(g, swell::tr("TIMING", "D\xc3\x89""CALAGE", "DESFASE"), 580, 517, timing.isMouseOverOrDragging());
    // le nombre de voix : un cadran rond, − et + de part et d'autre
    {
        const auto c = juce::Rectangle<float>(84, 84).withCentre(voicesCentre);
        g.setColour(juce::Colour(0xff2e3a4a)); g.drawEllipse(c.reduced(4), 2.6f);
        text1(g, juce::String(juce::roundToInt(proc.state.getRawParameterValue("voices")->load())), c, font(28), text);
        drawControlLabel(g, swell::tr("VOICES", "VOIX", "VOCES"), voicesCentre.x, 517);
    }
    // niveaux
    drawLevelRow(g, swell::tr("Input", "Entr\xc3\xa9""e", "Entrada"), 814, 450, 44, meterPosition(inLevel), juce::Colour(0xffb7c0cc));
    drawLevelRow(g, swell::tr("Doubles", "Doubles", "Dobles"), 814, 469, 44, meterPosition(doublesLevel), look.accent);
    drawLevelRow(g, swell::tr("Output", "Sortie", "Salida"), 814, 488, 44, meterPosition(outLevel), text);
}
