#include "PluginEditor.h"
#include "BinaryData.h"

// L'interface est dessinée dans un repère fixe de 1300 × 955, puis mise à l'échelle.
namespace {
constexpr float designW = 1300.f, designH = 955.f;
// Charte Swell ; accent violet pour le Vocal Doubler.
const juce::Colour window{0xff1b1c20}, screenFill{0xff141518}, line{0xff2b2c30}, track{0xff34353a}, faceEdge{0xff3b3c42};
const juce::Colour button{0xff27262b}, buttonEdge{0xff3d3e44}, bar{0xff2a2b30};
const juce::Colour text{0xfff1f1f3}, soft{0xffc9cad0}, muted{0xffa3a4ab}, dim{0xff7d7e86};
const juce::Colour accent{0xffb88cff}, accentInk{0xff150c22};
// L'écran : horizontal = gauche/droite, vertical = écart de hauteur, traîne = retard.
const juce::Rectangle<float> screen{60, 239, 1180, 300};
constexpr float centreX = 650.f, centreY = 395.f, panReach = 480.f, pitchReach = 96.f;
constexpr float pi = juce::MathConstants<float>::pi;

juce::String utf8(const char* s) { return juce::String::fromUTF8(s); }
juce::Font font(float size, bool bold = false, float kerning = 0)
{
    juce::Font f(juce::FontOptions(size, bold ? juce::Font::bold : juce::Font::plain));
    f.setExtraKerningFactor(kerning);
    return f;
}
void label(juce::Graphics& g, const juce::String& s, juce::Rectangle<float> r, juce::Font f, juce::Colour colour, juce::Justification align = juce::Justification::centred)
{
    g.setColour(colour); g.setFont(f); g.drawText(s, r, align, false);
}
const juce::PathStrokeType rounded(float thickness) { return {thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded}; }
float meterPosition(float peak) { return juce::jlimit(0.f, 1.f, (juce::Decibels::gainToDecibels(peak, -60.f) + 48.f) / 48.f); }
}

// ───── Look ─────
DoublerLook::DoublerLook()
{
    setColour(juce::ComboBox::textColourId, text);
    setColour(juce::PopupMenu::backgroundColourId, window);
    setColour(juce::PopupMenu::textColourId, text);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, accent);
    setColour(juce::PopupMenu::highlightedTextColourId, accentInk);
}
void DoublerLook::drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider& slider)
{
    const auto centre = juce::Rectangle<float>((float)x, (float)y, (float)w, (float)h).getCentre();
    const float ringR = 92.f, faceR = 72.f, angle = start + pos * (end - start);
    juce::Path full, value;
    full.addCentredArc(centre.x, centre.y, ringR, ringR, 0, start, end, true);
    g.setColour(track); g.strokePath(full, rounded(10));
    if (pos > .004f)
    {
        value.addCentredArc(centre.x, centre.y, ringR, ringR, 0, start, angle, true);
        g.setColour(accent); g.strokePath(value, rounded(10));
    }
    const auto face = juce::Rectangle<float>(faceR * 2, faceR * 2).withCentre(centre);
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff2d2e33), centre.x, face.getY(), juce::Colour(0xff212227), centre.x, face.getBottom(), false));
    g.fillEllipse(face);
    g.setColour(faceEdge); g.drawEllipse(face, 2);
    g.setColour(accent);
    g.drawLine({centre.getPointOnCircumference(faceR - 22, angle), centre.getPointOnCircumference(faceR - 7, angle)}, 7);
    label(g, juce::String((int)std::round(slider.getValue())) + (slider.getName() == "timing" ? " ms" : " %"), face, font(26, true), text);
}
void DoublerLook::drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool)
{
    const bool main = b.getName() == "Bypass", round = b.getName() == "Step", on = b.getToggleState();
    const auto r = b.getLocalBounds().toFloat().reduced(1);
    const float corner = round ? r.getHeight() * .5f : main ? 11.f : 7.f;
    g.setColour(main && on ? accent : over ? button.brighter(.06f) : button);
    g.fillRoundedRectangle(r, corner);
    g.setColour(on || (round && over) ? accent : buttonEdge);
    g.drawRoundedRectangle(r, corner, 2);
}
void DoublerLook::drawButtonText(juce::Graphics& g, juce::TextButton& b, bool over, bool)
{
    const bool main = b.getName() == "Bypass", on = b.getToggleState();
    if (b.getName() == "Step")
    {
        // − et + dessinés : nets à toutes les tailles
        const auto c = b.getLocalBounds().toFloat().getCentre();
        g.setColour(over ? accent : soft);
        g.fillRoundedRectangle(c.x - 9, c.y - 1.5f, 18, 3, 1.5f);
        if (b.getButtonText() == "+") g.fillRoundedRectangle(c.x - 1.5f, c.y - 9, 3, 18, 1.5f);
        return;
    }
    label(g, b.getButtonText(), b.getLocalBounds().toFloat(), main ? font(25, true) : font(18, false, .02f), main ? (on ? accentInk : text) : soft);
}
namespace {
juce::AttributedString tipText(const juce::String& s)
{
    juce::AttributedString a; a.append(s, font(15), text); a.setWordWrap(juce::AttributedString::byWord); return a;
}
}
juce::Rectangle<int> DoublerLook::getTooltipBounds(const juce::String& s, juce::Point<int> pos, juce::Rectangle<int> parent)
{
    juce::TextLayout l; l.createLayout(tipText(s), 280.f);
    const int w = (int)std::ceil(l.getWidth()) + 24, h = (int)std::ceil(l.getHeight()) + 16;
    return juce::Rectangle<int>(pos.x - w / 2, pos.y + 20, w, h).constrainedWithin(parent);
}
void DoublerLook::drawTooltip(juce::Graphics& g, const juce::String& s, int w, int h)
{
    g.fillAll(window);
    g.setColour(buttonEdge); g.drawRect(0, 0, w, h);
    juce::TextLayout l; l.createLayout(tipText(s), (float)w - 24);
    l.draw(g, {12.f, 8.f, (float)w - 24, (float)h - 16});
}
void DoublerLook::drawComboBox(juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox&)
{
    const auto r = juce::Rectangle<float>((float)w, (float)h).reduced(1);
    g.setColour(button); g.fillRoundedRectangle(r, 9);
    g.setColour(buttonEdge); g.drawRoundedRectangle(r, 9, 2);
    juce::Path arrow;
    const float x = (float)w - 30, y = (float)h * .5f;
    arrow.startNewSubPath(x - 8, y - 4); arrow.lineTo(x, y + 4); arrow.lineTo(x + 8, y - 4);
    g.setColour(soft); g.strokePath(arrow, rounded(2.5f));
}
juce::Font DoublerLook::getComboBoxFont(juce::ComboBox&) { return font(20, true); }
void DoublerLook::positionComboBoxText(juce::ComboBox& box, juce::Label& l)
{
    l.setBounds(18, 0, box.getWidth() - 62, box.getHeight());
    l.setFont(getComboBoxFont(box));
}

// ───── Éditeur ─────
DoublerEditor::DoublerEditor(DoublerProcessor& p) : AudioProcessorEditor(p), proc(p)
{
    setLookAndFeel(&look);
    logo = juce::ImageCache::getFromMemory(BinaryData::swellmark_png, BinaryData::swellmark_pngSize);
    for (auto* slider : {&spread, &timing, &mix})
    {
        slider->setSliderStyle(juce::Slider::RotaryVerticalDrag);
        slider->setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        slider->setRotaryParameters(pi * 1.25f, pi * 2.75f, true);
        addAndMakeVisible(*slider);
    }
    spread.setName("spread"); timing.setName("timing"); mix.setName("mix");
    spread.setTitle("Largeur"); timing.setTitle(utf8("D\xc3\xa9""calage")); mix.setTitle("Mix");
    spread.setTooltip(utf8("\xc3\x89""carte les doubles entre gauche et droite. \xc3\x80 0 %, tout reste au centre, derri\xc3\xa8re la voix."));
    timing.setTooltip(utf8("D\xc3\xa9""cale les doubles dans le temps : peu pour des prises serr\xc3\xa9""es, beaucoup pour un groupe plus l\xc3\xa2""che. Ils arrivent toujours apr\xc3\xa8s la voix."));
    mix.setTooltip(utf8("Dose les doubles. \xc3\x80 0 %, la voix ressort intacte ; au-del\xc3\xa0 de 50 %, la voix principale recule un peu."));
    spreadLink = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(proc.state, "spread", spread);
    timingLink = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(proc.state, "timing", timing);
    mixLink = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(proc.state, "mix", mix);

    bypass.setName("Bypass"); bypass.setClickingTogglesState(true);
    bypassLink = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(proc.state, "bypass", bypass);
    fewer.setName("Step"); more.setName("Step");
    fewer.setTitle("Une voix de moins"); more.setTitle("Une voix de plus");
    fewer.setTooltip("Un double de moins."); more.setTooltip(utf8("Un double de plus (jusqu'\xc3\xa0 12). Le volume des doubles ne monte pas avec leur nombre."));
    bypass.setTooltip(utf8("Coupe l'effet pour comparer avec la voix d'origine."));
    fewer.onClick = [this] { changeVoices(-1); };
    more.onClick = [this] { changeVoices(1); };

    for (size_t i = 0; i < doublerPresets.size(); ++i) presets.addItem(utf8(doublerPresets[i].name), (int)i + 1);
    presets.setTooltip(utf8("Un point de d\xc3\xa9part : double naturel, rap, refrain, ch\xc5\x93ur... Une \xc3\xa9toile appara\xc3\xaet si tu retouches un r\xc3\xa9glage."));
    previous.setTooltip(utf8("Preset pr\xc3\xa9""c\xc3\xa9""dent")); next.setTooltip("Preset suivant");
    presets.setTitle("Preset");
    presets.onChange = [this] { if (presets.getSelectedId() > 0) proc.loadPreset(presets.getSelectedId() - 1); };
    const int count = (int)doublerPresets.size();
    previous.onClick = [this, count] { proc.loadPreset((proc.currentPreset.load() + count - 1) % count); };
    next.onClick = [this, count] { proc.loadPreset((proc.currentPreset.load() + 1) % count); };
    previous.setTitle("Preset precedent"); next.setTitle("Preset suivant");
    for (auto* c : std::initializer_list<juce::Component*>{&bypass, &fewer, &more, &presets, &previous, &next}) addAndMakeVisible(*c);
    for (auto& d : dots) { d.x = centreX; d.y = centreY; }

    setResizable(true, true);
    setResizeLimits(650, 478, 1560, 1146);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio(designW / designH);
    setSize(845, 621);
    refresh();
    startTimerHz(30);
}
DoublerEditor::~DoublerEditor() { stopTimer(); setLookAndFeel(nullptr); }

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
    auto place = [this](juce::Component& c, int x, int y, int w, int h)
    {
        c.setTransform(juce::AffineTransform());
        c.setBounds(x, y, w, h);
        c.setTransform(juce::AffineTransform::scale(scale));
    };
    place(previous, 716, 70, 44, 52);
    place(presets, 768, 70, 240, 52);
    place(next, 1016, 70, 44, 52);
    place(bypass, 1083, 64, 163, 63);
    // quatre colonnes de 295 : Voix, Largeur, Décalage, Mix
    place(fewer, 90, 677, 46, 46);
    place(more, 280, 677, 46, 46);
    place(spread, 403, 600, 200, 200);
    place(timing, 698, 600, 200, 200);
    place(mix, 993, 600, 200, 200);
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
        d.tail += (view.delayMs.load() * 2.4f - d.tail) * .3f;
    }
    inLevel = std::max(proc.inputPeak.exchange(0), inLevel * .88f);
    doublesLevel = std::max(proc.doublesPeak.exchange(0), doublesLevel * .88f);
    outLevel = std::max(proc.outputPeak.exchange(0), outLevel * .88f);
    pulse += (meterPosition(inLevel) - pulse) * .5f;
    const juce::String name = utf8(doublerPresets[(size_t)proc.currentPreset.load()].name) + (proc.presetUntouched() ? "" : " *");
    if (presets.getText() != name) presets.setText(name, juce::dontSendNotification);
    repaint();
}

void DoublerEditor::drawScreen(juce::Graphics& g, bool active)
{
    g.setColour(screenFill); g.fillRoundedRectangle(screen, 16);
    const float top = screen.getY(), bottom = screen.getBottom();
    g.setColour(line);
    g.drawLine(screen.getX() + 40, centreY, screen.getRight() - 40, centreY, 1.5f);
    for (float x : {centreX - panReach, centreX, centreX + panReach}) g.drawLine(x, top + 34, x, bottom - 30, 1.5f);
    auto mark = [&g](const juce::String& s, float x, float y, juce::Font f, juce::Colour c, juce::Justification j = juce::Justification::centred)
    {
        label(g, s, juce::Rectangle<float>(260, 24).withCentre({x, y}), f, c, j);
    };
    mark("Gauche", centreX - panReach, top + 18, font(17, true), soft);
    mark("Centre", centreX, top + 18, font(17, true), soft);
    mark("Droite", centreX + panReach, top + 18, font(17, true), soft);
    mark(utf8("plus aigu"), screen.getX() + 176, top + 46, font(14), dim, juce::Justification::centredLeft);
    mark("plus grave", screen.getX() + 176, bottom - 40, font(14), dim, juce::Justification::centredLeft);
    mark(utf8("la tra\xc3\xaene = le d\xc3\xa9""calage"), screen.getRight() - 176, bottom - 40, font(14), dim, juce::Justification::centredRight);

    // les doubles
    const float size = 9.f + 12.f * pulse;
    const float mixAmount = proc.state.getRawParameterValue("mix")->load() / 100.f;
    for (const auto& d : dots)
    {
        if (d.shown < .01f) continue;
        const float alpha = d.shown * (.3f + .7f * mixAmount);
        if (d.tail > 2)
        {
            g.setGradientFill(juce::ColourGradient(accent.withAlpha(0.f), d.x - d.tail, d.y, accent.withAlpha(.5f * alpha), d.x, d.y, false));
            g.fillRoundedRectangle(d.x - d.tail, d.y - size * .45f, d.tail, size * .9f, size * .45f);
        }
        g.setColour(accent.withAlpha(.2f * alpha)); g.fillEllipse(juce::Rectangle<float>(size * 4, size * 4).withCentre({d.x, d.y}));
        g.setColour(accent.withAlpha(.4f + .6f * alpha)); g.fillEllipse(juce::Rectangle<float>(size * 2, size * 2).withCentre({d.x, d.y}));
    }
    // la voix principale : au centre, juste, à l'heure
    g.setColour(text.withAlpha(.25f * pulse));
    g.drawEllipse(juce::Rectangle<float>(40 + 32 * pulse, 40 + 32 * pulse).withCentre({centreX, centreY}), 2);
    g.setColour(active ? text : soft);
    g.fillEllipse(juce::Rectangle<float>(20 + 18 * pulse, 20 + 18 * pulse).withCentre({centreX, centreY}));
    mark("voix principale", centreX, bottom - 14, font(14), dim);
}

void DoublerEditor::drawMeters(juce::Graphics& g)
{
    const float y = 873;
    auto level = [&](float x, float w, float amount, juce::Colour colour)
    {
        g.setColour(bar); g.fillRoundedRectangle(x, y, w, 14, 7);
        if (amount > .01f) { g.setColour(colour); g.fillRoundedRectangle(x, y, std::max(14.f, w * amount), 14, 7); }
    };
    const auto left = juce::Justification::centredLeft;
    label(g, utf8("Entr\xc3\xa9""e"), {77, y - 6, 80, 26}, font(18), soft, left);
    level(157, 267, meterPosition(inLevel), juce::Colour(0xffb7b7c1));
    label(g, "Doubles", {452, y - 6, 100, 26}, font(18), soft, left);
    level(560, 265, meterPosition(doublesLevel), accent);
    label(g, "Sortie", {880, y - 6, 80, 26}, font(18), soft, left);
    level(960, 267, meterPosition(outLevel), juce::Colour(0xffeeeef0));
}

void DoublerEditor::paint(juce::Graphics& g)
{
    g.fillAll(window);
    g.addTransform(juce::AffineTransform::scale(scale));
    const bool active = proc.state.getRawParameterValue("bypass")->load() < .5f;
    const auto left = juce::Justification::centredLeft;

    // en-tête, commun à la gamme Swell
    g.setOpacity(1);
    g.drawImage(logo, {56, 56, 72, 65}, juce::RectanglePlacement::centred);
    label(g, "swell", {147, 42, 160, 56}, font(46, true), text, left);
    label(g, "AUDIO", {148, 101, 160, 24}, font(16, false, .32f), soft, left);
    g.setColour(line); g.fillRect(306.f, 57.f, 2.f, 74.f);
    label(g, "Vocal Doubler", {338, 58, 500, 64}, font(44, true), text, left);
    g.setColour(line); g.fillRect(0.f, 176.f, designW, 2.f);

    label(g, utf8("Une seule prise. Plusieurs voix, comme si tu les avais chant\xc3\xa9""es."), {0, 193, designW, 30}, font(21, false, .02f), muted);
    drawScreen(g, active);

    // commandes
    const char* names[]{"Voix", "Largeur", "D\xc3\xa9""calage", "Mix"};
    const char* hints[]{"Nombre de doubles", "\xc3\x89""carte en st\xc3\xa9r\xc3\xa9o", "D\xc3\xa9""cale les doubles", "Dose les doubles"};
    for (int i = 0; i < 4; ++i)
    {
        const float x = 60.f + 295.f * (float)i;
        label(g, utf8(names[i]), {x, 562, 295, 30}, font(24, true), text);
        label(g, utf8(hints[i]), {x, 806, 295, 26}, font(18, false, .02f), muted);
    }
    // le compteur de voix
    const auto count = juce::Rectangle<float>(124, 124).withCentre({207.5f, 700});
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff2d2e33), count.getCentreX(), count.getY(), juce::Colour(0xff212227), count.getCentreX(), count.getBottom(), false));
    g.fillEllipse(count);
    g.setColour(faceEdge); g.drawEllipse(count, 2);
    label(g, juce::String(juce::roundToInt(proc.state.getRawParameterValue("voices")->load())), count, font(58, true), text);

    g.setColour(line); g.fillRect(0.f, 842.f, designW, 2.f);
    drawMeters(g);
    label(g, utf8("v" JucePlugin_VersionString " \xc2\xb7 par @sevyondatracks"), {868, 920, 400, 24}, font(17, false, .02f), dim, juce::Justification::centredRight);
}
