// PROTEON - ANKS Labs
// L'editeur du bas : Recherche, Construction, Sequence, Macros, Arrangement.
#include "Editor.h"

namespace proteon::ui
{
struct Page : juce::Component { explicit Page (State& s) : st (s), lab (s.lab) {} State& st; Lab& lab; virtual void rebuild() {} virtual void tick() {} };

// ====================================================================== Recherche
struct Search final : Page
{
    std::vector<std::unique_ptr<Btn>> buttons;
    std::array<Knob, 5> k;
    Btn go { "TIRER UN MORCEAU", [this] { lab.random(); }, U8 ("Tire une fiche et une construction par piste, puis calcule les sons l'un après l'autre. Les pistes verrouillées restent.") },
        again { "REFAIRE LA PISTE", [this] { lab.redrawSelected(); }, U8 ("Nouveau tirage pour la piste choisie seulement") },
        add { "AJOUTER UNE PISTE", [this] { addMenu(); } }, bad { "MAUVAIS TIRAGE", [this] { lab.badDraw(); }, U8 ("Ce mélange de style et de surprises sortira moins souvent") };
    explicit Search (State& s) : Page (s)
    {
        for (auto& x : styles())
        {
            auto b = std::make_unique<Btn> (x.name, [this, id = x.id] { lab.draw.styleId = id; rebuild(); }, x.description);
            b->size = 12.5f;
            addAndMakeVisible (*b);
            buttons.push_back (std::move (b));
        }
        auto make = [] (const char* n, float lo, float hi, float d, float step = 0, juce::StringArray c = {}) { ParamInfo p; p.name = U8 (n); p.min = lo; p.max = hi; p.def = d; p.step = step; p.choices = std::move (c); return p; };
        juce::StringArray open { "Auto" }, sur { "Auto", "0", "1", "2", "3", "4", "5", "6" };
        for (int i = 0; i <= 10; ++i) open.add (String (i * 10) + " %");
        k[0].set (make ("OUVERTURE", 0, 11, 0, 1, open), 0); k[1].set (make ("SURPRISES", 0, 7, 0, 1, sur), 0);
        k[2].set (make ("+ MODULAR", 0, 1, 0.5f), lab.hybrid.modules); k[3].set (make ("+ SOUS-RACKS", 0, 1, 0.25f), lab.hybrid.racks); k[4].set (make ("SOURCES MOD.", 0, 1, 0.25f), lab.hybrid.sources);
        k[0].onChange = [this] (float v) { lab.draw.openness = v < 0.5f ? -1.0f : (v - 1) / 10; };
        k[1].onChange = [this] (float v) { lab.draw.surprises = v < 0.5f ? -1 : (int) v - 1; };
        k[2].onChange = [this] (float v) { lab.hybrid.modules = v; }; k[3].onChange = [this] (float v) { lab.hybrid.racks = v; }; k[4].onChange = [this] (float v) { lab.hybrid.sources = v; };
        for (auto& x : k) { x.showValue = false; addAndMakeVisible (x); }
        for (size_t i = 2; i < 5; ++i) k[i].accent = col::amber;
        go.on = true; go.size = 17;
        for (auto* b : { &go, &again, &add, &bad }) addAndMakeVisible (b);
        for (auto* b : { &again, &add, &bad }) b->size = 12;
        add.menu = true;
    }
    void addMenu()
    {
        juce::PopupMenu m;
        for (int i = 0; i < roles().size(); ++i) m.addItem (1 + i, roleName (roles()[i]));
        m.addSeparator();
        m.addItem (99, "Construction manuelle (oscillateurs MODULAR)");
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&add), [this] (int r) { if (r == 99) lab.addManual(); else if (r > 0) lab.addTrack (roles()[r - 1]); });
    }
    void resized() override
    {
        String fam; int x = 10, y = 0; size_t i = 0;
        for (auto& s : styles())
        {
            if (s.family != fam) { if (fam.isNotEmpty()) x += 128; fam = s.family; y = 34; }
            buttons[i++]->setBounds (x, y, 120, 30);
            y += 34;
        }
        for (int n = 0; n < 5; ++n) k[(size_t) n].setBounds (672 + n * 82, 34, 74, 78);
        go.setBounds (672, 132, 402, 58); again.setBounds (672, 200, 130, 32); add.setBounds (808, 200, 142, 32); bad.setBounds (956, 200, 118, 32);
    }
    void rebuild() override { size_t i = 0; for (auto& s : styles()) buttons[i++]->setOn (s.id == lab.draw.styleId); repaint(); }
    void paint (juce::Graphics& g) override
    {
        String fam; int x = 10;
        g.setFont (font (11, true));
        for (auto& s : styles()) if (s.family != fam) { if (fam.isNotEmpty()) x += 128; fam = s.family; g.setColour (col::amber); g.drawText (fam, x, 8, 124, 18, juce::Justification::left); }
        g.setColour (col::dim); g.setFont (font (11));
        g.drawText (U8 ("RECETTE RANDOMIZER X"), 672, 8, 170, 18, juce::Justification::left);
        g.setColour (col::amber); g.drawText (U8 ("HYBRIDATION"), 836, 8, 200, 18, juce::Justification::left);
        const juce::Rectangle<int> r (1100, 6, getWidth() - 1110, getHeight() - 14);
        frame (g, r.toFloat(), col::well, col::line);
        auto in = r.reduced (14, 10);
        const auto* c = lab.current();
        g.setColour (col::text); g.setFont (titleFont (15));
        g.drawText (c ? "FICHE  " + String (lab.selected + 1).paddedLeft ('0', 2) + " " + lab.track().name : String ("FICHE"), in.removeFromTop (22), juce::Justification::left);
        g.setFont (font (12.5f));
        if (! c) { g.setColour (col::dim); g.drawFittedText (U8 ("Choisis un style puis TIRER UN MORCEAU. La fiche de chaque piste dira d'où vient son son et ce qui y a été ajouté."), in, juce::Justification::topLeft, 5); return; }
        const auto& s = c->sheet;
        auto line = [&] (const String& a, const String& b) { if (b.isEmpty()) return; auto l = in.removeFromTop (18); g.setColour (col::dim); g.drawText (a, l.removeFromLeft (86), juce::Justification::left); g.setColour (col::text); g.drawText (b, l, juce::Justification::left, true); };
        line ("Style", s.styleName.isEmpty() ? U8 ("Construction manuelle") : s.styleName + (s.variante.isNotEmpty() ? U8 ("  ·  ") + s.variante : String()));
        line ("Technique", s.description);
        line ("Surprise", s.surprise == "son" ? String ("carte de son") : (s.surprise == "jeu" ? String ("carte de jeu") : s.surprise.fromFirstOccurrenceOf ("fragment:", false, false)));
        if (s.seed) line ("Graine", String (s.seed) + (s.ouverture > 0 ? "   ouverture " + String (juce::roundToInt (s.ouverture * 100)) + " %" : String()));
        in.removeFromTop (4);
        g.setColour (col::dim); g.setFont (font (11.5f));
        juce::AttributedString t;
        for (auto& n : s.notes) t.append (U8 ("• ") + n + "\n", font (11.5f), n.startsWith ("Ajout") || n.startsWith ("Source") ? col::amber : col::dim);
        t.draw (g, in.toFloat());
    }
};

// ====================================================================== Construction
struct Curve final : juce::Component, juce::SettableTooltipClient
{
    State& st; Lab& lab;
    std::vector<juce::Point<float>> pts; int drag = -1; bool pencil = false;
    Btn target { "", [this] { pick(); } }, free { U8 ("CRAYON"), [this] { pencil = ! pencil; free.setOn (pencil); }, U8 ("Dessin à main levée") }, clear { "EFFACER", [this] { if (st.lane.block >= 0) { lab.remember ("courbe"); lab.setLane (st.lane, {}); } } };
    explicit Curve (State& s) : st (s), lab (s.lab) { target.menu = true; for (auto* b : { &target, &free, &clear }) { b->size = 11; addAndMakeVisible (b); } }
    juce::Rectangle<float> area() const { return getLocalBounds().toFloat().withTrimmedTop (32).withTrimmedLeft (30).withTrimmedBottom (18).withTrimmedRight (6); }
    void resized() override { target.setBounds (90, 2, getWidth() - 226, 24); free.setBounds (getWidth() - 132, 2, 62, 24); clear.setBounds (getWidth() - 66, 2, 64, 24); }
    void pick()
    {
        juce::PopupMenu m;
        int id = 1;
        std::vector<Target> ids;
        for (int i = 0; i < 4; ++i) { m.addItem (id++, "Macro " + String (i + 1)); ids.push_back ({ kMacroBlock, i }); }
        for (auto& b : st.blocks)
        {
            if (b.id == kOutBlock) continue;
            juce::PopupMenu s;
            for (int p = 0; p < (int) b.params.size(); ++p) { if (b.params[(size_t) p].hidden || b.params[(size_t) p].rebuild) continue; s.addItem (id++, b.params[(size_t) p].name); ids.push_back ({ b.id, p }); }
            m.addSubMenu (b.title, s);
        }
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&target), [this, ids] (int r) { if (r > 0) { st.lane = ids[(size_t) r - 1]; st.refresh(); } });
    }
    void rebuild()
    {
        auto* c = lab.current();
        bool ok = false;
        if (c) { ok = st.lane.block == kMacroBlock; for (auto& b : st.blocks) ok |= b.id == st.lane.block; }
        if (! ok) { st.lane = {}; if (c && ! c->lanes.empty()) st.lane = c->lanes.front().target; }
        pts.clear();
        if (c) for (auto& l : c->lanes) if (l.target == st.lane) pts = l.points;
        String n = U8 ("choisir un réglage");
        if (st.lane.block == kMacroBlock) n = "Macro " + String (st.lane.param + 1);
        else for (auto& b : st.blocks) if (b.id == st.lane.block && st.lane.param < (int) b.params.size()) n = b.title + " / " + b.params[(size_t) st.lane.param].name;
        target.setText (n);
        repaint();
    }
    juce::Point<float> toScreen (juce::Point<float> p) const { const auto a = area(); return { a.getX() + p.x * a.getWidth(), a.getBottom() - p.y * a.getHeight() }; }
    juce::Point<float> toData (juce::Point<float> p) const { const auto a = area(); return { juce::jlimit (0.0f, 1.0f, (p.x - a.getX()) / a.getWidth()), juce::jlimit (0.0f, 1.0f, (a.getBottom() - p.y) / a.getHeight()) }; }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (! area().expanded (6).contains (e.position) || ! lab.current()) return;
        if (st.lane.block < 0) { pick(); return; }
        drag = -1;
        if (pencil) { drag = -2; mouseDrag (e); return; }
        for (int i = 0; i < (int) pts.size(); ++i) if (toScreen (pts[(size_t) i]).getDistanceFrom (e.position) < 9) drag = i;
        if (e.mods.isPopupMenu()) { if (drag >= 0) { pts.erase (pts.begin() + drag); drag = -1; commit(); } return; }
        if (drag < 0)
        {
            const auto p = toData (e.position);
            auto it = std::lower_bound (pts.begin(), pts.end(), p, [] (auto a, auto b) { return a.x < b.x; });
            drag = (int) (it - pts.begin());
            pts.insert (it, p);
        }
        repaint();
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        const auto p = toData (e.position);
        if (drag == -2)
        {
            const float w = 1.0f / 96;
            const float x = std::round (p.x / w) * w;
            pts.erase (std::remove_if (pts.begin(), pts.end(), [&] (auto q) { return std::abs (q.x - x) < w * 0.9f; }), pts.end());
            pts.push_back ({ x, p.y });
            std::sort (pts.begin(), pts.end(), [] (auto a, auto b) { return a.x < b.x; });
        }
        else if (drag >= 0 && drag < (int) pts.size())
        {
            const float lo = drag > 0 ? pts[(size_t) drag - 1].x : 0, hi = drag + 1 < (int) pts.size() ? pts[(size_t) drag + 1].x : 1;
            pts[(size_t) drag] = { juce::jlimit (lo, hi, p.x), p.y };
        }
        repaint();
    }
    void mouseUp (const juce::MouseEvent&) override { if (drag != -1) commit(); drag = -1; }
    void commit() { lab.remember ("courbe"); lab.setLane (st.lane, pts); }
    float head = -1;
    void tick()
    {
        float h = -1;
        if (auto* c = lab.current(); c && lab.core.playing) { const double x = lab.core.pos16 / c->loopLen16 (lab.variant()); h = (float) (x - std::floor (x)); }
        if (std::abs (h - head) > 0.004f) { head = h; if (! pts.empty()) repaint(); }
    }
    void paint (juce::Graphics& g) override
    {
        g.setColour (col::text); g.setFont (font (11.5f, true)); g.drawText ("AUTOMATION", 4, 2, 86, 24, juce::Justification::centredLeft);
        const auto a = area();
        g.setColour (col::well); g.fillRect (a);
        const auto* c = lab.current();
        const int bars = c ? std::max (1, (int) std::lround (c->loopLen16 (lab.variant()) / 16)) : 4;
        g.setFont (font (10));
        for (int i = 0; i <= bars; ++i) { const float x = a.getX() + a.getWidth() * (float) i / (float) bars; g.setColour (col::line); g.drawVerticalLine ((int) x, a.getY(), a.getBottom()); if (i < bars) { g.setColour (col::dim); g.drawText (String (i + 1), (int) x + 3, (int) a.getBottom() + 2, 30, 14, juce::Justification::left); } }
        for (int i = 0; i <= 4; ++i) { const float y = a.getY() + a.getHeight() * (float) i / 4; g.setColour (col::line); g.drawHorizontalLine ((int) y, a.getX(), a.getRight()); g.setColour (col::dim); g.drawText (String (100 - i * 25), 0, (int) y - 7, 26, 14, juce::Justification::right); }
        if (pts.empty()) { g.setColour (col::dim); g.setFont (font (12)); g.drawFittedText (st.lane.block < 0 ? U8 ("Clic droit sur un potard, puis « Dessiner son automation ».") : U8 ("Clique pour poser des points. Clic droit sur un point : le retirer."), a.toNearestInt().reduced (20), juce::Justification::centred, 2); return; }
        juce::Path p;
        p.startNewSubPath (a.getX(), toScreen (pts.front()).y);
        for (auto& q : pts) p.lineTo (toScreen (q));
        p.lineTo (a.getRight(), toScreen (pts.back()).y);
        auto fill = p;
        fill.lineTo (a.getBottomRight()); fill.lineTo (a.getBottomLeft()); fill.closeSubPath();
        g.setGradientFill ({ col::red.withAlpha (0.5f), 0, a.getY(), col::red.withAlpha (0.06f), 0, a.getBottom(), false }); g.fillPath (fill);
        g.setColour (col::redHi); g.strokePath (p, juce::PathStrokeType (1.8f));
        if (! pencil) for (auto& q : pts) g.fillEllipse (juce::Rectangle<float> (7, 7).withCentre (toScreen (q)));
        if (head >= 0) { g.setColour (col::text); g.drawVerticalLine ((int) (a.getX() + head * a.getWidth()), a.getY(), a.getBottom()); }
    }
};

struct BlockBox final : juce::Component
{
    State& st; Lab& lab; BlockView b; bool all;
    std::vector<std::unique_ptr<Knob>> knobs; std::vector<int> params;
    Btn power { "", [this] { lab.setOn (b.id, ! b.on); }, "Actif / contourne" }, more { U8 ("•••"), [this] { menu(); } };
    static constexpr int kW = 56, kH = 66;
    BlockBox (State& s, BlockView v) : st (s), lab (s.lab), b (std::move (v))
    {
        all = st.open.count (b.id) && ! b.isRack;
        if (all) { for (int i = 0; i < (int) b.params.size(); ++i) if (! b.params[(size_t) i].hidden) params.push_back (i); }
        else params = b.face;
        for (int p : params) { auto k = std::make_unique<Knob>(); st.bind (*k, b, p); addAndMakeVisible (*k); knobs.push_back (std::move (k)); }
        const bool inst = b.id >= kFirstInst;
        if (inst) addAndMakeVisible (power);
        power.on = b.on; power.size = 1;
        more.flat = true; more.size = 10; addAndMakeVisible (more);
    }
    int columns() const { return all ? std::max (4, ((int) params.size() + 2) / 3) : (params.size() > 4 ? 4 : std::max (3, (int) params.size())); }
    int width() const { return columns() * kW + 12; }
    void resized() override
    {
        power.setBounds (8, 8, 13, 13); more.setBounds (getWidth() - 32, 4, 28, 20);
        const int rows = all ? 3 : 2, h = std::min (kH + 12, (getHeight() - 32) / rows);
        for (size_t i = 0; i < knobs.size(); ++i) knobs[i]->setBounds (6 + (int) i % columns() * kW, 30 + (int) i / columns() * h, kW, h - 6);
    }
    void tick() { for (size_t i = 0; i < knobs.size(); ++i) knobs[i]->update (lab.get ({ b.id, params[i] })); }
    void menu()
    {
        juce::PopupMenu m;
        const bool inst = b.id >= kFirstInst;
        m.addSectionHeader (b.title + U8 ("  ·  ") + originName (b.origin));
        if (b.isRack) m.addItem (1, "Ouvrir le sous-rack", true, st.open.count (b.id) > 0);
        else if ((int) b.params.size() > (int) b.face.size()) m.addItem (1, U8 ("Tous les réglages"), true, all);
        if (inst) { m.addItem (2, U8 ("Déplacer à gauche")); m.addItem (3, U8 ("Déplacer à droite")); m.addItem (4, "Retirer"); }
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&more), [this] (int r)
        {
            const int id = b.id;
            auto& s = st;
            if (r == 1) { if (s.open.count (id)) s.open.erase (id); else s.open.insert (id); juce::MessageManager::callAsync ([&s] { s.refresh(); }); }
            if (r == 2) s.lab.moveModule (id, -1);
            if (r == 3) s.lab.moveModule (id, 1);
            if (r == 4) s.lab.removeModule (id);
        });
    }
    void paint (juce::Graphics& g) override
    {
        frame (g, getLocalBounds().toFloat(), b.parent ? col::raised : col::well, b.isRack ? col::amberDim : (b.parent ? col::amberDim : col::lineHi));
        const bool inst = b.id >= kFirstInst;
        if (! inst) { g.setColour (b.isSource ? col::amber : col::red); g.fillRect (10, 11, 8, 8); }
        g.setColour (b.on ? col::text : col::faint); g.setFont (font (11.5f, true)); g.drawText (b.title, 26, 4, getWidth() - 60, 21, juce::Justification::centredLeft, true);
        g.setColour (b.origin == Origin::Modular ? col::redHi : (b.origin == Origin::RandomizerX ? col::amber : col::dim)); g.fillRect (8, 25, getWidth() - 16, 2);
    }
};

struct Construct final : Page
{
    juce::Viewport view; juce::Component strip;
    std::vector<std::unique_ptr<BlockBox>> boxes;
    Btn source { "SOURCE", [this] { sourceMenu(); } }, plus { "+", [this] { addMenu(); }, U8 ("Ajouter un module MODULAR, un module RANDOMIZER X ou un sous-rack") };
    Curve curve; std::array<Knob, 4> macro;
    int lastX = -1;
    std::unique_ptr<juce::FileChooser> chooser;
    explicit Construct (State& s) : Page (s), curve (s)
    {
        view.setViewedComponent (&strip, false); view.setScrollBarsShown (false, true); view.setScrollBarThickness (9);
        addAndMakeVisible (view); addAndMakeVisible (source); addAndMakeVisible (curve);
        strip.addAndMakeVisible (plus); plus.size = 24; source.menu = true; source.size = 12;
        for (int i = 0; i < 4; ++i)
        {
            auto& k = macro[(size_t) i];
            k.accent = col::amber; addAndMakeVisible (k);
            k.onStart = [this] { lab.remember ("macroval"); };
            k.onChange = [this, i] (float v) { lab.set ({ kMacroBlock, i }, v); };
        }
    }
    void sourceMenu()
    {
        auto* c = lab.current();
        if (! c) return;
        juce::PopupMenu m;
        m.addItem (1, U8 ("Voix RANDOMIZER X (celle du tirage)"), (bool) c->rx, c->source == SourceKind::Rx);
        m.addItem (2, "Oscillateurs A / B de MODULAR", true, c->source == SourceKind::Oscillators);
        m.addItem (3, "ZCR : les 200 presets de MODULAR", true, c->source == SourceKind::Zcr);
        m.addItem (4, "Wave : charger un son (WAV)...", true, c->source == SourceKind::Wave);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&source), [this] (int r)
        {
            if (r == 1) lab.setSource (SourceKind::Rx);
            if (r == 2) lab.setSource (SourceKind::Oscillators);
            if (r == 3) lab.setSource (SourceKind::Zcr);
            if (r == 4)
            {
                chooser = std::make_unique<juce::FileChooser> ("Choisir un son", juce::File::getSpecialLocation (juce::File::userMusicDirectory), "*.wav;*.aif;*.aiff;*.flac");
                chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& f) { if (f.getResult() != juce::File()) lab.loadWave (f.getResult()); });
            }
        });
    }
    void addMenu()
    {
        if (! lab.current()) return;
        juce::PopupMenu m, mod, rx, rk;
        std::map<String, juce::PopupMenu> a, b;
        const auto& all = catalog();
        for (int i = 0; i < (int) all.size(); ++i) if (all[(size_t) i].insertable) (all[(size_t) i].origin == Origin::Modular ? a : b)[all[(size_t) i].category].addItem (100 + i, all[(size_t) i].name);
        for (auto& [n, x] : a) mod.addSubMenu (n, x);
        for (auto& [n, x] : b) rx.addSubMenu (n, x);
        const auto names = rackNames();
        for (int i = 0; i < names.size(); ++i) rk.addItem (1 + i, names[i]);
        m.addSubMenu ("MODULAR", mod); m.addSubMenu ("RANDOMIZER X", rx); m.addSubMenu (U8 ("Sous-racks RX (2 ou 3 briques)"), rk);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&plus), [this] (int r) { if (r >= 100) lab.addModule (catalog()[(size_t) (r - 100)].type); else if (r > 0) lab.addRack (r - 1); });
    }
    void resized() override
    {
        source.setBounds (8, 4, 190, 24);
        view.setBounds (8, 32, 1000, getHeight() - 36);
        curve.setBounds (1022, 2, 384, getHeight() - 8);
        for (int i = 0; i < 4; ++i) macro[(size_t) i].setBounds (1422 + (i % 2) * 78, 34 + (i / 2) * 104, 70, 88);
    }
    void rebuild() override
    {
        boxes.clear();
        auto* c = lab.current();
        int x = 0;
        const int h = view.getHeight() - 10;
        for (auto& b : st.blocks)
        {
            auto box = std::make_unique<BlockBox> (st, b);
            strip.addAndMakeVisible (*box);
            box->setBounds (x, 0, box->width(), h);
            x += box->width() + (b.parent ? 8 : 16);
            boxes.push_back (std::move (box));
        }
        plus.setVisible (c != nullptr);
        plus.setBounds (x, h / 2 - 30, 40, 60);
        strip.setSize (std::max (view.getWidth(), x + 50), h);
        static const char* const names[] = { "SOURCE : RANDOMIZER X", "SOURCE : OSCILLATEURS", "SOURCE : ZCR", "SOURCE : WAVE" };
        source.setText (c ? names[(int) c->source] : "SOURCE");
        source.setVisible (c != nullptr);
        for (int i = 0; i < 4; ++i)
        {
            auto& k = macro[(size_t) i];
            k.setVisible (c != nullptr);
            if (! c) continue;
            ParamInfo p; p.name = c->macros[(size_t) i].name; k.set (p, c->macros[(size_t) i].value);
        }
        curve.rebuild();
        scrollTo();
        repaint();
    }
    void scrollTo() { if (st.firstBlock < (int) boxes.size() && ! boxes.empty()) { const int x = boxes[(size_t) st.firstBlock]->getX(); const int m = std::max (0, strip.getWidth() - view.getWidth()); if (lastX < 0 || std::abs (view.getViewPositionX() - std::min (x, m)) > boxes[(size_t) st.firstBlock]->getWidth()) view.setViewPosition (std::min (x, m), 0); lastX = view.getViewPositionX(); } }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override { view.setViewPosition (view.getViewPositionX() - (int) ((w.deltaY + w.deltaX) * 500), 0); }
    void tick() override
    {
        for (auto& b : boxes) b->tick();
        curve.tick();
        if (view.getViewPositionX() != lastX && ! boxes.empty())
        {
            // le MIDI Mix suit les modules visibles
            lastX = view.getViewPositionX();
            int f = 0;
            while (f + 1 < (int) boxes.size() && boxes[(size_t) f]->getRight() < lastX + 40) ++f;
            f = juce::jlimit (0, std::max (0, (int) boxes.size() - 3), f);
            if (f != st.firstBlock) { st.firstBlock = f; if (auto* r = findParentComponentOfClass<Root>()) for (auto* p : r->getChildren()) if (auto* part = dynamic_cast<Part*> (p); part && part->title == "MIDI MIX") part->rebuild(); }
        }
    }
    void paint (juce::Graphics& g) override
    {
        g.setColour (col::line); g.drawVerticalLine (1014, 4, (float) getHeight() - 8); g.drawVerticalLine (1412, 4, (float) getHeight() - 8);
        g.setColour (col::text); g.setFont (font (11.5f, true)); g.drawText ("MACROS (PISTE)", 1424, 2, 150, 24, juce::Justification::centredLeft);
        if (! lab.current()) { g.setColour (col::dim); g.setFont (font (14)); g.drawText (U8 ("Cette piste est vide. Va dans RECHERCHE, ou clic droit sur son nom pour ajouter une piste."), 10, 60, 990, 60, juce::Justification::centred); return; }
        g.setColour (col::dim); g.setFont (font (11));
        g.drawText (U8 ("Molette ou barre du bas pour parcourir la chaîne. Ambre = RANDOMIZER X, rouge = MODULAR."), 212, 4, 640, 24, juce::Justification::centredLeft);
    }
};

// ====================================================================== Sequence
struct Seq final : Page
{
    std::array<Knob, 7> k; std::array<Knob, 2> g2;
    Btn slide { U8 ("GLISSÉ"), [this] { edit ([] (Step& s) { s.slide = ! s.slide; }); }, U8 ("La note glisse vers la suivante sans se relancer") }, up { "OCT +", [this] { shift (12); } }, down { "OCT -", [this] { shift (-12); } }, wipe { "VIDER", [this] { if (auto* p = pat()) { lab.remember ("motif"); auto q = *p; for (auto& s : q.steps) s = {}; lab.setPattern (q); st.refresh(); } } };
    std::array<std::unique_ptr<Btn>, 8> vars;
    int low = 36, head = -1; int mode = 0, dragStep = -1;
    static constexpr int rows = 15, left = 214, right = 1290;
    explicit Seq (State& s) : Page (s)
    {
        auto make = [] (const char* n, float lo, float hi, float d, juce::StringArray c = {}, const char* u = "") { ParamInfo p; p.name = U8 (n); p.min = lo; p.max = hi; p.def = d; p.step = 1; p.choices = std::move (c); p.unit = u; return p; };
        const ParamInfo infos[7] = { make ("Vélocité", 1, 127, 100), make ("Durée", 1, 64, 1, {}, "pas"), make ("Porte", 5, 100, 100, {}, "%"), make ("Probabilité", 0, 100, 100, {}, "%"), make ("Condition", 0, (float) conditionNames().size() - 1, 0, conditionNames()), make ("Décalage", -23, 23, 0), make ("Roulement", 1, 8, 1) };
        for (size_t i = 0; i < 7; ++i)
        {
            k[i].set (infos[i], infos[i].def); addAndMakeVisible (k[i]);
            k[i].onStart = [this] { lab.remember ("motif"); };
            k[i].onChange = [this, i] (float v) { edit ([i, v] (Step& s) { int* f[] = { &s.vel, &s.len, &s.gate, &s.prob, &s.cond, &s.micro, &s.retrig }; *f[i] = (int) v; }, false); };
        }
        g2[0].set (make ("Longueur", 1, 64, 16, {}, "pas"), 16); g2[1].set (make ("Swing", 50, 80, 50, {}, "%"), 50);
        for (size_t i = 0; i < 2; ++i) { addAndMakeVisible (g2[i]); g2[i].onStart = [this] { lab.remember ("motif"); }; g2[i].onChange = [this, i] (float v) { if (auto* p = pat()) { auto q = *p; (i == 0 ? q.length : q.swing) = (int) v; lab.setPattern (q); st.refresh(); } }; }
        for (int i = 0; i < 8; ++i) { vars[(size_t) i] = std::make_unique<Btn> (letter (i), [this, i] { lab.selectVariant (i); }, U8 ("Variante ") + letter (i)); addAndMakeVisible (*vars[(size_t) i]); }
        for (auto* b : { &slide, &up, &down, &wipe }) { b->size = 11; addAndMakeVisible (b); }
        slide.onColour = col::amber;
    }
    Pattern* pat() const { auto* c = lab.current(); return c && c->driven ? &c->patterns[(size_t) lab.variant()] : nullptr; }
    void edit (std::function<void (Step&)> f, bool remember = true) { if (auto* p = pat()) { if (remember) lab.remember ("motif"); auto q = *p; f (q.steps[(size_t) std::min (st.step, q.length - 1)]); lab.setPattern (q); st.refresh(); } }
    void shift (int d) { if (auto* p = pat()) { lab.remember ("motif"); auto q = *p; for (auto& s : q.steps) s.note = juce::jlimit (0, 127, s.note + d); low = juce::jlimit (0, 112, low + d); lab.setPattern (q); st.refresh(); } }
    juce::Rectangle<int> grid() const { return { left, 6, right - left, getHeight() - 62 }; }
    juce::Rectangle<int> velo() const { return { left, getHeight() - 50, right - left, 42 }; }
    void resized() override
    {
        for (int i = 0; i < 8; ++i) vars[(size_t) i]->setBounds (10 + (i % 4) * 42, 8 + (i / 4) * 34, 38, 30);
        for (int i = 0; i < 2; ++i) g2[(size_t) i].setBounds (18 + i * 84, 84, 66, 72);
        up.setBounds (10, 166, 50, 26); down.setBounds (64, 166, 50, 26); wipe.setBounds (118, 166, 58, 26);
        for (int i = 0; i < 7; ++i) k[(size_t) i].setBounds (1304 + (i % 4) * 68, 24 + (i / 4) * 96, 64, 80);
        slide.setBounds (1510, 134, 62, 40);
    }
    void rebuild() override
    {
        auto* p = pat();
        for (auto& x : k) x.setVisible (p != nullptr);
        for (auto& x : g2) x.setVisible (p != nullptr);
        for (auto* b : { &slide, &up, &down, &wipe }) b->setVisible (p != nullptr);
        for (int i = 0; i < 8; ++i) { vars[(size_t) i]->setVisible (lab.current() != nullptr); vars[(size_t) i]->setOn (lab.variant() == i); }
        if (p)
        {
            st.step = std::min (st.step, p->length - 1);
            const auto& s = p->steps[(size_t) st.step];
            const int v[7] = { s.vel, s.len, s.gate, s.prob, s.cond, s.micro, s.retrig };
            for (size_t i = 0; i < 7; ++i) k[i].update ((float) v[i]);
            g2[0].update ((float) p->length); g2[1].update ((float) p->swing); slide.setOn (s.slide);
            // garde les notes a l'ecran
            int lo = 127, hi = 0;
            for (int i = 0; i < p->length; ++i) if (p->steps[(size_t) i].on) { lo = std::min (lo, p->steps[(size_t) i].note); hi = std::max (hi, p->steps[(size_t) i].note); }
            const auto key = std::make_pair (lab.selected, lab.variant());
            if (hi >= lo && key != seen) { low = juce::jlimit (0, 127 - rows, (lo + hi) / 2 - rows / 2); seen = key; }
        }
        repaint();
    }
    std::pair<int, int> seen { -1, -1 };
    void tick() override
    {
        int h = -1;
        if (auto* p = pat(); p && lab.core.playing && lab.core.sounding[(size_t) lab.selected] == lab.variant()) h = (int) std::floor (lab.core.pos16 * speedFactor (p->speed)) % p->length;
        if (h != head) { head = h; repaint (left, 0, right - left, getHeight()); }
    }
    int stepAt (int x) const { auto* p = pat(); return p ? juce::jlimit (0, p->length - 1, (x - left) * p->length / (right - left)) : 0; }
    int noteAt (int y) const { const auto g = grid(); return low + rows - 1 - juce::jlimit (0, rows - 1, (y - g.getY()) * rows / g.getHeight()); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        auto* p = pat();
        mode = 0;
        if (! p || e.x < left || e.x > right) return;
        const int s = stepAt (e.x);
        lab.remember ("motif" + String (juce::Time::getMillisecondCounter()));
        auto q = *p;
        auto& x = q.steps[(size_t) s];
        st.step = dragStep = s;
        if (velo().expanded (0, 5).contains (e.getPosition())) { mode = 2; mouseDrag (e); return; }
        if (! grid().contains (e.getPosition())) return;
        const int n = noteAt (e.y);
        if (x.on && (e.mods.isPopupMenu() || x.note == n)) { if (e.mods.isPopupMenu()) x.on = false; else pendingOff = true; }
        else { if (! x.on) { const int old = x.vel; x = {}; x.vel = old; } x.on = true; x.note = n; }
        mode = 1;
        lab.setPattern (q);
        st.refresh();
    }
    bool pendingOff = false;
    void mouseDrag (const juce::MouseEvent& e) override
    {
        auto* p = pat();
        if (! p || mode == 0) return;
        auto q = *p;
        if (mode == 2) { const auto v = velo(); st.step = stepAt (e.x); q.steps[(size_t) st.step].vel = juce::jlimit (1, 127, (int) (127.0f * (float) (v.getBottom() - e.y) / (float) v.getHeight())); }
        else
        {
            const int s = stepAt (e.x), n = noteAt (e.y);
            auto& x = q.steps[(size_t) dragStep];
            if (! x.on) return;
            const int len = juce::jlimit (1, q.length - dragStep, s - dragStep + 1);
            if (x.note == n && x.len == len) return;
            if (! e.mouseWasDraggedSinceMouseDown()) return;
            pendingOff = false;
            x.note = n;
            if (s >= dragStep) x.len = len;
        }
        lab.setPattern (q);
        st.refresh();
    }
    void mouseUp (const juce::MouseEvent&) override
    {
        if (pendingOff) if (auto* p = pat()) { auto q = *p; q.steps[(size_t) dragStep].on = false; lab.setPattern (q); st.refresh(); }
        pendingOff = false; mode = 0;
    }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override { low = juce::jlimit (0, 127 - rows, low + (w.deltaY > 0 ? 2 : -2)); repaint(); }
    void paint (juce::Graphics& g) override
    {
        auto* p = pat();
        if (! p) { g.setColour (col::dim); g.setFont (font (14)); g.drawFittedText (lab.current() ? U8 ("Ce son est tenu par son module d'origine : il n'a pas de notes à éditer. Une source MODULAR lui en donnera.") : U8 ("Cette piste est vide."), getLocalBounds().withTrimmedLeft (220).reduced (40), juce::Justification::centred, 2); return; }
        const auto r = grid().toFloat(), v = velo().toFloat();
        const float w = r.getWidth() / (float) p->length, h = r.getHeight() / rows;
        for (int i = 0; i < rows; ++i)
        {
            const int n = low + rows - 1 - i, k12 = n % 12;
            const bool black = k12 == 1 || k12 == 3 || k12 == 6 || k12 == 8 || k12 == 10;
            g.setColour (black ? col::well : juce::Colour (0xff19191d)); g.fillRect (r.getX(), r.getY() + (float) i * h, r.getWidth(), h - 0.6f);
            if (k12 == 0) { g.setColour (col::dim); g.setFont (font (10)); g.drawText ("Do " + String (n / 12 - 2), (int) r.getX() - 34, (int) (r.getY() + (float) i * h) - 1, 30, (int) h + 2, juce::Justification::right); }
        }
        for (int i = 0; i <= p->length; ++i) { g.setColour (i % 16 == 0 ? col::lineHi : (i % 4 == 0 ? col::line.brighter (0.1f) : col::line.withAlpha (0.6f))); g.drawVerticalLine ((int) (r.getX() + (float) i * w), r.getY(), v.getBottom()); }
        for (int i = 0; i < p->length; ++i)
        {
            const auto& s = p->steps[(size_t) i];
            const float x = r.getX() + (float) i * w;
            if (i == head) { g.setColour (col::text.withAlpha (0.10f)); g.fillRect (x, r.getY(), w, v.getBottom() - r.getY()); }
            if (i == st.step) { g.setColour (col::amber.withAlpha (0.12f)); g.fillRect (x, r.getY(), w, v.getBottom() - r.getY()); }
            if (! s.on) continue;
            const float vh = v.getHeight() * (float) s.vel / 127;
            g.setColour (col::amber.withAlpha (0.85f)); g.fillRect (x + 1.5f, v.getBottom() - vh, std::max (2.0f, w - 4), vh);
            const int row = low + rows - 1 - s.note;
            if (row < 0 || row >= rows) { g.setColour (col::redHi); g.fillRect (x + 2, row < 0 ? r.getY() : r.getBottom() - 3, w - 4, 3.0f); continue; }
            const juce::Rectangle<float> b (x + 1, r.getY() + (float) row * h + 0.5f, w * (float) std::min (s.len, p->length - i) - 2, h - 1.6f);
            g.setColour (col::redHi.withMultipliedBrightness (0.5f + (float) s.vel / 254)); g.fillRoundedRectangle (b, 2);
            if (s.slide) { g.setColour (col::amber); g.fillRect (b.withX (b.getRight() - 4).withWidth (4)); }
            if (s.cond || s.prob < 100 || s.retrig > 1) { g.setColour (col::text); g.fillEllipse (b.getX() + 3, b.getCentreY() - 1.5f, 3, 3); }
        }
        g.setColour (col::dim); g.setFont (font (11)); g.drawText (U8 ("VÉL."), (int) v.getX() - 34, (int) v.getY(), 30, 14, juce::Justification::right);
        g.setColour (col::text); g.setFont (font (11.5f, true)); g.drawText ("PAS " + String (st.step + 1), 1306, 4, 120, 18, juce::Justification::left);
        g.setColour (col::dim); g.setFont (font (11)); g.drawFittedText (U8 ("Clic : poser / retirer. Glisser : hauteur et durée."), 1306, 212, 270, 18, juce::Justification::left, 1);
    }
};

// ====================================================================== Macros
struct Macros final : Page
{
    std::array<Knob, 4> k; std::vector<std::unique_ptr<Btn>> btn;
    explicit Macros (State& s) : Page (s)
    {
        for (int i = 0; i < 4; ++i)
        {
            auto& x = k[(size_t) i];
            x.accent = col::amber; addAndMakeVisible (x);
            x.onStart = [this] { lab.remember ("macroval"); };
            x.onChange = [this, i] (float v) { lab.set ({ kMacroBlock, i }, v); };
            auto b = std::make_unique<Btn> ("EFFACER", [this, i] { lab.clearMacro (i); });
            b->size = 11; addAndMakeVisible (*b); btn.push_back (std::move (b));
            auto d = std::make_unique<Btn> ("DESSINER", [this, i] { st.lane = { kMacroBlock, i }; st.tab = 1; st.refresh(); }, "Automation de ce macro");
            d->size = 11; addAndMakeVisible (*d); btn.push_back (std::move (d));
        }
    }
    void resized() override { for (int i = 0; i < 4; ++i) { const int x = 10 + i * 394; k[(size_t) i].setBounds (x + 14, 44, 96, 110); btn[(size_t) i * 2]->setBounds (x + 14, 172, 96, 24); btn[(size_t) i * 2 + 1]->setBounds (x + 14, 202, 96, 24); } }
    void rebuild() override
    {
        auto* c = lab.current();
        for (int i = 0; i < 4; ++i) { k[(size_t) i].setVisible (c != nullptr); if (c) { ParamInfo p; p.name = c->macros[(size_t) i].name; k[(size_t) i].set (p, c->macros[(size_t) i].value); } }
        for (auto& b : btn) b->setVisible (c != nullptr);
        repaint();
    }
    void paint (juce::Graphics& g) override
    {
        auto* c = lab.current();
        if (! c) return;
        const auto blocks = blocksOf (*c);
        for (int i = 0; i < 4; ++i)
        {
            const juce::Rectangle<float> r (10.0f + (float) i * 394, 6, 384, (float) getHeight() - 14);
            frame (g, r, col::well, col::line);
            g.setColour (col::text); g.setFont (titleFont (14)); g.drawText ("MACRO " + String (i + 1), r.withTrimmedLeft (14).removeFromTop (30), juce::Justification::centredLeft);
            auto in = r.withTrimmedLeft (130).withTrimmedTop (38).toNearestInt();
            const auto& t = c->macros[(size_t) i].targets;
            g.setFont (font (12));
            if (t.empty()) { g.setColour (col::dim); g.drawFittedText (U8 ("Rien n'est relié. Dans CONSTRUCTION, clic droit sur un potard puis « Relier au macro ")+ String (i + 1) + U8 (" »."), in.removeFromTop (70).withTrimmedRight (10), juce::Justification::topLeft, 4); }
            for (size_t n = 0; n < t.size() && n < 8; ++n)
            {
                const auto* p = paramInfo (blocks, t[n].t);
                String title; for (auto& b : blocks) if (b.id == t[n].t.block) title = b.title;
                auto l = in.removeFromTop (21);
                g.setColour (col::text); g.drawText (p ? title + " / " + p->name : String ("(module absent)"), l.removeFromLeft (170), juce::Justification::left, true);
                g.setColour (col::dim); if (p) g.drawText (p->text (p->fromNorm (t[n].lo)) + " > " + p->text (p->fromNorm (t[n].hi)), l.withTrimmedRight (8), juce::Justification::right, true);
            }
        }
    }
};

// ====================================================================== Arrangement
struct Arrange final : Page
{
    std::vector<std::unique_ptr<Btn>> brush;
    Btn follow { "ARRANGEMENT", [this] { st.gridArrange = ! lab.core.arrangement; lab.setArrangement (! lab.core.arrangement); }, U8 ("Allumé : la lecture suit ce plan. Éteint : la Session commande.") }, autoB { "STRUCTURE AUTO", [this] { lab.structure(); }, "Nouvelle structure selon les recettes de RANDOMIZER X" },
        shorter { "-", [this] { lab.setLength (lab.project.length - 8); } }, longer { "+", [this] { lab.setLength (lab.project.length + 8); } };
    int head = -1; std::vector<int> rowsShown;
    explicit Arrange (State& s) : Page (s)
    {
        for (int i = 0; i < 9; ++i) { auto b = std::make_unique<Btn> (i < 8 ? letter (i) : String ("GOMME"), [this, i] { st.brush = i < 8 ? i : -1; rebuild(); }); b->size = 12; addAndMakeVisible (*b); brush.push_back (std::move (b)); }
        for (auto* b : { &follow, &autoB, &shorter, &longer }) { b->size = 12; addAndMakeVisible (b); }
    }
    void resized() override
    {
        follow.setBounds (8, 4, 120, 26); autoB.setBounds (134, 4, 130, 26);
        for (int i = 0; i < 9; ++i) brush[(size_t) i]->setBounds (360 + i * 36, 4, i < 8 ? 32 : 64, 26);
        shorter.setBounds (840, 4, 30, 26); longer.setBounds (966, 4, 30, 26);
    }
    void rebuild() override
    {
        for (int i = 0; i < 9; ++i) brush[(size_t) i]->setOn (st.brush == (i < 8 ? i : -1));
        follow.setOn (lab.core.arrangement);
        rowsShown.clear();
        for (int t = 0; t < kTracks; ++t) if (lab.project.tracks[(size_t) t].c) rowsShown.push_back (t);
        repaint();
    }
    juce::Rectangle<float> area() const { return { 110, 54, (float) getWidth() - 122, (float) getHeight() - 62 }; }
    float rowH() const { return std::min (24.0f, area().getHeight() / (float) std::max<size_t> (1, rowsShown.size())); }
    void tick() override
    {
        const int h = lab.core.arrangement && lab.core.playing ? (int) (lab.core.pos16 / 4) : -1;
        if (h != head) { head = h; repaint(); }
    }
    bool where (juce::Point<float> p, int& t, int& bar) const
    {
        const auto a = area();
        const int r = (int) ((p.y - a.getY()) / rowH());
        if (p.y < a.getY() || r < 0 || r >= (int) rowsShown.size() || p.x < a.getX() || p.x >= a.getRight()) return false;
        t = rowsShown[(size_t) r];
        bar = juce::jlimit (0, lab.project.length - 1, (int) ((p.x - a.getX()) / a.getWidth() * (float) lab.project.length));
        return true;
    }
    int unit() const { return lab.project.length >= 64 ? 4 : 2; }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto a = area();
        if (e.position.y > 32 && e.position.y < a.getY() && e.position.x > a.getX())
        {
            const int bar = (int) ((e.position.x - a.getX()) / a.getWidth() * (float) lab.project.length);
            st.gridArrange = true; lab.setArrangement (true); if (! lab.core.playing) lab.play (true);
            lab.core.seek (bar * 16.0);
            return;
        }
        int t, bar;
        if (! where (e.position, t, bar)) return;
        if (e.mods.isPopupMenu())
        {
            juce::PopupMenu m;
            m.addItem (1, U8 ("Transition : glisser depuis la variante d'avant"));
            m.addItem (2, "Retirer ce bloc");
            m.showMenuAsync ({}, [this, t, bar] (int r)
            {
                if (r == 1) lab.toggleTransition (t, bar);
                if (r == 2) if (const int k = lab.project.blockAt (t, bar); k >= 0) { lab.remember ("bloc"); const auto b = lab.project.tracks[(size_t) t].blocks[(size_t) k]; lab.paintBlock (t, b.from, b.len, -1); st.refresh(); }
            });
            return;
        }
        lab.remember ("bloc" + String (juce::Time::getMillisecondCounter()));
        mouseDrag (e);
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        int t, bar;
        if (e.mods.isPopupMenu() || ! where (e.position, t, bar)) return;
        bar = bar / unit() * unit();
        const int len = std::min (unit(), lab.project.length - bar), k = lab.project.blockAt (t, bar);
        if ((k >= 0 ? lab.project.tracks[(size_t) t].blocks[(size_t) k].slot : -1) == st.brush) return;
        lab.paintBlock (t, bar, len, st.brush);
        repaint();
    }
    void mouseUp (const juce::MouseEvent&) override { st.refresh(); }
    void paint (juce::Graphics& g) override
    {
        g.setColour (col::dim); g.setFont (font (11.5f)); g.drawText ("PINCEAU", 290, 4, 66, 26, juce::Justification::centredLeft); g.drawText ("LONGUEUR", 770, 4, 70, 26, juce::Justification::centredLeft);
        g.setColour (col::text); g.drawText (String (lab.project.length) + " mesures", 872, 4, 92, 26, juce::Justification::centred);
        g.setColour (col::dim); g.drawText (U8 ("Clic : peindre. Clic droit : transition. Règle : aller à cet endroit."), 1016, 4, 560, 26, juce::Justification::centredLeft);
        const auto a = area();
        const float w = a.getWidth() / (float) lab.project.length, h = rowH();
        for (auto& s : lab.project.sections)
        {
            const juce::Rectangle<float> r (a.getX() + (float) s.from * w, 34, (float) s.len * w - 2, 17);
            const bool loop = lab.core.loopEnd > lab.core.loopStart && lab.core.loopStart == s.from;
            g.setColour (loop ? col::red : col::raised); g.fillRect (r);
            g.setColour (col::text); g.setFont (font (11, true)); g.drawText (s.name, r.withTrimmedLeft (5), juce::Justification::centredLeft, true);
        }
        for (size_t i = 0; i < rowsShown.size(); ++i)
        {
            const int t = rowsShown[i];
            const auto& tr = lab.project.tracks[(size_t) t];
            const float y = a.getY() + (float) i * h;
            g.setColour (t == lab.selected ? col::redDim : (i % 2 ? col::well : juce::Colour (0xff16161a))); g.fillRect (4.0f, y, 102.0f, h - 1);
            g.setColour (i % 2 ? col::well : juce::Colour (0xff16161a)); g.fillRect (a.getX(), y, a.getWidth(), h - 1);
            g.setColour (col::text); g.setFont (font (std::min (12.0f, h - 1))); g.drawText (String (t + 1).paddedLeft ('0', 2) + "  " + tr.name, 10, (int) y, 94, (int) h, juce::Justification::centredLeft, true);
            for (auto& b : tr.blocks)
            {
                const juce::Rectangle<float> r (a.getX() + (float) b.from * w + 0.5f, y + 1, (float) b.len * w - 1.5f, h - 3);
                const auto c = (b.slot % 2 ? col::amber : col::redHi).withMultipliedBrightness (0.85f - 0.1f * (float) (b.slot / 2));
                if (b.transition) g.setGradientFill ({ c.withMultipliedAlpha (0.25f), r.getX(), 0, c, r.getRight(), 0, false }); else g.setColour (c);
                g.fillRoundedRectangle (r, 2);
                g.setColour (b.slot % 2 ? col::back : col::text); g.setFont (font (std::min (12.0f, h - 2), true)); g.drawText (letter (b.slot) + (b.transition ? U8 ("  ↗") : String()), r.withTrimmedLeft (5), juce::Justification::centredLeft);
            }
        }
        for (int b = 0; b <= lab.project.length; b += 8) { g.setColour (col::lineHi.withAlpha (0.55f)); g.drawVerticalLine ((int) (a.getX() + (float) b * w), a.getY(), a.getY() + h * (float) rowsShown.size()); }
        if (head >= 0) { g.setColour (col::text); g.fillRect (a.getX() + (float) (lab.core.pos16 / 16) * w, 34.0f, 1.6f, a.getY() - 34 + h * (float) rowsShown.size()); }
    }
};

struct Bottom final : Part
{
    std::array<std::unique_ptr<Page>, 5> pages;
    std::array<std::unique_ptr<Btn>, 5> tabs;
    explicit Bottom (State& s) : Part (s)
    {
        header = 38;
        pages[0] = std::make_unique<Search> (s); pages[1] = std::make_unique<Construct> (s); pages[2] = std::make_unique<Seq> (s); pages[3] = std::make_unique<Macros> (s); pages[4] = std::make_unique<Arrange> (s);
        const char* const n[] = { "RECHERCHE", "CONSTRUCTION", "SÉQUENCE", "MACROS", "ARRANGEMENT" };
        for (int i = 0; i < 5; ++i) { tabs[(size_t) i] = std::make_unique<Btn> (U8 (n[i]), [this, i] { st.tab = i; st.refresh(); }); tabs[(size_t) i]->size = 12.5f; addAndMakeVisible (*tabs[(size_t) i]); addChildComponent (*pages[(size_t) i]); }
    }
    void resized() override { for (int i = 0; i < 5; ++i) { tabs[(size_t) i]->setBounds (330 + i * 146, 6, 142, 27); pages[(size_t) i]->setBounds (0, 40, getWidth(), getHeight() - 42); } }
    void rebuild() override
    {
        title = U8 ("ÉDITEUR PISTE : ") + String (lab.selected + 1).paddedLeft ('0', 2);
        subtitle = {};
        for (int i = 0; i < 5; ++i) { tabs[(size_t) i]->setOn (st.tab == i); pages[(size_t) i]->setVisible (st.tab == i); }
        pages[(size_t) st.tab]->rebuild();
        repaint (0, 0, getWidth(), 40);
    }
    void tick() override { pages[(size_t) st.tab]->tick(); }
    void paint (juce::Graphics& g) override
    {
        Panel::paint (g);
        if (lab.current()) { g.setColour (col::redHi); g.setFont (titleFont (17)); g.drawText (lab.track().name, 206, 0, 120, header, juce::Justification::centredLeft); }
        g.setColour (col::line); g.drawHorizontalLine (39, 1, (float) getWidth() - 1);
    }
};
std::unique_ptr<Part> makeBottom (State& s) { return std::make_unique<Bottom> (s); }
} // namespace proteon::ui
