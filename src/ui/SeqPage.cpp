// PROTEON - ANKS Labs
// La page SEQUENCE : le panneau de KINETAKT (touches de pas, TRIG, LOCKS, LFO, ARP) et VARIER.
#include "Editor.h"

namespace proteon::ui
{
namespace
{
constexpr int L = 240, R = 1024, gridY = 6, gridH = 104, velY = 116, velH = 30, lockY = 154, lockH = 40, keyY = 204,
              keyH = 48, sideX = 1116, rows = 9;

ParamInfo make (
    const char* n, float lo, float hi, float d, juce::StringArray c = {}, const char* u = "", float step = 1)
{
    ParamInfo p;
    p.name = U8 (n);
    p.min = lo;
    p.max = hi;
    p.def = d;
    p.step = step;
    p.choices = std::move (c);
    p.unit = u;
    return p;
}

String noteName (int n)
{
    static const char* names[] = { "Do", "Do#", "Ré", "Ré#", "Mi", "Fa", "Fa#", "Sol", "Sol#", "La", "La#", "Si" };
    return U8 (names[n % 12]) + " " + String (n / 12 - 2);
}

String chordName (int n)
{
    return n == kNoChord ? String ("non") : (n > 0 ? "+" : "") + String (n);
}

struct Amount final : juce::Component, juce::SettableTooltipClient
{
    explicit Amount (State& s) : st (s) { setTooltip (U8 ("De presque pareil à méconnaissable")); }

    State& st;

    void mouseDown (const juce::MouseEvent& e) override { mouseDrag (e); }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        st.amount = juce::jlimit (0.0f, 1.0f, ((float) e.x - 8) / (float) (getWidth() - 16));
        repaint();
    }

    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
    {
        st.amount = juce::jlimit (0.0f, 1.0f, st.amount + (w.deltaY > 0 ? 0.05f : -0.05f));
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const float y = (float) getHeight() / 2, w = (float) getWidth() - 16, x = 8 + w * st.amount;
        g.setColour (col::lineHi);
        g.fillRoundedRectangle (8, y - 2, w, 4, 2);
        g.setColour (col::amber);
        g.fillRoundedRectangle (8, y - 2, x - 8, 4, 2);
        g.setColour (col::text);
        g.fillEllipse (x - 7, y - 7, 14, 14);
    }
};

struct VariantBtn final : Btn
{
    bool kept = false;

    void paint (juce::Graphics& g) override
    {
        Btn::paint (g);
        if (kept)
        {
            g.setColour (col::amber);
            g.fillRect (getWidth() - 10, 4, 6, 5);
            g.drawRoundedRectangle ((float) getWidth() - 9, 1.5f, 4, 5, 2, 1);
        }
    }
};
} // namespace

struct Seq final : Page
{
    std::array<VariantBtn, 8> vars;
    Btn varyBtn { "VARIER",
        [this]
        {
            lab.varySteps (st.wholeSong, st.amount);
            st.refresh();
        },
        U8 ("Fabrique les autres variantes à partir de celle qui est choisie. Celles que tu verrouilles (clic droit) "
            "ne bougent pas.") },
        one { "PISTE",
            [this]
            {
                st.wholeSong = false;
                rebuild();
            },
            U8 ("VARIER agit sur la piste choisie") },
        song { "MORCEAU",
            [this]
            {
                st.wholeSong = true;
                rebuild();
            },
            U8 ("VARIER agit sur toutes les pistes, sauf le kick techno et les pistes verrouillées") },
        up { "OCT +", [this] { shift (12); } }, down { "OCT -", [this] { shift (-12); } },
        wipe { "VIDER", [this] { change ("vider", [] (Pattern& p) { p.steps = {}; }); },
            "Efface les pas de cette variante" };
    Amount amount { st };
    Knob length;
    Btn speed { "1x", [this] { speedMenu(); }, "Vitesse de la piste" };
    std::array<Btn, 4> pages, sides;
    std::array<Knob, 8> trig;
    std::array<Knob, 4> lfo, arp;
    Btn dest { "DESTINATION", [this]
        {
            targetMenu (st, &dest, pat() ? pat()->lfo.dest : Target(), true,
                [this] (Target t)
                {
                    change ("lfo",
                        [t] (Pattern& p)
                        {
                            p.lfo.dest = t;
                            if (t.block >= 0 && p.lfo.depth == 0)
                                p.lfo.depth = 40;
                        });
                });
        } };
    std::array<Btn, 3> chord;
    Btn tenir { "TENIR", [this] { change ("arp", [] (Pattern& p) { p.arp.hold = ! p.arp.hold; }); },
        U8 ("Allumé : l'arpège court jusqu'à la note suivante. Éteint : pendant la durée du pas.") };
    Btn glide { "GLISSER VERS LE SUIVANT", [this] { edit ([] (Step& s) { s.slide = ! s.slide; }, false); },
        U8 ("Les locks de ce pas glissent jusqu'au prochain pas verrouillé ; la note glisse aussi") },
        copy { "COPIER",
            [this]
            {
                if (auto* p = pat())
                {
                    clip = p->steps[(size_t) shownStep()];
                    rebuild();
                }
            },
            "Copie ce pas avec ses locks" },
        paste { "COLLER",
            [this]
            {
                if (clip)
                    edit ([c = *clip] (Step& s) { s = c; }, false);
            },
            U8 ("Colle sur le pas choisi ou les pas tenus") },
        clear { "EFFACER", [this] { edit ([] (Step& s) { s.clearLocks(); }, false); },
            U8 ("Enlève les locks de ce pas") };
    std::optional<Step> clip;
    int low = 44, head = -1, mode = 0, dragStep = -1, lockRow = -1;
    float phase = -1;
    bool pendingOff = false, erase = false;
    juce::uint64 seen = 0;
    std::pair<int, int> seenPattern { -1, -1 };
    BlockView dummy;

    explicit Seq (State& s) : Page (s)
    {
        for (int i = 0; i < 8; ++i)
        {
            auto& b = vars[(size_t) i];
            b.text = letter (i);
            b.setTooltip ("Variante " + letter (i) + U8 (". Clic droit : verrouiller, copier"));
            b.onClick = [this, i]
            {
                lab.selectVariant (i);
                st.refresh();
            };
            b.onRight = [this, i] { variantMenu (i); };
            addAndMakeVisible (b);
        }
        varyBtn.size = 15;
        varyBtn.on = true;
        for (auto* b :
            { &varyBtn, &one, &song, &up, &down, &wipe, &speed, &dest, &tenir, &glide, &copy, &paste, &clear })
        {
            if (b != &varyBtn)
                b->size = 11;
            addAndMakeVisible (b);
        }
        speed.menu = dest.menu = true;
        tenir.onColour = col::amber;
        addAndMakeVisible (amount);
        length.set (make ("Longueur", 1, 64, 16), 16);
        length.centre = true;
        addAndMakeVisible (length);
        length.onStart = [this] { lab.remember ("motif"); };
        length.onChange = [this] (float v) { change ("motif", [v] (Pattern& p) { p.length = (int) v; }); };
        for (int i = 0; i < 4; ++i)
        {
            pages[(size_t) i].size = 10;
            pages[(size_t) i].onClick = [this, i] { page (i); };
            addAndMakeVisible (pages[(size_t) i]);
            static const char* names[] = { "TRIG", "LOCKS", "LFO", "ARP" };
            auto& b = sides[(size_t) i];
            b.text = names[i];
            b.size = 11.5f;
            b.onClick = [this, i]
            {
                st.side = i;
                rebuild();
            };
            addAndMakeVisible (b);
        }
        juce::StringArray notes;
        for (int i = 0; i < 128; ++i)
            notes.add (noteName (i));
        const ParamInfo t[8] = { make ("Note", 0, 127, 48, notes), make ("Vélocité", 1, 127, 100),
            []
            {
                auto p = make ("Durée", 0.05f, 64, 1, {}, "pas", 0);
                p.skew = 0.35f;
                return p;
            }(),
            make ("Probabilité", 0, 100, 100, {}, "%"),
            make ("Condition", 0, (float) conditionNames().size() - 1, 0, conditionNames()),
            make ("Décalage", -23, 23, 0), make ("Roulement", 1, 8, 1), make ("Glissé", 0, 1, 0, { "non", "oui" }) };
        const ParamInfo f[4] = { make ("Forme", 0, 5, 0, lfoWaves()), make ("Cycle", 0, 9, 5, lfoCycles()),
            make ("Profondeur", -100, 100, 0, {}, "%"), make ("Mode", 0, 2, 0, lfoModes()) };
        const ParamInfo a[4] = { make ("Mode", 0, 5, 0, arpModes()), make ("Vitesse", 0, 5, 1, arpSpeeds()),
            make ("Octaves", 1, 4, 1), make ("Durée", 5, 100, 50, {}, "%") };
        auto knob = [this] (Knob& k, const ParamInfo& i, std::function<void (float)> f)
        {
            k.set (i, i.def);
            k.centre = true;
            k.onStart = [this] { lab.remember ("motif"); };
            k.onChange = std::move (f);
            addChildComponent (k);
        };
        for (int i = 0; i < 8; ++i)
        {
            trig[(size_t) i].tag = String::charToString ((juce::juce_wchar) ('A' + i));
            knob (trig[(size_t) i], t[i], [this, i] (float v) { setTrig (i, v); });
        }
        for (int i = 0; i < 4; ++i)
        {
            knob (lfo[(size_t) i], f[i],
                [this, i] (float v)
                {
                    change ("motif",
                        [i, v] (Pattern& p)
                        {
                            int* x[] = { &p.lfo.wave, &p.lfo.cycle, &p.lfo.depth, &p.lfo.mode };
                            *x[i] = (int) v;
                        });
                });
            knob (arp[(size_t) i], a[i],
                [this, i] (float v)
                {
                    change ("motif",
                        [i, v] (Pattern& p)
                        {
                            int* x[] = { &p.arp.mode, &p.arp.speed, &p.arp.octaves, &p.arp.gate };
                            *x[i] = (int) v;
                        });
                });
        }
        for (int i = 0; i < 3; ++i)
        {
            auto& b = chord[(size_t) i];
            b.size = 11;
            b.menu = true;
            b.onClick = [this, i] { chordMenu (i); };
            b.setTooltip (U8 ("Note ajoutée à l'arpège, en demi-tons"));
            addAndMakeVisible (b);
        }
        trig[4].setTooltip ("Condition");
    }

    // ---- acces au motif
    Pattern* pat () const
    {
        auto* c = lab.current();
        return c ? &c->patterns[(size_t) lab.variant()] : nullptr;
    }

    bool driven () const
    {
        auto* c = lab.current();
        return c && c->driven;
    }

    int first () const { return st.stepPage * 16; }

    int shownStep () const { return st.held.empty() ? st.step : *st.held.begin(); }

    std::set<int> steps () const { return st.held.empty() ? std::set<int> { st.step } : st.held; }

    void change (const char* tag, std::function<void (Pattern&)> f)
    {
        if (auto* p = pat())
        {
            lab.remember (tag);
            auto q = *p;
            f (q);
            lab.setPattern (q);
            st.refresh();
        }
    }

    void edit (std::function<void (Step&)> f, bool wake)
    {
        change ("motif",
            [&] (Pattern& p)
            {
                for (int i : steps())
                    if (i < p.length)
                    {
                        auto& s = p.steps[(size_t) i];
                        if (wake && ! s.on && driven())
                        {
                            const auto n = noteFor (p, i);
                            s.on = true;
                            s.note = n;
                        }
                        f (s);
                    }
            });
    }

    static int noteFor (const Pattern& p, int i)
    {
        for (int b = 1; b <= p.length; ++b)
            if (const auto& o = p.steps[(size_t) ((i - b + p.length) % p.length)]; o.on)
                return o.note;
        return 48;
    }

    void setTrig (int i, float v)
    {
        edit (
            [i, v] (Step& s)
            {
                if (i == 2)
                {
                    s.len = juce::jlimit (1, 64, (int) std::ceil (v - 1e-4f));
                    s.gate = juce::jlimit (5, 100, juce::roundToInt (v / (float) s.len * 100));
                    return;
                }
                if (i == 7)
                {
                    s.slide = v > 0.5f;
                    return;
                }
                int* x[] = { &s.note, &s.vel, nullptr, &s.prob, &s.cond, &s.micro, &s.retrig };
                *x[i] = (int) v;
            },
            true);
    }

    void shift (int d)
    {
        change ("octave",
            [this, d] (Pattern& p)
            {
                for (auto& s : p.steps)
                    if (s.on)
                        s.note = juce::jlimit (0, 127, s.note + d);
                low = juce::jlimit (0, 127 - rows, low + d);
            });
    }

    // ---- menus
    void variantMenu (int v)
    {
        if (! lab.current())
            return;
        juce::PopupMenu m, c;
        for (int i = 0; i < 8; ++i)
            c.addItem (10 + i, "Variante " + letter (i), i != v);
        m.addItem (1, U8 ("Verrouiller : VARIER n'y touche plus"), true, (lab.track().kept >> v & 1) != 0);
        m.addSubMenu ("Copier vers", c);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&vars[(size_t) v]),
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

    void speedMenu ()
    {
        juce::PopupMenu m;
        for (int i = 0; i < speedNames().size(); ++i)
            m.addItem (i + 1, speedNames()[i], true, pat() && pat()->speed == i);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&speed),
            [this] (int r)
            {
                if (r)
                    change ("motif", [r] (Pattern& p) { p.speed = r - 1; });
            });
    }

    void chordMenu (int k)
    {
        static const char* names[] = { "", "demi-ton", "ton", "tierce mineure", "tierce majeure", "quarte", "triton",
            "quinte", "sixte mineure", "sixte", "septième mineure", "septième majeure", "octave" };
        juce::PopupMenu m;
        m.addItem (1, "non", true, pat() && pat()->arp.notes[(size_t) k] == kNoChord);
        for (int n : { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 15, 19, 24, -5, -7, -12 })
            m.addItem (100 + n, chordName (n) + (n > 0 && n <= 12 ? "  " + U8 (names[n]) : String()), true,
                pat() && pat()->arp.notes[(size_t) k] == n);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&chord[(size_t) k]),
            [this, k] (int r)
            {
                if (r)
                    change ("arp",
                        [k, r] (Pattern& p)
                        {
                            p.arp.notes[(size_t) k] = r == 1 ? kNoChord : r - 100;
                            if (p.arp.mode == 0)
                                p.arp.mode = 1;
                        });
            });
    }

    void page (int i)
    {
        auto* p = pat();
        if (! p)
            return;
        if (i * 16 < p->length)
        {
            st.stepPage = i;
            st.refresh();
            return;
        }
        juce::PopupMenu m;
        m.addItem (1, U8 ("Allonger jusqu'à ") + String (i * 16 + 16) + U8 (" pas, en recopiant le motif"));
        m.addItem (2, U8 ("Allonger avec des pas vides"));
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&pages[(size_t) i]),
            [this, i] (int r)
            {
                if (r == 0)
                    return;
                change ("allonger",
                    [i, r] (Pattern& q)
                    {
                        const int old = q.length;
                        q.length = i * 16 + 16;
                        for (int k = old; k < q.length; ++k)
                            q.steps[(size_t) k] = r == 1 ? q.steps[(size_t) (k % old)] : Step();
                    });
                st.stepPage = i;
                st.refresh();
            });
    }

    // ---- mise en place
    static juce::Rectangle<int> knobAt (int i, int y) { return { sideX + 9 + (i % 4) * 112, y, 66, 76 }; }

    void resized () override
    {
        for (int i = 0; i < 8; ++i)
            vars[(size_t) i].setBounds (10 + (i % 4) * 42, 8 + (i / 4) * 34, 38, 29);
        varyBtn.setBounds (10, 84, 164, 34);
        amount.setBounds (6, 124, 172, 22);
        one.setBounds (10, 168, 80, 26);
        song.setBounds (94, 168, 80, 26);
        up.setBounds (10, 226, 52, 26);
        down.setBounds (66, 226, 52, 26);
        wipe.setBounds (122, 226, 52, 26);
        length.setBounds (1036, 6, 64, 72);
        speed.setBounds (1040, 92, 58, 24);
        for (int i = 0; i < 4; ++i)
        {
            pages[(size_t) i].setBounds (1040, 144 + i * 27, 58, 23);
            sides[(size_t) i].setBounds (sideX + i * 74, 8, 70, 24);
        }
        for (int i = 0; i < 8; ++i)
            trig[(size_t) i].setBounds (knobAt (i, 44 + (i / 4) * 102));
        for (int i = 0; i < 4; ++i)
        {
            lfo[(size_t) i].setBounds (knobAt (i, 128));
            arp[(size_t) i].setBounds (knobAt (i, 128));
        }
        dest.setBounds (sideX, 218, 462, 26);
        for (int i = 0; i < 3; ++i)
            chord[(size_t) i].setBounds (sideX + i * 118, 218, 112, 26);
        tenir.setBounds (sideX + 354, 218, 108, 26);
        glide.setBounds (sideX, 218, 182, 28);
        copy.setBounds (sideX + 190, 218, 86, 28);
        paste.setBounds (sideX + 284, 218, 86, 28);
        clear.setBounds (sideX + 378, 218, 84, 28);
    }

    void rebuild () override
    {
        auto* p = pat();
        const bool has = p != nullptr, notes = driven();
        seen = has ? lab.track().patternRevision[(size_t) lab.variant()] : 0;
        for (int i = 0; i < 8; ++i)
        {
            auto& b = vars[(size_t) i];
            b.setVisible (has);
            b.setOn (lab.variant() == i);
            const bool k = lab.track().kept >> i & 1;
            if (k != b.kept)
            {
                b.kept = k;
                b.repaint();
            }
        }
        one.setOn (! st.wholeSong);
        song.setOn (st.wholeSong);
        for (auto* b : { &up, &down, &wipe })
            b->setVisible (notes);
        for (juce::Component* b : { (juce::Component*) &length, (juce::Component*) &speed })
            b->setVisible (has);
        for (auto& b : pages)
            b.setVisible (has);
        for (int i = 0; i < 4; ++i)
        {
            sides[(size_t) i].setVisible (has);
            sides[(size_t) i].setOn (st.side == i);
            lfo[(size_t) i].setVisible (has && st.side == 2);
            arp[(size_t) i].setVisible (notes && st.side == 3);
        }
        for (auto& k : trig)
            k.setVisible (notes && st.side == 0);
        dest.setVisible (has && st.side == 2);
        for (auto& b : chord)
            b.setVisible (notes && st.side == 3);
        tenir.setVisible (notes && st.side == 3);
        for (auto* b : { &glide, &copy, &paste, &clear })
            b->setVisible (has && st.side == 1);
        if (! p)
        {
            repaint();
            return;
        }

        st.step = juce::jlimit (0, p->length - 1, st.step);
        st.stepPage = juce::jlimit (0, (p->length - 1) / 16, st.stepPage);
        for (auto it = st.held.begin(); it != st.held.end();)
            if (*it >= p->length)
                it = st.held.erase (it);
            else
                ++it;
        length.update ((float) p->length);
        speed.setText (speedNames()[juce::jlimit (0, 4, p->speed)]);
        for (int i = 0; i < 4; ++i)
        {
            pages[(size_t) i].setText (
                (i * 16 < p->length ? "" : "+ ") + String (i * 16 + 1) + "-" + String (i * 16 + 16));
            pages[(size_t) i].setOn (st.stepPage == i);
        }
        const auto& s = p->steps[(size_t) shownStep()];
        const float t[8] = { (float) (s.on ? s.note : noteFor (*p, shownStep())), (float) s.vel,
            (float) s.len * (float) s.gate / 100, (float) s.prob, (float) s.cond, (float) s.micro, (float) s.retrig,
            s.slide ? 1.0f : 0.0f };
        for (size_t i = 0; i < 8; ++i)
            trig[i].update (t[i]);
        trig[4].setTooltip ("Condition : " + conditionHelp()[std::min (s.cond, (int) condCycles)]);
        const float f[4] = { (float) p->lfo.wave, (float) p->lfo.cycle, (float) p->lfo.depth, (float) p->lfo.mode },
                    a[4] = { (float) p->arp.mode, (float) p->arp.speed, (float) p->arp.octaves, (float) p->arp.gate };
        for (size_t i = 0; i < 4; ++i)
        {
            lfo[i].update (f[i]);
            arp[i].update (a[i]);
        }
        dest.setText ("DESTINATION : " + nameOf (p->lfo.dest, "aucune"));
        for (int i = 0; i < 3; ++i)
            chord[(size_t) i].setText ("NOTE " + String (i + 2) + " : " + chordName (p->arp.notes[(size_t) i]));
        tenir.setOn (p->arp.hold);
        glide.setOn (s.slide);
        paste.setEnabled (clip.has_value());
        paste.repaint();
        // garde les notes a l'ecran quand on change de motif
        const auto key = std::make_pair (lab.selected, lab.variant());
        int lo = 127, hi = 0;
        for (int i = first(); i < std::min (p->length, first() + 16); ++i)
            if (const auto& x = p->steps[(size_t) i]; x.on)
            {
                lo = std::min (lo, x.note);
                hi = std::max (hi, x.note);
            }
        if (hi >= lo && key != seenPattern)
        {
            low = juce::jlimit (0, 127 - rows, (lo + hi) / 2 - rows / 2);
            seenPattern = key;
        }
        if (! paramOf (st.lockParam))
        {
            st.lockParam = {};
            for (auto& x : p->steps)
                for (int k = 0; k < x.locks && st.lockParam.block < 0; ++k)
                    if (paramOf (x.lock[(size_t) k].t))
                        st.lockParam = x.lock[(size_t) k].t;
        }
        repaint();
    }

    const ParamInfo* paramOf (Target t) const
    {
        if (t.block < 0)
            return nullptr;
        for (auto& b : st.blocks)
            if (b.id == t.block && t.param >= 0 && t.param < (int) b.params.size())
                return &b.params[(size_t) t.param];
        // brique d'un sous-rack ferme
        if (auto* c = lab.current(); c && t.block != kMacroBlock)
            if (const auto* m = c->find (t.block))
                if (const auto* i = findInfo (m->type); i && t.param >= 0 && t.param < (int) i->params.size())
                    return &i->params[(size_t) t.param];
        static const ParamInfo macro = []
        {
            ParamInfo p;
            p.name = "Macro";
            return p;
        }();
        return t.block == kMacroBlock ? &macro : nullptr;
    }

    String nameOf (Target t, const String& none) const
    {
        const auto* i = paramOf (t);
        if (! i)
            return none;
        if (t.block == kMacroBlock)
            return "MACRO " + String (t.param + 1);
        for (auto& b : st.blocks)
            if (b.id == t.block)
                return b.title + " : " + i->name;
        return i->name;
    }

    void tick () override
    {
        auto* p = pat();
        if (p && seen != lab.track().patternRevision[(size_t) lab.variant()]
            && ! juce::ModifierKeys::getCurrentModifiersRealtime().isRightButtonDown())
            rebuild();
        int h = -1;
        float ph = -1;
        if (p && lab.core.playing && lab.core.sounding[(size_t) lab.selected] == lab.variant())
        {
            const double at = lab.core.pos16 * speedFactor (p->speed);
            h = (int) ((juce::int64) std::floor (at) % p->length);
            const double x = at / lfoSteps (p->lfo.cycle);
            ph = (float) (x - std::floor (x));
        }
        if (h != head)
        {
            head = h;
            repaint (L, 0, R - L, getHeight());
        }
        if (st.side == 2 && std::abs (ph - phase) > 0.004f)
        {
            phase = ph;
            repaint (sideX, 36, 470, 90);
        }
    }

    // ---- souris
    float stepW () const { return (float) (R - L) / 16; }

    int stepAt (int x) const
    {
        auto* p = pat();
        return p ? juce::jlimit (first(), std::min (p->length, first() + 16) - 1,
                       first() + (int) std::floor ((float) (x - L) / stepW()))
                 : 0;
    }

    int noteAt (int y) const
    {
        return juce::jlimit (0, 127, low + rows - 1 - juce::jlimit (0, rows - 1, (y - gridY) * rows / gridH));
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        auto* p = pat();
        mode = 0;
        pendingOff = false;
        if (! p)
            return;
        const auto at = e.getPosition();
        const bool right = e.mods.isPopupMenu();
        if (juce::Rectangle<int> (178, lockY, L - 180, lockH).contains (at))
        {
            targetMenu (st, this, st.lockParam, false,
                [this] (Target t)
                {
                    st.lockParam = t;
                    st.refresh();
                });
            return;
        }
        if (st.side == 1 && at.x >= sideX && at.y > 36 && at.y < 214)
        {
            lockRowDown (e);
            return;
        }
        if (at.x < L || at.x >= R)
            return;
        const int s = first() + (int) std::floor ((float) (at.x - L) / stepW());
        if (s >= p->length)
        {
            if (at.y >= keyY)
                lab.say (U8 ("Ce pas est après la fin du motif : augmente LONGUEUR."));
            return;
        }
        if (at.y >= keyY && at.y < keyY + keyH)
        {
            if (right)
            {
                st.hold (s);
                st.refresh();
                return;
            }
            const bool was = p->steps[(size_t) s].on, chosen = st.step == s;
            st.step = s;
            if (driven() && (! was || chosen))
                change (was ? "pas-" : "pas+",
                    [&] (Pattern& q)
                    {
                        auto& x = q.steps[(size_t) s];
                        if (was)
                            x.on = false;
                        else
                        {
                            const int n = noteFor (q, s);
                            x.on = true;
                            x.note = n;
                        }
                    });
            else
                st.refresh();
            return;
        }
        if (at.y >= lockY && at.y < lockY + lockH)
        {
            if (! paramOf (st.lockParam))
            {
                targetMenu (st, this, st.lockParam, false,
                    [this] (Target t)
                    {
                        st.lockParam = t;
                        st.refresh();
                    });
                return;
            }
            lab.remember ("ligne" + String (juce::Time::getMillisecondCounter()));
            mode = 3;
            erase = right;
            st.step = s;
            mouseDrag (e);
            return;
        }
        if (! driven())
            return;
        lab.remember ("motif" + String (juce::Time::getMillisecondCounter()));
        st.step = dragStep = s;
        if (at.y >= velY - 4 && at.y < velY + velH + 4)
        {
            mode = 2;
            mouseDrag (e);
            return;
        }
        if (at.y >= gridY && at.y < gridY + gridH)
        {
            auto q = *p;
            auto& x = q.steps[(size_t) s];
            const int n = noteAt (at.y);
            if (right)
                x.on = false;
            else if (x.on && x.note == n)
                pendingOff = true;
            else
            {
                x.on = true;
                x.note = n;
            }
            mode = right ? 0 : 1;
            lab.setPattern (q);
            st.refresh();
        }
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        auto* p = pat();
        if (! p || mode == 0)
            return;
        if (mode == 4)
        {
            lockRowDrag (e);
            return;
        }
        const int s = stepAt (e.x);
        if (mode == 3)
        {
            const auto* i = paramOf (st.lockParam);
            if (! i)
                return;
            if (erase)
                lab.unlockSteps ({ s }, st.lockParam);
            else
                lab.lockSteps ({ s }, st.lockParam, i->fromNorm ((float) (lockY + lockH - e.y) / (float) lockH));
            st.step = s;
            rebuild();
            return;
        }
        auto q = *p;
        if (mode == 2)
        {
            st.step = s;
            q.steps[(size_t) s].vel = juce::jlimit (1, 127, 127 * (velY + velH - e.y) / velH);
        }
        else
        {
            auto& x = q.steps[(size_t) dragStep];
            const int n = noteAt (e.y), len = juce::jlimit (1, q.length - dragStep, s - dragStep + 1);
            if (! x.on || ! e.mouseWasDraggedSinceMouseDown() || (x.note == n && x.len == len))
                return;
            pendingOff = false;
            x.note = n;
            if (s >= dragStep)
            {
                if (x.len != len)
                    x.gate = 100;
                x.len = len;
            }
        }
        lab.setPattern (q);
        st.refresh();
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        if (pendingOff)
            if (auto* p = pat())
            {
                auto q = *p;
                q.steps[(size_t) dragStep].on = false;
                lab.setPattern (q);
            }
        if (mode)
            st.refresh();
        pendingOff = false;
        mode = 0;
        lockRow = -1;
    }

    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        auto* p = pat();
        if (! p || e.x < L || e.x >= R)
            return;
        const auto* i = paramOf (st.lockParam);
        const int s = first() + (int) std::floor ((float) (e.x - L) / stepW());
        if (e.y >= lockY && i && s < p->length)
        {
            // comme sur KINETAKT : la molette sur un pas verrouille le dernier potard
            const auto& x = p->steps[(size_t) s];
            const int k = x.findLock (st.lockParam);
            const float now = k >= 0 ? x.lock[(size_t) k].v : i->toNorm (lab.get (st.lockParam));
            lab.remember ("molette");
            lab.lockSteps ({ s }, st.lockParam, i->fromNorm (now + (w.deltaY > 0 ? 0.04f : -0.04f)));
            st.step = s;
            rebuild();
        }
        else if (e.y < lockY)
        {
            low = juce::jlimit (0, 127 - rows, low + (w.deltaY > 0 ? 2 : -2));
            repaint();
        }
    }

    juce::Rectangle<int> lockCell (int i) const { return { sideX + (i % 2) * 234, 40 + (i / 2) * 43, 228, 38 }; }

    void lockRowDown (const juce::MouseEvent& e)
    {
        const auto& s = pat()->steps[(size_t) shownStep()];
        for (int i = 0; i < s.locks; ++i)
            if (const auto r = lockCell (i); r.contains (e.getPosition()))
            {
                const auto t = s.lock[(size_t) i].t;
                lab.remember ("locks" + String (juce::Time::getMillisecondCounter()));
                if (e.x > r.getRight() - 24)
                {
                    lab.unlockSteps (steps(), t);
                    st.refresh();
                    return;
                }
                st.lockParam = t;
                lockRow = i;
                mode = 4;
                lockRowDrag (e);
                return;
            }
    }

    void lockRowDrag (const juce::MouseEvent& e)
    {
        const auto& s = pat()->steps[(size_t) shownStep()];
        if (lockRow < 0 || lockRow >= s.locks)
            return;
        const auto t = s.lock[(size_t) lockRow].t;
        const auto r = lockCell (lockRow);
        if (const auto* i = paramOf (t))
            lab.lockSteps (steps(), t, i->fromNorm ((float) (e.x - r.getX() - 10) / (float) (r.getWidth() - 44)));
        rebuild();
    }

    // ---- dessin
    void paint (juce::Graphics& g) override
    {
        g.setColour (col::dim);
        g.setFont (font (11));
        g.drawText (U8 ("léger"), 10, 146, 60, 14, juce::Justification::left);
        g.drawText (U8 ("méchant"), 100, 146, 74, 14, juce::Justification::right);
        auto* c = lab.current();
        const bool foundation = c && isFoundation (lab.project, *c);
        g.setColour (foundation ? col::amber : col::dim);
        g.drawFittedText (st.wholeSong
                              ? U8 ("Kick techno : jamais touché")
                              : (foundation ? U8 ("Kick techno : socle, intact")
                                            : U8 ("Depuis ") + letter (lab.variant()) + U8 (", vers les 7 autres")),
            10, 200, 166, 18, juce::Justification::centredLeft, 1);
        auto* p = pat();
        if (! p)
        {
            g.setColour (col::dim);
            g.setFont (font (14));
            g.drawText ("Cette piste est vide.", L, 0, R - L, getHeight(), juce::Justification::centred);
            return;
        }
        paintSteps (g, *p);
        paintSide (g, *p);
    }

    void paintSteps (juce::Graphics& g, const Pattern& p)
    {
        const float w = stepW(), rh = (float) gridH / rows;
        auto X = [&] (int i) { return (float) L + (float) (i - first()) * w; };
        const int last = std::min (p.length, first() + 16);
        for (int i = 0; i < rows; ++i)
        {
            const int n = low + rows - 1 - i, k = n % 12;
            const bool black = k == 1 || k == 3 || k == 6 || k == 8 || k == 10;
            g.setColour (black ? col::well : juce::Colour (0xff19191d));
            g.fillRect ((float) L, gridY + (float) i * rh, (float) (R - L), rh - 0.8f);
            if (k == 0 || i == rows - 1)
            {
                g.setColour (col::dim);
                g.setFont (font (10));
                if (k == 0 || (low + rows - 1) % 12 > rows - 1)
                    g.drawText (noteName (n), L - 50, (int) (gridY + (float) i * rh) - 1, 44, (int) rh + 2,
                        juce::Justification::right);
            }
        }
        g.setColour (col::well);
        g.fillRect (L, velY, R - L, velH);
        g.fillRect (L, lockY, R - L, lockH);
        for (int i = 0; i <= 16; ++i)
        {
            g.setColour (i % 4 == 0 ? col::lineHi : col::line.withAlpha (0.7f));
            g.drawVerticalLine ((int) ((float) L + (float) i * w), (float) gridY, (float) (lockY + lockH));
        }
        if (last < first() + 16)
        {
            g.setColour (col::back.withAlpha (0.65f));
            g.fillRect (X (last), (float) gridY, X (first() + 16) - X (last), (float) (lockY + lockH - gridY));
        }
        const auto* info = paramOf (st.lockParam);
        g.setFont (font (10));
        g.setColour (col::dim);
        g.drawText (U8 ("VÉL."), L - 50, velY + 8, 44, 14, juce::Justification::right);
        g.setColour (col::amber);
        g.setFont (font (10.5f, true));
        g.drawText ("LOCK", 178, lockY + 2, 56, 15, juce::Justification::right);
        g.setFont (font (10));
        g.drawFittedText (
            (info ? (st.lockParam.block == kMacroBlock ? "Macro " + String (st.lockParam.param + 1) : info->name)
                  : String ("choisir")),
            172, lockY + 17, 52, 22, juce::Justification::topRight, 2, 0.8f);
        {
            juce::Path t;
            t.addTriangle (227, lockY + 21, 234, lockY + 21, 230.5f, lockY + 25);
            g.fillPath (t);
        }
        const float base = info ? info->toNorm (lab.get (st.lockParam)) : 0;
        if (info)
        {
            g.setColour (col::amberDim);
            const float y = (float) (lockY + lockH) - base * lockH;
            for (float x = (float) L; x < (float) R; x += 8)
                g.fillRect (x, std::min (y, (float) (lockY + lockH - 1)), 4.0f, 1.0f);
        }
        for (int i = first(); i < last; ++i)
        {
            const auto& s = p.steps[(size_t) i];
            const bool held = st.held.count (i) > 0;
            if (held || i == st.step)
            {
                g.setColour ((held ? col::text : col::amber).withAlpha (0.12f));
                g.fillRect (X (i), (float) gridY, w, (float) (lockY + lockH - gridY));
            }
            if (i == head)
            {
                g.setColour (col::text.withAlpha (0.10f));
                g.fillRect (X (i), (float) gridY, w, (float) (lockY + lockH - gridY));
            }
            if (info)
                if (const int k = s.findLock (st.lockParam); k >= 0)
                {
                    const float h = std::max (2.0f, s.lock[(size_t) k].v * lockH);
                    g.setColour (s.on ? col::redHi : col::redHi.withMultipliedBrightness (0.6f));
                    g.fillRect (X (i) + 4, (float) (lockY + lockH) - h, w - 8, h);
                }
            if (! s.on || ! driven())
                continue;
            const float vh = (float) velH * (float) s.vel / 127;
            g.setColour (col::amber.withAlpha (0.85f));
            g.fillRect (X (i) + 4, (float) (velY + velH) - vh, w - 8, vh);
            const int row = low + rows - 1 - s.note;
            if (row < 0 || row >= rows)
            {
                g.setColour (col::redHi);
                g.fillRect (X (i) + 3, row < 0 ? (float) gridY : (float) (gridY + gridH) - 3, w - 6, 3.0f);
                continue;
            }
            const float len = std::min ((float) s.len * (float) s.gate / 100, (float) (first() + 16 - i)),
                        x = X (i) + 2 + (float) s.micro / 24 * w, y = gridY + (float) row * rh + 1;
            g.setColour (col::redHi.withMultipliedBrightness (0.55f + (float) s.vel / 280));
            if (s.retrig > 1)
                for (int k = 0; k < s.retrig; ++k)
                    g.fillRoundedRectangle (
                        x + (float) k * (w - 4) / (float) s.retrig, y, (w - 4) / (float) s.retrig - 2, rh - 3, 2);
            else
                g.fillRoundedRectangle (x, y, std::max (5.0f, len * w - 4), rh - 3, 2);
            if (s.slide)
            {
                g.setColour (col::amber);
                g.fillRect (x + std::max (5.0f, len * w - 4) - 4, y, 4.0f, rh - 3);
            }
        }
        if (! driven())
        {
            g.setColour (col::dim);
            g.setFont (font (13));
            g.drawFittedText (U8 ("Ce son est tenu par son module d'origine : pas de notes, mais les locks, le LFO et "
                                  "VARIER le font bouger."),
                L + 40, gridY + 10, R - L - 80, gridH - 20, juce::Justification::centred, 2);
        }

        for (int k = 0; k < 16; ++k)
        {
            const int i = first() + k;
            const juce::Rectangle<float> r (X (i) + 2, (float) keyY, w - 4, (float) keyH);
            const bool in = i < p.length, held = st.held.count (i) > 0, chosen = in && i == st.step;
            const auto& s = p.steps[(size_t) std::min (i, kMaxSteps - 1)];
            const bool on = in && s.on && driven(), lonely = in && ! on && s.locks > 0;
            g.setColour (! in ? col::well
                              : (on ? col::red.withMultipliedBrightness (i == head ? 1.35f : 1.0f)
                                    : (lonely ? juce::Colour (0xff4d2226) : (i == head ? col::lineHi : col::raised))));
            g.fillRoundedRectangle (r, 4);
            g.setColour (held ? juce::Colours::white : (chosen ? col::amber : (in ? col::lineHi : col::line)));
            g.drawRoundedRectangle (r.reduced (held || chosen ? 1.0f : 0.5f), 4, held || chosen ? 2.4f : 1.0f);
            g.setColour (on || lonely ? col::text : (in ? col::dim : col::faint));
            g.setFont (font (12, true));
            g.drawText (String (i + 1), r.withHeight (26), juce::Justification::centred);
            if (! in)
                continue;
            if (s.locks > 0)
            {
                g.setColour (col::amber);
                g.fillEllipse (r.getRight() - 9, r.getY() + 4, 5, 5);
            }
            juce::StringArray tags;
            if (on)
            {
                if (s.cond)
                    tags.add (conditionNames()[s.cond]);
                if (s.retrig > 1)
                    tags.add ("x" + String (s.retrig));
                if (s.prob < 100)
                    tags.add (String (s.prob) + "%");
            }
            else if (lonely)
                tags.add ("lock seul");
            g.setColour (col::text);
            g.setFont (font (9.5f));
            g.drawFittedText (tags.joinIntoString (U8 (" · ")),
                r.withTrimmedTop (27).withTrimmedBottom (4).toNearestInt(), juce::Justification::centred, 1, 0.75f);
        }
    }

    void paintSide (juce::Graphics& g, const Pattern& p)
    {
        const auto& s = p.steps[(size_t) shownStep()];
        const juce::Rectangle<float> screen ((float) sideX, 38, 462, 80);
        g.setFont (font (12, true));
        g.setColour (st.held.empty() ? col::text : juce::Colours::white);
        const int n = (int) st.held.size();
        const String who =
            st.side >= 2
                ? "MOTIF " + letter (lab.variant())
                : (n == 0 ? "PAS " + String (st.step + 1)
                          : (n == 1 ? "PAS " + String (shownStep() + 1) + " TENU" : String (n) + " PAS TENUS"));
        g.drawText (who, sideX + 300, 8, 162, 13, juce::Justification::right);
        const auto listened = lab.project.above (lab.selected, lab.variant());
        const double clipLen = lab.current()->clipLen16 (lab.variant(), &listened) / 16;
        g.setColour (col::dim);
        g.setFont (font (10));
        g.drawText (
            "boucle : " + (clipLen == std::round (clipLen) ? String ((int) clipLen) : String (clipLen, 1)) + " mesures",
            sideX + 300, 22, 162, 12, juce::Justification::right);
        if (! driven() && (st.side == 0 || st.side == 3))
        {
            g.setFont (font (12.5f));
            g.drawFittedText (
                U8 ("Pas de notes ici. Va dans LOCKS ou LFO, ou choisis une source MODULAR dans CONSTRUCTION."), sideX,
                80, 462, 60, juce::Justification::centred, 2);
            return;
        }
        if (st.side == 1)
        {
            for (int i = 0; i < 8; ++i)
            {
                const auto r = lockCell (i).toFloat();
                if (i >= s.locks)
                {
                    g.setColour (col::line);
                    g.drawRoundedRectangle (r.reduced (0.5f), 3, 1);
                    if (i == s.locks)
                    {
                        g.setColour (col::dim);
                        g.setFont (font (11));
                        g.drawFittedText (st.held.empty()
                                              ? U8 ("Clic droit sur un pas pour le tenir, puis tourne un potard")
                                              : U8 ("Tourne un potard : il s'ajoute ici"),
                            r.reduced (8, 2).toNearestInt(), juce::Justification::centredLeft, 2);
                    }
                    continue;
                }
                const auto& l = s.lock[(size_t) i];
                const auto* info = paramOf (l.t);
                frame (g, r, col::well, l.t == st.lockParam ? col::amber : col::amberDim);
                g.setColour (info ? col::text : col::faint);
                g.setFont (font (11, true));
                g.drawText (nameOf (l.t, U8 ("réglage absent")),
                    r.withTrimmedLeft (10).withTrimmedRight (78).withHeight (22), juce::Justification::centredLeft,
                    true);
                g.setColour (col::amber);
                g.setFont (font (11, true));
                if (info)
                    g.drawText (info->text (info->fromNorm (l.v)),
                        r.withTrimmedRight (28).withHeight (22).removeFromRight (70), juce::Justification::centredRight,
                        true);
                const juce::Rectangle<float> bar (r.getX() + 10, r.getY() + 25, r.getWidth() - 44, 5);
                g.setColour (col::line);
                g.fillRoundedRectangle (bar, 2.5f);
                g.setColour (col::amber);
                g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * l.v), 2.5f);
                g.setColour (col::dim);
                g.setFont (font (15));
                g.drawText (U8 ("×"), r.withTrimmedLeft (r.getWidth() - 24), juce::Justification::centred);
            }
        }
        if (st.side == 2)
        {
            frame (g, screen, col::well, col::line);
            const auto in = screen.reduced (8, 10);
            const float d = (float) p.lfo.depth / 100;
            juce::Path path;
            for (int i = 0; i <= 240; ++i)
            {
                const float x = in.getX() + in.getWidth() * (float) i / 240,
                            y = in.getCentreY() - lfoWave (p.lfo.wave, i / 120.0) * d * in.getHeight() / 2;
                if (i)
                    path.lineTo (x, y);
                else
                    path.startNewSubPath (x, y);
            }
            g.setColour (p.lfo.active() ? col::redHi : col::faint);
            g.strokePath (path, juce::PathStrokeType (2));
            if (phase >= 0 && p.lfo.active() && p.lfo.mode == 0)
            {
                g.setColour (col::amber);
                g.fillEllipse (juce::Rectangle<float> (9, 9).withCentre ({ in.getX() + in.getWidth() * phase / 2,
                    in.getCentreY() - lfoWave (p.lfo.wave, phase) * d * in.getHeight() / 2 }));
            }
            if (! p.lfo.active())
            {
                g.setColour (col::dim);
                g.setFont (font (12));
                g.drawText (U8 ("Choisis une destination : ce potard bougera tout seul, en mesure."),
                    screen.withTrimmedTop (44), juce::Justification::centred);
            }
        }
        if (st.side == 3)
        {
            frame (g, screen, col::well, col::line);
            if (p.arp.mode == 0)
            {
                g.setColour (col::dim);
                g.setFont (font (12));
                g.drawText (U8 ("Arpégiateur arrêté : tourne MODE, puis ajoute des notes en bas."), screen,
                    juce::Justification::centred);
                return;
            }
            // un apercu joue par le vrai sequenceur
            Pattern q = p;
            q.steps = {};
            q.length = 16;
            q.speed = 1;
            q.steps[0].on = true;
            q.steps[0].note = 48;
            q.steps[0].len = 16;
            q.prob = 100;
            SequencePlayer pl;
            pl.setPattern (q, 64);
            std::vector<std::pair<double, int>> on;
            NoteEv ev[32];
            for (int k = 0; k < 64; ++k)
            {
                const int c = pl.process (k * 0.25, 1500, 48000, 120, true, ev, 32);
                for (int i = 0; i < c; ++i)
                    if (ev[i].on)
                        on.emplace_back (k * 0.25 + ev[i].offset / 6000.0, ev[i].note);
            }
            int lo = 127, hi = 0;
            for (auto& x : on)
            {
                lo = std::min (lo, x.second);
                hi = std::max (hi, x.second);
            }
            const auto in = screen.reduced (8, 9);
            const float w = in.getWidth() / 16, len = (float) arpSteps (p.arp.speed) * (float) p.arp.gate / 100;
            for (auto& x : on)
            {
                const float y = hi == lo ? 0.5f : 1 - (float) (x.second - lo) / (float) (hi - lo);
                g.setColour (x.second == 48 ? col::redHi : col::redHi.withMultipliedBrightness (0.75f));
                g.fillRoundedRectangle (in.getX() + (float) x.first * w, in.getY() + y * (in.getHeight() - 7),
                    std::max (2.0f, len * w - 1), 7, 2);
            }
        }
    }
};

std::unique_ptr<Page> makeSequence (State& s)
{
    return std::make_unique<Seq> (s);
}
} // namespace proteon::ui
