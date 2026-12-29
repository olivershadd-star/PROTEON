// PROTEON - ANKS Labs
// Ce que montrent les ecrans : tirage, sources, module en entier, fiche, melange, Vie, Figer, master.
#include "Screen.h"
#include "../engines/ModularBridge.h"

namespace proteon::ui
{
juce::StringArray pagesOfA()
{
    return { "Tirage", "Voix RX", "Osc", "ZCR", "Wave", "Biblio", "Projets" };
}

juce::StringArray pagesOfB()
{
    return { "Fiche", U8 ("Mélange"), "Enveloppe", "Hauteur", "Vie", "Figer" };
}

juce::StringArray pagesOfMaster()
{
    return { "Master", "Retours", "Colle", "Lim.", "Jeu" };
}

namespace
{
String percent (float x)
{
    return String (juce::roundToInt (x * 100)) + " %";
}

bool named (const ParamInfo& p, std::initializer_list<const char*> words)
{
    const auto n = p.name.toLowerCase();
    for (auto* w : words)
        if (n.contains (U8 (w)))
            return true;
    return false;
}

// Les reglages de la source dont le nom contient l'un de ces mots, groupes par brique
Rows sourceRows (State& st, std::initializer_list<const char*> words)
{
    Rows rows;
    for (auto& b : st.blocks)
    {
        if (! b.isSource || b.title == "SORTIE RX")
            continue;
        bool first = true;
        for (int i = 0; i < (int) b.params.size(); ++i)
        {
            const auto& p = b.params[(size_t) i];
            if (p.hidden || ! named (p, words))
                continue;
            if (first && b.origin == Origin::RandomizerX)
                rows.push_back (headRow (b.title));
            first = false;
            rows.push_back (soundRow (st, b, i));
        }
    }
    return rows;
}

Row useSource (State& st, const char* name, SourceKind k)
{
    return actionRow (U8 (name), "OK",
        [&st, k]
        {
            st.lab.setSource (k);
            st.refresh();
        });
}

const BlockView* sourceBlock (const State& st, int id)
{
    return st.block (id);
}

// ====================================================================== ecran A
ScreenPage drawPage (State& st)
{
    auto& lab = st.lab;
    ScreenPage p;
    p.titleA = "Tirage";
    juce::StringArray names;
    int now = 0;
    String family;
    for (auto& s : styles())
    {
        if (s.id == lab.draw.styleId)
        {
            now = names.size();
            family = s.family;
        }
        names.add (s.name);
    }
    auto style = paramRow (choice ("Style", names), (float) now, {},
        [&st] (float v)
        {
            st.lab.draw.styleId = styles()[(size_t) v].id;
            st.later();
        });
    style.act = [&st] { styleMenu (st, nullptr); };
    p.a.push_back (style);
    p.a.push_back (textRow ("Famille", accented (family)));
    juce::StringArray open { "Auto" }, extra { "Auto" };
    for (int i = 0; i <= 10; ++i)
        open.add (String (i * 10) + " %");
    for (int i = 0; i <= 6; ++i)
        extra.add (String (i));
    p.a.push_back (
        paramRow (choice ("Ouverture", open), lab.draw.openness < 0 ? 0.0f : 1 + std::round (lab.draw.openness * 10),
            {}, [&lab] (float v) { lab.draw.openness = v < 0.5f ? -1.0f : (v - 1) / 10; }));
    p.a.push_back (paramRow (choice ("Surprises", extra), (float) lab.draw.surprises + 1, {},
        [&lab] (float v) { lab.draw.surprises = (int) v - 1; }));
    p.a.push_back (gapRow());
    auto dose = [&] (const char* name, float def, float& value)
    { p.a.push_back (paramRow (range (name, 0, 1, def), value, {}, [&value] (float v) { value = v; })); };
    dose ("Modules MODULAR", 0.5f, lab.hybrid.modules);
    dose ("Sous-racks RANDOMIZER X", 0.25f, lab.hybrid.racks);
    dose ("Sources MODULAR", 0.25f, lab.hybrid.sources);
    dose ("Saleté", 0, lab.hybrid.dirt);
    p.a.push_back (gapRow());
    int all = 0, kept = 0;
    for (auto& t : lab.project.tracks)
    {
        all += t.c != nullptr;
        kept += t.c && t.locked;
    }
    p.a.push_back (
        textRow ("Tempo", String (lab.project.bpm, lab.project.bpm == std::round (lab.project.bpm) ? 0 : 1)));
    p.a.push_back (
        textRow (U8 ("Pistes gardées"), all ? String (kept) + " sur " + String (all) : String ("aucune piste")));
    p.a.push_back (textRow ("Dernier tirage", lab.project.song ? String (lab.draw.seed) : String ("aucun")));
    return p;
}

ScreenPage voicePage (State& st)
{
    ScreenPage p;
    p.titleA = "Voix RANDOMIZER X";
    p.titleB = "Suite";
    const auto* c = st.lab.current();
    if (! c || ! c->rx)
    {
        p.a.push_back (textRow (c ? U8 ("Pas de voix RANDOMIZER X ici") : String ("Piste vide"), {}));
        return p;
    }
    if (c->source != SourceKind::Rx)
    {
        p.a.push_back (useSource (st, "Jouer avec cette voix", SourceKind::Rx));
        return p;
    }
    const BlockView* chosen = nullptr;
    for (auto& b : st.blocks)
        if (b.isSource && (b.id == st.voiceBlock || ! chosen))
            chosen = &b;
    for (auto& b : st.blocks)
    {
        if (! b.isSource)
            continue;
        int n = 0;
        for (auto& i : b.params)
            n += ! i.hidden;
        const auto name = b.title == "SORTIE RX" ? String ("Sortie") : b.title;
        auto r = actionRow (name, n == 0 ? U8 ("—") : String (n) + U8 (" réglages"),
            [&st, id = b.id]
            {
                st.voiceBlock = id;
                st.pageB = pbMore;
                st.refresh();
            });
        r.marked = &b == chosen;
        p.a.push_back (r);
        if (! r.marked)
            continue;
        p.titleB = name;
        if (const auto* info = findInfo (b.type))
            addNote (p.b, info->help);
        for (int i = 0; i < (int) b.params.size(); ++i)
            if (! b.params[(size_t) i].hidden)
                p.b.push_back (soundRow (st, b, i));
    }
    return p;
}

ScreenPage oscPage (State& st)
{
    ScreenPage p;
    p.titleA = "Oscillateur A";
    p.titleB = "Oscillateur B";
    const auto* b = sourceBlock (st, kOscBlock);
    if (! b)
    {
        if (st.lab.current())
            p.a.push_back (useSource (st, "Jouer avec les oscillateurs", SourceKind::Oscillators));
        return p;
    }
    for (int s = 0; s < 2; ++s)
    {
        auto& rows = s == 0 ? p.a : p.b;
        const auto& type = b->params[(size_t) s];
        (s == 0 ? p.titleA : p.titleB) += U8 (" · ") + type.text (st.lab.get ({ kOscBlock, s }));
        rows.push_back (soundRow (st, *b, s, "Type"));
        rows.push_back (soundRow (st, *b, s == 0 ? opLevelA : opLevelB, "Niveau"));
        rows.push_back (soundRow (st, *b, s == 0 ? opOctA : opOctB, "Octave"));
        for (int k = 0; k < 16; ++k)
        {
            const int i = kOscCommon + s * 16 + k;
            const auto& q = b->params[(size_t) i];
            if (q.name.length() > 2 && ! q.hidden)
                rows.push_back (soundRow (st, *b, i, q.name.substring (2)));
        }
    }
    return p;
}

ScreenPage zcrPage (State& st)
{
    ScreenPage p;
    p.titleA = "ZCR";
    p.titleB = "Les 200 sons";
    p.lists = false;
    const auto* c = st.lab.current();
    const auto* b = sourceBlock (st, kZcrBlock);
    if (! c)
        return p;
    if (! b)
        p.a.push_back (useSource (st, "Jouer avec ZCR", SourceKind::Zcr));
    const int now = c->zcr.empty() ? -1 : (int) std::lround (c->zcr[zpPreset]);
    auto pick = [&st] (int i)
    {
        st.lab.remember ("zcr" + String (juce::Time::getMillisecondCounter()));
        st.lab.setSource (SourceKind::Zcr);
        st.lab.set ({ kZcrBlock, zpPreset }, (float) i, false);
        st.refresh();
    };
    if (b)
    {
        p.titleA = "ZCR " + U8 ("· ") + zcrPresetName (now);
        for (int i = 0; i < (int) b->params.size(); ++i)
            p.a.push_back (soundRow (st, *b, i));
        p.a.push_back (textRow ("Famille", zcrPresetCategory (now)));
        p.a.push_back (gapRow());
        p.a.push_back (actionRow ("Au hasard dans cette famille", "OK",
            [pick, family = zcrPresetCategory (now)]
            {
                juce::Array<int> same;
                for (int i = 0; i < zcrCount(); ++i)
                    if (zcrPresetCategory (i) == family)
                        same.add (i);
                pick (same[juce::Random::getSystemRandom().nextInt (same.size())]);
            }));
    }
    String family;
    for (int i = 0; i < zcrCount(); ++i)
    {
        if (zcrPresetCategory (i) != family)
        {
            family = zcrPresetCategory (i);
            p.b.push_back (headRow (family));
        }
        auto r = actionRow (zcrPresetName (i), String (i + 1), [pick, i] { pick (i); });
        r.marked = b && i == now;
        p.b.push_back (r);
    }
    return p;
}

ScreenPage wavePage (State& st)
{
    ScreenPage p;
    p.titleA = "Wave";
    p.titleB = U8 ("Bibliothèque");
    const auto* c = st.lab.current();
    if (! c)
        return p;
    const auto* b = sourceBlock (st, kWaveBlock);
    const auto file = c->waveFile.isEmpty() ? juce::File() : juce::File (c->waveFile);
    p.a.push_back (actionRow (
        "Fichier", file == juce::File() ? U8 ("choisir…") : file.getFileName(), [&st] { sourceMenu (st, nullptr); }));
    if (! b && file != juce::File())
        p.a.push_back (useSource (st, "Jouer avec ce son", SourceKind::Wave));
    if (! b)
        addNote (p.a, U8 ("Un son WAV devient la source de cette piste. Il reste où il est, le projet retient son "
                          "emplacement."));
    if (b)
        for (int i = 0; i < (int) b->params.size(); ++i)
            p.a.push_back (soundRow (st, *b, i));
    auto shelf = libraryPage (st);
    p.b = std::move (shelf.b);
    p.titleB = shelf.titleB;
    return p;
}

// Tous les reglages d'un module, comme un Controle de MODULAR
ScreenPage modulePage (State& st)
{
    ScreenPage p;
    const auto* b = st.block (st.detail);
    if (! b)
    {
        p.titleA = "Module";
        p.a.push_back (textRow (U8 ("Choisis un module dans le rack"), {}));
        return p;
    }
    p.titleA = b->title + U8 (" · ") + (b->origin == Origin::Modular ? "MODULAR" : "RANDOMIZER X");
    p.titleB = b->title + ", suite";
    Rows all;
    auto fill = [&] (const BlockView& x)
    {
        for (int i = 0; i < (int) x.params.size(); ++i)
            if (! x.params[(size_t) i].hidden)
                all.push_back (soundRow (st, x, i));
    };
    if (b->isRack)
        for (auto& x : st.blocks)
        {
            if (x.parent != b->id)
                continue;
            all.push_back (headRow (x.title));
            fill (x);
        }
    else
        fill (*b);
    const size_t half = all.size() <= 12 ? all.size() : std::max<size_t> (12, (all.size() + 1) / 2);
    p.a.assign (all.begin(), all.begin() + (long) half);
    p.b.assign (all.begin() + (long) half, all.end());
    return p;
}
} // namespace

ScreenPage pageA (State& st, int page)
{
    switch (page)
    {
        case paVoice: return voicePage (st);
        case paOsc: return oscPage (st);
        case paZcr: return zcrPage (st);
        case paWave: return wavePage (st);
        case paLibrary: return libraryPage (st);
        case paProjects: return projectsPage (st);
        case paModule: return modulePage (st);
        default: return drawPage (st);
    }
}

// ====================================================================== ecran B
namespace
{
Rows sheetPage (State& st)
{
    Rows rows;
    const auto* c = st.lab.current();
    if (! c)
    {
        addNote (rows, U8 ("Choisis un style, puis TIRER. La fiche de chaque piste dira d'où vient son son."));
        return rows;
    }
    const auto& s = c->sheet;
    rows.push_back (textRow ("Piste", String (st.lab.selected + 1).paddedLeft ('0', 2) + " " + st.lab.track().name));
    rows.push_back (textRow ("Style", s.styleName.isEmpty()
                                          ? String ("construction manuelle")
                                          : s.styleName + (s.variante.isEmpty() ? String() : U8 (" · ") + s.variante)));
    if (s.description.length() > 32)
        addNote (rows, "Technique : " + s.description); // trop long pour tenir en face
    else if (s.description.isNotEmpty())
        rows.push_back (textRow ("Technique", s.description));
    static const char* const sources[] = { "voix RANDOMIZER X", "oscillateurs A / B", "ZCR", "wave" };
    auto source = actionRow ("Source", sources[(int) c->source], [&st] { st.showSource(); });
    source.right = [&st] { sourceMenu (st, nullptr); };
    rows.push_back (source);
    if (s.surprise.isNotEmpty())
        rows.push_back (textRow (
            "Surprise", s.surprise == "son"
                            ? String ("carte de son")
                            : (s.surprise == "jeu" ? String ("carte de jeu")
                                                   : s.surprise.fromFirstOccurrenceOf ("fragment:", false, false))));
    if (s.seed)
        rows.push_back (textRow ("Graine", String (s.trackSeed ? s.trackSeed : s.seed)));
    rows.push_back (gapRow());
    char slot = 'A';
    for (auto& m : c->chain)
    {
        const auto* i = findInfo (m.type);
        const bool rack = m.type == "rack";
        const auto origin = rack || ! i ? Origin::RandomizerX : i->origin;
        bool drawn = false;
        for (auto& n : s.notes)
            drawn |= n.startsWith ("Ajout") && n.contains (": " + m.name + ".");
        rows.push_back (actionRow (
            String::charToString ((juce::juce_wchar) slot++) + "  " + (rack || ! i ? m.name : i->title),
            (drawn ? U8 ("tirage · ") : U8 ("ajouté · ")) + (origin == Origin::Modular ? "MODULAR" : "RANDOMIZER X"),
            [&st, id = m.id] { st.showModule (id); }));
        rows.back().colour = col::textOf (origin);
    }
    bool first = true;
    for (auto& n : s.notes)
    {
        if (n.startsWith ("Ajout"))
            continue;
        if (first)
            rows.push_back (gapRow());
        first = false;
        addNote (rows, n);
    }
    return rows;
}

Rows mixPage (State& st)
{
    Rows rows;
    auto& lab = st.lab;
    if (! lab.current())
        return rows;
    const int t = lab.selected;
    const auto& tr = lab.track();
    auto mix = [&] (const ParamInfo& i, float v, std::function<void (Track&, float)> f)
    {
        rows.push_back (paramRow (
            i, v, [&lab] { lab.remember ("mix"); },
            [&lab, t, f] (float x) { lab.setMix (t, [&] (Track& q) { f (q, x); }); }));
    };
    rows.push_back (headRow ("Piste"));
    mix (range ("Volume", -60, 6, 0, "dB", 2.2f), tr.gainDb, [] (Track& q, float x) { q.gainDb = x; });
    mix (range ("Pan", -1, 1, 0), tr.pan, [] (Track& q, float x) { q.pan = x; });
    mix (range ("Réverbe", 0, 1, 0), tr.sendA, [] (Track& q, float x) { q.sendA = x; });
    mix (range ("Delay", 0, 1, 0), tr.sendB, [] (Track& q, float x) { q.sendB = x; });
    mix (range ("Graves", -15, 15, 0, "dB"), tr.tone.low, [] (Track& q, float x) { q.tone.low = x; });
    mix (range ("Médium", -15, 15, 0, "dB"), tr.tone.mid, [] (Track& q, float x) { q.tone.mid = x; });
    mix (range ("Aigus", -15, 15, 0, "dB"), tr.tone.high, [] (Track& q, float x) { q.tone.high = x; });
    mix (range ("Coupe-bas", Tone::kLowest, 1000, Tone::kLowest, "Hz", 0.33f), tr.tone.lowCut,
        [] (Track& q, float x) { q.tone.lowCut = x; });
    mix (range ("Coupe-haut", 1000, Tone::kHighest, Tone::kHighest, "Hz", 0.44f), tr.tone.highCut,
        [] (Track& q, float x) { q.tone.highCut = x; });
    auto more =
        sourceRows (st, { "niveau", "gain", "volume", "bruit", "sous-osc", "sync", "fm de b", "anneau", "sub" });
    if (! more.empty())
        rows.push_back (headRow ("Source"));
    rows.insert (rows.end(), more.begin(), more.end());
    return rows;
}

Rows pitchPage (State& st)
{
    Rows rows;
    auto& lab = st.lab;
    const auto* c = lab.current();
    if (! c)
        return rows;
    rows.push_back (paramRow (
        range ("Transposition", -24, 24, 0, "dt", 1, 1), (float) c->tune, [&lab] { lab.remember ("transposition"); },
        [&lab] (float v) { lab.setTune ((int) v); }));
    if (! c->driven)
        addNote (rows, U8 ("Ce son est tenu : il n'a pas de notes"));
    rows.push_back (gapRow());
    auto more = sourceRows (st, { "accord", "octave", "hauteur", "glisse", "note d'origine", "épaisseur", "désaccord",
                                    "balayage", "op2 freq", "op3 freq", "rapport" });
    rows.insert (rows.end(), more.begin(), more.end());
    return rows;
}

Rows shapePage (State& st)
{
    auto rows = sourceRows (
        st, { "attaque", "déclin", "declin", "maintien", "relâch", "relach", "decay", "chute", "ptime", "idecay" });
    if (const auto* c = st.lab.current(); c && rows.empty())
        addNote (
            rows, c->source == SourceKind::Zcr
                      ? U8 ("Chaque son ZCR a sa propre enveloppe. Pour la changer, pose un module du rack : Porte "
                            "passe-bas ou Semi-modulaire.")
                      : U8 ("Cette source n'a pas d'enveloppe à elle. Pose un module du rack : Porte passe-bas ou "
                            "Semi-modulaire."));
    return rows;
}

Rows lifePage (State& st)
{
    Rows rows;
    auto& lab = st.lab;
    const auto* c = lab.current();
    if (! c)
        return rows;
    const auto& l = c->life;
    auto put = [&] (const ParamInfo& i, float v, std::function<void (Life&, float)> f)
    {
        rows.push_back (paramRow (
            i, v, [&lab] { lab.remember ("vie"); },
            [&lab, f] (float x) { lab.setLife ([&] (Life& q) { f (q, x); }); }));
    };
    put (yesNo ("Vie"), l.on ? 1.0f : 0.0f, [] (Life& q, float x) { q.on = x > 0.5f; });
    put (choice ("Caractère", lifeCharacters()), (float) l.character, [] (Life& q, float x) { q.character = (int) x; });
    put (range ("Quantité", 0, 1, 0.3f), l.amount, [] (Life& q, float x) { q.amount = x; });
    put (range ("Vitesse", 0.5f, 30, 6, "s", 0.5f), l.seconds, [] (Life& q, float x) { q.seconds = x; });
    put (range ("Sur la source", 0, 1, 0.5f), l.source, [] (Life& q, float x) { q.source = x; });
    put (range ("Sur les modules", 0, 1, 0.5f), l.modules, [] (Life& q, float x) { q.modules = x; });
    if (const auto* b = st.block (kOscBlock))
    {
        rows.push_back (headRow ("Oscillateurs"));
        rows.push_back (soundRow (st, *b, opLife, U8 ("Dérive de hauteur")));
        rows.push_back (soundRow (st, *b, opLifeSpeed, U8 ("Vitesse de la dérive")));
    }
    rows.push_back (gapRow());
    addNote (rows, U8 ("Les réglages flottent un peu, chacun à sa façon. La boucle dure alors 8 mesures au moins."));
    return rows;
}

Rows freezePage (State& st)
{
    Rows rows;
    if (! st.lab.current())
        return rows;
    auto put = [&] (const char* name, const char* value, Lab::Freeze kind, bool load)
    { rows.push_back (actionRow (U8 (name), U8 (value), [&st, kind, load] { st.lab.freeze (kind, load); })); };
    rows.push_back (headRow (U8 ("Figer dans la bibliothèque")));
    put ("Une note, source seule", "WAV", Lab::Freeze::Note, false);
    put ("La boucle, source seule", "WAV", Lab::Freeze::Source, false);
    put ("La boucle, avec ses modules", "WAV", Lab::Freeze::Everything, false);
    rows.push_back (headRow ("Figer et charger"));
    put ("Une note", "sur cette piste", Lab::Freeze::Note, true);
    put ("La boucle, source seule", "nouvelle piste", Lab::Freeze::Source, true);
    put ("La boucle, avec ses modules", "nouvelle piste", Lab::Freeze::Everything, true);
    rows.push_back (gapRow());
    addNote (
        rows, U8 ("Le son devient un WAV : tu peux le retravailler avec un rack neuf. Une boucle garde son tempo."));
    return rows;
}
} // namespace

Rows pageB (State& st, int page, String& name)
{
    switch (page)
    {
        case pbMix: name = U8 ("Mélange de la piste"); return mixPage (st);
        case pbShape: name = "Enveloppe"; return shapePage (st);
        case pbPitch: name = "Hauteur"; return pitchPage (st);
        case pbLife: name = "Vie du son"; return lifePage (st);
        case pbFreeze: name = "Figer"; return freezePage (st);
        default: name = "Fiche de la piste"; return sheetPage (st);
    }
}

// ====================================================================== Voix & Master
Rows pageMaster (State& st, int page)
{
    auto& lab = st.lab;
    Rows rows;
    auto start = [&lab] { lab.remember ("mix"); };
    auto put = [&] (const ParamInfo& i, float v, std::function<void (Project&, float)> f)
    {
        rows.push_back (
            paramRow (i, v, start, [&lab, f] (float x) { lab.setMasterSettings ([&] (Project& q) { f (q, x); }); }));
    };
    const auto& p = lab.project;
    if (page == 0)
    {
        put (range ("Volume général", -60, 6, 0, "dB", 2.2f), p.masterDb, [] (Project& q, float x) { q.masterDb = x; });
        put (range ("Graves", -15, 15, 0, "dB"), p.masterTone.low, [] (Project& q, float x) { q.masterTone.low = x; });
        put (range ("Médium", -15, 15, 0, "dB"), p.masterTone.mid, [] (Project& q, float x) { q.masterTone.mid = x; });
        put (range ("Aigus", -15, 15, 0, "dB"), p.masterTone.high, [] (Project& q, float x) { q.masterTone.high = x; });
        put (range ("Coupe-bas", Tone::kLowest, 1000, Tone::kLowest, "Hz", 0.33f), p.masterTone.lowCut,
            [] (Project& q, float x) { q.masterTone.lowCut = x; });
        put (range ("Coupe-haut", 1000, Tone::kHighest, Tone::kHighest, "Hz", 0.44f), p.masterTone.highCut,
            [] (Project& q, float x) { q.masterTone.highCut = x; });
    }
    if (page == 1)
        for (int k = 0; k < 2; ++k)
        {
            const auto& b = p.buses[(size_t) k];
            const auto* i = findInfo ("rx." + b.type);
            rows.push_back (
                headRow ((k == 0 ? U8 ("Réverbe") : String ("Delay")) + (i ? U8 (" · ") + i->title : String())));
            rows.push_back (paramRow (range ("Volume", -60, 6, -3, "dB", 2.2f), b.db, start,
                [&lab, k] (float x) { lab.setBus (k, [x] (BusState& q) { q.db = x; }); }));
            for (int n = 0; i && n < (int) std::min (i->params.size(), b.p.size()); ++n)
                if (! i->params[(size_t) n].hidden)
                    rows.push_back (paramRow (i->params[(size_t) n], b.p[(size_t) n], start,
                        [&lab, k, n] (float x) { lab.setBusParam (k, n, x); }));
        }
    if (page == 2)
    {
        put (range ("Colle", 0, 1, 0), p.glue, [] (Project& q, float x) { q.glue = x; });
        rows.push_back (textRow ("Elle retient", decibels (lab.core.glued.load()) + " dB"));
        addNote (rows, "Un compresseur doux sur tout le mix.");
        addNote (rows, U8 ("À 0 %, le son n'est pas touché."));
    }
    if (page == 3)
    {
        put (choice ("Limiteur", { U8 ("Coupé"), "Propre", "Fort" }), p.limiter ? (p.limiterLoud ? 2.0f : 1.0f) : 0.0f,
            [] (Project& q, float x)
            {
                q.limiter = x > 0.5f;
                q.limiterLoud = x > 1.5f;
            });
        put (range ("Plafond", -6, -0.1f, -1, "dB"), p.ceilingDb, [] (Project& q, float x) { q.ceilingDb = x; });
        put (range ("Pousser", 0, 12, 0, "dB"), p.pushDb, [] (Project& q, float x) { q.pushDb = x; });
        rows.push_back (textRow ("Il retient", decibels (lab.core.reduction.load()) + " dB"));
    }
    if (page == 4)
    {
        rows.push_back (paramRow (yesNo ("Écoute directe"), lab.directLatched() ? 1.0f : 0.0f, {},
            [&lab] (float x) { lab.setDirect (x > 0.5f); }));
        rows.push_back (paramRow (yesNo ("Métronome"), lab.core.metronome ? 1.0f : 0.0f, {},
            [&lab] (float x) { lab.core.metronome = x > 0.5f; }));
        rows.push_back (textRow ("Clavier MIDI", U8 ("joue la piste choisie")));
        rows.push_back (textRow ("Voix par piste", "1"));
    }
    return rows;
}
} // namespace proteon::ui
