#include "Ui.h"
#include <FontData.h>

namespace proteon::ui
{
static juce::Typeface::Ptr face (int which)
{
    static const juce::Typeface::Ptr f[] = { juce::Typeface::createSystemTypefaceFor (
                                                 FontData::InterRegular_ttf, FontData::InterRegular_ttfSize),
        juce::Typeface::createSystemTypefaceFor (FontData::InterSemiBold_ttf, FontData::InterSemiBold_ttfSize),
        juce::Typeface::createSystemTypefaceFor (FontData::SpaceGroteskBold_ttf, FontData::SpaceGroteskBold_ttfSize) };
    return f[which];
}

juce::Font font (float size, bool bold)
{
    return juce::Font (juce::FontOptions (face (bold ? 1 : 0)).withHeight (size));
}

juce::Font titleFont (float size)
{
    return juce::Font (juce::FontOptions (face (2)).withHeight (size));
}

String letter (int v)
{
    return String::charToString ((juce::juce_wchar) kVariantNames[juce::jlimit (0, 7, v)]);
}

void frame (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour fill, juce::Colour edge)
{
    g.setColour (fill);
    g.fillRoundedRectangle (r, 3);
    g.setColour (edge);
    g.drawRoundedRectangle (r.reduced (0.5f), 3, 1);
}

Look::Look()
{
    setColour (juce::PopupMenu::backgroundColourId, col::raised);
    setColour (juce::PopupMenu::textColourId, col::text);
    setColour (juce::PopupMenu::headerTextColourId, col::amber);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, col::red);
    setColour (juce::PopupMenu::highlightedTextColourId, col::text);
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
    setColour (juce::ResizableWindow::backgroundColourId, col::back);
    setColour (juce::DocumentWindow::textColourId, col::text);
    setDefaultSansSerifTypeface (face (0));
}

void Panel::paint (juce::Graphics& g)
{
    frame (g, getLocalBounds().toFloat(), col::panel, col::line);
    if (title.isEmpty())
        return;
    g.setColour (col::red);
    g.fillRect (10, 9, 4, header - 18);
    g.setColour (col::text);
    g.setFont (titleFont (17));
    const int w = juce::GlyphArrangement::getStringWidthInt (titleFont (17), title);
    g.drawText (title, 22, 0, w + 4, header, juce::Justification::centredLeft);
    if (subtitle.isNotEmpty())
    {
        g.setColour (col::dim);
        g.setFont (font (11.5f));
        g.drawText (subtitle, 30 + w, 1, 260, header, juce::Justification::centredLeft);
    }
}

void Btn::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    const bool over = isMouseOver(), down = isMouseButtonDown();
    if (! flat || on)
        frame (g, r,
            on ? onColour.withMultipliedBrightness (down ? 0.8f : 1.0f)
               : (over ? col::raised.brighter (0.08f) : col::raised),
            on ? onColour.brighter (0.3f) : (over ? col::lineHi : col::line));
    g.setColour (! isEnabled() ? col::faint
                               : (on ? (onColour == col::amber ? col::back : col::text)
                                     : (over || ! flat ? col::text : col::dim)));
    if (! icon.isEmpty())
    {
        const float s = std::min (r.getWidth(), r.getHeight()) * 0.42f;
        g.fillPath (icon, icon.getTransformToScaleToFit (r.withSizeKeepingCentre (s, s), true));
        return;
    }
    g.setFont (font (size, true));
    g.drawFittedText (text, getLocalBounds().reduced (menu ? 8 : 3, 0).withTrimmedRight (menu ? 12 : 0),
        menu ? juce::Justification::centredLeft : juce::Justification::centred, 1, 0.85f);
    if (menu)
    {
        juce::Path p;
        const float x = r.getRight() - 13, y = r.getCentreY() - 2;
        p.addTriangle (x, y, x + 8, y, x + 4, y + 5);
        g.fillPath (p);
    }
}

// ---------------------------------------------------------------------- potard
void Knob::paint (juce::Graphics& g)
{
    if (info.name.isEmpty())
        return;
    auto r = getLocalBounds().toFloat();
    const float labelH = written ? 21.0f : (compact ? 11.0f : 13.0f);
    auto label = r.removeFromBottom (labelH);
    const float d = std::min (r.getWidth(), r.getHeight()) - 3;
    const auto c = r.withSizeKeepingCentre (d, d);
    const float n = info.toNorm (value);
    const float a0 = juce::MathConstants<float>::pi * 1.25f, a1 = juce::MathConstants<float>::pi * 2.75f,
                a = a0 + (a1 - a0) * n;
    const bool live = hover || dragging;
    juce::Path ring, arc;
    const float rad = d / 2 - 1;
    ring.addCentredArc (c.getCentreX(), c.getCentreY(), rad, rad, 0, a0, a1, true);
    g.setColour (col::lineHi);
    g.strokePath (ring, juce::PathStrokeType (1.6f));
    const float zero = info.min < 0 && info.max > 0 ? a0 + (a1 - a0) * info.toNorm (0) : a0;
    arc.addCentredArc (c.getCentreX(), c.getCentreY(), rad, rad, 0, std::min (zero, a), std::max (zero, a), true);
    g.setColour (automated || locked ? col::amber : accent);
    g.strokePath (arc, juce::PathStrokeType (locked ? 3.4f : 2.4f));
    const auto body = c.reduced (d * 0.15f);
    g.setGradientFill ({ juce::Colour (0xff3a3a40), body.getX(), body.getY(), juce::Colour (0xff16161a), body.getX(),
        body.getBottom(), false });
    g.fillEllipse (body);
    g.setColour (live ? col::dim : col::line);
    g.drawEllipse (body, 1);
    const float s = std::sin (a), k = -std::cos (a), rr = body.getWidth() / 2;
    g.setColour (col::text);
    g.drawLine (c.getCentreX() + s * rr * (centre ? 0.66f : 0.35f), c.getCentreY() + k * rr * (centre ? 0.66f : 0.35f),
        c.getCentreX() + s * rr * 0.9f, c.getCentreY() + k * rr * 0.9f, 2);
    if (written)
    {
        g.setColour (value == info.def ? col::dim : col::text);
        g.setFont (font (9.5f, true));
        g.drawFittedText (
            textOf (value), label.removeFromTop (11).toNearestInt(), juce::Justification::centred, 1, 0.8f);
        g.setColour (live ? col::text : col::dim);
        g.setFont (font (8.5f));
        g.drawFittedText (info.name, label.toNearestInt(), juce::Justification::centred, 1, 0.75f);
        return;
    }
    g.setFont (font (compact ? 9.5f : 11.0f));
    if (centre)
    {
        g.setColour (col::text);
        g.setFont (font (10.5f, true));
        g.drawFittedText (
            info.text (value), c.reduced (d * 0.17f).toNearestInt(), juce::Justification::centred, 1, 0.7f);
        g.setColour (col::dim);
        g.setFont (font (10, true));
        g.drawText (tag, 0, 0, 12, 12, juce::Justification::topLeft);
        g.setFont (font (11.0f));
    }
    g.setColour (locked ? col::amber : (live ? col::text : col::dim));
    const auto txt = (live && ! centre) || showValue ? info.text (value) : info.name;
    g.drawText (txt, label.expanded (3, 0), juce::Justification::centred, true);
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
    if (info.name.isEmpty())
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
    {
        juce::PopupMenu m;
        const int cur = (int) std::lround (value - info.min);
        const int columns = info.choices.size() > 40 ? 4 : 1;
        for (int i = 0; i < info.choices.size(); ++i)
        {
            if (columns > 1 && i > 0 && i % 50 == 0)
                m.addColumnBreak();
            m.addItem (i + 1, info.choices[i], true, i == cur);
        }
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
            [safe = juce::Component::SafePointer<Knob> (this)] (int r)
            {
                if (r > 0 && safe)
                    safe->change (safe->info.min + (float) (r - 1));
            });
    }
}

void Knob::mouseDoubleClick (const juce::MouseEvent&)
{
    if (info.choices.isEmpty() && info.name.isNotEmpty())
    {
        if (onStart)
            onStart();
        change (info.def);
    }
}

void Knob::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (info.name.isEmpty() || std::abs (w.deltaX) > std::abs (w.deltaY))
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

void Knob::menu()
{
    juce::PopupMenu m;
    m.addSectionHeader (info.name + " : " + info.text (value));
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
            {
                auto* w = new juce::AlertWindow (safe->info.name,
                    U8 ("Entre ") + safe->info.text (safe->info.min) + " et " + safe->info.text (safe->info.max),
                    juce::MessageBoxIconType::NoIcon);
                w->addTextEditor ("v", String (safe->value));
                w->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
                w->addButton ("Annuler", 0, juce::KeyPress (juce::KeyPress::escapeKey));
                w->enterModalState (true,
                    juce::ModalCallbackFunction::create (
                        [safe, w] (int ok)
                        {
                            if (ok == 1 && safe)
                            {
                                if (safe->onStart)
                                    safe->onStart();
                                safe->change (
                                    w->getTextEditorContents ("v").replaceCharacter (',', '.').getFloatValue());
                            }
                        }),
                    true);
            }
            else if (safe->onMenu)
                safe->onMenu (r);
        });
}
} // namespace proteon::ui
