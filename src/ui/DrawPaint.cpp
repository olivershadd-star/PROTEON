// PROTEON - ANKS Labs
// La vue DESSIN : tracer a la souris, et montrer la grille, les notes et la courbe.
#include "Draw.h"

namespace proteon::ui
{
namespace
{
String stamp (const char* tag)
{
    return tag + String (juce::Time::getMillisecondCounter()) + "-";
}
} // namespace

juce::Point<float> Draw::unit (juce::Point<float> p) const
{
    return { juce::jlimit (0.0f, 1.0f, (p.x - kArea.getX()) / kArea.getWidth()),
        juce::jlimit (0.0f, 1.0f, (kArea.getBottom() - p.y) / kArea.getHeight()) };
}

juce::Point<float> Draw::onScreen (juce::Point<float> p) const
{
    return { kArea.getX() + p.x * kArea.getWidth(), kArea.getBottom() - p.y * kArea.getHeight() };
}

void Draw::mouseDown (const juce::MouseEvent& e)
{
    drawing = false;
    drag = -1;
    if (! kArea.expanded (4).contains (e.position) || ! lab.current())
        return;
    if (automation())
    {
        pressPoint (e);
        return;
    }
    const auto* m = data();
    if (m->move == Move::Lfo)
    {
        lab.say (U8 ("Ce macro suit un LFO : choisis « Dessin » pour tracer à la souris."));
        return;
    }
    if (work.empty())
        work.fill (0);
    drawing = true;
    last = unit (e.position);
    stroke (last, last);
}

void Draw::stroke (juce::Point<float> a, juce::Point<float> b)
{
    const int n = work.shape == Drawing::Free ? (int) work.v.size() : work.bars * 16;
    const int i = std::min (n - 1, (int) (a.x * (float) n)), j = std::min (n - 1, (int) (b.x * (float) n));
    for (int k = std::min (i, j); k <= std::max (i, j); ++k)
    {
        const float f = i == j ? 1.0f : (float) (k - i) / (float) (j - i), y = a.y + (b.y - a.y) * f;
        if (work.shape == Drawing::Free)
            work.setPoint (k, y);
        else
            work.setStep (k, y);
    }
    repaint();
}

void Draw::pressPoint (const juce::MouseEvent& e)
{
    if (st.lane.block < 0)
    {
        targets();
        return;
    }
    if (pencil)
    {
        drag = -2;
        mouseDrag (e);
        return;
    }
    for (int i = 0; i < (int) points.size(); ++i)
        if (onScreen (points[(size_t) i]).getDistanceFrom (e.position) < 10)
            drag = i;
    if (e.mods.isPopupMenu())
    {
        if (drag >= 0)
            points.erase (points.begin() + drag);
        const bool removed = drag >= 0;
        drag = -1;
        if (removed)
            saveLane();
        return;
    }
    if (drag < 0)
    {
        const auto p = unit (e.position);
        auto it = std::lower_bound (points.begin(), points.end(), p, [] (auto a, auto b) { return a.x < b.x; });
        drag = (int) (it - points.begin());
        points.insert (it, p);
    }
    repaint();
}

void Draw::saveLane()
{
    lab.remember (stamp ("courbe"));
    lab.setLane (st.lane, points);
    st.refresh();
}

void Draw::mouseDrag (const juce::MouseEvent& e)
{
    const auto p = unit (e.position);
    if (drawing)
    {
        stroke (last, p);
        last = p;
        return;
    }
    if (drag == -2)
    {
        const float w = 1.0f / 96, x = std::round (p.x / w) * w;
        points.erase (
            std::remove_if (points.begin(), points.end(), [&] (auto q) { return std::abs (q.x - x) < w * 0.9f; }),
            points.end());
        points.push_back ({ x, p.y });
        std::sort (points.begin(), points.end(), [] (auto a, auto b) { return a.x < b.x; });
    }
    else if (drag >= 0 && drag < (int) points.size())
    {
        const float lo = drag > 0 ? points[(size_t) drag - 1].x : 0,
                    hi = drag + 1 < (int) points.size() ? points[(size_t) drag + 1].x : 1;
        points[(size_t) drag] = { juce::jlimit (lo, hi, p.x), p.y };
    }
    else
        return;
    repaint();
}

void Draw::mouseUp (const juce::MouseEvent&)
{
    const bool curve = drag != -1, line = drawing;
    drag = -1;
    drawing = false;
    if (curve)
        saveLane();
    if (line)
        commit ("trait");
}

void Draw::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    frame (g, r, 18, col::panel, col::edge);
    accents (g, r, 18, col::red, 60);
    const auto* c = lab.current();
    if (! c)
    {
        g.setColour (col::dim);
        g.setFont (body (15));
        g.drawText ("Cette piste est vide.", getLocalBounds(), juce::Justification::centred);
        return;
    }
    const auto* m = data();
    g.setColour (col::dim);
    g.setFont (body (12));
    g.drawText (automation() ? U8 ("Réglage") : String ("Cible"), 14, kLine, 48, 24, juce::Justification::centredLeft);
    if (from.isVisible())
    {
        g.drawText ("de", 340, kLine, 20, 24, juce::Justification::centredLeft);
        g.drawText (U8 ("à"), 452, kLine, 16, 24, juce::Justification::centredLeft);
    }
    if (m && m->move == Move::Lfo)
        g.drawText ("Amplitude", 502, kTools, 56, 24, juce::Justification::centredLeft);
    else if (m)
        g.drawText ("Mesures", 467, kTools, 46, 24, juce::Justification::centredLeft);
    String tip =
        U8 ("Glisse la souris pour dessiner. La courbe suit la lecture ; à l'arrêt, le potard reprend la main.");
    if (automation())
        tip = pencil ? U8 ("Dessine à main levée sur toute la boucle.")
                     : U8 ("Clique pour poser un point, glisse-le, clic droit pour le retirer.");
    else if (m && m->move == Move::Lfo)
        tip = U8 ("Le potard du macro règle le milieu, l'amplitude la hauteur du mouvement.");
    g.drawFittedText (tip, 566, kLine, 434, 24, juce::Justification::centredRight, 1, 0.75f);
    paintGrid (g);
    if (automation())
        paintLane (g);
    else
        paintMacro (g, *m);
    if (head >= 0)
    {
        g.setColour (col::hot);
        g.fillRect ((float) head - 0.8f, kArea.getY() - 10, 1.6f, kArea.getHeight() + 10);
    }
}

void Draw::paintGrid (juce::Graphics& g) const
{
    g.setColour (col::well);
    g.fillRect (kArea);
    const double span = span16();
    const int steps = (int) std::lround (span);
    for (int i = 0; i <= steps; ++i)
    {
        const bool bar = i % 16 == 0, beat = i % 4 == 0;
        if (! beat && steps > 64)
            continue;
        g.setColour (bar ? col::lineHi : (beat ? juce::Colour (0xff3a333a) : juce::Colour (0xff211d23)));
        g.fillRect (
            kArea.getX() + kArea.getWidth() * (float) i / (float) steps - 0.5f, kArea.getY(), 1.0f, kArea.getHeight());
    }
    for (int i = 0; i <= 4; ++i)
    {
        g.setColour (i == 2 ? juce::Colour (0xff4a424a) : juce::Colour (0xff2c272d));
        g.fillRect (kArea.getX(), kArea.getY() + kArea.getHeight() * (float) i / 4 - 0.5f, kArea.getWidth(), 1.0f);
    }
    // les notes du motif, en rose au-dessus : pour dessiner en face des coups
    const auto& p = lab.current()->patterns[(size_t) lab.variant()];
    const double unit16 = 1.0 / speedFactor (p.speed), one = p.lengthIn16();
    g.setColour (col::red);
    for (double turn = 0; turn < span; turn += one)
        for (int i = 0; i < p.length; ++i)
            if (const double at = turn + i * unit16; p.steps[(size_t) i].on && at < span)
                g.fillRect (kArea.getX() + kArea.getWidth() * (float) (at / span), kArea.getY() - 8,
                    std::max (2.0f, kArea.getWidth() * (float) (unit16 / span) - 3), 4.0f);
    g.setColour (col::dim);
    g.setFont (title (11));
    for (int b = 0; b * 16 < steps; ++b)
        g.drawText (String (b + 1), (int) (kArea.getX() + kArea.getWidth() * (float) (b * 16) / (float) steps) + 4,
            (int) kArea.getBottom() + 3, 30, 14, juce::Justification::centredLeft);
}

void Draw::paintMacro (juce::Graphics& g, const Macro& m) const
{
    Macro shown = m;
    if (m.move != Move::Lfo && ! work.empty())
    {
        shown.move = Move::Drawing;
        shown.drawing = work;
    }
    const auto c = m.targets.empty() ? col::dim : col::redText;
    if (! work.empty() && m.move != Move::Lfo && work.shape == Drawing::Steps)
    {
        g.setColour (col::red.withAlpha (0.16f));
        const int n = work.bars * 16;
        const float w = kArea.getWidth() / (float) n;
        for (int i = 0; i < n; ++i)
        {
            const float h = work.v[(size_t) (i * Drawing::kPerStep)] * kArea.getHeight();
            g.fillRect (kArea.getX() + (float) i * w + 1, kArea.getBottom() - h, w - 2, h);
        }
    }
    g.setColour (c.withAlpha (m.moves() || drawing ? 1.0f : 0.45f));
    paintMotion (g, kArea, shown, c.withAlpha (m.moves() || drawing ? 1.0f : 0.45f), 2.2f);
}

void Draw::paintLane (juce::Graphics& g) const
{
    if (points.empty())
    {
        g.setColour (col::dim);
        g.setFont (body (15));
        g.drawFittedText (
            st.lane.block < 0
                ? U8 ("Choisis un réglage au-dessus, ou clic droit sur un potard puis « Dessiner son automation ».")
                : U8 ("Clique pour poser le premier point."),
            kArea.toNearestInt(), juce::Justification::centred, 2);
        return;
    }
    juce::Path p;
    p.startNewSubPath (kArea.getX(), onScreen (points.front()).y);
    for (auto& q : points)
        p.lineTo (onScreen (q));
    p.lineTo (kArea.getRight(), onScreen (points.back()).y);
    auto fill = p;
    fill.lineTo (kArea.getBottomRight());
    fill.lineTo (kArea.getBottomLeft());
    fill.closeSubPath();
    g.setColour (col::amber.withAlpha (0.13f));
    g.fillPath (fill);
    g.setColour (col::amber);
    g.strokePath (p, juce::PathStrokeType (2.2f));
    if (! pencil)
        for (auto& q : points)
            g.fillEllipse (juce::Rectangle<float> (9, 9).withCentre (onScreen (q)));
}
} // namespace proteon::ui
