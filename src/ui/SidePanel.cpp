// PROTEON - ANKS Labs
// Page SEQUENCE, a droite : TRIG, LOCKS, LFO, ARP.
#include "SeqModel.h"
#include <optional>

namespace proteon::ui
{
namespace
{
constexpr int kWidth = 462;

enum Side
{
    sideTrig,
    sideLocks,
    sideLfo,
    sideArp
};

String chordName (int n)
{
    return n == kNoChord ? String ("non") : (n > 0 ? "+" : "") + String (n);
}

juce::Rectangle<int> lockCell (int i)
{
    return { (i % 2) * 234, 40 + (i / 2) * 43, 228, 38 };
}

juce::Rectangle<int> knobAt (int i, int y)
{
    return { 9 + (i % 4) * 112, y, 66, 76 };
}

std::array<ParamInfo, 8> trigInfos()
{
    juce::StringArray notes;
    for (int i = 0; i < 128; ++i)
        notes.add (noteName (i));
    auto duration = makeInfo ("Durée", 0.05f, 64, 1, {}, "pas", 0);
    duration.skew = 0.35f;
    const auto conditions = conditionNames();
    return { makeInfo ("Note", 0, 127, 48, notes), makeInfo ("Vélocité", 1, 127, 100), duration,
        makeInfo ("Probabilité", 0, 100, 100, {}, "%"),
        makeInfo ("Condition", 0, (float) conditions.size() - 1, 0, conditions), makeInfo ("Décalage", -23, 23, 0),
        makeInfo ("Roulement", 1, 8, 1), makeInfo ("Glissé", 0, 1, 0, { "non", "oui" }) };
}

std::array<ParamInfo, 4> lfoInfos()
{
    return { makeInfo ("Forme", 0, 5, 0, lfoWaves()), makeInfo ("Cycle", 0, 9, 5, lfoCycles()),
        makeInfo ("Profondeur", -100, 100, 0, {}, "%"), makeInfo ("Mode", 0, 2, 0, lfoModes()) };
}

std::array<ParamInfo, 4> arpInfos()
{
    return { makeInfo ("Mode", 0, 5, 0, arpModes()), makeInfo ("Vitesse", 0, 5, 1, arpSpeeds()),
        makeInfo ("Octaves", 1, 4, 1), makeInfo ("Durée", 5, 100, 50, {}, "%") };
}

// Les valeurs derriere les potards, dans le meme ordre qu'eux
std::array<int*, 4> lfoValues (Pattern& p)
{
    return { &p.lfo.wave, &p.lfo.cycle, &p.lfo.depth, &p.lfo.mode };
}

std::array<int*, 4> arpValues (Pattern& p)
{
    return { &p.arp.mode, &p.arp.speed, &p.arp.octaves, &p.arp.gate };
}

void setTrig (Step& s, int knob, float v)
{
    switch (knob)
    {
        case 0: s.note = (int) v; break;
        case 1: s.vel = (int) v; break;
        case 2:
            s.len = juce::jlimit (1, 64, (int) std::ceil (v - 1e-4f));
            s.gate = juce::jlimit (5, 100, juce::roundToInt (v / (float) s.len * 100));
            break;
        case 3: s.prob = (int) v; break;
        case 4: s.cond = (int) v; break;
        case 5: s.micro = (int) v; break;
        case 6: s.retrig = (int) v; break;
        default: s.slide = v > 0.5f;
    }
}
} // namespace

struct SidePanel final : Page
{
    SeqModel& model;
    std::array<Btn, 4> tabs;
    std::array<Knob, 8> trig;
    std::array<Knob, 4> lfo, arp;
    Btn dest, hold, glide, copy, paste, clear;
    std::array<Btn, 3> chord;
    std::optional<Step> clip; // pas copie
    int dragLock = -1;
    float phase = -1; // position du LFO pendant la lecture

    explicit SidePanel (SeqModel& m) : Page (m.st), model (m)
    {
        static const char* names[] = { "TRIG", "LOCKS", "LFO", "ARP" };
        for (int i = 0; i < 4; ++i)
        {
            button (tabs[(size_t) i], names[i], {},
                [this, i]
                {
                    st.side = i;
                    model.rebuild();
                });
            tabs[(size_t) i].size = 11.5f;
        }
        makeKnobs();
        makeLockButtons();
        makeLfoAndArpButtons();
    }

    void button (Btn& b, const String& text, const String& tip, std::function<void()> f)
    {
        b.text = text;
        b.size = 11;
        b.onClick = std::move (f);
        b.setTooltip (tip);
        addAndMakeVisible (b);
    }

    void knob (Knob& k, const ParamInfo& i, std::function<void (float)> f)
    {
        k.set (i, i.def);
        k.centre = true;
        k.onStart = [this] { lab.remember ("motif"); };
        k.onChange = std::move (f);
        addChildComponent (k);
    }

    void makeKnobs()
    {
        const auto t = trigInfos();
        const auto l = lfoInfos(), a = arpInfos();
        for (int i = 0; i < 8; ++i)
        {
            auto& k = trig[(size_t) i];
            k.tag = String::charToString ((juce::juce_wchar) ('A' + i));
            knob (
                k, t[(size_t) i], [this, i] (float v) { model.edit ([i, v] (Step& s) { setTrig (s, i, v); }, true); });
        }
        for (size_t i = 0; i < 4; ++i)
        {
            knob (lfo[i], l[i],
                [this, i] (float v) { model.change ("motif", [i, v] (Pattern& p) { *lfoValues (p)[i] = (int) v; }); });
            knob (arp[i], a[i],
                [this, i] (float v) { model.change ("motif", [i, v] (Pattern& p) { *arpValues (p)[i] = (int) v; }); });
        }
    }

    void makeLockButtons()
    {
        button (glide, "GLISSER VERS LE SUIVANT",
            U8 ("Les locks de ce pas glissent jusqu'au prochain pas verrouillé ; la note glisse aussi"),
            [this] { model.edit ([] (Step& s) { s.slide = ! s.slide; }, false); });
        button (copy, "COPIER", "Copie ce pas avec ses locks",
            [this]
            {
                if (const auto* p = model.pat())
                    clip = p->steps[(size_t) model.shownStep()];
                model.rebuild();
            });
        button (paste, "COLLER", U8 ("Colle sur le pas choisi ou les pas tenus"),
            [this]
            {
                if (clip)
                    model.edit ([c = *clip] (Step& s) { s = c; }, false);
            });
        button (clear, "EFFACER", U8 ("Enlève les locks de ce pas"),
            [this] { model.edit ([] (Step& s) { s.clearLocks(); }, false); });
    }

    void makeLfoAndArpButtons()
    {
        button (dest, "DESTINATION", {}, [this] { chooseDestination(); });
        dest.menu = true;
        for (int i = 0; i < 3; ++i)
        {
            auto& b = chord[(size_t) i];
            button (b, {}, U8 ("Note ajoutée à l'arpège, en demi-tons"), [this, i] { chordMenu (i); });
            b.menu = true;
        }
        button (hold, "TENIR",
            U8 ("Allumé : l'arpège court jusqu'à la note suivante. Éteint : pendant la durée du pas."),
            [this] { model.change ("arp", [] (Pattern& p) { p.arp.hold = ! p.arp.hold; }); });
        hold.onColour = col::amber;
    }

    // ---- menus
    void chooseDestination()
    {
        const auto* p = model.pat();
        targetMenu (st, &dest, p ? p->lfo.dest : Target(), true,
            [this] (Target t)
            {
                model.change ("lfo",
                    [t] (Pattern& q)
                    {
                        q.lfo.dest = t;
                        if (t.block >= 0 && q.lfo.depth == 0)
                            q.lfo.depth = 40;
                    });
            });
    }

    void chordMenu (int k)
    {
        static const char* names[] = { "", "demi-ton", "ton", "tierce mineure", "tierce majeure", "quarte", "triton",
            "quinte", "sixte mineure", "sixte", "septième mineure", "septième majeure", "octave" };
        const auto* p = model.pat();
        const int now = p ? p->arp.notes[(size_t) k] : kNoChord;
        juce::PopupMenu m;
        m.addItem (1, "non", true, p && now == kNoChord);
        for (int n : { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 15, 19, 24, -5, -7, -12 })
        {
            const String name = n > 0 && n <= 12 ? "  " + U8 (names[n]) : String();
            m.addItem (100 + n, chordName (n) + name, true, p && now == n);
        }
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&chord[(size_t) k]),
            [this, k] (int r)
            {
                if (r == 0)
                    return;
                model.change ("arp",
                    [k, r] (Pattern& q)
                    {
                        q.arp.notes[(size_t) k] = r == 1 ? kNoChord : r - 100;
                        if (q.arp.mode == 0)
                            q.arp.mode = 1;
                    });
            });
    }

    // ---- mise en place
    void resized() override
    {
        for (int i = 0; i < 4; ++i)
        {
            tabs[(size_t) i].setBounds (i * 74, 8, 70, 24);
            lfo[(size_t) i].setBounds (knobAt (i, 128));
            arp[(size_t) i].setBounds (knobAt (i, 128));
        }
        for (int i = 0; i < 8; ++i)
            trig[(size_t) i].setBounds (knobAt (i, 44 + (i / 4) * 102));
        for (int i = 0; i < 3; ++i)
            chord[(size_t) i].setBounds (i * 118, 218, 112, 26);
        hold.setBounds (354, 218, 108, 26);
        dest.setBounds (0, 218, kWidth, 26);
        glide.setBounds (0, 218, 182, 28);
        copy.setBounds (190, 218, 86, 28);
        paste.setBounds (284, 218, 86, 28);
        clear.setBounds (378, 218, 84, 28);
    }

    void rebuild() override
    {
        auto* p = model.pat();
        const bool has = p != nullptr, notes = model.driven();
        for (int i = 0; i < 4; ++i)
        {
            tabs[(size_t) i].setVisible (has);
            tabs[(size_t) i].setOn (st.side == i);
            lfo[(size_t) i].setVisible (has && st.side == sideLfo);
            arp[(size_t) i].setVisible (notes && st.side == sideArp);
        }
        for (auto& k : trig)
            k.setVisible (notes && st.side == sideTrig);
        dest.setVisible (has && st.side == sideLfo);
        for (auto& b : chord)
            b.setVisible (notes && st.side == sideArp);
        hold.setVisible (notes && st.side == sideArp);
        for (auto* b : { &glide, &copy, &paste, &clear })
            b->setVisible (has && st.side == sideLocks);
        if (p)
            showValues (*p);
        repaint();
    }

    void showValues (Pattern& p)
    {
        const int i = model.shownStep();
        const auto& s = p.steps[(size_t) i];
        const int note = s.on ? s.note : SeqModel::noteFor (p, i);
        const float values[8] = { (float) note, (float) s.vel, (float) s.len * (float) s.gate / 100, (float) s.prob,
            (float) s.cond, (float) s.micro, (float) s.retrig, s.slide ? 1.0f : 0.0f };
        for (size_t k = 0; k < 8; ++k)
            trig[k].update (values[k]);
        trig[4].setTooltip ("Condition : " + conditionHelp()[std::min (s.cond, (int) condCycles)]);
        for (size_t k = 0; k < 4; ++k)
        {
            lfo[k].update ((float) *lfoValues (p)[k]);
            arp[k].update ((float) *arpValues (p)[k]);
        }
        dest.setText ("DESTINATION : " + model.nameOf (p.lfo.dest, "aucune"));
        for (int k = 0; k < 3; ++k)
            chord[(size_t) k].setText ("NOTE " + String (k + 2) + " : " + chordName (p.arp.notes[(size_t) k]));
        hold.setOn (p.arp.hold);
        glide.setOn (s.slide);
        paste.setEnabled (clip.has_value());
        paste.repaint();
    }

    void tick() override
    {
        const auto* p = model.pat();
        float now = -1;
        if (p && lab.core.playing && lab.core.sounding[(size_t) lab.selected] == lab.variant())
        {
            const double turns = lab.core.pos16 * speedFactor (p->speed) / lfoSteps (p->lfo.cycle);
            now = (float) (turns - std::floor (turns));
        }
        if (st.side != sideLfo || std::abs (now - phase) <= 0.004f)
            return;
        phase = now;
        repaint (0, 36, 470, 90);
    }

    // ---- souris : la liste des locks
    void mouseDown (const juce::MouseEvent& e) override
    {
        dragLock = -1;
        const auto* p = model.pat();
        if (! p || st.side != sideLocks)
            return;
        const auto& s = p->steps[(size_t) model.shownStep()];
        for (int i = 0; i < s.locks; ++i)
        {
            const auto r = lockCell (i);
            if (! r.contains (e.getPosition()))
                continue;
            const auto t = s.lock[(size_t) i].t;
            lab.remember ("locks" + String (juce::Time::getMillisecondCounter()));
            if (e.x > r.getRight() - 24)
            {
                lab.unlockSteps (model.steps(), t); // la croix
                st.refresh();
                return;
            }
            st.lockParam = t;
            dragLock = i;
            mouseDrag (e);
            return;
        }
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        const auto* p = model.pat();
        if (! p || dragLock < 0)
            return;
        const auto& s = p->steps[(size_t) model.shownStep()];
        if (dragLock >= s.locks)
            return;
        const auto t = s.lock[(size_t) dragLock].t;
        const auto r = lockCell (dragLock);
        if (const auto* i = model.paramOf (t))
            lab.lockSteps (model.steps(), t, i->fromNorm ((float) (e.x - r.getX() - 10) / (float) (r.getWidth() - 44)));
        model.rebuild();
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        if (dragLock >= 0)
            st.refresh();
        dragLock = -1;
    }

    // ---- dessin
    void paint (juce::Graphics& g) override
    {
        const auto* p = model.pat();
        if (! p)
            return;
        paintTitle (g);
        if (! model.driven() && (st.side == sideTrig || st.side == sideArp))
        {
            g.setFont (font (12.5f));
            g.drawFittedText (
                U8 ("Pas de notes ici. Va dans LOCKS ou LFO, ou choisis une source MODULAR dans CONSTRUCTION."), 0, 80,
                kWidth, 60, juce::Justification::centred, 2);
            return;
        }
        if (st.side == sideLocks)
            paintLocks (g, p->steps[(size_t) model.shownStep()]);
        if (st.side == sideLfo)
            paintLfo (g, *p);
        if (st.side == sideArp)
            paintArp (g, *p);
    }

    void paintTitle (juce::Graphics& g)
    {
        const int held = (int) st.held.size();
        String who = "PAS " + String (st.step + 1);
        if (held == 1)
            who = "PAS " + String (model.shownStep() + 1) + " TENU";
        if (held > 1)
            who = String (held) + " PAS TENUS";
        if (st.side >= sideLfo)
            who = "MOTIF " + letter (lab.variant());
        g.setFont (font (12, true));
        g.setColour (held == 0 ? col::text : juce::Colours::white);
        g.drawText (who, 300, 8, 162, 13, juce::Justification::right);

        const auto above = lab.project.above (lab.selected, lab.variant());
        const double bars = lab.current()->clipLen16 (lab.variant(), &above) / 16;
        const String count = bars == std::round (bars) ? String ((int) bars) : String (bars, 1);
        g.setColour (col::dim);
        g.setFont (font (10));
        g.drawText ("boucle : " + count + " mesures", 300, 22, 162, 12, juce::Justification::right);
    }

    void paintLocks (juce::Graphics& g, const Step& s)
    {
        for (int i = 0; i < kMaxLocks; ++i)
            if (i < s.locks)
                paintLock (g, lockCell (i).toFloat(), s.lock[(size_t) i]);
            else
                paintFreeCell (g, lockCell (i).toFloat(), i == s.locks);
    }

    void paintFreeCell (juce::Graphics& g, juce::Rectangle<float> r, bool next)
    {
        g.setColour (col::line);
        g.drawRoundedRectangle (r.reduced (0.5f), 3, 1);
        if (! next)
            return;
        g.setColour (col::dim);
        g.setFont (font (11));
        g.drawFittedText (st.held.empty() ? U8 ("Clic droit sur un pas pour le tenir, puis tourne un potard")
                                          : U8 ("Tourne un potard : il s'ajoute ici"),
            r.reduced (8, 2).toNearestInt(), juce::Justification::centredLeft, 2);
    }

    void paintLock (juce::Graphics& g, juce::Rectangle<float> r, const Lock& l)
    {
        const auto* info = model.paramOf (l.t);
        const auto line = r.withHeight (22);
        frame (g, r, col::well, l.t == st.lockParam ? col::amber : col::amberDim);
        g.setFont (font (11, true));
        g.setColour (info ? col::text : col::faint);
        g.drawText (model.nameOf (l.t, U8 ("réglage absent")), line.withTrimmedLeft (10).withTrimmedRight (78),
            juce::Justification::centredLeft, true);
        g.setColour (col::amber);
        if (info)
            g.drawText (info->text (info->fromNorm (l.v)), line.withTrimmedRight (28).removeFromRight (70),
                juce::Justification::centredRight, true);
        const juce::Rectangle<float> bar (r.getX() + 10, r.getY() + 25, r.getWidth() - 44, 5);
        g.setColour (col::line);
        g.fillRoundedRectangle (bar, 2.5f);
        g.setColour (col::amber);
        g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * l.v), 2.5f);
        g.setColour (col::dim);
        g.setFont (font (15));
        g.drawText (U8 ("×"), r.withTrimmedLeft (r.getWidth() - 24), juce::Justification::centred);
    }

    static juce::Rectangle<float> screen() { return { 0, 38, (float) kWidth, 80 }; }

    // Deux tours du LFO, et le point qui avance pendant la lecture
    void paintLfo (juce::Graphics& g, const Pattern& p)
    {
        frame (g, screen(), col::well, col::line);
        const auto in = screen().reduced (8, 10);
        const float depth = (float) p.lfo.depth / 100;
        auto y = [&] (double turns)
        { return in.getCentreY() - lfoWave (p.lfo.wave, turns) * depth * in.getHeight() / 2; };
        juce::Path path;
        path.startNewSubPath (in.getX(), y (0));
        for (int i = 1; i <= 240; ++i)
            path.lineTo (in.getX() + in.getWidth() * (float) i / 240, y (i / 120.0));
        g.setColour (p.lfo.active() ? col::redHi : col::faint);
        g.strokePath (path, juce::PathStrokeType (2));
        if (! p.lfo.active())
        {
            g.setColour (col::dim);
            g.setFont (font (12));
            g.drawText (U8 ("Choisis une destination : ce potard bougera tout seul, en mesure."),
                screen().withTrimmedTop (44), juce::Justification::centred);
        }
        else if (phase >= 0 && p.lfo.mode == 0)
        {
            const juce::Point<float> at (in.getX() + in.getWidth() * phase / 2, y (phase));
            g.setColour (col::amber);
            g.fillEllipse (juce::Rectangle<float> (9, 9).withCentre (at));
        }
    }

    // Une mesure d'arpege, jouee par le vrai sequenceur
    static std::vector<std::pair<double, int>> previewArp (const Pattern& p)
    {
        Pattern q = p;
        q.steps = {};
        q.length = 16;
        q.speed = 1;
        q.prob = 100;
        q.steps[0].on = true;
        q.steps[0].note = 48;
        q.steps[0].len = 16;
        SequencePlayer player;
        player.setPattern (q, 64);
        std::vector<std::pair<double, int>> notes;
        NoteEv ev[32];
        for (int k = 0; k < 64; ++k)
        {
            const int n = player.process (k * 0.25, 1500, 48000, 120, true, ev, 32);
            for (int i = 0; i < n; ++i)
                if (ev[i].on)
                    notes.emplace_back (k * 0.25 + ev[i].offset / 6000.0, ev[i].note);
        }
        return notes;
    }

    void paintArp (juce::Graphics& g, const Pattern& p)
    {
        frame (g, screen(), col::well, col::line);
        if (p.arp.mode == 0)
        {
            g.setColour (col::dim);
            g.setFont (font (12));
            g.drawText (U8 ("Arpégiateur arrêté : tourne MODE, puis ajoute des notes en bas."), screen(),
                juce::Justification::centred);
            return;
        }
        const auto notes = previewArp (p);
        int lo = 127, hi = 0;
        for (const auto& [at, note] : notes)
        {
            lo = std::min (lo, note);
            hi = std::max (hi, note);
        }
        const auto in = screen().reduced (8, 9);
        const float w = in.getWidth() / 16, len = (float) arpSteps (p.arp.speed) * (float) p.arp.gate / 100;
        for (const auto& [at, note] : notes)
        {
            const float height = hi == lo ? 0.5f : 1 - (float) (note - lo) / (float) (hi - lo);
            g.setColour (note == 48 ? col::redHi : col::redHi.withMultipliedBrightness (0.75f));
            g.fillRoundedRectangle (in.getX() + (float) at * w, in.getY() + height * (in.getHeight() - 7),
                std::max (2.0f, len * w - 1), 7, 2);
        }
    }
};

std::unique_ptr<Page> makeSidePanel (SeqModel& m)
{
    return std::make_unique<SidePanel> (m);
}
} // namespace proteon::ui
