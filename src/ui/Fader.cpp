#include "Fader.h"

namespace proteon::ui
{
namespace
{
constexpr float kTop = 6, kKnee = -12, kBottom = -60, kUpper = 0.52f;
constexpr int kHead = 16, kFoot = 52; // marge en haut ; chiffre et crete en bas
} // namespace

Fader::Fader (bool l) : large (l)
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
        repaint (meters().expanded (2).toNearestInt());
    }
    if (std::abs (highest - peak) > 0.0005f)
    {
        peak = highest;
        repaint (foot());
    }
}

juce::Rectangle<float> Fader::track() const
{
    return { large ? 33.0f : 21.0f, (float) kHead, 5, (float) (getHeight() - kHead - kFoot) };
}

juce::Rectangle<float> Fader::meters() const
{
    const auto t = track();
    return large ? juce::Rectangle<float> ((float) getWidth() - 54, t.getY() - 6, 44, t.getHeight() + 12)
                 : juce::Rectangle<float> ((float) getWidth() - 22, t.getY() - 6, 17, t.getHeight() + 12);
}

juce::Rectangle<int> Fader::box() const
{
    return { 4, getHeight() - 38, (large ? 76 : getWidth() - 8), 21 };
}

juce::Rectangle<int> Fader::foot() const
{
    return large ? juce::Rectangle<int> (getWidth() - 100, getHeight() - 38, 96, 21)
                 : juce::Rectangle<int> (2, getHeight() - 15, getWidth() - 4, 14);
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
    if (foot().expanded (0, 2).contains (e.getPosition()))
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
    editor->setFont (title (12.5f));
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
    const auto t = track(), m = meters();
    g.setColour (juce::Colour (0xff08080a));
    g.fillRect (t);
    g.setColour (juce::Colour (0xff3a343a));
    g.drawRect (t, 1);
    for (int db : { 6, 3, 0, -3, -6, -9, -12, -18, -24, -36, -48, -60 })
    {
        const float y = t.getY() + placeOf ((float) db) * t.getHeight();
        const bool big = db == 0 || db == 6 || db == -6 || db == -12 || db == -24 || db == -48;
        g.setColour (db == 0 ? col::text : juce::Colour (0xff5a525a));
        g.fillRect (t.getX() - (big ? 9.0f : 6.0f), y - 0.5f, big ? 6.0f : 3.0f, 1.0f);
        g.fillRect (t.getRight() + 3, y - 0.5f, big ? 6.0f : 3.0f, 1.0f);
        if (large && big)
        {
            g.setColour (db == 0 ? col::text : col::dim);
            g.setFont (title (11.5f, Weight::Medium));
            g.drawText (String (db), (int) t.getRight() + 30, (int) y - 8, 30, 16, juce::Justification::centredLeft);
        }
    }
    const float half = (m.getWidth() - 3) / 2;
    for (int side = 0; side < 2; ++side)
    {
        const float heard = juce::Decibels::gainToDecibels (level[(size_t) side], -90.0f);
        segments (g, { m.getX() + (float) side * (half + 3), m.getY(), half, m.getHeight() },
            heard <= -60 ? 0.0f : 1 - placeOf (heard), (int) m.getHeight() / 5,
            accent == col::red && ! large ? col::red : col::amber, true);
    }
    const float y = t.getY() + placeOf (value) * t.getHeight(), x = t.getCentreX();
    g.setColour (accent);
    g.fillRect (x - 1.5f, y, 3.0f, t.getBottom() - y);
    const float w = large ? 27.0f : 18.0f, h = large ? 17.0f : 12.0f;
    juce::Path cap;
    cap.startNewSubPath (x - w + h * 0.47f, y - h);
    cap.lineTo (x + w, y - h);
    cap.lineTo (x + w - h * 0.47f, y + h);
    cap.lineTo (x - w, y + h);
    cap.closeSubPath();
    g.setColour (large ? juce::Colour (0xff33262b) : juce::Colour (0xff2a262d));
    g.fillPath (cap);
    g.setColour (large ? col::redText : juce::Colour (0xff8a7f88));
    g.strokePath (cap, juce::PathStrokeType (1));
    g.setColour (col::hot);
    g.fillRect (x - w + 3, y - 1, w * 2 - 6, 2.0f);

    g.setColour (col::well);
    g.fillRect (box());
    g.setColour (col::line);
    g.drawRect (box(), 1);
    g.setColour (col::text);
    g.setFont (title (large ? 14.0f : 12.5f, large ? Weight::Bold : Weight::Semi));
    g.drawFittedText (decibels (value) + " dB", box().reduced (2, 0), juce::Justification::centred, 1, 0.7f);
    const float top = juce::Decibels::gainToDecibels (peak, -100.0f);
    const bool hot = top > -0.95f;
    if (hot)
    {
        g.setColour (col::redFill);
        g.fillRect (foot());
    }
    g.setColour (hot ? juce::Colours::white : (large ? col::amberText : col::dim));
    g.setFont (large ? title (12.5f) : body (11));
    g.drawText (top < -60 ? U8 ("pic —") : "pic " + decibels (top), foot(),
        large ? juce::Justification::centredRight : juce::Justification::centred);
}
} // namespace proteon::ui
