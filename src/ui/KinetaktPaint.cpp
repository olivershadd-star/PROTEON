// PROTEON - ANKS Labs
// Le dessin de la vue KINETAKT : grille, velocites, ligne LOCK, panneaux du bas.
#include "Kinetakt.h"

namespace proteon::ui
{
void Kinetakt::paint (juce::Graphics& g)
{
    const auto panel = [&g] (float x, float y, float w, float h, float c, juce::Colour fill, juce::Colour a)
    {
        frame (g, { x, y, w, h }, c, fill, col::edge);
        accents (g, { x, y, w, h }, c, a);
    };
    const float w = (float) getWidth();
    panel (0, 0, w, 46, 14, col::panel, col::red);
    panel (0, kGridY, w, kGridH, 16, col::well, col::red);
    panel (0, kFootY, 532, kFootH, 16, col::panel, col::red);
    panel (542, kFootY, 264, kFootH, 16, col::panel, col::amber);
    panel (816, kFootY, 264, kFootH, 16, col::panel, col::red);
    g.setColour (col::dim);
    g.setFont (body (12));
    g.drawText ("Variantes", 16, 0, 58, 46, juce::Justification::centredLeft);
    g.drawText ("Longueur", 718, 0, 52, 46, juce::Justification::centredLeft);
    g.drawText ("Vitesse", 834, 0, 44, 46, juce::Justification::centredLeft);
    g.setColour (col::redText);
    g.setFont (title (12.5f, Weight::Bold));
    g.drawText ("VARIER", 364, 0, 54, 46, juce::Justification::centredLeft);
    const auto* p = model.pat();
    paintFoot (g, p);
    if (! p)
    {
        g.setColour (col::dim);
        g.setFont (body (15));
        g.drawText ("Cette piste est vide.", 0, kGridY, getWidth(), kGridH, juce::Justification::centred);
        return;
    }
    paintGrid (g, *p);
    for (int i = model.first(); i < lastStep (*p); ++i)
        paintStep (g, *p, i);
    if (! model.driven())
    {
        g.setColour (col::dim);
        g.setFont (body (14));
        g.drawFittedText (U8 ("Ce son est tenu par son module d'origine : pas de notes, mais les locks, le LFO et "
                              "VARIER le font bouger."),
            200, kNotes.y, getWidth() - 400, kNotes.h, juce::Justification::centred, 2);
    }
    paintLabels (g);
}

void Kinetakt::paintGrid (juce::Graphics& g, const Pattern& p) const
{
    const float rowH = (float) kNotes.h / SeqModel::kRows, right = kStepLeft + width() * 16 - 5;
    const int top = model.low + SeqModel::kRows - 1;
    for (int i = 0; i < SeqModel::kRows; ++i)
    {
        const int n = top - i, k = n % 12;
        const float y = kNotes.y + (float) i * rowH;
        if (k == 1 || k == 3 || k == 6 || k == 8 || k == 10)
        {
            g.setColour (juce::Colour (0xff141318));
            g.fillRect (kStepLeft - 2, y, right - kStepLeft + 4, rowH);
        }
        if (k == 0)
        {
            g.setColour (juce::Colour (0xff5a3138));
            g.fillRect (kStepLeft - 2, y + rowH, right - kStepLeft + 4, 1.0f);
        }
    }
    for (int i = 0; i <= 16; ++i)
    {
        g.setColour (i % 4 == 0 ? juce::Colour (0xff4a424a) : juce::Colour (0xff28242a));
        g.fillRect (kStepLeft + (float) i * width() - 3, (float) kNotes.y, 1.0f, (float) (kLock.bottom() - kNotes.y));
    }
    g.setColour (juce::Colour (0xff4a424a));
    g.fillRect (10.0f, (float) kVel.y - 4, (float) getWidth() - 20, 1.0f);
    g.fillRect (10.0f, (float) kLock.y - 4, (float) getWidth() - 20, 1.0f);
    const int end = model.first() + 16;
    if (lastStep (p) < end)
    {
        g.setColour (col::back.withAlpha (0.65f));
        const float x = xOf (lastStep (p)) - 2;
        g.fillRect (x, (float) kNotes.y, xOf (end) - x, (float) (kLock.bottom() - kNotes.y));
    }
    if (const auto* info = model.paramOf (st.lockParam))
    {
        // la valeur de fond, en pointilles
        const float y = (float) kLock.bottom() - info->toNorm (lab.get (st.lockParam)) * kLock.h;
        g.setColour (juce::Colour (0xff8a5a1c));
        for (float x = kStepLeft; x < right; x += 9)
            g.fillRect (x, std::min (y, (float) kLock.bottom() - 1), 5.0f, 1.0f);
    }
}

void Kinetakt::paintStep (juce::Graphics& g, const Pattern& p, int i) const
{
    const auto& s = p.steps[(size_t) i];
    const float x = xOf (i), w = width() - 5;
    const bool held = st.held.count (i) > 0;
    if (held || i == head || i == st.step)
    {
        g.setColour (col::hot.withAlpha (held ? 0.14f : (i == head ? 0.09f : 0.045f)));
        g.fillRect (x, (float) kNotes.y, w, (float) (kLock.bottom() - kNotes.y));
    }
    if (const int k = s.findLock (st.lockParam); k >= 0 && model.paramOf (st.lockParam))
    {
        const float h = std::max (3.0f, s.lock[(size_t) k].v * kLock.h);
        g.setColour (juce::Colour (0xff8a5a1c).withAlpha (s.on || ! model.driven() ? 1.0f : 0.5f));
        g.fillRect (x, (float) kLock.bottom() - h, w, h);
        g.setColour (col::amber);
        g.fillRect (x, (float) kLock.bottom() - h, w, 2.5f);
    }
    if (! s.on || ! model.driven())
        return;
    const float h = std::max (3.0f, (float) kVel.h * (float) s.vel / 127);
    g.setColour (col::redFill);
    g.fillRect (x, (float) kVel.bottom() - h, w, h);
    g.setColour (col::redText);
    g.fillRect (x, (float) kVel.bottom() - h, w, 2.5f);
    paintNote (g, s, i);
}

void Kinetakt::paintNote (juce::Graphics& g, const Step& s, int i) const
{
    const float w = width(), rowH = (float) kNotes.h / SeqModel::kRows;
    const int row = model.low + SeqModel::kRows - 1 - s.note;
    if (row < 0 || row >= SeqModel::kRows)
    {
        // hors de vue : un trait en haut ou en bas
        g.setColour (col::red);
        g.fillRect (xOf (i), row < 0 ? (float) kNotes.y : (float) kNotes.bottom() - 3, w - 5, 3.0f);
        return;
    }
    const float len = std::min ((float) s.len * (float) s.gate / 100, (float) (model.first() + 16 - i));
    const float x = xOf (i) + (float) s.micro / 24 * w, y = kNotes.y + (float) row * rowH + 1;
    const float full = std::max (6.0f, len * w - 5), height = rowH - 2;
    g.setColour (col::red.withMultipliedBrightness (0.6f + (float) s.vel / 317));
    if (s.retrig > 1)
        for (int k = 0; k < s.retrig; ++k)
            g.fillRect (x + (float) k * (w - 5) / (float) s.retrig, y, (w - 5) / (float) s.retrig - 2, height);
    else
        g.fillRect (x, y, full, height);
    if (s.slide)
    {
        g.setColour (col::amber);
        g.fillRect (x + full - 5, y, 5.0f, height);
    }
    if (i == st.step)
    {
        g.setColour (col::hot);
        g.drawRect (x, y, full, height, 1.6f);
    }
    if (s.cond == 0 && s.retrig < 2 && s.prob == 100)
        return;
    g.setColour (col::hot);
    g.setFont (title (11));
    const float ty = row == 0 ? y + rowH : y - 15;
    g.drawText (tagOf (s), juce::Rectangle<float> (xOf (i), ty, w - 5, 14), juce::Justification::centred);
}

void Kinetakt::paintLabels (juce::Graphics& g) const
{
    const auto f = title (10.5f);
    auto label = [&] (const String& s, int y, juce::Colour c, bool menu)
    {
        const float w = widthOf (f, s) + (menu ? 26 : 12);
        const juce::Rectangle<float> r ((float) getWidth() - 14 - w, (float) y, w, 16);
        g.setColour (col::well.withAlpha (0.88f));
        g.fillRect (r);
        g.setColour (c);
        g.setFont (f);
        g.drawText (s, r.withTrimmedLeft (5), juce::Justification::centredLeft, false);
        if (menu)
            icon (g, Icon::Caret, { r.getRight() - 15, r.getY() + 3, 11, 11 }, c);
    };
    label ("NOTES", kNotes.y - 2, col::redText, false);
    label (U8 ("VÉLOCITÉ"), kVel.y - 2, col::redText, false);
    label (U8 ("LOCK · ") + model.nameOf (st.lockParam, U8 ("choisir un réglage")), kLock.y - 2, col::amberText, true);
}

void Kinetakt::paintFoot (juce::Graphics& g, const Pattern* p) const
{
    const int held = (int) st.held.size();
    g.setColour (col::redText);
    g.setFont (title (14, Weight::Bold));
    g.drawText (
        held > 1 ? String (held) + " PAS TENUS" : "PAS " + String (model.shownStep() + 1) + (held ? " TENU" : ""), 16,
        kFootY + 8, 130, 22, juce::Justification::centredLeft);
    g.setColour (col::dim);
    g.setFont (body (12));
    g.drawText (held ? U8 ("tourne un potard du rack : lock") : U8 ("réglages du pas choisi"), 146, kFootY + 9, 230, 22,
        juce::Justification::centredLeft);
    g.setColour (col::amberText);
    g.setFont (title (13, Weight::Bold));
    g.drawText ("LOCKS DU PAS", 558, kFootY + 8, 116, 22, juce::Justification::centredLeft);
    if (! p)
        return;
    const auto& s = p->steps[(size_t) model.shownStep()];
    for (int k = 0; k < 4; ++k)
        if (firstLock + k < s.locks)
            paintLock (g, lockCell (k).toFloat(), s.lock[(size_t) (firstLock + k)]);
        else if (firstLock + k == s.locks)
        {
            g.setColour (col::dim);
            g.setFont (body (12));
            g.drawFittedText (U8 ("Clic droit sur un pas pour le tenir, puis tourne un potard du rack."),
                lockCell (k).withHeight (k == 3 ? 26 : 34), juce::Justification::centredLeft, 2);
        }
    if (s.locks > 4)
    {
        g.setColour (col::amber);
        g.fillRect (
            798.0f, (float) kFootY + 38 + 116 * (float) firstLock / (float) s.locks, 2.0f, 116 * 4 / (float) s.locks);
    }
    if (st.side == 2)
    {
        const auto above = lab.project.above (lab.selected, lab.variant());
        const double bars = lab.current()->clipLen16 (lab.variant(), &above) / 16;
        g.setColour (col::dim);
        g.setFont (body (12));
        g.drawText (U8 ("Boucle calculée : ") + (bars == std::round (bars) ? String ((int) bars) : String (bars, 1))
                        + " mesures",
            830, kFootY + 132, 236, 22, juce::Justification::centredLeft);
    }
}

void Kinetakt::paintLock (juce::Graphics& g, juce::Rectangle<float> r, const Lock& l) const
{
    const auto* info = model.paramOf (l.t);
    const auto* b = st.block (l.t.block);
    const auto o = b ? b->origin : Origin::RandomizerX;
    g.setColour (col::well);
    g.fillRect (r);
    g.setColour (col::of (o).withAlpha (0.22f));
    g.fillRect (r.withTrimmedLeft (3).withWidth ((r.getWidth() - 30) * l.v));
    g.setColour (l.t == st.lockParam ? col::amber : col::line);
    g.drawRect (r, 1);
    g.setColour (col::of (o));
    g.fillRect (r.withWidth (3));
    g.setFont (body (13));
    g.setColour (info ? col::text : col::faint);
    g.drawFittedText (model.nameOf (l.t, U8 ("réglage absent")),
        r.withTrimmedLeft (10).withTrimmedRight (92).toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
    g.setFont (title (12.5f));
    if (info)
        g.drawFittedText (info->text (info->fromNorm (l.v)),
            r.withTrimmedRight (28).removeFromRight (64).toNearestInt(), juce::Justification::centredRight, 1, 0.7f);
    icon (g, Icon::Close, { r.getRight() - 19, r.getCentreY() - 6, 12, 12 }, col::dim);
}
} // namespace proteon::ui
