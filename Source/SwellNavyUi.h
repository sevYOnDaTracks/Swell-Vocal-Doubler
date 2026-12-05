// Swell Audio — interface "navy" commune à la gamme (Balance, Vocal Doubler, Spatial).
// Même fichier dans chaque plugin : palette, en-tête, potards à arc fin, boutons ronds,
// sélecteur de preset, menus, info-bulles et zoom 75 / 100 / 125 %.
// Repère de dessin : 1040 × 585 (16:9), mis à l'échelle d'un bloc.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace swellui
{
constexpr float designW = 1040.f, designH = 585.f;
constexpr int headerH = 47, bottomTop = 393;

// ───── Palette ─────
const juce::Colour bgTop{0xff111b28}, bgBottom{0xff0a111a}, plotTop{0xff0b1320}, plotBottom{0xff080e17};
const juce::Colour panel{0xff0e1724}, panelHi{0xff1a2636}, boxFill{0xff0f1925}, boxFillHot{0xff142030};
const juce::Colour text{0xffe3e8ee}, textDim{0xff8e9aa8}, textFaint{0xff5d6a7a};
const juce::Colour cyan{0xff2ad4c8}, slate{0xff3f5470};
const juce::Colour ok{0xff57d79e}, caution{0xfff4b765}, danger{0xffff6b6b};

inline juce::String utf8(const char* s) { return juce::String::fromUTF8(s); }
inline juce::Font font(float size, bool bold = false)
{
    return juce::Font(juce::FontOptions(size, bold ? juce::Font::bold : juce::Font::plain));
}
// capitales espacées des libellés (AMOUNT, MIX...)
inline juce::Font labelFont(float size = 12.5f)
{
    return juce::Font(juce::FontOptions(size, juce::Font::plain).withKerningFactor(0.22f));
}
inline void text1(juce::Graphics& g, const juce::String& s, juce::Rectangle<float> r, juce::Font f, juce::Colour c,
                  juce::Justification j = juce::Justification::centred)
{
    g.setColour(c); g.setFont(f); g.drawText(s, r, j, false);
}
inline juce::PathStrokeType roundStroke(float t) { return {t, juce::PathStrokeType::curved, juce::PathStrokeType::rounded}; }

// ───── Fond, en-tête, zone graphique ─────
inline void drawBackground(juce::Graphics& g)
{
    g.setGradientFill(juce::ColourGradient(bgTop, 0, 0, bgBottom, 0, designH, false));
    g.fillRect(0.f, 0.f, designW, designH);
    // halo discret derrière le grand potard
    g.setGradientFill(juce::ColourGradient(juce::Colours::white.withAlpha(.035f), 247, 470, juce::Colours::transparentWhite, 247 + 260, 470, true));
    g.fillRect(0.f, (float)bottomTop, designW, designH - (float)bottomTop);
    g.setColour(juce::Colours::white.withAlpha(.07f));
    g.drawHorizontalLine(headerH, 0, designW);
    g.drawHorizontalLine(bottomTop, 0, designW);
    // séparateurs : barre du bas, et entre la roue crantée et le zoom
    g.setColour(juce::Colours::white.withAlpha(.08f));
    g.drawVerticalLine(363, 440.f, 500.f);
    g.drawVerticalLine(799, 440.f, 500.f);
    g.setColour(juce::Colours::white.withAlpha(.12f));
    g.drawVerticalLine(981, 14.f, 34.f);
}

// Le S du vrai logo Swell, un trait, puis le nom du produit (ou « Swell Audio » si le logo manque).
inline void drawHeader(juce::Graphics& g, const juce::Image& logoMark, const juce::String& product)
{
    float x = 79.f;
    if (logoMark.isValid())
    {
        const float h = 23.f, w = h * (float)logoMark.getWidth() / (float)logoMark.getHeight();
        g.setOpacity(.95f);
        g.drawImage(logoMark, {28.f, 12.f, w, h}, juce::RectanglePlacement::stretchToFit);
        g.setOpacity(1.f);
    }
    else
    {
        text1(g, "Swell Audio", {26, 8, 120, 31}, font(17, true), text, juce::Justification::centredLeft);
        x = 154.f;
    }
    g.setColour(juce::Colours::white.withAlpha(.18f));
    g.drawVerticalLine(juce::roundToInt(x - 14.f), 14.f, 34.f);
    text1(g, product, {x, 8, 300, 31}, font(21), text, juce::Justification::centredLeft);
}

// Cadre de la zone principale : fond plus sombre, axes gauche, droit et bas.
inline void drawPlotFrame(juce::Graphics& g, juce::Rectangle<float> a)
{
    g.setGradientFill(juce::ColourGradient(plotTop, a.getX(), a.getY(), plotBottom, a.getX(), a.getBottom(), false));
    g.fillRect(a);
    g.setColour(juce::Colours::white.withAlpha(.16f));
    g.drawVerticalLine(juce::roundToInt(a.getX()), a.getY(), a.getBottom());
    g.drawVerticalLine(juce::roundToInt(a.getRight()) - 1, a.getY(), a.getBottom());
    g.drawHorizontalLine(juce::roundToInt(a.getBottom()), a.getX(), a.getRight());
}

// ───── Potards à arc fin ─────
constexpr float arcStart = juce::MathConstants<float>::pi * 1.25f, arcEnd = juce::MathConstants<float>::pi * 2.75f;

inline void drawBigKnob(juce::Graphics& g, juce::Rectangle<float> circle, float norm, const juce::String& value, bool hot, juce::Colour accent)
{
    const auto c = circle.getCentre();
    const float R = circle.getWidth() * .5f, av = arcStart + norm * (arcEnd - arcStart);
    g.setColour(juce::Colours::black.withAlpha(.35f));
    g.fillEllipse(circle.translated(0, 4).reduced(2));
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff1f2b3a), c.x, c.y - R, juce::Colour(0xff070c13), c.x, c.y + R, false));
    g.fillEllipse(circle.reduced(1));
    g.setColour(juce::Colours::white.withAlpha(.06f));
    g.drawEllipse(circle.reduced(1.5f), 1);

    const float rArc = R - 9.f;
    juce::Path track, arc;
    track.addCentredArc(c.x, c.y, rArc, rArc, 0, arcStart, arcEnd, true);
    g.setColour(juce::Colour(0xff0a121c)); g.strokePath(track, roundStroke(5));
    if (norm > .002f)
    {
        arc.addCentredArc(c.x, c.y, rArc, rArc, 0, arcStart, av, true);
        g.setColour(accent.withAlpha(.18f)); g.strokePath(arc, roundStroke(9));   // halo
        g.setColour(accent); g.strokePath(arc, roundStroke(3.5f));
    }
    const float rb = rArc - 9.f;
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff2a3644), c.x - rb * .6f, c.y - rb, juce::Colour(0xff0b121b), c.x + rb * .4f, c.y + rb, false));
    g.fillEllipse(c.x - rb, c.y - rb, rb * 2, rb * 2);
    g.setColour(juce::Colours::white.withAlpha(hot ? .16f : .09f));
    g.drawEllipse(c.x - rb + .5f, c.y - rb + .5f, rb * 2 - 1, rb * 2 - 1, 1);
    g.setColour(accent);
    g.drawLine({c.getPointOnCircumference(rArc + 2, av), c.getPointOnCircumference(rArc - 11, av)}, 2.2f);
    text1(g, value, circle.withSizeKeepingCentre(rb * 2, 40), font(30), text);
}

inline void drawSmallKnob(juce::Graphics& g, juce::Rectangle<float> circle, float norm, const juce::String& value, bool hot, juce::Colour accent)
{
    const auto c = circle.getCentre();
    const float rArc = circle.getWidth() * .5f - 4.f, av = arcStart + norm * (arcEnd - arcStart);
    juce::Path track, arc;
    track.addCentredArc(c.x, c.y, rArc, rArc, 0, arcStart, arcEnd, true);
    g.setColour(hot ? juce::Colour(0xff3a4758) : juce::Colour(0xff2e3a4a)); g.strokePath(track, roundStroke(2.6f));
    if (norm > .002f)
    {
        arc.addCentredArc(c.x, c.y, rArc, rArc, 0, arcStart, av, true);
        g.setColour(hot ? accent : juce::Colour(0xff9aa6b4)); g.strokePath(arc, roundStroke(2.6f));
    }
    g.setColour(hot ? accent : text);
    g.drawLine({c.getPointOnCircumference(rArc + 3, av), c.getPointOnCircumference(rArc - 7, av)}, 2);
    if (hot) text1(g, value, circle.reduced(12), font(13.5f), text);   // la valeur au survol et pendant le réglage
}

// libellé sous un potard ou un bouton rond
inline void drawControlLabel(juce::Graphics& g, const juce::String& s, float centreX, float y, bool hot = false, float size = 12.5f)
{
    text1(g, s, {centreX - 90, y, 180, 16}, labelFont(size), hot ? text : textDim);
}

// ───── Boutons ronds, icônes ─────
inline void drawDisc(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour ring, float ringAlpha)
{
    const float s = std::min(r.getWidth(), r.getHeight());
    r = r.withSizeKeepingCentre(s, s).reduced(2);
    g.setColour(juce::Colours::black.withAlpha(.3f)); g.fillEllipse(r.translated(0, 2));
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff1a2534), r.getCentreX(), r.getY(), juce::Colour(0xff0c131c), r.getCentreX(), r.getBottom(), false));
    g.fillEllipse(r);
    g.setColour(ring.withAlpha(ringAlpha)); g.drawEllipse(r.reduced(.5f), 1);
}

inline void drawPower(juce::Graphics& g, juce::Rectangle<float> r, bool processing, bool hot, juce::Colour accent)
{
    const auto c = r.getCentre();
    if (processing)
    {
        const float rr = std::min(r.getWidth(), r.getHeight()) * .5f - 1;
        g.setColour(accent.withAlpha(.10f)); g.fillEllipse(c.x - rr, c.y - rr, rr * 2, rr * 2);
    }
    drawDisc(g, r, processing ? accent : juce::Colours::white, processing ? (hot ? .75f : .5f) : (hot ? .16f : .08f));
    const float rr = 7.5f;
    juce::Path p;
    p.addCentredArc(c.x, c.y + .5f, rr, rr, 0, .65f, juce::MathConstants<float>::twoPi - .65f, true);
    p.startNewSubPath(c.x, c.y - rr - 1.5f); p.lineTo(c.x, c.y - 1.5f);
    g.setColour(processing ? accent : (hot ? text : textDim)); g.strokePath(p, roundStroke(1.8f));
}

inline void drawChevron(juce::Graphics& g, juce::Point<float> c, bool right, juce::Colour col)
{
    const float s = right ? 1.f : -1.f;
    juce::Path ch;
    ch.startNewSubPath(c.x - 2.5f * s, c.y - 5.5f); ch.lineTo(c.x + 2.5f * s, c.y); ch.lineTo(c.x - 2.5f * s, c.y + 5.5f);
    g.setColour(col); g.strokePath(ch, roundStroke(1.6f));
}

inline void drawGear(juce::Graphics& g, juce::Point<float> c, juce::Colour col)
{
    const int teeth = 8;
    juce::Path gear;
    for (int i = 0; i < teeth * 4; ++i)
    {
        const float a = juce::MathConstants<float>::twoPi * ((float)i - .5f) / (float)(teeth * 4);
        const auto pt = c.getPointOnCircumference((i % 4 == 0 || i % 4 == 1) ? 9.2f : 7.f, a);
        if (i == 0) gear.startNewSubPath(pt); else gear.lineTo(pt);
    }
    gear.closeSubPath();
    g.setColour(col);
    g.strokePath(gear, roundStroke(1.4f));
    g.drawEllipse(c.x - 3, c.y - 3, 6, 6, 1.4f);
}

inline void drawZoomBrackets(juce::Graphics& g, juce::Point<float> c, juce::Colour col)
{
    const float a = 7.5f, l = 4.2f;
    juce::Path p;
    for (int sx : {-1, 1})
        for (int sy : {-1, 1})
        {
            const juce::Point<float> k(c.x + (float)sx * a, c.y + (float)sy * a);
            p.startNewSubPath(k.x, k.y - (float)sy * l); p.lineTo(k); p.lineTo(k.x - (float)sx * l, k.y);
        }
    g.setColour(col);
    g.strokePath(p, juce::PathStrokeType(1.6f, juce::PathStrokeType::mitered, juce::PathStrokeType::square));
}

// Barre de niveau fine : libellé à gauche, barre à droite.
inline void drawLevelRow(juce::Graphics& g, const juce::String& name, float x, float y, float barW, float amount, juce::Colour col)
{
    text1(g, name, {x, y - 7, 60, 14}, font(11.5f), textDim, juce::Justification::centredLeft);
    const float bx = x + 52;
    g.setColour(juce::Colour(0xff1a2636)); g.fillRoundedRectangle(bx, y - 2, barW, 4, 2);
    if (amount > .01f) { g.setColour(col); g.fillRoundedRectangle(bx, y - 2, std::max(4.f, barW * amount), 4, 2); }
}

// ───── LookAndFeel ─────
// Le style d'un composant JUCE est choisi par son nom :
//   Slider  "big" / "small" (+ propriété "suffix" : " %", " ms"...)
//   Button  "Power" (bascule = bypass), "Prev", "Next", "Minus", "Plus", "Gear", "Zoom",
//           "Round" (bascule ronde avec texte), "Primary", sinon bouton texte sobre.
class NavyLook : public juce::LookAndFeel_V4
{
public:
    juce::Colour accent = cyan;

    NavyLook()
    {
        setColour(juce::ComboBox::textColourId, text);
        setColour(juce::PopupMenu::backgroundColourId, panelHi);
        setColour(juce::PopupMenu::textColourId, text);
        setColour(juce::PopupMenu::headerTextColourId, textDim);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, accent);
        setColour(juce::PopupMenu::highlightedTextColourId, bgBottom);
        setColour(juce::TooltipWindow::backgroundColourId, panelHi);
        setColour(juce::TooltipWindow::textColourId, text);
    }
    void setAccent(juce::Colour c) { accent = c; setColour(juce::PopupMenu::highlightedBackgroundColourId, c); }

    void drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider& s) override
    {
        const auto r = juce::Rectangle<float>((float)x, (float)y, (float)w, (float)h);
        const float d = std::min(r.getWidth(), r.getHeight());
        const auto circle = r.withSizeKeepingCentre(d, d);
        const juce::String value = juce::String(juce::roundToInt(s.getValue())) + s.getProperties()["suffix"].toString();
        const bool hot = s.isMouseOverOrDragging();
        if (s.getName() == "big") drawBigKnob(g, circle, pos, value, hot, accent);
        else drawSmallKnob(g, circle, pos, value, hot, accent);
    }

    void drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override
    {
        const auto name = b.getName();
        const auto r = b.getLocalBounds().toFloat();
        const bool on = b.getToggleState();
        if (name == "Power") { drawPower(g, r, !on, over, accent); return; }
        if (name == "Prev" || name == "Next" || name == "Gear" || name == "Zoom") return;   // icônes seules
        if (name == "Minus" || name == "Plus") { drawDisc(g, r, over ? accent : juce::Colours::white, over ? .6f : .1f); return; }
        if (name == "Round") { drawDisc(g, r, on ? accent : juce::Colours::white, on ? .75f : (over ? .16f : .08f)); return; }
        const auto box = r.reduced(.5f);
        if (name == "Primary")
        {
            g.setColour(over || down ? accent.brighter(.12f) : accent); g.fillRoundedRectangle(box, 5);
            return;
        }
        g.setColour(on ? accent.withAlpha(.16f) : (over ? boxFillHot : boxFill)); g.fillRoundedRectangle(box, 5);
        g.setColour(on ? accent.withAlpha(.8f) : juce::Colours::white.withAlpha(over ? .22f : .14f)); g.drawRoundedRectangle(box, 5, 1);
    }

    void drawButtonText(juce::Graphics& g, juce::TextButton& b, bool over, bool) override
    {
        const auto name = b.getName();
        const auto r = b.getLocalBounds().toFloat();
        const auto c = r.getCentre();
        const bool on = b.getToggleState();
        const bool open = b.getProperties()["menuOpen"];
        const auto icon = open ? accent : (over ? text : textDim);
        if (name == "Power") return;
        if (name == "Prev" || name == "Next") { drawChevron(g, c, name == "Next", over ? accent : text.withAlpha(.85f)); return; }
        if (name == "Gear") { drawGear(g, c, icon); return; }
        if (name == "Zoom") { drawZoomBrackets(g, c, icon); return; }
        if (name == "Minus" || name == "Plus")
        {
            g.setColour(over ? accent : text.withAlpha(.85f));
            g.fillRoundedRectangle(c.x - 5, c.y - .8f, 10, 1.6f, .8f);
            if (name == "Plus") g.fillRoundedRectangle(c.x - .8f, c.y - 5, 1.6f, 10, .8f);
            return;
        }
        if (name == "Round") { text1(g, b.getButtonText(), r, labelFont(10.5f), on ? accent : (over ? text : text.withAlpha(.8f))); return; }
        if (name == "Primary") { text1(g, b.getButtonText(), r, font(13.5f, true), bgBottom); return; }
        text1(g, b.getButtonText(), r, font(13.5f), on ? accent : (over ? text : text.withAlpha(.85f)));
    }

    void drawComboBox(juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box) override
    {
        const auto r = juce::Rectangle<float>((float)w, (float)h).reduced(.5f);
        const bool hot = box.isMouseOver(true) || box.isPopupActive();
        g.setColour(hot ? boxFillHot : boxFill); g.fillRoundedRectangle(r, 5);
        g.setColour(box.isPopupActive() ? accent.withAlpha(.7f) : juce::Colours::white.withAlpha(hot ? .22f : .14f));
        g.drawRoundedRectangle(r, 5, 1);
        const float cx = r.getRight() - 15, cy = r.getCentreY();
        juce::Path ch;
        ch.startNewSubPath(cx - 4, cy - 2); ch.lineTo(cx, cy + 2); ch.lineTo(cx + 4, cy - 2);
        g.setColour(hot ? text : textDim); g.strokePath(ch, roundStroke(1.4f));
    }
    juce::Font getComboBoxFont(juce::ComboBox&) override { return font(14); }
    void positionComboBoxText(juce::ComboBox& box, juce::Label& l) override
    {
        l.setBounds(14, 0, box.getWidth() - 44, box.getHeight());
        l.setFont(getComboBoxFont(box));
        l.setJustificationType(juce::Justification::centred);
        l.setMinimumHorizontalScale(.85f);
    }

    juce::Font getPopupMenuFont() override { return font(14); }
    void drawPopupMenuBackground(juce::Graphics& g, int w, int h) override
    {
        g.fillAll(panelHi);
        g.setColour(juce::Colours::white.withAlpha(.12f)); g.drawRect(0, 0, w, h);
    }
    void drawPopupMenuItem(juce::Graphics& g, const juce::Rectangle<int>& area, bool isSeparator, bool isActive, bool isHighlighted,
                           bool isTicked, bool hasSubMenu, const juce::String& t, const juce::String& shortcut,
                           const juce::Drawable* icon, const juce::Colour* textColour) override
    {
        if (isSeparator || hasSubMenu || icon != nullptr || shortcut.isNotEmpty())
        {
            LookAndFeel_V4::drawPopupMenuItem(g, area, isSeparator, isActive, isHighlighted, isTicked, hasSubMenu, t, shortcut, icon, textColour);
            return;
        }
        const bool hot = isHighlighted && isActive;   // seule la ligne pointée est colorée
        if (hot) { g.setColour(accent); g.fillRoundedRectangle(area.toFloat().reduced(3, 1.5f), 4); }
        if (isTicked)
        {
            const auto c = area.withWidth(area.getHeight()).toFloat().getCentre();
            const float u = (float)area.getHeight() * .13f;
            juce::Path tick;
            tick.startNewSubPath(c.x - 1.7f * u, c.y + .1f * u); tick.lineTo(c.x - .5f * u, c.y + 1.3f * u); tick.lineTo(c.x + 1.8f * u, c.y - 1.3f * u);
            g.setColour(hot ? bgBottom : accent); g.strokePath(tick, roundStroke(1.8f));
        }
        g.setColour(!isActive ? textFaint : (hot ? bgBottom : text));
        g.setFont(getPopupMenuFont());
        g.drawText(t, area.withTrimmedLeft(area.getHeight()).withTrimmedRight(12), juce::Justification::centredLeft, true);
    }

    juce::Rectangle<int> getTooltipBounds(const juce::String& s, juce::Point<int> pos, juce::Rectangle<int> parent) override
    {
        juce::TextLayout l; l.createLayout(tip(s), 280.f);
        const int w = (int)std::ceil(l.getWidth()) + 24, h = (int)std::ceil(l.getHeight()) + 16;
        return juce::Rectangle<int>(pos.x - w / 2, pos.y + 20, w, h).constrainedWithin(parent);
    }
    void drawTooltip(juce::Graphics& g, const juce::String& s, int w, int h) override
    {
        g.fillAll(panelHi);
        g.setColour(juce::Colours::white.withAlpha(.14f)); g.drawRect(0, 0, w, h);
        juce::TextLayout l; l.createLayout(tip(s), (float)w - 24);
        l.draw(g, {12.f, 8.f, (float)w - 24, (float)h - 16});
    }

private:
    static juce::AttributedString tip(const juce::String& s)
    {
        juce::AttributedString a; a.append(s, font(14), text); a.setWordWrap(juce::AttributedString::byWord); return a;
    }
};

// ───── Zoom 75 / 100 / 125 % ─────
inline const int zoomLevels[]{75, 100, 125};
inline juce::Rectangle<int> sizeForZoom(int percent)
{
    return {juce::roundToInt(designW * (float)percent / 100.f), juce::roundToInt(designH * (float)percent / 100.f)};
}
inline int zoomForWidth(int width)
{
    int best = 100, dist = 1 << 30;
    for (int z : zoomLevels)
        if (std::abs(sizeForZoom(z).getWidth() - width) < dist) { dist = std::abs(sizeForZoom(z).getWidth() - width); best = z; }
    return best;
}
// la taille tient dans la zone utile de l'écran qui affiche le plugin (marge pour la barre de titre de l'hôte)
inline bool zoomFits(const juce::Component& c, int percent)
{
    const auto& displays = juce::Desktop::getInstance().getDisplays();
    const juce::Displays::Display* d = c.isShowing() ? displays.getDisplayForRect(c.getScreenBounds()) : nullptr;
    if (d == nullptr) d = displays.getPrimaryDisplay();
    if (d == nullptr) return true;
    const auto r = sizeForZoom(percent);
    return r.getWidth() <= d->userArea.getWidth() && r.getHeight() + 40 <= d->userArea.getHeight();
}
// plus grand niveau qui tient, sans dépasser le niveau voulu
inline int fittingZoom(const juce::Component& c, int wanted)
{
    if (zoomFits(c, wanted)) return wanted;
    int z = zoomLevels[0];
    for (int level : zoomLevels) if (level < wanted && zoomFits(c, level)) z = level;
    return z;
}
inline juce::PopupMenu zoomMenu(const juce::Component& c, NavyLook& look, int idBase = 0)
{
    juce::PopupMenu m;
    m.setLookAndFeel(&look);
    const int active = zoomForWidth(c.getWidth());
    for (int i = 0; i < 3; ++i)
        m.addItem(juce::PopupMenu::Item(juce::String(zoomLevels[i]) + " %").setID(idBase + i + 1)
                      .setTicked(zoomLevels[i] == active).setEnabled(zoomLevels[i] == active || zoomFits(c, zoomLevels[i])));
    return m;
}
// Menu sous un bouton de l'en-tête, bords droits alignés ; le bouton s'éclaire tant qu'il est ouvert.
inline void showHeaderMenu(juce::Button& button, juce::PopupMenu menu, int width, std::function<void(int)> onResult)
{
    const auto b = button.getScreenBounds();
    const int w = juce::roundToInt((float)width * juce::Component::getApproximateScaleFactorForComponent(&button));
    button.getProperties().set("menuOpen", true);
    button.repaint();
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&button)
                           .withTargetScreenArea({b.getRight() - w, b.getY(), w, b.getHeight()})
                           .withMinimumWidth(width).withMaximumNumColumns(1).withStandardItemHeight(28),
                       [safe = juce::Component::SafePointer<juce::Button>(&button), onResult](int result)
                       {
                           if (safe != nullptr) { safe->getProperties().set("menuOpen", false); safe->repaint(); }
                           if (onResult) onResult(result);
                       });
}
} // namespace swellui
