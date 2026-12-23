#include "Editor.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>

namespace proteon::ui
{
void State::bind (Knob& k, const BlockView& b, int param)
{
    const Target t { b.id, param };
    const auto info = b.params[(size_t) param];
    k.set (info, lab.get (t));
    k.automated = false;
    if (auto* c = lab.current()) for (auto& l : c->lanes) k.automated |= l.target == t;
    sync (k, t);
    k.onStart = [this, t] { touched = t; lab.remember ((held.empty() ? "reglage" : "lock") + String (t.block) + ":" + String (t.param)); };
    k.onChange = [this, t, rebuild = info.rebuild, can = lockable (info, t)] (float v)
    {
        touched = t;
        if (held.empty()) { lab.set (t, v, rebuild); return; }
        if (! can) { lab.say (U8 ("Ce réglage ne peut pas changer pas par pas.")); return; }
        lockParam = t; side = 1;
        lab.lockSteps (held, t, v);
    };
    if (t.block == kOutBlock) { k.extendMenu = nullptr; return; }
    k.extendMenu = [this] (juce::PopupMenu& m)
    {
        m.addSeparator();
        if (auto* c = lab.current()) for (int i = 0; i < 4; ++i) m.addItem (101 + i, "Relier au macro " + String (i + 1) + "  (" + c->macros[(size_t) i].name + ")");
        m.addSeparator();
        m.addItem (110, "Dessiner son automation");
        m.addItem (111, "Effacer son automation");
        m.addSeparator();
        m.addItem (112, U8 ("Montrer dans la ligne LOCK"));
        m.addItem (113, "Le LFO de piste bouge ce potard");
    };
    k.onMenu = [this, t] (int r)
    {
        if (r >= 101 && r <= 104) lab.assignMacro (r - 101, t);
        if (r == 110) { lane = t; tab = 1; juce::MessageManager::callAsync ([this] { refresh(); }); }
        if (r == 111) { lab.remember ("courbe"); lab.setLane (t, {}); }
        if (r == 112) { lockParam = t; tab = 2; juce::MessageManager::callAsync ([this] { refresh(); }); }
        if (r == 113 && lab.current())
        {
            lab.remember ("lfo");
            auto p = lab.current()->patterns[(size_t) lab.variant()];
            p.lfo.dest = t; if (p.lfo.depth == 0) p.lfo.depth = 30;
            lab.setPattern (p);
            tab = 2; side = 2;
            juce::MessageManager::callAsync ([this] { refresh(); });
        }
    };
}
void State::sync (Knob& k, Target t)
{
    float v = lab.get (t);
    bool locked = false;
    if (! held.empty() && lab.current())
    {
        const auto& s = lab.current()->patterns[(size_t) lab.variant()].steps[(size_t) *held.begin()];
        if (const int i = s.findLock (t); i >= 0) { v = k.info.fromNorm (s.lock[(size_t) i].v); locked = true; }
    }
    if (locked != k.locked) { k.locked = locked; k.repaint(); }
    k.update (v);
}
void State::hold (int step)
{
    if (held.count (step)) held.erase (step); else held.insert (step);
    heldFor = { lab.selected, lab.variant() };
    if (! held.empty()) { this->step = step; lab.say (U8 ("Pas tenu : tourne n'importe quel potard, il ne changera que sur ce pas. Échap pour relâcher.")); }
}
void targetMenu (State& st, juce::Component* at, Target now, bool none, std::function<void (Target)> done)
{
    auto* c = st.lab.current();
    if (! c) return;
    std::vector<Target> all;
    juce::PopupMenu m;
    if (none) m.addItem (1, "Aucun", true, now.block < 0);
    // d'abord ce qui est deja verrouille dans ce motif
    const auto blocks = blocksOf (*c);
    const auto& p = c->patterns[(size_t) st.lab.variant()];
    std::vector<Target> used;
    for (auto& s : p.steps) for (int k = 0; k < s.locks; ++k) if (std::find (used.begin(), used.end(), s.lock[(size_t) k].t) == used.end()) used.push_back (s.lock[(size_t) k].t);
    auto item = [&] (juce::PopupMenu& to, Target t, const String& name) { all.push_back (t); to.addItem (99 + (int) all.size(), name, true, t == now); };
    for (auto t : used) if (const auto* i = paramInfo (blocks, t)) { String title = t.block == kMacroBlock ? String ("Macro ") + String (t.param + 1) : String(); for (auto& b : blocks) if (b.id == t.block) title = b.title + " : " + i->name; item (m, t, title); }
    if (! used.empty()) m.addSeparator();
    for (auto& b : blocks)
    {
        juce::PopupMenu sub;
        int n = 0;
        for (int i = 0; i < (int) b.params.size(); ++i) if (! b.params[(size_t) i].hidden && lockable (b.params[(size_t) i], { b.id, i })) { item (sub, { b.id, i }, b.params[(size_t) i].name); if (++n % 30 == 0) sub.addColumnBreak(); }
        if (n) m.addSubMenu ((b.parent ? U8 ("   ") : String()) + b.title, sub);
    }
    juce::PopupMenu macros;
    for (int i = 0; i < 4; ++i) item (macros, { kMacroBlock, i }, String (i + 1) + "  " + c->macros[(size_t) i].name);
    m.addSubMenu ("MACROS", macros);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (at), [all, done] (int r) { if (r == 1) done ({}); else if (r >= 100) done (all[(size_t) r - 100]); });
}

// ====================================================================== bandeau
struct Top final : Part
{
    Btn stop, play, metro, open, save, undo, redo, setup, info, limit;
    Knob master;
    juce::Label bpm;
    float mp[2] {}; int cpuShown = -1;
    explicit Top (State& s) : Part (s)
    {
        auto icon = [] (Btn& b, const char* svg) { b.icon = juce::Drawable::parseSVGPath (svg); };
        icon (stop, "M0 0h10v10h-10z");
        icon (play, "M0 0L10 6L0 12z");
        icon (metro, "M3 0h4l3 12h-10zM4.2 2L2.4 10h5.2L7.2 7L5 9L4.4 8.3L6.8 6L5.8 2z");
        icon (open, "M0 1h4l1 1.5h6v7.5h-11zM1.2 4v4.8h8.6v-4.8z");
        icon (save, "M0 0h9l2 2v9h-11zM2 1.2v3h5.5v-3zM2 6.2v3.6h7v-3.6z");
        icon (undo, "M4 0v2.5h3a4 4 0 0 1 0 8h-4v-1.6h4a2.4 2.4 0 0 0 0-4.8h-3v2.6l-4-3.4z");
        icon (redo, "M7 0v2.5h-3a4 4 0 0 0 0 8h4v-1.6h-4a2.4 2.4 0 0 1 0-4.8h3v2.6l4-3.4z");
        stop.onClick = [this] { lab.play (false); };
        play.onClick = [this] { lab.play (! lab.core.playing); };
        metro.onClick = [this] { lab.core.metronome = ! lab.core.metronome; };
        open.onClick = [this] { fileMenu (st, &open); };
        save.onClick = [this]
        {
            if (lab.file != juce::File()) { if (const auto r = lab.save (lab.file); r.failed()) lab.say (r.getErrorMessage()); }
            else fileMenu (st, &save);
        };
        undo.onClick = [this] { lab.undo(); };
        redo.onClick = [this] { lab.redo(); };
        icon (setup, "M4.2 0h1.6l.3 1.4l1.1.5l1.2-.8l1.2 1.2l-.8 1.2l.5 1.1l1.4.3v1.6l-1.4.3l-.5 1.1l.8 1.2l-1.2 1.2l-1.2-.8l-1.1.5l-.3 1.4h-1.6l-.3-1.4l-1.1-.5l-1.2.8l-1.2-1.2l.8-1.2l-.5-1.1l-1.4-.3v-1.6l1.4-.3l.5-1.1l-.8-1.2l1.2-1.2l1.2.8l1.1-.5zM5 3.6a1.6 1.6 0 1 0 .01 0z");
        setup.icon.setUsingNonZeroWinding (false);
        setup.onClick = [] { if (auto* h = juce::StandalonePluginHolder::getInstance()) h->showAudioSettingsDialog(); };
        setup.setTooltip ("Carte son et claviers MIDI");
        info.text = "?";
        info.onClick = [this]
        {
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::NoIcon, "PROTEON " PROTEON_VERSION,
                U8 ("Laboratoire génératif modulaire - ANKS Labs. Version expérimentale.\n\n"
                    "1. RECHERCHE : choisis un style, puis TIRER UN MORCEAU.\n"
                    "2. Les cases passent au rouge quand un son est calculé.\n"
                    "3. Clique une piste pour ouvrir sa construction en bas.\n"
                    "4. Clic droit sur un potard : macro, automation, valeur précise.\n"
                    "5. Double-clic : valeur de départ. Maj : réglage fin.\n"
                    "6. Clic droit sur le nom d'une piste : verrouiller, refaire, copier.\n"
                    "7. SÉQUENCE : VARIER fabrique les autres variantes. Clic droit sur un pas, puis un potard : lock.\n\n"
                    "Espace : lecture. F tenu : FILL. Échap : relâcher les pas. Ctrl+Z / Ctrl+Y : annuler, refaire.\n\n"
                    "Construit avec MODULAR 1.16.8, RANDOMIZER X 0.2.1 et les règles de KINETAKT 0.10.0 (GPL-3 / AGPL-3), Surge XT, Plaits, Airwindows, JUCE."));
        };
        limit.text = "LIM"; limit.onColour = col::amber;
        limit.onClick = [this] { lab.project.limiter = ! lab.project.limiter; lab.syncMix(); limit.setOn (lab.project.limiter); };
        stop.setTooltip ("Stop"); play.setTooltip ("Lecture (barre d'espace)"); metro.setTooltip (U8 ("Métronome")); open.setTooltip ("Fichier : nouveau, ouvrir, exporter"); save.setTooltip ("Enregistrer");
        undo.setTooltip ("Annuler (Ctrl+Z)"); redo.setTooltip (U8 ("Refaire (Ctrl+Y)")); info.setTooltip ("Mode d'emploi"); limit.setTooltip (U8 ("Limiteur général, plafond -1 dB"));
        for (auto* b : { &stop, &play, &metro, &open, &save, &undo, &redo, &setup, &info, &limit }) addAndMakeVisible (b);
        ParamInfo p; p.name = "MASTER"; p.min = -60; p.max = 6; p.def = 0; p.skew = 2.5f; p.unit = "dB";
        master.compact = true;
        master.set (p, 0);
        master.onChange = [this] (float v) { lab.setMaster (v); };
        addAndMakeVisible (master);
        bpm.setEditable (true);
        bpm.setFont (font (17, true));
        bpm.setJustificationType (juce::Justification::centred);
        bpm.setColour (juce::Label::textColourId, col::text);
        bpm.setColour (juce::Label::backgroundColourId, col::well);
        bpm.setColour (juce::Label::outlineColourId, col::line);
        bpm.onTextChange = [this] { const double b = bpm.getText().replaceCharacter (',', '.').getDoubleValue(); if (b >= 40 && b <= 250) { lab.remember ("tempo"); lab.setBpm (b); } rebuild(); };
        bpm.setTooltip (U8 ("Tempo : double-clic pour le taper, molette pour le régler. Les sons sont recalculés au nouveau tempo."));
        addAndMakeVisible (bpm);
        bpm.addMouseListener (this, false);
        header = 0;
    }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        if (e.eventComponent == &bpm) { lab.remember ("tempo"); lab.setBpm (std::round (lab.project.bpm + (w.deltaY > 0 ? 1 : -1))); }
    }
    void resized() override
    {
        stop.setBounds (650, 9, 50, 34); play.setBounds (706, 9, 56, 34);
        bpm.setBounds (820, 9, 74, 34); metro.setBounds (904, 9, 40, 34);
        master.setBounds (1010, 3, 52, 46); limit.setBounds (1180, 13, 42, 26);
        open.setBounds (1276, 9, 42, 34); save.setBounds (1322, 9, 42, 34); undo.setBounds (1375, 9, 42, 34); redo.setBounds (1421, 9, 42, 34); setup.setBounds (1474, 9, 42, 34); info.setBounds (1520, 9, 34, 34);
    }
    void rebuild() override
    {
        play.setOn (lab.core.playing); bpm.setText (String (lab.project.bpm, lab.project.bpm == std::round (lab.project.bpm) ? 0 : 1), juce::dontSendNotification);
        undo.setEnabled (lab.canUndo()); redo.setEnabled (lab.canRedo()); undo.repaint(); redo.repaint();
        limit.setOn (lab.project.limiter); master.update (lab.project.masterDb);
    }
    void tick() override
    {
        metro.setOn (lab.core.metronome);
        const float a = lab.core.masterPeak[0], b = lab.core.masterPeak[1];
        const int c = juce::roundToInt (lab.core.cpu * 100);
        if (std::abs (a - mp[0]) > 0.004f || std::abs (b - mp[1]) > 0.004f || c != cpuShown) { mp[0] = a; mp[1] = b; cpuShown = c; repaint (1064, 0, 200, 52); }
    }
    void paint (juce::Graphics& g) override
    {
        g.fillAll (col::panel);
        g.setColour (col::line); g.drawHorizontalLine (getHeight() - 1, 0, (float) getWidth());
        juce::Path logo;
        logo.startNewSubPath (18, 40); logo.lineTo (35, 12); logo.lineTo (52, 40); logo.lineTo (44, 40); logo.lineTo (35, 25); logo.lineTo (26, 40); logo.closeSubPath();
        g.setColour (col::redHi); g.fillPath (logo);
        g.setColour (col::text); g.setFont (font (13, true)); g.drawText ("ANKS", 60, 10, 60, 16, juce::Justification::left); g.drawText ("LABS", 60, 25, 60, 16, juce::Justification::left);
        g.setColour (col::red); g.fillRect (116, 13, 2, 26);
        g.setColour (col::text); g.setFont (titleFont (27)); g.drawText ("PROTEON", 134, 0, 160, 52, juce::Justification::centredLeft);
        g.setColour (col::dim); g.setFont (font (11)); g.drawText ("LABORATOIRE", 292, 12, 200, 14, juce::Justification::left); g.drawText (U8 ("GÉNÉRATIF MODULAIRE"), 292, 26, 200, 14, juce::Justification::left);
        g.drawText ("BPM", 782, 0, 34, 52, juce::Justification::centredLeft);
        for (int i = 0; i < 2; ++i)
        {
            const float db = juce::Decibels::gainToDecibels (mp[i], -60.0f), n = juce::jlimit (0.0f, 1.0f, (db + 48) / 48);
            const juce::Rectangle<float> r (1068, 17.0f + (float) i * 10, 104, 7);
            g.setColour (col::well); g.fillRect (r);
            g.setColour (db > -1.2f ? col::redHi : col::amber); g.fillRect (r.withWidth (104 * n));
        }
        g.setColour (cpuShown > 70 ? col::redHi : col::dim); g.setFont (font (10)); g.drawText ("CPU " + String (std::max (0, cpuShown)) + " %", 1226, 0, 46, 52, juce::Justification::centredLeft);
        g.setColour (col::dim); g.drawText ("v" PROTEON_VERSION, 1560, 0, 40, 52, juce::Justification::centredLeft);
    }
};

// ====================================================================== MIDI Mix : 3 modules x 8 commandes
struct MidiMix final : Part
{
    std::array<Knob, 24> k;
    std::array<const BlockView*, 3> shown {};
    explicit MidiMix (State& s) : Part (s)
    {
        title = "MIDI MIX"; subtitle = U8 ("MODULES DE LA PISTE CHOISIE");
        for (auto& x : k) addChildComponent (x);
    }
    void resized() override
    {
        for (int i = 0; i < 24; ++i) k[(size_t) i].setBounds (8 + (i % 8) * 47, 64 + (i / 8) * 90, 46, 56);
    }
    void rebuild() override
    {
        for (int row = 0; row < 3; ++row)
        {
            const size_t bi = (size_t) (st.firstBlock + row);
            shown[(size_t) row] = bi < st.blocks.size() ? &st.blocks[bi] : nullptr;
            for (int i = 0; i < 8; ++i)
            {
                auto& x = k[(size_t) (row * 8 + i)];
                const auto* b = shown[(size_t) row];
                const bool ok = b && i < (int) b->face.size();
                x.setVisible (ok);
                if (ok) { st.bind (x, *b, b->face[(size_t) i]); x.compact = true; }
            }
        }
        repaint();
    }
    void tick() override
    {
        for (int row = 0; row < 3; ++row) if (const auto* b = shown[(size_t) row]) for (int i = 0; i < 8 && i < (int) b->face.size(); ++i) st.sync (k[(size_t) (row * 8 + i)], { b->id, b->face[(size_t) i] });
    }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
    {
        const int n = juce::jlimit (0, std::max (0, (int) st.blocks.size() - 3), st.firstBlock + (w.deltaY > 0 ? -1 : 1));
        if (n != st.firstBlock) { st.firstBlock = n; st.refresh(); }
    }
    void paint (juce::Graphics& g) override
    {
        Panel::paint (g);
        for (int row = 0; row < 3; ++row)
        {
            const juce::Rectangle<float> r (6, 38.0f + (float) row * 90, (float) getWidth() - 12, 87);
            frame (g, r, col::well, col::line);
            const auto* b = shown[(size_t) row];
            g.setColour (b ? (b->on ? col::red : col::faint) : col::line); g.fillRect (r.getX() + 8, r.getY() + 9, 7.0f, 7.0f);
            g.setColour (b ? col::text : col::faint); g.setFont (font (11.5f, true));
            g.drawText (String ("MODULE ") + String::charToString ((juce::juce_wchar) ('A' + row)) + (b ? U8 ("  ·  ") + b->title : String()), r.withTrimmedLeft (22).removeFromTop (25), juce::Justification::centredLeft);
        }
    }
};

// ====================================================================== C9 : montage et navigation
struct C9 final : Part
{
    int first = 0, playing = -1;
    explicit C9 (State& s) : Part (s) { title = "C9"; subtitle = "MONTAGE / NAVIGATION"; }
    juce::Rectangle<int> row (int i) const { return { 8, 40 + i * 21, 250, 20 }; }
    void rebuild() override { first = juce::jlimit (0, std::max (0, (int) lab.project.sections.size() - 6), first); repaint(); }
    void tick() override
    {
        int p = -1;
        if (lab.core.arrangement && lab.core.playing) for (int i = 0; i < (int) lab.project.sections.size(); ++i) { const auto& s = lab.project.sections[(size_t) i]; const int bar = (int) (lab.core.pos16 / 16); if (bar >= s.from && bar < s.from + s.len) p = i; }
        if (p != playing) { playing = p; repaint(); }
    }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override { first += w.deltaY > 0 ? -1 : 1; rebuild(); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto& s = lab.project.sections;
        for (int i = 0; i < 6; ++i)
            if (row (i).contains (e.getPosition()) && first + i < (int) s.size())
            {
                const auto& x = s[(size_t) (first + i)];
                const bool looped = lab.core.loopEnd > lab.core.loopStart && lab.core.loopStart == x.from && lab.core.loopEnd == x.from + x.len;
                if (e.mods.isPopupMenu() || looped) { lab.core.loopStart = 0; lab.core.loopEnd = 0; }
                else { lab.core.loopStart = x.from; lab.core.loopEnd = x.from + x.len; }
                if (! looped)
                {
                    lab.setArrangement (true);
                    lab.play (true);
                }
                lab.say (looped ? U8 ("Boucle retirée : tout le morceau défile.") : U8 ("Boucle sur ") + x.name + U8 (" : reclique pour la retirer."));
                repaint();
            }
    }
    void paint (juce::Graphics& g) override
    {
        Panel::paint (g);
        const auto& s = lab.project.sections;
        g.setFont (font (12));
        if (s.empty()) { g.setColour (col::dim); g.drawFittedText (U8 ("Les sections du morceau apparaîtront ici après un tirage."), 14, 46, 240, 40, juce::Justification::topLeft, 2); }
        for (int i = 0; i < 6 && first + i < (int) s.size(); ++i)
        {
            const auto& x = s[(size_t) (first + i)];
            const auto r = row (i).toFloat();
            const bool loop = lab.core.loopEnd > lab.core.loopStart && lab.core.loopStart == x.from;
            if (loop || first + i == playing) { g.setColour (loop ? col::red : col::redDim); g.fillRoundedRectangle (r, 2); }
            g.setColour (col::text);
            juce::Path p; p.addTriangle (r.getX() + 8, r.getY() + 6, r.getX() + 8, r.getY() + 14, r.getX() + 15, r.getY() + 10); g.fillPath (p);
            g.drawText ("C9-" + String (first + i + 1).paddedLeft ('0', 2), r.withTrimmedLeft (24), juce::Justification::centredLeft);
            g.drawText (x.name, r.withTrimmedLeft (84), juce::Justification::centredLeft);
            g.setColour (col::dim); g.drawText (String (x.len) + " mes.", r.withTrimmedRight (8), juce::Justification::centredRight);
        }
        int n = 0; for (auto& t : lab.project.tracks) n += t.c != nullptr;
        g.setColour (col::line); g.drawVerticalLine (268, 44, (float) getHeight() - 10);
        g.setColour (col::dim); g.setFont (font (11.5f));
        g.drawText (String (n) + " pistes", 280, 46, 110, 18, juce::Justification::left);
        g.drawText (String (lab.project.length) + " mesures", 280, 66, 110, 18, juce::Justification::left);
        g.drawText (String (lab.project.bpm, 0) + " BPM  4/4", 280, 86, 110, 18, juce::Justification::left);
        g.setColour (col::text);
        g.drawText (lab.project.name, 280, 112, 112, 18, juce::Justification::left);
    }
};

// ====================================================================== Session
struct Strip final : juce::Component
{
    State& st; Lab& lab; int slot;
    Knob pan, a, b;
    Btn solo { "S", [this] { edit ([] (Track& t) { t.solo = ! t.solo; }); }, "Solo" }, mute { "M", [this] { edit ([] (Track& t) { t.mute = ! t.mute; }); }, "Muet" };
    std::array<Lab::Cell, 4> cells {};
    std::array<int, 2> run { -1, -1 };
    std::array<float, 2> peak {};
    std::map<juce::uint64, std::vector<float>> thumbs;
    bool dragFader = false;
    Strip (State& s, int i) : st (s), lab (s.lab), slot (i)
    {
        auto make = [] (const char* n, float lo, float hi) { ParamInfo p; p.name = n; p.min = lo; p.max = hi; return p; };
        pan.set (make ("PAN", -1, 1), 0); a.set (make ("ENV. A", 0, 1), 0); b.set (make ("ENV. B", 0, 1), 0);
        pan.onChange = [this] (float v) { edit ([v] (Track& t) { t.pan = v; }); };
        a.onChange = [this] (float v) { edit ([v] (Track& t) { t.sendA = v; }); };
        b.onChange = [this] (float v) { edit ([v] (Track& t) { t.sendB = v; }); };
        for (auto* k : { &pan, &a, &b }) { k->compact = true; k->onStart = [this] { lab.remember ("mix"); }; addAndMakeVisible (k); }
        a.accent = b.accent = col::amber;
        a.setTooltip (U8 ("Envoi vers la réverbe")); b.setTooltip ("Envoi vers le delay");
        solo.size = mute.size = 11; solo.onColour = col::amber;
        addAndMakeVisible (solo); addAndMakeVisible (mute);
    }
    int track() const { return st.bank + slot; }
    Track& data() const { return lab.project.tracks[(size_t) track()]; }
    void edit (std::function<void (Track&)> f) { lab.setMix (track(), std::move (f)); rebuild(); }
    juce::Rectangle<int> cellRect (int i) const { return { 3, 44 + i * 41, getWidth() - 6, 38 }; }
    juce::Rectangle<int> faderRect() const { return { 50, 296, 26, getHeight() - 296 - 30 }; }
    void resized() override
    {
        const int w = getWidth();
        pan.setBounds (3, 211, 32, 42); a.setBounds (w / 2 - 16, 211, 32, 42); b.setBounds (w - 35, 211, 32, 42);
        solo.setBounds (w / 2 - 28, 262, 26, 22); mute.setBounds (w / 2 + 2, 262, 26, 22);
    }
    void rebuild()
    {
        const auto& t = data();
        const bool on = t.c != nullptr;
        pan.update (t.pan); a.update (t.sendA); b.update (t.sendB); solo.setOn (t.solo); mute.setOn (t.mute);
        for (auto* k : { &pan, &a, &b }) k->setVisible (on);
        solo.setVisible (on); mute.setVisible (on);
        tick (true);
        if (thumbs.size() > 24) thumbs.clear();
        repaint();
    }
    void tick (bool force = false)
    {
        const int t = track();
        bool redraw = false;
        for (int i = 0; i < 4; ++i) { const auto c = lab.cell (t, st.cells + i); if (c != cells[(size_t) i]) { cells[(size_t) i] = c; redraw = true; } }
        const std::array<int, 2> r { lab.core.sounding[(size_t) t].load(), lab.core.arrangement ? lab.core.sounding[(size_t) t].load() : lab.core.wanted[(size_t) t].load() };
        if (r != run) { run = r; redraw = true; }
        if (redraw && ! force) repaint (0, 40, getWidth(), 170);
        const float pl = lab.core.peaks[(size_t) t * 2], pr = lab.core.peaks[(size_t) t * 2 + 1];
        if (std::abs (pl - peak[0]) > 0.003f || std::abs (pr - peak[1]) > 0.003f) { peak = { pl, pr }; repaint (8, 290, 36, getHeight() - 316); }
    }
    static float toY (float db) { return db <= -60 ? 1.0f : (db > 6 ? 0.0f : (6 - db) / (db > -24 ? 48.0f : 48.0f + (-24 - db) * 0.35f)); }
    float faderPos (float db) const { const float n = juce::jlimit (0.0f, 1.0f, std::pow ((juce::jlimit (-60.0f, 6.0f, db) + 60) / 66.0f, 2.2f)); return 1 - n; }
    float dbAt (float y) const { return std::pow (juce::jlimit (0.0f, 1.0f, 1 - y), 1 / 2.2f) * 66 - 60; }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto p = e.getPosition();
        const bool has = data().c != nullptr;
        if (p.y < 42 || p.y > getHeight() - 28)
        {
            if (e.mods.isPopupMenu()) { menu(); return; }
            lab.select (track());
            return;
        }
        for (int i = 0; i < 4; ++i)
            if (cellRect (i).contains (p))
            {
                if (! has) { lab.select (track()); return; }
                if (e.mods.isPopupMenu()) { cellMenu (st.cells + i); return; }
                lab.select (track());
                lab.launch (track(), st.cells + i);
                return;
            }
        if (has && faderRect().expanded (10, 8).contains (p)) { lab.remember ("mix"); dragFader = true; mouseDrag (e); }
        else lab.select (track());
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! dragFader) return;
        const auto f = faderRect();
        const float db = dbAt ((float) (e.y - f.getY()) / (float) f.getHeight());
        edit ([db] (Track& t) { t.gainDb = std::abs (db) < 0.6f ? 0 : db; });
    }
    void mouseUp (const juce::MouseEvent&) override { dragFader = false; }
    void mouseDoubleClick (const juce::MouseEvent& e) override { if (faderRect().expanded (10, 8).contains (e.getPosition())) edit ([] (Track& t) { t.gainDb = 0; }); }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        if (e.y > 40 && e.y < 210) { const int n = w.deltaY > 0 ? 0 : 4; if (n != st.cells) { st.cells = n; st.refresh(); } }
        else if (e.y > 290 && data().c) edit ([&] (Track& t) { t.gainDb = juce::jlimit (-60.0f, 6.0f, t.gainDb + (w.deltaY > 0 ? 0.5f : -0.5f)); });
    }
    void cellMenu (int v)
    {
        juce::PopupMenu m, copy;
        for (int i = 0; i < kVariants; ++i) copy.addItem (10 + i, "Variante " + letter (i), i != v);
        m.addSectionHeader (data().name + "  " + letter (v));
        m.addSubMenu ("Copier vers", copy);
        m.showMenuAsync ({}, [this, v] (int r) { if (r >= 10) { lab.select (track()); lab.copyVariant (v, r - 10); } });
    }
    void menu()
    {
        juce::PopupMenu m, add, copy;
        const bool has = data().c != nullptr;
        for (int i = 0; i < roles().size(); ++i) add.addItem (100 + i, roleName (roles()[i]));
        add.addSeparator();
        add.addItem (199, "Construction manuelle (oscillateurs MODULAR)");
        for (int i = 0; i < kTracks; ++i) if (i != track()) copy.addItem (200 + i, String (i + 1).paddedLeft ('0', 2) + "  " + (lab.project.tracks[(size_t) i].c ? lab.project.tracks[(size_t) i].name : String ("(vide)")));
        m.addSectionHeader (String (track() + 1).paddedLeft ('0', 2) + "  " + (has ? data().name : String ("(vide)")));
        m.addItem (1, U8 ("Verrouiller : TIRER n'y touche plus"), has, data().locked);
        m.addItem (2, "Refaire cette piste", has && data().part >= 0);
        m.addItem (3, "Renommer", has);
        m.addSubMenu ("Copier cette construction vers", copy, has);
        m.addItem (4, "Retirer la piste", has);
        m.addSeparator();
        m.addSubMenu ("Ajouter une piste", add);
        m.showMenuAsync ({}, [this] (int r)
        {
            if (r == 0) return;
            if (r == 1) { data().locked = ! data().locked; st.refresh(); }
            if (r == 2) { lab.select (track()); lab.redrawSelected(); }
            if (r == 4) lab.removeTrack (track());
            if (r >= 100 && r < 199) lab.addTrack (roles()[r - 100]);
            if (r == 199) lab.addManual();
            if (r >= 200) { lab.select (track()); lab.copySoundTo (r - 200); }
            if (r == 3)
            {
                auto* w = new juce::AlertWindow ("Nom de la piste", {}, juce::MessageBoxIconType::NoIcon);
                w->addTextEditor ("n", data().name);
                w->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
                w->addButton ("Annuler", 0, juce::KeyPress (juce::KeyPress::escapeKey));
                w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w, t = track()] (int ok) { if (ok == 1) { lab.project.tracks[(size_t) t].name = w->getTextEditorContents ("n").substring (0, 14); st.refresh(); } }), true);
            }
        });
    }
    void drawWave (juce::Graphics& g, juce::Rectangle<float> r, const AssetPtr& a)
    {
        auto& v = thumbs[a->key];
        if (v.empty())
        {
            const int n = 40, f = a->audio.getNumSamples();
            float top = 1e-5f;
            for (int i = 0; i < n; ++i) { v.push_back (a->audio.getMagnitude ((int) ((juce::int64) f * i / n), std::max (1, f / n))); top = std::max (top, v.back()); }
            for (auto& x : v) x /= top;
        }
        const float w = r.getWidth() / (float) v.size();
        for (size_t i = 0; i < v.size(); ++i) { const float h = std::max (1.5f, v[i] * r.getHeight()); g.fillRect (r.getX() + (float) i * w, r.getCentreY() - h / 2, std::max (1.0f, w - 0.7f), h); }
    }
    void drawNotes (juce::Graphics& g, juce::Rectangle<float> r, const Pattern& p)
    {
        int lo = 127, hi = 0;
        for (int i = 0; i < p.length; ++i) if (p.steps[(size_t) i].on) { lo = std::min (lo, p.steps[(size_t) i].note); hi = std::max (hi, p.steps[(size_t) i].note); }
        const float w = r.getWidth() / (float) p.length;
        for (int i = 0; i < p.length; ++i)
        {
            const auto& s = p.steps[(size_t) i];
            if (! s.on) continue;
            const float y = hi == lo ? 0.5f : 1 - (float) (s.note - lo) / (float) (hi - lo);
            g.fillRect (r.getX() + (float) i * w, r.getY() + y * (r.getHeight() - 3), std::max (1.5f, w * (float) std::min (s.len, p.length - i) - 0.8f), 3.0f);
        }
    }
    void paint (juce::Graphics& g) override
    {
        const auto& t = data();
        const bool sel = lab.selected == track();
        frame (g, getLocalBounds().toFloat(), col::well, sel ? col::red : col::line);
        if (sel) { g.setGradientFill ({ col::redDim, 0, 0, col::redDim.withAlpha (0.0f), 0, 90, false }); g.fillRect (1, 1, getWidth() - 2, 90); }
        g.setColour (t.c ? col::text : col::faint);
        g.setFont (titleFont (15)); g.drawText (String (track() + 1).paddedLeft ('0', 2), 9, 4, 40, 18, juce::Justification::left);
        g.setFont (font (11.5f, true)); g.drawText (t.c ? t.name : U8 ("—"), 9, 22, getWidth() - 14, 16, juce::Justification::left);
        if (t.locked) { g.setColour (col::amber); g.setFont (font (9.5f, true)); g.drawText ("VERROU", 30, 5, getWidth() - 36, 14, juce::Justification::right); }
        for (int i = 0; i < 4; ++i)
        {
            const int v = st.cells + i;
            const auto r = cellRect (i).toFloat();
            const auto c = cells[(size_t) i];
            const bool playing = run[0] == v, queued = ! playing && run[1] == v && lab.core.playing;
            frame (g, r, playing ? col::red.withMultipliedBrightness (0.62f) : col::raised, playing ? col::redHi : (queued ? col::amber : col::line));
            g.setColour (playing || queued ? col::text : col::dim);
            g.setFont (font (9.5f, true)); g.drawText (letter (v), r.reduced (4, 3), juce::Justification::topLeft);
            if (! t.c) continue;
            juce::Path p; p.addTriangle (r.getX() + 5, r.getY() + 19, r.getX() + 5, r.getY() + 28, r.getX() + 12, r.getY() + 23.5f);
            g.fillPath (p);
            const auto in = r.withTrimmedLeft (18).reduced (3, 7);
            const auto& a = t.assets[(size_t) v];
            g.setColour ((playing ? col::text : (c == Lab::Cell::Ready ? juce::Colour (0xffc9c6c0) : col::faint)));
            if (a && c != Lab::Cell::Waiting) drawWave (g, in, a);
            else drawNotes (g, in, t.c->patterns[(size_t) v]);
            if (c == Lab::Cell::Rendering) { g.setColour (col::amber); g.fillRect (r.getX() + 2, r.getBottom() - 3, r.getWidth() - 4, 2.0f); }
            else if (c == Lab::Cell::Stale) { g.setColour (col::amber); g.fillEllipse (r.getRight() - 9, r.getY() + 4, 5, 5); }
        }
        if (! t.c) return;
        const auto f = faderRect().toFloat();
        for (int ch = 0; ch < 2; ++ch)
        {
            const float n = juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (peak[(size_t) ch], -60.0f) + 48) / 48);
            const int segs = (int) f.getHeight() / 6;
            for (int k = 0; k < segs; ++k)
            {
                const float q = (float) k / (float) segs;
                g.setColour (q < n ? (q > 0.93f ? col::redHi : col::amber) : col::raised);
                g.fillRect (12.0f + (float) ch * 11, f.getBottom() - 5 - (float) k * 6, 9.0f, 4.0f);
            }
        }
        g.setColour (col::back); g.fillRoundedRectangle (f.getCentreX() - 2, f.getY(), 4, f.getHeight(), 2);
        g.setFont (font (9.5f));
        for (int db : { 6, 0, -6, -12, -24, -48 }) { const float y = f.getY() + faderPos ((float) db) * f.getHeight(); g.setColour (col::faint); g.drawHorizontalLine ((int) y, f.getRight() - 4, f.getRight() + 1); g.setColour (col::dim); g.drawText (String (db), (int) f.getRight() + 5, (int) y - 6, 20, 12, juce::Justification::left); }
        const auto cap = juce::Rectangle<float> (26, 13).withCentre ({ f.getCentreX(), f.getY() + faderPos (t.gainDb) * f.getHeight() });
        g.setGradientFill ({ juce::Colour (0xff6a6a70), 0, cap.getY(), juce::Colour (0xff2b2b30), 0, cap.getBottom(), false }); g.fillRoundedRectangle (cap, 2);
        g.setColour (col::redHi); g.fillRect (cap.withSizeKeepingCentre (24, 2));
        const juce::Rectangle<float> foot (3, (float) getHeight() - 25, (float) getWidth() - 6, 22);
        frame (g, foot, sel ? col::red : col::raised, sel ? col::redHi : col::line);
        g.setColour (col::text); g.setFont (font (12, true)); g.drawText (String (track() + 1).paddedLeft ('0', 2), foot, juce::Justification::centred);
    }
};

struct Session final : Part
{
    std::vector<std::unique_ptr<Strip>> strips;
    Btn b1 { "01-08", [this] { st.bank = 0; st.refresh(); } }, b2 { "09-16", [this] { st.bank = 8; st.refresh(); } }, c1 { "A-D", [this] { st.cells = 0; st.refresh(); } }, c2 { "E-H", [this] { st.cells = 4; st.refresh(); } },
        halt { U8 ("TOUT ARRÊTER"), [this] { lab.stopAll(); } };
    explicit Session (State& s) : Part (s)
    {
        title = "SESSION"; subtitle = U8 ("UN SON CALCULÉ PAR CASE");
        for (int i = 0; i < 8; ++i) { strips.push_back (std::make_unique<Strip> (s, i)); addAndMakeVisible (*strips.back()); }
        for (auto* b : { &b1, &b2, &c1, &c2, &halt }) { b->size = 11.5f; addAndMakeVisible (b); }
    }
    void resized() override
    {
        const int w = (getWidth() - 12) / 8;
        for (int i = 0; i < 8; ++i) strips[(size_t) i]->setBounds (6 + i * w, 38, w - 3, getHeight() - 44);
        halt.setBounds (getWidth() - 488, 7, 108, 23);
        c1.setBounds (getWidth() - 306, 7, 46, 23); c2.setBounds (getWidth() - 257, 7, 46, 23);
        b1.setBounds (getWidth() - 142, 7, 64, 23); b2.setBounds (getWidth() - 75, 7, 64, 23);
    }
    void rebuild() override { b1.setOn (st.bank == 0); b2.setOn (st.bank == 8); c1.setOn (st.cells == 0); c2.setOn (st.cells == 4); for (auto& s : strips) s->rebuild(); }
    void tick() override { for (auto& s : strips) s->tick(); }
    void paint (juce::Graphics& g) override
    {
        Panel::paint (g);
        g.setColour (col::dim); g.setFont (font (11));
        g.drawText ("VARIANTES", getWidth() - 366, 0, 58, 36, juce::Justification::centredLeft); g.drawText ("BANQUE", getWidth() - 194, 0, 50, 36, juce::Justification::centredLeft);
    }
};

// ====================================================================== grille 8 x 8
struct Grid final : Part
{
    Btn s1 { "SESSION", [this] { st.gridArrange = false; lab.setArrangement (false); st.refresh(); }, "Les pads lancent les variantes" }, s2 { "ARRANGEMENT", [this] { st.gridArrange = true; lab.setArrangement (true); st.refresh(); }, "Le morceau suit ses sections ; les pads peignent les blocs" };
    std::array<int, 64> shown {};
    bool blink = false; int count = 0;
    explicit Grid (State& s) : Part (s) { header = 0; for (auto* b : { &s1, &s2 }) { b->size = 12.5f; addAndMakeVisible (b); } shown.fill (-1); }
    void resized() override { const int w = (getWidth() - 20) / 2; s1.setBounds (8, 8, w, 28); s2.setBounds (12 + w, 8, w, 28); }
    juce::Rectangle<float> pad (int x, int y) const { const float w = ((float) getWidth() - 38) / 8, h = ((float) getHeight() - 66) / 8; return { 30 + (float) x * w, 58 + (float) y * h, w - 4, h - 4 }; }
    int barsPerPad() const { return std::max (1, lab.project.length / 8); }
    int stateOf (int x, int y) const
    {
        if (st.gridArrange)
        {
            const int t = st.bank + y, bar = x * barsPerPad();
            const int k = lab.project.blockAt (t, bar);
            const bool here = lab.core.playing && (int) (lab.core.pos16 / 16) / barsPerPad() == x;
            return k < 0 ? (here ? 5 : 0) : 100 + lab.project.tracks[(size_t) t].blocks[(size_t) k].slot + (here ? 100 : 0);
        }
        const int t = st.bank + x;
        const auto c = lab.cell (t, y);
        if (c == Lab::Cell::Empty) return 0;
        if (lab.core.sounding[(size_t) t] == y) return 1;
        if (lab.core.wanted[(size_t) t] == y && lab.core.playing) return blink ? 1 : 2;
        if (c == Lab::Cell::Rendering) return 2;
        return c == Lab::Cell::Ready ? 3 : (c == Lab::Cell::Stale ? 3 : 4);
    }
    void rebuild() override { s1.setOn (! st.gridArrange); s2.setOn (st.gridArrange); repaint(); }
    void tick() override
    {
        if (++count % 8 == 0) blink = ! blink;
        bool d = false;
        for (int i = 0; i < 64; ++i) { const int v = stateOf (i % 8, i / 8); if (v != shown[(size_t) i]) { shown[(size_t) i] = v; d = true; } }
        if (d) repaint();
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        for (int y = 0; y < 8; ++y)
        {
            if (! st.gridArrange && e.x < 28 && e.y > pad (0, y).getY() && e.y < pad (0, y).getBottom()) { lab.launchRow (y); return; }
            for (int x = 0; x < 8; ++x)
                if (pad (x, y).contains (e.position))
                {
                    if (! st.gridArrange) { if (lab.project.tracks[(size_t) (st.bank + x)].c) { lab.select (st.bank + x); lab.launch (st.bank + x, y); } return; }
                    const int t = st.bank + y, n = barsPerPad(), bar = x * n;
                    if (! lab.project.tracks[(size_t) t].c) return;
                    lab.remember ("bloc");
                    const int k = lab.project.blockAt (t, bar);
                    const bool same = k >= 0 && lab.project.tracks[(size_t) t].blocks[(size_t) k].slot == st.brush;
                    lab.paintBlock (t, bar, x == 7 ? lab.project.length - bar : n, same || e.mods.isPopupMenu() ? -1 : st.brush);
                    st.refresh();
                    return;
                }
        }
    }
    void paint (juce::Graphics& g) override
    {
        Panel::paint (g);
        g.setFont (font (11));
        for (int i = 0; i < 8; ++i)
        {
            g.setColour (col::dim);
            g.drawText (st.gridArrange ? String (i * barsPerPad() + 1) : String (st.bank + i + 1), pad (i, 0).withY (40).withHeight (16), juce::Justification::centred);
            g.drawText (st.gridArrange ? String (st.bank + i + 1) : letter (i), pad (0, i).withX (6).withWidth (20), juce::Justification::centred);
        }
        for (int i = 0; i < 64; ++i)
        {
            const int v = shown[(size_t) i];
            const auto r = pad (i % 8, i / 8);
            juce::Colour c = col::raised;
            if (v == 1) c = col::redHi; else if (v == 2) c = col::amber; else if (v == 3) c = col::redDim; else if (v == 4) c = juce::Colour (0xff2a2a2f); else if (v == 5) c = juce::Colour (0xff34343a);
            if (v >= 100) { const int s = v % 100; c = (s % 2 ? col::amber : col::redHi).withMultipliedBrightness (v >= 200 ? 1.0f : 0.72f - 0.05f * (float) (s / 2)); }
            g.setColour (c); g.fillRoundedRectangle (r, 3);
            g.setColour (col::back.withAlpha (0.5f)); g.drawRoundedRectangle (r.reduced (0.5f), 3, 1);
            if (v >= 100) { g.setColour ((v % 100) % 2 ? col::back : col::text); g.setFont (font (11, true)); g.drawText (letter (v % 100), r, juce::Justification::centred); }
        }
    }
};

// ====================================================================== BeatStep : 16 pas de la piste choisie
struct BeatStep final : Part
{
    std::array<Knob, 4> k;
    Btn page { "", [this] { if (auto* c = lab.current()) { const int n = (c->patterns[(size_t) lab.variant()].length + 15) / 16; st.stepPage = (st.stepPage + 1) % std::max (1, n); st.refresh(); } }, "Pages de 16 pas" };
    int head = -1; bool painting = false;
    explicit BeatStep (State& s) : Part (s)
    {
        title = "BEATSTEP";
        auto make = [] (const char* n, float lo, float hi, float d, juce::StringArray c = {}, const char* u = "") { ParamInfo p; p.name = n; p.min = lo; p.max = hi; p.def = d; p.step = 1; p.choices = std::move (c); p.unit = u; return p; };
        const ParamInfo infos[4] = { make ("VITESSE", 0, 4, 1, { "x2", "x1", "1/2", "1/4", "1/8" }), make ("SWING", 50, 80, 50, {}, "%"), make ("PORTE", 10, 100, 100, {}, "%"), make ("PROBA.", 0, 100, 100, {}, "%") };
        for (size_t i = 0; i < 4; ++i)
        {
            k[i].set (infos[i], infos[i].def);
            k[i].onStart = [this] { lab.remember ("motif"); };
            k[i].onChange = [this, i] (float v) { if (auto* c = lab.current()) { auto p = c->patterns[(size_t) lab.variant()]; (i == 0 ? p.speed : (i == 1 ? p.swing : (i == 2 ? p.gate : p.prob))) = (int) v; lab.setPattern (p); st.refresh(); } };
            addAndMakeVisible (k[i]);
        }
        page.size = 11; addAndMakeVisible (page);
    }
    void resized() override { for (int i = 0; i < 4; ++i) k[(size_t) i].setBounds (16 + i * 84, 38, 66, 60); page.setBounds (getWidth() - 74, 7, 64, 23); }
    juce::Rectangle<float> cell (int i) const { const float w = ((float) getWidth() - 18) / 16; return { 9 + (float) i * w, 124, w - 3, (float) getHeight() - 134 }; }
    Pattern* pat() const { auto* c = lab.current(); return c && c->driven ? &c->patterns[(size_t) lab.variant()] : nullptr; }
    void rebuild() override
    {
        auto* p = pat();
        for (auto& x : k) x.setVisible (p != nullptr);
        subtitle = lab.current() ? lab.track().name + "  " + letter (lab.variant()) : String();
        if (p)
        {
            const float v[4] = { (float) p->speed, (float) p->swing, (float) p->gate, (float) p->prob };
            for (size_t i = 0; i < 4; ++i) k[i].update (v[i]);
            st.stepPage = std::min (st.stepPage, (p->length - 1) / 16);
            page.setText (String (st.stepPage * 16 + 1) + "-" + String (st.stepPage * 16 + 16));
        }
        repaint();
    }
    void tick() override
    {
        int h = -1;
        if (auto* p = pat(); p && lab.core.playing && (lab.core.sounding[(size_t) lab.selected] == lab.variant())) h = (int) std::floor (lab.core.pos16 * speedFactor (p->speed)) % p->length;
        if (h != head) { head = h; repaint (0, 100, getWidth(), getHeight() - 100); }
    }
    void mouseDown (const juce::MouseEvent& e) override { painting = false; hit (e, true); }
    void mouseDrag (const juce::MouseEvent& e) override { hit (e, false); }
    int lastHit = -1;
    void hit (const juce::MouseEvent& e, bool first)
    {
        auto* p = pat();
        if (! p) return;
        for (int i = 0; i < 16; ++i)
        {
            const int s = st.stepPage * 16 + i;
            if (! cell (i).contains (e.position) || s >= p->length || (! first && s == lastHit)) continue;
            lab.remember ("motif");
            auto q = *p;
            auto& x = q.steps[(size_t) s];
            if (first) painting = ! x.on;
            if (painting && ! x.on)
            {
                // reprend la note posee juste avant
                for (int b = 1; b <= q.length; ++b) if (const auto& o = q.steps[(size_t) ((s - b + q.length) % q.length)]; o.on) { x = o; x.clearLocks(); x.len = 1; x.micro = 0; x.slide = false; break; }
                x.on = true;
            }
            else if (! painting) x.on = false;
            lastHit = s; st.step = s;
            lab.setPattern (q);
            st.refresh();
        }
    }
    void paint (juce::Graphics& g) override
    {
        Panel::paint (g);
        const auto* p = pat();
        if (! p) { g.setColour (col::dim); g.setFont (font (12)); g.drawFittedText (lab.current() ? U8 ("Ce son est tenu par son module d'origine : pas de pas à programmer.") : U8 ("Aucune piste choisie."), getLocalBounds().withTrimmedTop (40).reduced (16), juce::Justification::centred, 3); return; }
        for (int i = 0; i < 16; ++i)
        {
            const int s = st.stepPage * 16 + i;
            const auto r = cell (i);
            const bool in = s < p->length;
            g.setColour (i % 4 == 0 ? col::text : col::dim); g.setFont (font (9.5f)); g.drawText (String (s + 1), r.withY (107).withHeight (14).expanded (3, 0), juce::Justification::centred);
            const auto& x = p->steps[(size_t) s];
            g.setColour (! in ? col::well : (x.on ? (x.vel > 110 ? col::amber : col::redHi.withMultipliedBrightness (0.45f + (float) x.vel / 230)) : (i % 4 == 0 ? juce::Colour (0xff303036) : col::raised)));
            g.fillRoundedRectangle (r, 2);
            if (s == head) { g.setColour (col::text); g.drawRoundedRectangle (r.reduced (0.7f), 2, 1.6f); }
        }
    }
};

// ====================================================================== barre d'etat
struct Status final : Part
{
    String shown; int mode = -1;
    Btn direct { U8 ("ÉCOUTE DIRECTE"), [this] { lab.setDirect (! lab.directLatched()); }, U8 ("La construction choisie joue en direct (clavier MIDI compris). Les calculs attendent.") };
    explicit Status (State& s) : Part (s) { header = 0; direct.size = 11; direct.onColour = col::amber; addAndMakeVisible (direct); }
    void resized() override { direct.setBounds (getWidth() - 440, 5, 130, 22); }
    void rebuild() override { direct.setOn (lab.liveActive()); }
    void tick() override
    {
        const auto s = lab.status(); const int m = lab.liveActive() ? 2 : (lab.rendering() ? 1 : 0);
        direct.setOn (lab.liveActive());
        if (s != shown || m != mode) { shown = s; mode = m; repaint(); }
    }
    void paint (juce::Graphics& g) override
    {
        frame (g, getLocalBounds().toFloat(), col::panel, col::line);
        g.setColour (mode == 2 ? col::redHi : (mode == 1 ? col::amber : col::faint)); g.fillEllipse (14, (float) getHeight() / 2 - 4, 8, 8);
        g.setColour (col::text); g.setFont (font (12.5f)); g.drawText (shown, 32, 0, getWidth() - 490, getHeight(), juce::Justification::centredLeft);
        g.setColour (col::dim); g.setFont (font (11.5f)); g.drawText (U8 ("PROTEON  ·  LABORATOIRE GÉNÉRATIF"), getWidth() - 290, 0, 276, getHeight(), juce::Justification::centredRight);
    }
};

std::unique_ptr<Part> makeTop (State& s) { return std::make_unique<Top> (s); }
std::unique_ptr<Part> makeMidiMix (State& s) { return std::make_unique<MidiMix> (s); }
std::unique_ptr<Part> makeC9 (State& s) { return std::make_unique<C9> (s); }
std::unique_ptr<Part> makeSession (State& s) { return std::make_unique<Session> (s); }
std::unique_ptr<Part> makeGrid (State& s) { return std::make_unique<Grid> (s); }
std::unique_ptr<Part> makeBeatStep (State& s) { return std::make_unique<BeatStep> (s); }
std::unique_ptr<Part> makeStatus (State& s) { return std::make_unique<Status> (s); }

// ====================================================================== fichiers
static std::unique_ptr<juce::FileChooser> chooser;
void fileMenu (State& st, juce::Component* at)
{
    juce::PopupMenu m;
    m.addItem (1, "Nouveau projet");
    m.addItem (2, U8 ("Ouvrir…"));
    m.addItem (3, "Enregistrer", st.lab.file != juce::File());
    m.addItem (4, U8 ("Enregistrer sous…"));
    m.addSeparator();
    m.addItem (5, U8 ("Exporter les boucles calculées (WAV)…"));
    m.addItem (6, U8 ("Exporter le morceau arrangé (WAV)…"));
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (at), [&st] (int r)
    {
        auto& lab = st.lab;
        auto report = [&lab] (const juce::Result& x, const String& ok) { if (x.failed()) juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "PROTEON", x.getErrorMessage()); else if (ok.isNotEmpty()) lab.say (ok); };
        Lab::folder().createDirectory();
        const int save = juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting;
        if (r == 1) lab.newProject();
        if (r == 2)
        {
            chooser = std::make_unique<juce::FileChooser> ("Ouvrir un projet", Lab::folder(), "*.proteon");
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [&lab, report] (const juce::FileChooser& c) { if (c.getResult() != juce::File()) report (lab.open (c.getResult()), {}); });
        }
        if (r == 3) report (lab.save (lab.file), {});
        if (r == 4)
        {
            chooser = std::make_unique<juce::FileChooser> ("Enregistrer le projet", Lab::folder().getChildFile (lab.project.name + ".proteon"), "*.proteon");
            chooser->launchAsync (save, [&lab, report] (const juce::FileChooser& c) { if (c.getResult() != juce::File()) report (lab.save (c.getResult().withFileExtension ("proteon")), {}); });
        }
        if (r == 5)
        {
            int n = 0;
            const auto dir = Lab::folder().getChildFile ("Exports").getChildFile (juce::File::createLegalFileName (lab.project.name) + "_" + juce::Time::getCurrentTime().formatted ("%Y-%m-%d_%H-%M-%S"));
            const auto x = lab.exportLoops (dir, n);
            report (x, String (n) + U8 (" boucles exportées."));
            if (x.wasOk() && n > 0) dir.revealToUser();
        }
        if (r == 6)
        {
            if (! lab.core.arrangement) lab.setArrangement (true);
            if (! lab.allReady()) { lab.say (U8 ("Certains sons de l'arrangement ne sont pas encore calculés : réessaie dans un instant.")); return; }
            chooser = std::make_unique<juce::FileChooser> ("Exporter le morceau", Lab::folder().getChildFile (lab.project.name + ".wav"), "*.wav");
            chooser->launchAsync (save, [&lab, report] (const juce::FileChooser& c) { if (c.getResult() != juce::File()) report (lab.exportMix (c.getResult().withFileExtension ("wav")), U8 ("Morceau exporté.")); });
        }
    });
}

// ====================================================================== l'ecran
Root::Root (Lab& l) : st (l), lab (l)
{
    setSize (1600, 900);
    st.refresh = [this] { refresh(); };
    auto add = [this] (std::unique_ptr<Part> p, int x, int y, int w, int h) { addAndMakeVisible (*p); p->setBounds (x, y, w, h); parts.push_back (std::move (p)); };
    add (makeTop (st), 0, 0, 1600, 53);
    add (makeMidiMix (st), 6, 60, 392, 314);
    add (makeC9 (st), 6, 380, 392, 172);
    add (makeSession (st), 404, 60, 828, 492);
    add (makeGrid (st), 1238, 60, 356, 304);
    add (makeBeatStep (st), 1238, 370, 356, 182);
    add (makeBottom (st), 6, 558, 1588, 302);
    add (makeStatus (st), 6, 866, 1588, 30);
    setWantsKeyboardFocus (true);
    lab.addChangeListener (this);
    refresh();
    startTimerHz (25);
}
Root::~Root() { stopTimer(); lab.removeChangeListener (this); }
void Root::refresh()
{
    if (st.heldFor != std::make_pair (lab.selected, lab.variant()) || ! lab.current()) st.held.clear();
    st.blocks.clear();
    if (auto* c = lab.current())
        for (auto& b : blocksOf (*c))
            if (b.parent == 0 || st.open.count (b.parent)) st.blocks.push_back (b);
    st.firstBlock = juce::jlimit (0, std::max (0, (int) st.blocks.size() - 3), st.firstBlock);
    for (auto& p : parts) p->rebuild();
}
void Root::tickAll() { for (auto& p : parts) p->tick(); }
bool Root::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::spaceKey) { lab.play (! lab.core.playing); return true; }
    if (k == juce::KeyPress ('z', juce::ModifierKeys::commandModifier, 0)) { lab.undo(); return true; }
    if (k == juce::KeyPress ('y', juce::ModifierKeys::commandModifier, 0)) { lab.redo(); return true; }
    if (k == juce::KeyPress::escapeKey && ! st.held.empty()) { st.held.clear(); refresh(); return true; }
    auto* c = st.tab == 2 ? lab.current() : nullptr;
    const bool side = k == juce::KeyPress::leftKey || k == juce::KeyPress::rightKey, up = k == juce::KeyPress::upKey || k == juce::KeyPress::downKey, del = k == juce::KeyPress::deleteKey;
    if (c && (side || up || del))
    {
        // comme sur KINETAKT : fleches = decalage et roulement du pas choisi, Suppr = ses locks
        auto p = c->patterns[(size_t) lab.variant()];
        const auto steps = st.held.empty() ? std::set<int> { st.step } : st.held;
        for (int i : steps)
        {
            auto& s = p.steps[(size_t) i];
            if (side) s.micro = juce::jlimit (-23, 23, s.micro + (k == juce::KeyPress::rightKey ? 1 : -1));
            if (up) s.retrig = juce::jlimit (1, 8, s.retrig + (k == juce::KeyPress::upKey ? 1 : -1));
            if (del) s.clearLocks();
        }
        lab.remember ("touche"); lab.setPattern (p); refresh();
        return true;
    }
    if (k == juce::KeyPress ('s', juce::ModifierKeys::commandModifier, 0)) { if (lab.file != juce::File()) lab.save (lab.file); else fileMenu (st, this); return true; }
    return false;
}
bool Root::keyStateChanged (bool)
{
    const bool down = juce::KeyPress::isKeyCurrentlyDown ('f') || juce::KeyPress::isKeyCurrentlyDown ('F');
    if (down == fillKey) return false;
    fillKey = down;
    lab.core.fill = down;
    return true;
}
} // namespace proteon::ui

ProteonEditor::ProteonEditor (ProteonProcessor& p) : AudioProcessorEditor (p), root (p.lab), tips (this, 600)
{
    setLookAndFeel (&look);
    juce::LookAndFeel::setDefaultLookAndFeel (&look);
    addAndMakeVisible (root);
    setResizable (true, true);
    setResizeLimits (960, 540, 3200, 1800);
    getConstrainer()->setFixedAspectRatio (1600.0 / 900.0);
    double s = 1;
    if (const auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()) s = std::min ({ 1.25, d->userArea.getWidth() * 0.97 / 1600.0, (d->userArea.getHeight() - 50) * 0.97 / 900.0 });
    setSize ((int) (1600 * s), (int) (900 * s));
}
ProteonEditor::~ProteonEditor() { juce::LookAndFeel::setDefaultLookAndFeel (nullptr); setLookAndFeel (nullptr); }
void ProteonEditor::resized() { root.setTransform (juce::AffineTransform::scale ((float) getWidth() / 1600.0f)); root.setTopLeftPosition (0, 0); }
juce::AudioProcessorEditor* ProteonProcessor::createEditor() { return new ProteonEditor (*this); }
