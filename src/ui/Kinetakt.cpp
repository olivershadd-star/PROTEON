// PROTEON - ANKS Labs
// La vue KINETAKT : ses boutons, ses menus et les valeurs montrees.
#include "Kinetakt.h"

namespace proteon::ui
{
namespace
{
String chordName (int n)
{
    return n == kNoChord ? String ("non") : (n > 0 ? "+" : "") + String (n);
}

String stamp (const char* tag)
{
    return tag + String (juce::Time::getMillisecondCounter());
}

// Les valeurs derriere les potards du panneau de droite
std::array<int*, 4> lfoValues (Pattern& p)
{
    return { &p.lfo.wave, &p.lfo.cycle, &p.lfo.depth, &p.lfo.mode };
}

std::array<int*, 4> arpValues (Pattern& p)
{
    return { &p.arp.mode, &p.arp.speed, &p.arp.octaves, &p.arp.gate };
}

std::array<int*, 4> seqValues (Pattern& p)
{
    return { &p.swing, &p.gate, &p.prob, &p.seed };
}
} // namespace

Kinetakt::Kinetakt (State& s) : Part (s)
{
    for (int i = 0; i < kVariants; ++i)
    {
        auto& b = vars[(size_t) i];
        b.text = letter (i);
        b.size = 14;
        b.setTooltip ("Variante " + letter (i) + U8 (". Clic droit : garder, copier"));
        b.onClick = [this, i]
        {
            lab.selectVariant (i);
            st.refresh();
        };
        b.onRight = [this, i] { variantMenu (i); };
        addAndMakeVisible (b);
    }
    static const char* const words[] = { "Un peu", "Moyen", "Fort" };
    static const float forces[] = { 0.15f, 0.4f, 0.8f };
    for (size_t i = 0; i < 3; ++i)
    {
        amounts[i].text = words[i];
        amounts[i].colour = col::amber;
        amounts[i].onClick = [this, f = forces[i]]
        {
            st.amount = f;
            rebuild();
        };
        addAndMakeVisible (amounts[i]);
    }
    whole.colour = hold.colour = col::amber;
    length.set (makeInfo ("Longueur", 1, 64, 16, {}, "pas"), 16);
    length.onStart = [this] { lab.remember ("motif"); };
    length.onChange = [this] (float v) { model.change ("motif", [v] (Pattern& p) { p.length = (int) v; }); };
    speed.set (makeInfo ("Vitesse de la piste", 0, 4, 1, speedNames()), 1);
    speed.onStart = [this] { lab.remember ("motif"); };
    speed.onChange = [this] (float v) { model.change ("motif", [v] (Pattern& p) { p.speed = (int) v; }); };
    for (auto* c : std::initializer_list<juce::Component*> {
             &whole, &length, &speed, &down, &up, &wipe, &copy, &paste, &addLock, &clearLocks })
        addAndMakeVisible (c);
    makeKnobs();
}

void Kinetakt::makeKnobs()
{
    const auto t = trigInfos();
    for (int i = 0; i < 8; ++i)
    {
        auto& k = trig[(size_t) i];
        k.set (t[(size_t) i], t[(size_t) i].def);
        k.onStart = [this] { lab.remember ("motif"); };
        k.onChange = [this, i] (float v) { model.edit ([i, v] (Step& s) { setTrig (s, i, v); }, true); };
        addAndMakeVisible (k);
    }
    const std::array<std::array<ParamInfo, 4>, 3> infos {
        { { makeInfo ("Forme", 0, 5, 0, lfoWaves()), makeInfo ("Cycle", 0, 9, 5, lfoCycles()),
              makeInfo ("Profondeur", -100, 100, 0, {}, "%"), makeInfo ("Mode", 0, 2, 0, lfoModes()) },
            { makeInfo ("Mode", 0, 5, 0, arpModes()), makeInfo ("Vitesse", 0, 5, 1, arpSpeeds()),
                makeInfo ("Octaves", 1, 4, 1), makeInfo ("Durée", 5, 100, 50, {}, "%") },
            { makeInfo ("Swing", 50, 80, 50, {}, "%"), makeInfo ("Porte", 10, 100, 100, {}, "%"),
                makeInfo ("Chance", 0, 100, 100, {}, "%"), makeInfo ("Hasard n°", 1, 999, 1) } }
    };
    for (size_t s = 0; s < 3; ++s)
        for (size_t i = 0; i < 4; ++i)
        {
            auto& k = side[s][i];
            k.set (infos[s][i], infos[s][i].def);
            k.onStart = [this] { lab.remember ("motif"); };
            k.onChange = [this, s, i] (float v)
            {
                model.change ("motif", [s, i, v] (Pattern& p)
                    { *(s == 0 ? lfoValues (p) : (s == 1 ? arpValues (p) : seqValues (p)))[i] = (int) v; });
            };
            addChildComponent (k);
        }
    static const char* const names[] = { "LFO", "Arpège", "Séquence" };
    for (int i = 0; i < 3; ++i)
    {
        auto& b = sides[(size_t) i];
        b.text = U8 (names[i]);
        b.onClick = [this, i]
        {
            st.side = i;
            rebuild();
        };
        addAndMakeVisible (b);
        auto& c = chord[(size_t) i];
        c.menu = true;
        c.setTooltip (U8 ("Note ajoutée à l'arpège, en demi-tons"));
        c.onClick = [this, i] { chordMenu (i); };
        addChildComponent (c);
    }
    dest.menu = true;
    addChildComponent (dest);
    addChildComponent (hold);
}

void Kinetakt::shift (int d)
{
    model.change ("octave",
        [this, d] (Pattern& p)
        {
            for (auto& s : p.steps)
                if (s.on)
                    s.note = juce::jlimit (0, 127, s.note + d);
            model.low = juce::jlimit (0, 127 - SeqModel::kRows, model.low + d);
        });
}

void Kinetakt::variantMenu (int v)
{
    if (! lab.current())
        return;
    juce::PopupMenu m, to;
    for (int i = 0; i < 8; ++i)
        to.addItem (10 + i, "Variante " + letter (i), i != v);
    m.addItem (1, U8 ("Garder : VARIER n'y touche plus"), true, (lab.track().kept >> v & 1) != 0);
    m.addSubMenu ("Copier vers", to);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (vars[(size_t) v].getScreenBounds()),
        [this, v] (int r)
        {
            if (r == 1)
                lab.keepVariant (v);
            if (r >= 10)
                lab.copyVariant (v, r - 10);
            if (r)
                st.refresh();
        });
}

void Kinetakt::copyStep()
{
    if (const auto* p = model.pat())
        clip = p->steps[(size_t) model.shownStep()];
    rebuild();
}

void Kinetakt::pasteStep()
{
    if (clip)
        model.edit ([c = *clip] (Step& s) { s = c; }, false);
}

void Kinetakt::newLock()
{
    targetMenu (st, &addLock, st.lockParam, false,
        [this] (Target t)
        {
            st.lockParam = t;
            lab.remember (stamp ("lock"));
            lab.lockSteps (model.steps(), t, lab.get (t));
            st.refresh();
        });
}

void Kinetakt::chooseDestination()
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

void Kinetakt::chordMenu (int k)
{
    static const char* names[] = { "", "demi-ton", "ton", "tierce mineure", "tierce majeure", "quarte", "triton",
        "quinte", "sixte mineure", "sixte", "septième mineure", "septième majeure", "octave" };
    const auto* p = model.pat();
    const int now = p ? p->arp.notes[(size_t) k] : kNoChord;
    juce::PopupMenu m;
    m.addItem (1, "non", true, p && now == kNoChord);
    for (int n : { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 15, 19, 24, -5, -7, -12 })
        m.addItem (100 + n, chordName (n) + (n > 0 && n <= 12 ? "  " + U8 (names[n]) : String()), true, p && now == n);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (chord[(size_t) k].getScreenBounds()),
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

void Kinetakt::resized()
{
    for (int i = 0; i < kVariants; ++i)
        vars[(size_t) i].setBounds (74 + i * 35, 9, 32, 28);
    for (int i = 0; i < 3; ++i)
        amounts[(size_t) i].setBounds (420 + i * 55, 10, 52, 26);
    whole.setBounds (592, 12, 116, 22);
    length.setBounds (770, 10, 56, 26);
    speed.setBounds (878, 10, 44, 26);
    down.setBounds (930, 10, 44, 26);
    up.setBounds (977, 10, 44, 26);
    wipe.setBounds (1024, 10, 44, 26);
    for (int i = 0; i < 8; ++i)
        trig[(size_t) i].setBounds (10 + (int) ((float) i * 64.5f), kFootY + 48, 64, 82);
    copy.setBounds (392, kFootY + 8, 60, 22);
    paste.setBounds (456, kFootY + 8, 60, 22);
    addLock.setBounds (676, kFootY + 8, 58, 22);
    clearLocks.setBounds (738, kFootY + 8, 58, 22);
    const int w[] = { 52, 66, 78 };
    int x = 830;
    for (size_t i = 0; i < 3; ++i)
    {
        sides[i].setBounds (x, kFootY + 8, w[i], 22);
        x += w[i] + 4;
        chord[i].setBounds (828 + (int) i * 58, kFootY + 132, 55, 22);
        for (int k = 0; k < 4; ++k)
            side[i][(size_t) k].setBounds (822 + k * 63, kFootY + 44, 62, 80);
    }
    hold.setBounds (1006, kFootY + 133, 68, 20);
    dest.setBounds (830, kFootY + 132, 236, 22);
}

void Kinetakt::rebuild()
{
    auto* p = model.pat();
    seen = p ? lab.track().patternRevision[(size_t) lab.variant()] : 0;
    if (p)
        model.tidy (*p);
    const bool has = p != nullptr, notes = model.driven();
    for (int i = 0; i < kVariants; ++i)
    {
        auto& b = vars[(size_t) i];
        b.setEnabled (has);
        b.setOn (has && lab.variant() == i);
        b.kept = lab.track().kept >> i & 1;
        b.repaint();
    }
    for (int i = 0; i < 3; ++i)
        amounts[(size_t) i].setOn (std::abs (st.amount - (i == 0 ? 0.15f : (i == 1 ? 0.4f : 0.8f))) < 0.11f);
    whole.setOn (st.wholeSong);
    for (auto* c : std::initializer_list<juce::Component*> { &length, &speed })
        c->setEnabled (has);
    for (auto* b : { &down, &up, &wipe })
        b->setEnabled (notes);
    for (auto* b : { &copy, &addLock, &clearLocks })
        b->setEnabled (has);
    paste.setEnabled (has && clip.has_value());
    for (auto& k : trig)
    {
        k.setEnabled (notes);
        k.setAlpha (notes ? 1.0f : 0.35f);
    }
    for (int s = 0; s < 3; ++s)
    {
        sides[(size_t) s].setOn (st.side == s);
        for (auto& k : side[(size_t) s])
        {
            k.setVisible (st.side == s);
            k.setEnabled (has && (s == 0 || notes));
            k.setAlpha (has && (s == 0 || notes) ? 1.0f : 0.35f);
        }
        chord[(size_t) s].setVisible (st.side == 1 && notes);
    }
    dest.setVisible (st.side == 0 && has);
    hold.setVisible (st.side == 1 && notes);
    if (p)
        showValues (*p);
    repaint();
}

void Kinetakt::showValues (Pattern& p)
{
    length.update ((float) p.length);
    speed.update ((float) p.speed);
    const int i = model.shownStep();
    const auto& s = p.steps[(size_t) i];
    for (int k = 0; k < 8; ++k)
        trig[(size_t) k].update (k == trNote && ! s.on ? (float) SeqModel::noteFor (p, i) : getTrig (s, k));
    trig[trCondition].setTooltip ("Condition : " + conditionHelp()[std::min (s.cond, (int) condCycles)]);
    for (size_t k = 0; k < 4; ++k)
    {
        side[0][k].update ((float) *lfoValues (p)[k]);
        side[1][k].update ((float) *arpValues (p)[k]);
        side[2][k].update ((float) *seqValues (p)[k]);
    }
    dest.setText ("Vers : " + model.nameOf (p.lfo.dest, U8 ("rien, choisis un réglage")));
    for (int k = 0; k < 3; ++k)
        chord[(size_t) k].setText (chordName (p.arp.notes[(size_t) k]));
    hold.setOn (p.arp.hold);
    firstLock = juce::jlimit (0, std::max (0, s.locks - 4), firstLock);
    const auto key = std::make_pair (lab.selected, lab.variant());
    if (key == seenPattern)
        return;
    // un nouveau motif s'affiche avec ses notes au milieu de la grille
    int lo = 127, hi = 0;
    for (int k = 0; k < p.length; ++k)
        if (p.steps[(size_t) k].on)
        {
            lo = std::min (lo, p.steps[(size_t) k].note);
            hi = std::max (hi, p.steps[(size_t) k].note);
        }
    if (hi < lo)
        return;
    model.low = juce::jlimit (0, 127 - SeqModel::kRows, (lo + hi) / 2 - SeqModel::kRows / 2);
    seenPattern = key;
}

void Kinetakt::tick()
{
    const auto* p = model.pat();
    if (p && seen != lab.track().patternRevision[(size_t) lab.variant()] && drag == Drag::None)
        rebuild();
    int now = -1;
    if (p && lab.core.playing && lab.core.sounding[(size_t) lab.selected] == lab.variant())
        now = (int) ((juce::int64) std::floor (lab.core.pos16 * speedFactor (p->speed)) % p->length);
    if (now == head)
        return;
    const int old = head;
    head = now;
    for (int i : { old, now })
        if (i >= model.first() && i < model.first() + 16)
            repaint (juce::Rectangle<float> (xOf (i) - 3, kGridY, width() + 2, kGridH).toNearestInt());
}

PartPtr makeKinetakt (State& s)
{
    return std::make_unique<Kinetakt> (s);
}
} // namespace proteon::ui
