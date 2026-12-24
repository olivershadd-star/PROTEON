#include "Fader.h"

namespace proteon::ui
{
namespace
{
constexpr float kTop = 6, kKnee = -12, kBottom = -60, kUpper = 0.52f;
constexpr int kHead = 8, kFoot = 48; // marge en haut ; chiffre et crete en bas
} // namespace

String decibels (float db)
{
    if (db <= kBottom + 0.1f)
        return U8 ("-∞");
    return (db > 0.04f ? "+" : "") + String (std::abs (db) < 0.05f ? 0.0f : db, 1).replaceCharacter ('.', ',');
}

Fader::Fader()
{
    setTooltip (U8 ("Glisser : volume. Maj : très fin. Molette : 0,5 dB. Double-clic : 0 dB. Clique le chiffre pour le "
                    "taper, la crête pour l'effacer."));
}

float Fader::placeOf (float db)
{
    if (db >= kKnee)
        return std::max (0.0f, (kTop - db) / (kTop - kKnee) * kUpper);
    return std::min (1.0f, kUpper + (kKnee - db) / (kKnee - kBottom) * (1 - kUpper));
}

float Fader::dbAt (float p)
{
    p = juce::jlimit (0.0f, 1.0f, p);
    return p <= kUpper ? kTop - p / kUpper * (kTop - kKnee) : kKnee - (p - kUpper) / (1 - kUpper) * (kKnee - kBottom);
}

void Fader::update (float db)
{
    if (std::abs (db - value) < 0.001f)
        return;
    value = db;
    repaint();
}

void Fader::meter (float left, float right, float highest)
{
    if (std::abs (left - level[0]) > 0.0005f || std::abs (right - level[1]) > 0.0005f)
    {
        level = { left, right };
        repaint (0, 0, 24, getHeight() - kFoot + 6);
    }
    if (std::abs (highest - peak) > 0.0005f)
    {
        peak = highest;
        repaint (0, getHeight() - 15, getWidth(), 15);
    }
}

juce::Rectangle<float> Fader::track() const
{
    return { (float) getWidth() / 2 - 5, (float) kHead, 3, (float) (getHeight() - kHead - kFoot) };
}

void Fader::resized()
{
    if (editor)
        editor->setBounds (box());
}

// ---------------------------------------------------------------------- gestes
void Fader::change (float db)
{
    db = std::round (juce::jlimit (kBottom, kTop, db) * 10) / 10;
    if (db == value)
        return;
    update (db);
    if (onChange)
        onChange (db);
}

void Fader::mouseDown (const juce::MouseEvent& e)
{
    dragging = false;
    if (box().contains (e.getPosition()))
    {
        type();
        return;
    }
    if (e.y > box().getBottom())
    {
        if (onClearPeak)
            onClearPeak();
        return;
    }
    // le geste part de la valeur en place : cliquer ne fait jamais sauter le volume
    dragging = true;
    lastY = e.y;
    place = placeOf (value);
    if (onStart)
        onStart();
}

void Fader::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging)
        return;
    const float speed = e.mods.isShiftDown() ? 0.12f : 1.0f;
    place = juce::jlimit (0.0f, 1.0f, place + (float) (e.y - lastY) / track().getHeight() * speed);
    lastY = e.y;
    change (dbAt (place));
}

void Fader::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (e.y >= box().getY())
        return;
    if (onStart)
        onStart();
    change (0);
    dragging = false;
}

void Fader::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const auto t = juce::Time::getMillisecondCounter();
    if (t - lastWheel > 800 && onStart)
        onStart();
    lastWheel = t;
    const float step = e.mods.isShiftDown() ? 0.1f : 0.5f;
    change (value + (w.deltaY > 0 ? step : -step));
}

void Fader::type()
{
    typing = true;
    editor = std::make_unique<juce::TextEditor>();
    editor->setFont (font (12.5f, true));
    editor->setJustification (juce::Justification::centred);
    editor->setText (decibels (value).replace (U8 ("-∞"), "-60"), false);
    editor->setBounds (box());
    addAndMakeVisible (*editor);
    editor->selectAll();
    editor->grabKeyboardFocus();
    auto close = [this] (bool keep)
    {
        if (! typing)
            return;
        typing = false;
        const auto text = editor->getText().replaceCharacter (',', '.').removeCharacters ("+ ");
        // la case se ferme apres son propre evenement
        juce::MessageManager::callAsync (
            [safe = juce::Component::SafePointer<Fader> (this)]
            {
                if (safe && ! safe->typing)
                    safe->editor.reset();
            });
        if (! keep || ! text.containsAnyOf ("0123456789"))
            return;
        if (onStart)
            onStart();
        change (text.getFloatValue());
    };
    editor->onReturnKey = [close] { close (true); };
    editor->onEscapeKey = [close] { close (false); };
    editor->onFocusLost = [close] { close (true); };
}

// ---------------------------------------------------------------------- dessin
void Fader::paint (juce::Graphics& g)
{
    paintMeter (g);
    paintScale (g);
    const auto r = track();
    const float y = r.getY() + placeOf (value) * r.getHeight();
    const auto cap = juce::Rectangle<float> (24, 18).withCentre ({ r.getCentreX(), y });
    g.setGradientFill (
        { juce::Colour (0xff77777e), 0, cap.getY(), juce::Colour (0xff3c3c42), 0, cap.getBottom(), false });
    g.fillRoundedRectangle (cap, 2);
    g.setColour (col::back);
    g.drawRoundedRectangle (cap, 2, 1);
    g.setColour (col::redHi);
    g.fillRect (cap.withSizeKeepingCentre (22, 2));

    frame (g, box().toFloat(), col::back, col::lineHi);
    g.setColour (col::text);
    g.setFont (font (12.5f, true));
    g.drawText (decibels (value), box(), juce::Justification::centred);

    const float top = juce::Decibels::gainToDecibels (peak, -60.0f);
    const juce::Rectangle<int> foot (2, getHeight() - 13, getWidth() - 4, 13);
    const bool hot = top > -0.95f;
    if (hot)
    {
        g.setColour (col::red);
        g.fillRoundedRectangle (foot.toFloat(), 3);
    }
    g.setColour (hot ? col::text : col::dim);
    g.setFont (font (9.5f));
    g.drawText (U8 ("crête ") + decibels (top), foot, juce::Justification::centred);
}

void Fader::paintMeter (juce::Graphics& g) const
{
    const auto r = track();
    const int count = (int) r.getHeight() / 6;
    for (int side = 0; side < 2; ++side)
    {
        const float heard = juce::Decibels::gainToDecibels (level[(size_t) side], -90.0f);
        for (int i = 0; i < count; ++i)
        {
            const float y = r.getBottom() - 5 - (float) i * 6, db = dbAt ((y + 2 - r.getY()) / r.getHeight());
            auto c = col::raised;
            if (db <= heard)
                c = db > -1 ? col::redHi : (db > -6 ? col::amber : col::amber.withMultipliedBrightness (0.82f));
            g.setColour (c);
            g.fillRect (3.0f + (float) side * 9, y, 8.0f, 4.0f);
        }
    }
}

void Fader::paintScale (juce::Graphics& g) const
{
    const auto r = track();
    g.setColour (col::back);
    g.fillRoundedRectangle (r, 1.5f);
    g.setColour (col::line);
    g.drawRoundedRectangle (r, 1.5f, 1);
    const int x = (int) r.getRight() + 2;
    auto line = [&] (float db, int width, juce::Colour c)
    {
        g.setColour (c);
        g.fillRect ((float) x, r.getY() + placeOf (db) * r.getHeight() - 0.5f, (float) width, 1.0f);
    };
    for (int db = 5; db > -12; --db)
        line ((float) db, 3, col::line);
    g.setFont (font (9.5f));
    for (int db : { 6, 3, 0, -3, -6, -9, -12, -18, -24, -36, -48, -60 })
    {
        line ((float) db, 6, db == 0 ? col::text : col::lineHi);
        g.setColour (db == 0 ? col::text : col::dim);
        g.drawText ((db > 0 ? "+" : "") + String (db), x + 11,
            (int) (r.getY() + placeOf ((float) db) * r.getHeight()) - 6, 26, 12, juce::Justification::left);
    }
}
} // namespace proteon::ui
