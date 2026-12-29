#include "Ui.h"
#include <FontData.h>

namespace proteon::ui
{
// ====================================================================== couleurs et polices
juce::Colour col::of (Origin o)
{
    return o == Origin::RandomizerX ? amber : red;
}

juce::Colour col::textOf (Origin o)
{
    return o == Origin::RandomizerX ? amberText : redText;
}

juce::Colour col::variant (int v)
{
    static const juce::Colour c[] = { juce::Colour (0xffe33d49), juce::Colour (0xffffb347), juce::Colour (0xfff0e2c8),
        juce::Colour (0xffc25b2e), juce::Colour (0xff9d3d5c), juce::Colour (0xffb98d4a), juce::Colour (0xff7f6a86),
        juce::Colour (0xff6f7f86) };
    return c[juce::jlimit (0, 7, v)];
}

static juce::Typeface::Ptr face (int which)
{
    using namespace FontData;
    static const juce::Typeface::Ptr f[] = { juce::Typeface::createSystemTypefaceFor (
                                                 BarlowSemiCondensedMedium_ttf, BarlowSemiCondensedMedium_ttfSize),
        juce::Typeface::createSystemTypefaceFor (BarlowSemiCondensedSemiBold_ttf, BarlowSemiCondensedSemiBold_ttfSize),
        juce::Typeface::createSystemTypefaceFor (ChakraPetchMedium_ttf, ChakraPetchMedium_ttfSize),
        juce::Typeface::createSystemTypefaceFor (ChakraPetchSemiBold_ttf, ChakraPetchSemiBold_ttfSize),
        juce::Typeface::createSystemTypefaceFor (ChakraPetchBold_ttf, ChakraPetchBold_ttfSize),
        juce::Typeface::createSystemTypefaceFor (ShareTechMonoRegular_ttf, ShareTechMonoRegular_ttfSize) };
    return f[which];
}

juce::Font body (float size, bool semi)
{
    return juce::Font (juce::FontOptions (face (semi ? 1 : 0)).withPointHeight (size));
}

juce::Font title (float size, Weight w)
{
    return juce::Font (juce::FontOptions (face (2 + (int) w)).withPointHeight (size));
}

juce::Font mono (float size)
{
    return juce::Font (juce::FontOptions (face (5)).withPointHeight (size));
}

float widthOf (const juce::Font& f, const String& s)
{
    return juce::GlyphArrangement::getStringWidth (f, s);
}

// ====================================================================== formes
juce::Path cut (juce::Rectangle<float> r, float c)
{
    const float d = c * 0.469f; // la pente de la marque : 15 pour 32
    juce::Path p;
    p.startNewSubPath (r.getX() + d, r.getY());
    p.lineTo (r.getRight(), r.getY());
    p.lineTo (r.getRight(), r.getBottom() - c);
    p.lineTo (r.getRight() - d, r.getBottom());
    p.lineTo (r.getX(), r.getBottom());
    p.lineTo (r.getX(), r.getY() + c);
    p.closeSubPath();
    return p;
}

juce::Path logo (float x, float y, float h)
{
    juce::Path p;
    const float k = h / 32;
    auto shape = [&] (std::initializer_list<juce::Point<float>> points)
    {
        bool first = true;
        for (auto q : points)
        {
            q = { x + q.x * k, y + q.y * k };
            if (first)
                p.startNewSubPath (q);
            else
                p.lineTo (q);
            first = false;
        }
        p.closeSubPath();
    };
    shape ({ { 0, 32 }, { 15, 0 }, { 22, 0 }, { 9, 32 } });
    shape ({ { 18, 32 }, { 30, 6 }, { 44, 32 }, { 35, 32 }, { 30, 21 }, { 26, 32 } });
    return p;
}

void frame (juce::Graphics& g, juce::Rectangle<float> r, float c, juce::Colour fill, juce::Colour edge)
{
    const auto p = cut (r.reduced (0.5f), c);
    g.setColour (fill);
    g.fillPath (p);
    g.setColour (edge);
    g.strokePath (p, juce::PathStrokeType (1));
}

void accents (juce::Graphics& g, juce::Rectangle<float> r, float c, juce::Colour colour, float length)
{
    r = r.reduced (0.5f);
    const float d = c * 0.469f;
    juce::Path a, b;
    a.startNewSubPath (r.getX(), r.getY() + c + length * 0.45f);
    a.lineTo (r.getX(), r.getY() + c);
    a.lineTo (r.getX() + d, r.getY());
    a.lineTo (r.getX() + d + length, r.getY());
    b.startNewSubPath (r.getRight(), r.getBottom() - c - length * 0.3f);
    b.lineTo (r.getRight(), r.getBottom() - c);
    b.lineTo (r.getRight() - d, r.getBottom());
    b.lineTo (r.getRight() - d - length * 0.6f, r.getBottom());
    g.setColour (colour);
    g.strokePath (a, juce::PathStrokeType (1.6f));
    g.setColour (colour.withAlpha (0.55f));
    g.strokePath (b, juce::PathStrokeType (1.6f));
}

void glass (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto p = cut (r.reduced (0.5f), 14);
    g.setColour (col::glass);
    g.fillPath (p);
    {
        const juce::Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (p);
        g.setColour (juce::Colour (0xff1b1309));
        for (float y = r.getY(); y < r.getBottom(); y += 4)
            g.fillRect (r.getX(), y, r.getWidth(), 2.0f);
    }
    g.setColour (col::glassLine);
    g.strokePath (p, juce::PathStrokeType (1));
}

void segments (
    juce::Graphics& g, juce::Rectangle<float> r, float amount, int count, juce::Colour c, bool vertical, bool hotTop)
{
    const float lit = amount * (float) count, unit = (vertical ? r.getHeight() : r.getWidth()) / (float) count;
    for (int i = 0; i < count; ++i)
    {
        const bool on = (float) i + 0.5f < lit;
        g.setColour (
            ! on ? juce::Colour (0xff25232a) : (hotTop && (float) i / (float) count > 0.92f ? col::redText : c));
        if (vertical)
            g.fillRect (r.getX(), r.getBottom() - (float) (i + 1) * unit + 0.8f, r.getWidth(), unit - 1.4f);
        else
            g.fillRect (r.getX() + (float) i * unit, r.getY(), unit - 1.4f, r.getHeight());
    }
}

String letter (int v)
{
    return String::charToString ((juce::juce_wchar) kVariantNames[juce::jlimit (0, 7, v)]);
}

String decibels (float db)
{
    if (db <= -59.9f)
        return U8 ("-∞");
    return String (std::abs (db) < 0.05f ? 0.0f : db, 1).replaceCharacter ('.', ',');
}

void icon (juce::Graphics& g, Icon i, juce::Rectangle<float> r, juce::Colour c)
{
    struct Shape
    {
        const char* d;
        bool fill;
    };

    static const std::map<Icon, Shape> all { { Icon::Play, { "M4 2.5L13.5 8L4 13.5Z", true } },
        { Icon::Stop, { "M3.5 3.5H12.5V12.5H3.5Z", true } }, { Icon::Up, { "M3 11L8 5L13 11Z", true } },
        { Icon::Down, { "M3 5L8 11L13 5Z", true } }, { Icon::Left, { "M11 3L5 8L11 13Z", true } },
        { Icon::Right, { "M5 3L11 8L5 13Z", true } },
        { Icon::Lock, { "M4 7.5H12V13.5H4ZM5.5 7.5V5A2.5 2.5 0 0 1 10.5 5V7.5", false } },
        { Icon::Undo, { "M6 3L3 6L6 9M3 6H10A3.5 3.5 0 0 1 10 13H6", false } },
        { Icon::Redo, { "M10 3L13 6L10 9M13 6H6A3.5 3.5 0 0 0 6 13H10", false } },
        { Icon::Folder, { "M2 4H6.5L8 5.5H14V12.5H2Z", false } },
        { Icon::Gear,
            { "M8 5.4A2.6 2.6 0 1 0 8 10.6A2.6 2.6 0 1 0 8 5.4M8 1.8V3.8M8 12.2V14.2M1.8 8H3.8M12.2 8H14.2M3.6 3.6L5 "
              "5M11 11L12.4 12.4M12.4 3.6L11 5M5 11L3.6 12.4",
                false } },
        { Icon::More, { "M3 8H3.2M8 8H8.2M13 8H13.2", false } },
        { Icon::Pen, { "M3 13L3.8 9.8L10.8 2.8L13.2 5.2L6.2 12.2Z", false } },
        { Icon::Close, { "M4 4L12 12M12 4L4 12", false } }, { Icon::Plus, { "M8 3V13M3 8H13", false } },
        { Icon::Caret, { "M4 6L8 10L12 6", false } },
        { Icon::Metronome, { "M6 2.5H10L12.5 13.5H3.5ZM8 11L12.5 4.5", false } },
        { Icon::Help, { "M5.5 6A2.5 2.5 0 1 1 8 8.7V10M8 12.8V13", false } } };
    const auto it = all.find (i);
    if (it == all.end())
        return;
    auto p = juce::Drawable::parseSVGPath (it->second.d);
    const auto t = juce::AffineTransform::scale (r.getWidth() / 16, r.getHeight() / 16).translated (r.getX(), r.getY());
    g.setColour (c);
    if (it->second.fill)
        g.fillPath (p, t);
    else
        g.strokePath (p, juce::PathStrokeType (1.7f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), t);
}

// ====================================================================== boutons
void Btn::setOn (bool b)
{
    if (b == on)
        return;
    on = b;
    repaint();
}

void Btn::setText (const String& t)
{
    if (t == text)
        return;
    text = t;
    repaint();
}

void Btn::mouseUp (const juce::MouseEvent& e)
{
    repaint();
    if (! isEnabled() || ! getLocalBounds().contains (e.getPosition()))
        return;
    // une copie : l'action peut changer ce bouton
    const auto f = e.mods.isPopupMenu() ? onRight : onClick;
    if (f)
        f();
}

void Btn::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    const bool over = isEnabled() && isMouseOver(), down = isEnabled() && isMouseButtonDown();
    auto fill = on ? (colour == col::red ? col::redFill : colour) : col::raised;
    if (over)
        fill = fill.brighter (0.12f);
    if (down)
        fill = fill.darker (0.2f);
    juce::Path p;
    if (slanted)
    {
        const float d = r.getHeight() * 0.466f;
        p.startNewSubPath (r.getX() + d, r.getY());
        p.lineTo (r.getRight(), r.getY());
        p.lineTo (r.getRight() - d, r.getBottom());
        p.lineTo (r.getX(), r.getBottom());
        p.closeSubPath();
    }
    else
        p.addRoundedRectangle (r, 2);
    g.setColour (fill);
    g.fillPath (p);
    g.setColour (on ? colour : (over ? col::lineHi : col::line));
    g.strokePath (p, juce::PathStrokeType (1));
    if (! under.isTransparent())
    {
        g.setColour (under);
        g.fillRect (r.getX(), r.getBottom() - 1.5f, r.getWidth(), 2.0f);
    }
    const auto ink = ! isEnabled()
                         ? col::faint.withAlpha (0.6f)
                         : (on ? (colour == col::red ? juce::Colours::white : juce::Colour (0xff140a0b)) : col::text);
    if (icon != Icon::None)
    {
        const float s = std::min (14.0f, std::min (r.getWidth(), r.getHeight()) * 0.62f);
        ui::icon (g, icon, r.withSizeKeepingCentre (s, s), ink);
        return;
    }
    g.setColour (ink);
    g.setFont (title (size, slanted ? Weight::Bold : Weight::Semi));
    auto in = getLocalBounds().reduced (menu ? 7 : 3, 0);
    if (menu)
    {
        ui::icon (g, Icon::Caret, { r.getRight() - 17, r.getCentreY() - 5.5f, 11, 11 }, on ? ink : col::dim);
        in.removeFromRight (12);
        g.setFont (body (12.5f));
    }
    g.drawFittedText (text, in, menu ? juce::Justification::centredLeft : juce::Justification::centred, 1, 0.8f);
}

void Switch::paint (juce::Graphics& g)
{
    const float y = (float) getHeight() / 2;
    const juce::Rectangle<float> box (0.5f, y - 5.5f, 23, 11);
    g.setColour (col::well);
    g.fillRect (box);
    g.setColour (on ? colour : (isMouseOver() ? col::lineHi : juce::Colour (0xff4a434a)));
    g.drawRect (box, 1);
    g.setColour (on ? colour : juce::Colour (0xff5a5259));
    g.fillRect (box.getX() + (on ? 12.0f : 2.0f), box.getY() + 2, 9.0f, 7.0f);
    g.setColour (on ? col::text : col::faint);
    g.setFont (title (11));
    g.drawFittedText (text, getLocalBounds().withTrimmedLeft (29), juce::Justification::centredLeft, 1, 0.75f);
}

// ====================================================================== potard
void Knob::set (const ParamInfo& i, float v)
{
    info = i;
    value = v;
    setTooltip (i.shown() + " : " + textOf (v));
    repaint();
}

void Knob::update (float v)
{
    if (v == value)
        return;
    value = v;
    setTooltip (info.shown() + " : " + textOf (v));
    repaint();
}

void Knob::setGhost (float x)
{
    if (std::abs (x - ghost) < 0.006f)
        return;
    ghost = x;
    repaint();
}

void Knob::over (bool b)
{
    hover = b;
    repaint();
}

void Knob::paint (juce::Graphics& g)
{
    if (empty())
        return;
    const float w = (float) getWidth(), cx = w / 2, cy = (named ? 13.0f : 0.0f) + radius + 6;
    const float a0 = -juce::MathConstants<float>::pi * 0.75f, sweep = juce::MathConstants<float>::pi * 1.5f;
    const float n = info.toNorm (value), zero = info.min < 0 && info.max > 0 ? info.toNorm (0) : 0.0f;
    const bool live = hover || dragging;
    auto at = [&] (float x, float r) -> juce::Point<float>
    {
        const float a = a0 + sweep * x;
        return { cx + r * std::sin (a), cy - r * std::cos (a) };
    };
    constexpr int count = 27;
    juce::Path lit, dark;
    const float lo = std::min (zero, n), hi = std::max (zero, n);
    for (int i = 0; i < count; ++i)
    {
        const float x = ((float) i + 0.5f) / count;
        auto& p = x > lo - 0.004f && x < hi + 0.004f && hi - lo > 0.008f ? lit : dark;
        p.startNewSubPath (at (x, radius - 2));
        p.lineTo (at (x, radius + 2));
    }
    const float thick = radius * sweep / count * 0.6f;
    g.setColour (live ? juce::Colour (0xff4d454f) : juce::Colour (0xff39333b));
    g.strokePath (dark, juce::PathStrokeType (thick));
    g.setColour (locked ? col::hot : accent);
    g.strokePath (lit, juce::PathStrokeType (thick));
    if (ghost >= 0)
    {
        // le mouvement du moment, en trait clair autour
        juce::Path q;
        const float a = a0 + sweep * std::min (n, ghost), b = a0 + sweep * std::max (n, ghost);
        q.addCentredArc (cx, cy, radius + 4.5f, radius + 4.5f, 0, a, b + 0.06f, true);
        g.setColour (col::hot);
        g.strokePath (q, juce::PathStrokeType (1.4f));
    }
    const auto disc = juce::Rectangle<float> (radius * 2 - 10, radius * 2 - 10).withCentre ({ cx, cy });
    g.setColour (juce::Colour (0xff1d1d24));
    g.fillEllipse (disc);
    g.setColour (live ? col::dim : juce::Colour (0xff45404a));
    g.drawEllipse (disc, 1);
    g.setColour (juce::Colour (0xff141419));
    g.fillEllipse (disc.reduced (4));
    g.setColour (col::hot);
    g.drawLine ({ at (n, radius * 0.28f), at (n, radius - 6) }, 2);
    if (automated)
    {
        g.setColour (col::hot);
        g.fillEllipse (cx - 2, cy + radius - 1, 4, 4);
    }
    if (named)
    {
        g.setColour (live || locked ? col::text : col::dim);
        g.setFont (body (11));
        g.drawFittedText (info.shown(), 0, 0, getWidth(), 13, juce::Justification::centred, 1, 0.65f);
    }
    if (valued)
    {
        g.setColour (locked ? col::amberText : col::text);
        g.setFont (title (radius > 17 ? 12.5f : 11.5f, Weight::Medium));
        g.drawFittedText (
            textOf (value), 0, (int) (cy + radius), getWidth(), 16, juce::Justification::centred, 1, 0.6f);
    }
}

void ValueBox::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (col::well);
    g.fillRoundedRectangle (r, 2);
    g.setColour (locked ? col::amber : (hover || dragging ? col::faint : (strong ? col::lineHi : col::line)));
    g.drawRoundedRectangle (r, 2, 1);
    if (empty())
        return;
    g.setColour (isEnabled() ? col::text : col::faint);
    g.setFont (title (size, strong ? Weight::Bold : Weight::Semi));
    g.drawFittedText (textOf (value), getLocalBounds().reduced (3, 0), juce::Justification::centred, 1, 0.75f);
}

void Knob::change (float v)
{
    v = info.snap (v);
    if (v == value)
        return;
    update (v);
    if (onChange)
        onChange (v);
}

void Knob::mouseDown (const juce::MouseEvent& e)
{
    if (empty() || ! isEnabled())
        return;
    if (e.mods.isPopupMenu())
    {
        menu();
        return;
    }
    startNorm = info.toNorm (value);
    dragging = true;
    if (onStart)
        onStart();
}

void Knob::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging)
        return;
    const float range = e.mods.isShiftDown() ? 1200.0f : 170.0f;
    change (
        info.fromNorm (startNorm + (float) (e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY()) / range));
}

void Knob::mouseUp (const juce::MouseEvent& e)
{
    if (! dragging)
        return;
    dragging = false;
    repaint();
    if (! info.choices.isEmpty() && ! e.mouseWasDraggedSinceMouseDown())
        choose();
}

void Knob::choose()
{
    juce::PopupMenu m;
    const int now = (int) std::lround (value - info.min), columns = info.choices.size() > 40 ? 4 : 1;
    for (int i = 0; i < info.choices.size(); ++i)
    {
        if (columns > 1 && i > 0 && i % 50 == 0)
            m.addColumnBreak();
        m.addItem (i + 1, info.choices[i], true, i == now);
    }
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
        [safe = juce::Component::SafePointer<Knob> (this)] (int r)
        {
            if (r > 0 && safe)
                safe->change (safe->info.min + (float) (r - 1));
        });
}

void Knob::mouseDoubleClick (const juce::MouseEvent&)
{
    if (empty() || ! info.choices.isEmpty())
        return;
    if (onStart)
        onStart();
    change (info.def);
}

void Knob::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (empty() || ! isEnabled() || std::abs (w.deltaX) > std::abs (w.deltaY))
    {
        Component::mouseWheelMove (e, w);
        return;
    }
    const auto t = juce::Time::getMillisecondCounter();
    if (t - lastWheel > 800 && onStart)
        onStart();
    lastWheel = t;
    if (info.step > 0)
        change (value + (w.deltaY > 0 ? info.step : -info.step));
    else
        change (info.fromNorm (info.toNorm (value) + w.deltaY * (e.mods.isShiftDown() ? 0.02f : 0.12f)));
}

void ask (const String& name, const String& message, const String& now, std::function<void (String)> done)
{
    auto* w = new juce::AlertWindow (name, message, juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("v", now);
    w->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Annuler", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true,
        juce::ModalCallbackFunction::create (
            [w, done] (int ok)
            {
                if (ok == 1)
                    done (w->getTextEditorContents ("v"));
            }),
        true);
}

void Knob::menu()
{
    juce::PopupMenu m;
    m.addSectionHeader (info.shown() + " : " + textOf (value));
    m.addItem (1, U8 ("Valeur de départ"));
    m.addItem (2, U8 ("Taper une valeur…"), info.choices.isEmpty());
    if (extendMenu)
        extendMenu (m);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
        [safe = juce::Component::SafePointer<Knob> (this)] (int r)
        {
            if (! safe || r == 0)
                return;
            if (r == 1)
            {
                if (safe->onStart)
                    safe->onStart();
                safe->change (safe->info.def);
            }
            else if (r == 2)
                ask (safe->info.shown(),
                    U8 ("Entre ") + safe->textOf (safe->info.min) + " et " + safe->textOf (safe->info.max),
                    safe->textOf (safe->value),
                    [safe] (const String& typed)
                    {
                        if (! safe)
                            return;
                        if (safe->onStart)
                            safe->onStart();
                        safe->change (safe->info.parse (typed));
                    });
            else if (safe->onMenu)
                safe->onMenu (r);
        });
}

// ====================================================================== menus et fenetres
Look::Look()
{
    using S = ColourScheme;
    // barre de titre, reglages de la carte son, fenetres de fichiers
    setColourScheme (S (col::back, col::panel, col::raised, col::lineHi, col::text, col::red, juce::Colours::white,
        col::redFill, col::text));
    setColour (juce::PopupMenu::backgroundColourId, col::raised);
    setColour (juce::PopupMenu::textColourId, col::text);
    setColour (juce::PopupMenu::headerTextColourId, col::amberText);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, col::redFill);
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour (juce::TooltipWindow::backgroundColourId, col::raised);
    setColour (juce::TooltipWindow::textColourId, col::text);
    setColour (juce::TooltipWindow::outlineColourId, col::lineHi);
    setColour (juce::ScrollBar::thumbColourId, col::lineHi);
    setColour (juce::AlertWindow::backgroundColourId, col::raised);
    setColour (juce::AlertWindow::textColourId, col::text);
    setColour (juce::AlertWindow::outlineColourId, col::lineHi);
    setColour (juce::TextButton::buttonColourId, col::panel);
    setColour (juce::TextButton::textColourOffId, col::text);
    setColour (juce::TextEditor::backgroundColourId, col::well);
    setColour (juce::TextEditor::textColourId, col::text);
    setColour (juce::TextEditor::outlineColourId, col::lineHi);
    setColour (juce::TextEditor::focusedOutlineColourId, col::red);
    setColour (juce::TextEditor::highlightColourId, col::redFill);
    setColour (juce::CaretComponent::caretColourId, col::hot);
    setColour (juce::ResizableWindow::backgroundColourId, col::back);
    setColour (juce::DocumentWindow::textColourId, col::text);
    setDefaultSansSerifTypeface (face (0));
}
} // namespace proteon::ui
