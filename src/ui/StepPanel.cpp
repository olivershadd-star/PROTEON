// PROTEON - ANKS Labs
// Page SEQUENCE, au centre : la grille des notes, les velocites, la ligne LOCK et les 16 touches de pas.
#include "SeqModel.h"

namespace proteon::ui
{
namespace
{
constexpr int kLeft = 68, kRight = 852; // les 16 pas
constexpr int kRows = SeqModel::kRows;

// Une bande horizontale du panneau
struct Band
{
    int y, h;

    int bottom() const { return y + h; }

    bool has (int py) const { return py >= y && py < y + h; }
};

constexpr Band kGrid { 6, 104 }, kVel { 116, 30 }, kLock { 154, 40 }, kKeys { 204, 48 };

String stamp (const char* tag)
{
    return tag + String (juce::Time::getMillisecondCounter());
}
} // namespace

struct StepPanel final : Page
{
    enum class Drag
    {
        None,
        Note,
        Velocity,
        Lock
    };

    SeqModel& model;
    Knob length;
    Btn speed;
    std::array<Btn, 4> pages;
    int head = -1; // pas en train de jouer
    Drag drag = Drag::None;
    int dragStep = -1;
    bool offOnRelease = false, erase = false; // clic simple sur une note : elle s'en va au relachement
    std::pair<int, int> seenPattern { -1, -1 };

    explicit StepPanel (SeqModel& m) : Page (m.st), model (m)
    {
        length.set (makeInfo ("Longueur", 1, 64, 16), 16);
        length.centre = true;
        length.onStart = [this] { lab.remember ("motif"); };
        length.onChange = [this] (float v) { model.change ("motif", [v] (Pattern& p) { p.length = (int) v; }); };
        addAndMakeVisible (length);
        speed.text = "1x";
        speed.size = 11;
        speed.menu = true;
        speed.setTooltip ("Vitesse de la piste");
        speed.onClick = [this] { speedMenu(); };
        addAndMakeVisible (speed);
        for (int i = 0; i < 4; ++i)
        {
            auto& b = pages[(size_t) i];
            b.size = 10;
            b.onClick = [this, i] { showPage (i); };
            addAndMakeVisible (b);
        }
    }

    void resized() override
    {
        length.setBounds (864, 6, 64, 72);
        speed.setBounds (868, 92, 58, 24);
        for (int i = 0; i < 4; ++i)
            pages[(size_t) i].setBounds (868, 144 + i * 27, 58, 23);
    }

    bool hitTest (int x, int) override { return x >= 6; } // a gauche, les boutons du panneau voisin

    void rebuild() override
    {
        const auto* p = model.pat();
        length.setVisible (p != nullptr);
        speed.setVisible (p != nullptr);
        for (auto& b : pages)
            b.setVisible (p != nullptr);
        if (p)
        {
            length.update ((float) p->length);
            speed.setText (speedNames()[juce::jlimit (0, 4, p->speed)]);
            for (int i = 0; i < 4; ++i)
            {
                const String range = String (i * 16 + 1) + "-" + String (i * 16 + 16);
                pages[(size_t) i].setText (i * 16 < p->length ? range : "+ " + range);
                pages[(size_t) i].setOn (st.stepPage == i);
            }
            centreNotes (*p);
        }
        repaint();
    }

    // Un nouveau motif s'affiche avec ses notes au milieu de la grille
    void centreNotes (const Pattern& p)
    {
        const auto key = std::make_pair (lab.selected, lab.variant());
        if (key == seenPattern)
            return;
        int lo = 127, hi = 0;
        for (int i = model.first(); i < lastStep (p); ++i)
        {
            const auto& s = p.steps[(size_t) i];
            if (! s.on)
                continue;
            lo = std::min (lo, s.note);
            hi = std::max (hi, s.note);
        }
        if (hi < lo)
            return;
        model.low = juce::jlimit (0, 127 - kRows, (lo + hi) / 2 - kRows / 2);
        seenPattern = key;
    }

    void tick() override
    {
        const auto* p = model.pat();
        int now = -1;
        if (p && lab.core.playing && lab.core.sounding[(size_t) lab.selected] == lab.variant())
            now = (int) ((juce::int64) std::floor (lab.core.pos16 * speedFactor (p->speed)) % p->length);
        if (now == head)
            return;
        head = now;
        repaint (kLeft, 0, kRight - kLeft, getHeight());
    }

    // ---- menus
    void speedMenu()
    {
        const auto* p = model.pat();
        juce::PopupMenu m;
        for (int i = 0; i < speedNames().size(); ++i)
            m.addItem (i + 1, speedNames()[i], true, p && p->speed == i);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&speed),
            [this] (int r)
            {
                if (r)
                    model.change ("motif", [r] (Pattern& q) { q.speed = r - 1; });
            });
    }

    void showPage (int i)
    {
        const auto* p = model.pat();
        if (! p)
            return;
        if (i * 16 < p->length)
        {
            st.stepPage = i;
            st.refresh();
            return;
        }
        const int end = i * 16 + 16;
        juce::PopupMenu m;
        m.addItem (1, U8 ("Allonger jusqu'à ") + String (end) + U8 (" pas, en recopiant le motif"));
        m.addItem (2, U8 ("Allonger avec des pas vides"));
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&pages[(size_t) i]),
            [this, i, end] (int r)
            {
                if (r)
                    lengthen (end, r == 1, i);
            });
    }

    void lengthen (int end, bool repeat, int page)
    {
        model.change ("allonger",
            [end, repeat] (Pattern& q)
            {
                const int old = q.length;
                q.length = end;
                for (int k = old; k < end; ++k)
                    q.steps[(size_t) k] = repeat ? q.steps[(size_t) (k % old)] : Step();
            });
        st.stepPage = page;
        st.refresh();
    }

    // ---- reperes
    float stepWidth() const { return (float) (kRight - kLeft) / 16; }

    float xOf (int step) const { return (float) kLeft + (float) (step - model.first()) * stepWidth(); }

    int lastStep (const Pattern& p) const { return std::min (p.length, model.first() + 16); } // un apres le dernier

    int stepUnder (int x) const { return model.first() + (int) std::floor ((float) (x - kLeft) / stepWidth()); }

    int noteAt (int y) const
    {
        const int row = juce::jlimit (0, kRows - 1, (y - kGrid.y) * kRows / kGrid.h);
        return juce::jlimit (0, 127, model.low + kRows - 1 - row);
    }

    // ---- souris
    void mouseDown (const juce::MouseEvent& e) override
    {
        drag = Drag::None;
        offOnRelease = false;
        const auto* p = model.pat();
        if (! p)
            return;
        const int y = e.y;
        if (e.x < kLeft - 2 && kLock.has (y))
        {
            model.chooseLock (this);
            return;
        }
        if (e.x < kLeft || e.x >= kRight)
            return;
        const int s = stepUnder (e.x);
        if (s >= p->length)
        {
            if (y >= kKeys.y)
                lab.say (U8 ("Ce pas est après la fin du motif : augmente LONGUEUR."));
            return;
        }
        const bool right = e.mods.isPopupMenu();
        if (kKeys.has (y))
            pressKey (*p, s, right);
        else if (kLock.has (y))
            pressLock (e, s, right);
        else if (model.driven())
        {
            lab.remember (stamp ("motif"));
            st.step = dragStep = s;
            if (y >= kVel.y - 4 && y < kVel.bottom() + 4)
            {
                drag = Drag::Velocity;
                mouseDrag (e);
            }
            else if (kGrid.has (y))
                pressNote (*p, s, noteAt (y), right);
        }
    }

    // Une touche : clic droit la tient, clic l'allume et la choisit, reclic l'eteint
    void pressKey (const Pattern& p, int s, bool right)
    {
        if (right)
        {
            st.hold (s);
            st.refresh();
            return;
        }
        const bool was = p.steps[(size_t) s].on, chosen = st.step == s;
        st.step = s;
        if (! model.driven() || (was && ! chosen))
        {
            st.refresh();
            return;
        }
        model.change (was ? "pas-" : "pas+",
            [s, was] (Pattern& q)
            {
                auto& x = q.steps[(size_t) s];
                if (! was)
                    x.note = SeqModel::noteFor (q, s);
                x.on = ! was;
            });
    }

    void pressLock (const juce::MouseEvent& e, int s, bool right)
    {
        if (! model.paramOf (st.lockParam))
        {
            model.chooseLock (this);
            return;
        }
        lab.remember (stamp ("ligne"));
        drag = Drag::Lock;
        erase = right;
        st.step = s;
        mouseDrag (e);
    }

    void pressNote (const Pattern& p, int s, int note, bool right)
    {
        auto q = p;
        auto& x = q.steps[(size_t) s];
        if (right)
            x.on = false;
        else if (x.on && x.note == note)
            offOnRelease = true;
        else
        {
            x.on = true;
            x.note = note;
        }
        drag = right ? Drag::None : Drag::Note;
        lab.setPattern (q);
        st.refresh();
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        const auto* p = model.pat();
        if (! p || drag == Drag::None)
            return;
        const int s = juce::jlimit (model.first(), lastStep (*p) - 1, stepUnder (e.x));
        if (drag == Drag::Lock)
            dragLock (s, e.y);
        else if (drag == Drag::Velocity)
        {
            auto q = *p;
            st.step = s;
            q.steps[(size_t) s].vel = juce::jlimit (1, 127, 127 * (kVel.bottom() - e.y) / kVel.h);
            lab.setPattern (q);
            st.refresh();
        }
        else if (e.mouseWasDraggedSinceMouseDown())
            dragNote (*p, s, noteAt (e.y));
    }

    void dragLock (int s, int y)
    {
        const auto* i = model.paramOf (st.lockParam);
        if (! i)
            return;
        if (erase)
            lab.unlockSteps ({ s }, st.lockParam);
        else
            lab.lockSteps ({ s }, st.lockParam, i->fromNorm ((float) (kLock.bottom() - y) / (float) kLock.h));
        st.step = s;
        model.rebuild();
    }

    // En hauteur : la note ; en largeur : sa duree
    void dragNote (const Pattern& p, int s, int note)
    {
        auto q = p;
        auto& x = q.steps[(size_t) dragStep];
        const int len = juce::jlimit (1, q.length - dragStep, s - dragStep + 1);
        if (! x.on || (x.note == note && x.len == len))
            return;
        offOnRelease = false;
        x.note = note;
        if (s >= dragStep)
        {
            if (x.len != len)
                x.gate = 100;
            x.len = len;
        }
        lab.setPattern (q);
        st.refresh();
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        if (const auto* p = model.pat(); p && offOnRelease)
        {
            auto q = *p;
            q.steps[(size_t) dragStep].on = false;
            lab.setPattern (q);
        }
        if (drag != Drag::None)
            st.refresh();
        offOnRelease = false;
        drag = Drag::None;
    }

    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        const auto* p = model.pat();
        if (! p || e.x < kLeft || e.x >= kRight)
            return;
        if (e.y < kLock.y)
        {
            model.low = juce::jlimit (0, 127 - kRows, model.low + (w.deltaY > 0 ? 2 : -2));
            repaint();
            return;
        }
        const auto* i = model.paramOf (st.lockParam);
        const int s = stepUnder (e.x);
        if (! i || s >= p->length)
            return;
        // comme sur KINETAKT : la molette sur un pas verrouille le dernier potard
        const auto& x = p->steps[(size_t) s];
        const int k = x.findLock (st.lockParam);
        const float now = k >= 0 ? x.lock[(size_t) k].v : i->toNorm (lab.get (st.lockParam));
        lab.remember ("molette");
        lab.lockSteps ({ s }, st.lockParam, i->fromNorm (now + (w.deltaY > 0 ? 0.04f : -0.04f)));
        st.step = s;
        model.rebuild();
    }

    // ---- dessin
    void paint (juce::Graphics& g) override
    {
        const auto* p = model.pat();
        if (! p)
        {
            g.setColour (col::dim);
            g.setFont (font (14));
            g.drawText ("Cette piste est vide.", kLeft, 0, kRight - kLeft, getHeight(), juce::Justification::centred);
            return;
        }
        paintGrid (g, *p);
        paintLockName (g);
        for (int i = model.first(); i < lastStep (*p); ++i)
            paintStep (g, *p, i);
        if (! model.driven())
        {
            g.setColour (col::dim);
            g.setFont (font (13));
            g.drawFittedText (U8 ("Ce son est tenu par son module d'origine : pas de notes, mais les locks, le LFO et "
                                  "VARIER le font bouger."),
                kLeft + 40, kGrid.y + 10, kRight - kLeft - 80, kGrid.h - 20, juce::Justification::centred, 2);
        }
        for (int k = 0; k < 16; ++k)
            paintKey (g, *p, model.first() + k);
    }

    void paintGrid (juce::Graphics& g, const Pattern& p)
    {
        const float rowH = (float) kGrid.h / kRows, width = (float) (kRight - kLeft);
        const int top = model.low + kRows - 1;
        for (int i = 0; i < kRows; ++i)
        {
            const int n = top - i, k = n % 12;
            const float y = kGrid.y + (float) i * rowH;
            const bool black = k == 1 || k == 3 || k == 6 || k == 8 || k == 10;
            g.setColour (black ? col::well : juce::Colour (0xff19191d));
            g.fillRect ((float) kLeft, y, width, rowH - 0.8f);
            const bool named = k == 0 || (i == kRows - 1 && top % 12 > kRows - 1);
            if (named)
            {
                g.setColour (col::dim);
                g.setFont (font (10));
                g.drawText (noteName (n), kLeft - 50, (int) y - 1, 44, (int) rowH + 2, juce::Justification::right);
            }
        }
        g.setColour (col::well);
        g.fillRect (kLeft, kVel.y, kRight - kLeft, kVel.h);
        g.fillRect (kLeft, kLock.y, kRight - kLeft, kLock.h);
        for (int i = 0; i <= 16; ++i)
        {
            g.setColour (i % 4 == 0 ? col::lineHi : col::line.withAlpha (0.7f));
            g.drawVerticalLine (
                (int) ((float) kLeft + (float) i * stepWidth()), (float) kGrid.y, (float) kLock.bottom());
        }
        const int end = model.first() + 16;
        if (lastStep (p) < end)
        {
            g.setColour (col::back.withAlpha (0.65f));
            const float x = xOf (lastStep (p));
            g.fillRect (x, (float) kGrid.y, xOf (end) - x, (float) (kLock.bottom() - kGrid.y));
        }
        g.setFont (font (10));
        g.setColour (col::dim);
        g.drawText (U8 ("VÉL."), kLeft - 50, kVel.y + 8, 44, 14, juce::Justification::right);
    }

    void paintLockName (juce::Graphics& g)
    {
        const auto* info = model.paramOf (st.lockParam);
        String name = "choisir";
        if (info)
            name = st.lockParam.block == kMacroBlock ? "Macro " + String (st.lockParam.param + 1) : info->name;
        g.setColour (col::amber);
        g.setFont (font (10.5f, true));
        g.drawText ("LOCK", 6, kLock.y + 2, 56, 15, juce::Justification::right);
        g.setFont (font (10));
        g.drawFittedText (name, 0, kLock.y + 17, 52, 22, juce::Justification::topRight, 2, 0.8f);
        juce::Path arrow;
        arrow.addTriangle (55, kLock.y + 21, 62, kLock.y + 21, 58.5f, kLock.y + 25);
        g.fillPath (arrow);
        if (! info)
            return;
        // la valeur de fond, en pointilles
        const float y = (float) kLock.bottom() - info->toNorm (lab.get (st.lockParam)) * kLock.h;
        g.setColour (col::amberDim);
        for (float x = (float) kLeft; x < (float) kRight; x += 8)
            g.fillRect (x, std::min (y, (float) (kLock.bottom() - 1)), 4.0f, 1.0f);
    }

    void paintStep (juce::Graphics& g, const Pattern& p, int i)
    {
        const auto& s = p.steps[(size_t) i];
        const float x = xOf (i), w = stepWidth();
        auto column = [&] (juce::Colour c)
        {
            g.setColour (c);
            g.fillRect (x, (float) kGrid.y, w, (float) (kLock.bottom() - kGrid.y));
        };
        const bool held = st.held.count (i) > 0;
        if (held || i == st.step)
            column ((held ? col::text : col::amber).withAlpha (0.12f));
        if (i == head)
            column (col::text.withAlpha (0.10f));
        if (const int k = s.findLock (st.lockParam); k >= 0 && model.paramOf (st.lockParam))
        {
            const float h = std::max (2.0f, s.lock[(size_t) k].v * kLock.h);
            g.setColour (s.on ? col::redHi : col::redHi.withMultipliedBrightness (0.6f));
            g.fillRect (x + 4, (float) kLock.bottom() - h, w - 8, h);
        }
        if (! s.on || ! model.driven())
            return;
        const float h = (float) kVel.h * (float) s.vel / 127;
        g.setColour (col::amber.withAlpha (0.85f));
        g.fillRect (x + 4, (float) kVel.bottom() - h, w - 8, h);
        paintNote (g, s, i);
    }

    void paintNote (juce::Graphics& g, const Step& s, int i)
    {
        const float w = stepWidth(), rowH = (float) kGrid.h / kRows;
        const int row = model.low + kRows - 1 - s.note;
        if (row < 0 || row >= kRows)
        {
            // hors de vue : un trait en haut ou en bas
            g.setColour (col::redHi);
            g.fillRect (xOf (i) + 3, row < 0 ? (float) kGrid.y : (float) kGrid.bottom() - 3, w - 6, 3.0f);
            return;
        }
        const float len = std::min ((float) s.len * (float) s.gate / 100, (float) (model.first() + 16 - i));
        const float x = xOf (i) + 2 + (float) s.micro / 24 * w, y = kGrid.y + (float) row * rowH + 1;
        const float width = std::max (5.0f, len * w - 4), height = rowH - 3;
        g.setColour (col::redHi.withMultipliedBrightness (0.55f + (float) s.vel / 280));
        if (s.retrig > 1)
        {
            const float one = (w - 4) / (float) s.retrig;
            for (int k = 0; k < s.retrig; ++k)
                g.fillRoundedRectangle (x + (float) k * (w - 4) / (float) s.retrig, y, one - 2, height, 2);
        }
        else
            g.fillRoundedRectangle (x, y, width, height, 2);
        if (s.slide)
        {
            g.setColour (col::amber);
            g.fillRect (x + width - 4, y, 4.0f, height);
        }
    }

    void paintKey (juce::Graphics& g, const Pattern& p, int i)
    {
        const juce::Rectangle<float> r (xOf (i) + 2, (float) kKeys.y, stepWidth() - 4, (float) kKeys.h);
        const auto& s = p.steps[(size_t) std::min (i, kMaxSteps - 1)];
        const bool in = i < p.length, held = st.held.count (i) > 0, chosen = in && i == st.step;
        const bool on = in && s.on && model.driven(), lonely = in && ! on && s.locks > 0, playing = i == head;

        auto body = playing ? col::lineHi : col::raised;
        if (! in)
            body = col::well;
        else if (on)
            body = col::red.withMultipliedBrightness (playing ? 1.35f : 1.0f);
        else if (lonely)
            body = juce::Colour (0xff4d2226);
        g.setColour (body);
        g.fillRoundedRectangle (r, 4);

        auto edge = in ? col::lineHi : col::line;
        if (chosen)
            edge = col::amber;
        if (held)
            edge = juce::Colours::white;
        const bool strong = held || chosen;
        g.setColour (edge);
        g.drawRoundedRectangle (r.reduced (strong ? 1.0f : 0.5f), 4, strong ? 2.4f : 1.0f);

        g.setColour (on || lonely ? col::text : (in ? col::dim : col::faint));
        g.setFont (font (12, true));
        g.drawText (String (i + 1), r.withHeight (26), juce::Justification::centred);
        if (! in)
            return;
        if (s.locks > 0)
        {
            g.setColour (col::amber);
            g.fillEllipse (r.getRight() - 9, r.getY() + 4, 5, 5);
        }
        g.setColour (col::text);
        g.setFont (font (9.5f));
        g.drawFittedText (on ? tagsOf (s) : (lonely ? String ("lock seul") : String()),
            r.withTrimmedTop (27).withTrimmedBottom (4).toNearestInt(), juce::Justification::centred, 1, 0.75f);
    }

    static String tagsOf (const Step& s)
    {
        juce::StringArray tags;
        if (s.cond)
            tags.add (conditionNames()[s.cond]);
        if (s.retrig > 1)
            tags.add ("x" + String (s.retrig));
        if (s.prob < 100)
            tags.add (String (s.prob) + "%");
        return tags.joinIntoString (U8 (" · "));
    }
};

std::unique_ptr<Page> makeStepPanel (SeqModel& m)
{
    return std::make_unique<StepPanel> (m);
}
} // namespace proteon::ui
