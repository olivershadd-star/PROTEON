// Ce que la 0.4.0 ajoute : macros qui bougent seules, Vie, transposition, colle, sons figes, bibliotheque.
#include "Outils.h"
#include "../src/audio/Console.h"

namespace
{
double rms (const AssetPtr& a, double from = 0, double to = 1)
{
    const int n = a->audio.getNumSamples(), i = (int) (from * n);
    return juce::Decibels::gainToDecibels (a->audio.getRMSLevel (0, i, (int) ((to - from) * n)), -120.0f);
}

double apart (const AssetPtr& a, const AssetPtr& b)
{
    const int n = std::min (a->audio.getNumSamples(), b->audio.getNumSamples());
    double worst = 0;
    for (int i = 0; i < n; i += 7)
        worst = std::max (worst, (double) std::abs (a->audio.getSample (0, i) - b->audio.getSample (0, i)));
    return worst;
}

void testDrawings()
{
    Drawing d;
    CHECK (d.empty() && d.at (0.3) == 0, "dessin vide");
    d.fill (0.5f);
    CHECK ((int) d.v.size() == Drawing::kPerBar && d.at (0.99) == 0.5f, "remplir");
    d.setStep (3, 1);
    CHECK (d.at (3.5 / 16) == 1 && d.at (4.5 / 16) == 0.5f, "un palier");
    d.setBars (4);
    CHECK (d.at ((16 + 3.5) / 64) == 1, "plus long, il se repete");
    d.setBars (1);
    CHECK (d.at (3.5 / 16) == 1 && d.bars == 1, "raccourci, le debut reste");
    d.invert();
    CHECK (d.at (3.5 / 16) == 0 && d.at (0) == 0.5f, "inverser");
    d.smooth();
    CHECK (d.shape == Drawing::Curve && d.at (3.0 / 16) > 0.1f && d.at (3.0 / 16) < 0.4f, "lisser");
    for (int w = 0; w < 6; ++w)
        for (int turns : { 1, 3, 8 })
        {
            d.wave (w, turns);
            for (float x : d.v)
                CHECK (x >= 0 && x <= 1, "forme " << w << " hors des bornes");
        }
    // une automation a points de la 0.3.1 devient un dessin fidele
    const auto f = drawingFrom ({ { 0, 0.1f }, { 0.5f, 0.9f }, { 1, 0.3f } }, 4);
    CHECK (std::abs (f.at (0.25) - 0.5) < 0.02 && std::abs (f.at (0.75) - 0.6) < 0.02, "points vers dessin");
}

void testMacroMotion()
{
    Macro m;
    CHECK (! m.moves() && m.at (12) == m.value, "a la main, rien ne bouge");
    m.move = Move::Lfo;
    m.depth = 0.5f;
    for (float v : { 0.0f, 0.5f, 1.0f })
    {
        m.value = v;
        float lo = 1, hi = 0;
        for (int i = 0; i < 400; ++i)
        {
            const float x = m.at (i * m.period16() / 400);
            lo = std::min (lo, x);
            hi = std::max (hi, x);
        }
        CHECK (std::abs (hi - lo - 0.5f) < 0.02f && lo > -0.001f && hi < 1.001f, "LFO " << lo << " a " << hi);
    }
    CHECK (std::abs (m.at (0) - m.at (m.period16())) < 1e-4, "le LFO ne boucle pas");
    m.move = Move::Drawing;
    CHECK (! m.moves(), "un dessin vide ne bouge pas");
}

// Une piste simple : une note grave tenue dans un filtre commande par le macro 1
Construction& bass (Project& p)
{
    auto& t = p.tracks[0];
    t.c = std::make_unique<Construction>();
    auto& c = *t.c;
    c.role = "BASS";
    initSource (c, SourceKind::Oscillators);
    c.source = SourceKind::Oscillators;
    c.chain.push_back (makeInst (p, "modular.filter"));
    Pattern q;
    q.length = 16;
    for (int i = 0; i < 16; i += 2)
    {
        q.steps[(size_t) i].on = true;
        q.steps[(size_t) i].note = 40;
        q.steps[(size_t) i].len = 2;
    }
    c.patterns.fill (q);
    return c;
}

void testMotionSound()
{
    const std::atomic<bool> no { false };
    Project p;
    auto& c = bass (p);
    const auto dry = renderAsset (request (p, 0, 0), no);
    CHECK (rms (dry) > -60, "la basse d'essai est muette " << rms (dry));
    CHECK (std::abs (dry->len16 - 64) < 0.01, "longueur de depart " << dry->len16);

    // un dessin de 8 mesures ferme le filtre sur la deuxieme moitie : la boucle dure 8 mesures
    auto& m = c.macros[0];
    m.targets.push_back ({ { c.chain[0].id, 0 }, 0.02f, 1.0f });
    m.move = Move::Drawing;
    m.drawing.fill (1);
    m.drawing.setBars (8);
    for (int s = 64; s < 128; ++s)
        m.drawing.setStep (s, 0);
    const auto moved = renderAsset (request (p, 0, 0), no);
    CHECK (std::abs (moved->len16 - 128) < 0.01, "la boucle suit le dessin : " << moved->len16);
    CHECK (rms (moved, 0.05, 0.45) > rms (moved, 0.55, 0.95) + 3,
        "le dessin ne bouge pas le son : " << rms (moved, 0.05, 0.45) << " / " << rms (moved, 0.55, 0.95));

    // sauver, relire : meme son
    Project q;
    String error;
    CHECK (q.fromVar (juce::JSON::parse (juce::JSON::toString (p.toVar(), true)), error), "relire : " << error);
    const auto& back = q.tracks[0].c->macros[0];
    CHECK (
        back.move == Move::Drawing && back.drawing.bars == 8 && back.drawing.at (0.9) < 0.01f, "le dessin est perdu");
    CHECK (apart (renderAsset (request (q, 0, 0), no), moved) < 0.02, "relu, le son change");

    // transposition : une octave plus haut, le meme motif
    m = {};
    c.tune = 12;
    const auto high = renderAsset (request (p, 0, 0), no);
    auto crossings = [] (const AssetPtr& a)
    {
        int n = 0;
        for (int i = 1; i < a->audio.getNumSamples(); ++i)
            n += (a->audio.getSample (0, i) > 0) != (a->audio.getSample (0, i - 1) > 0);
        return (double) n;
    };
    const double ratio = crossings (high) / crossings (dry);
    CHECK (ratio > 1.6 && ratio < 2.4, "transposition d'une octave : " << ratio);
    c.tune = 0;

    // la Vie : 8 mesures au moins, et le son n'est plus deux fois le meme
    c.life.on = true;
    c.life.amount = 0.8f;
    c.life.seconds = 2;
    const auto alive = renderAsset (request (p, 0, 0), no);
    CHECK (alive->len16 >= 128, "Vie : boucle de " << alive->len16);
    const int bar = (int) std::lround (alive->audio.getNumSamples() / alive->len16 * 16);
    double change = 0;
    for (int i = 0; i < bar; ++i)
        change = std::max (
            change, (double) std::abs (alive->audio.getSample (0, i + bar) - alive->audio.getSample (0, i + bar * 4)));
    CHECK (change > 0.01, "la Vie ne change rien");
}

void testGlue()
{
    Glue g;
    g.prepare (48000);
    std::vector<float> l (48000), r;
    for (size_t i = 0; i < l.size(); ++i)
        l[i] = 0.7f * (float) std::sin ((double) i * 0.01) * (i % 12000 < 3000 ? 1.0f : 0.3f);
    r = l;
    const auto x = l;
    g.process (l.data(), r.data(), (int) l.size(), 0);
    CHECK (l == x && r == x, "colle a zero : le son est touche");
    g.process (l.data(), r.data(), (int) l.size(), 1);
    CHECK (l != x, "la colle ne fait rien");
    float top = 0;
    for (float v : l)
        top = std::max (top, std::abs (v));
    CHECK (std::isfinite (top) && top < 1.5f, "la colle deborde " << top);
}

void testMovesAndLibrary()
{
    ProteonProcessor proc;
    auto& lab = proc.lab;
    lab.prepare (48000);
    lab.addManual();
    for (auto* m : { "modular.filter", "rx.CHORUS", "modular.comb" })
        lab.addModule (m);
    const auto ids = [&lab]
    {
        std::vector<int> v;
        for (auto& m : lab.current()->chain)
            v.push_back (m.id);
        return v;
    };
    const auto a = ids();
    lab.placeModule (a[0], 2);
    CHECK ((ids() == std::vector<int> { a[1], a[2], a[0] }), "deposer le premier module a la fin");
    lab.placeModule (a[0], 0);
    CHECK (ids() == a, "deposer le dernier module au debut");
    lab.assignMacro (0, { a[1], 0 });
    lab.swapModule (a[1], "modular.phaser");
    CHECK (lab.current()->chain[1].type == "modular.phaser", "remplacer un module");
    CHECK (lab.current()->macros[0].targets.empty(), "le macro vise encore un module remplace");
    lab.addModule ("rx.CHORUS", 1);
    CHECK (lab.current()->chain[1].type == "rx.CHORUS" && lab.current()->chain.size() == 4, "poser a une place");

    // un son enregistre revient sur une autre piste, avec ses modules
    Pattern beat;
    for (int i : { 0, 4, 8, 12 })
        beat.steps[(size_t) i].on = true;
    lab.setPattern (beat);
    lab.setDirect (false);
    const auto file = juce::File::createTempFile (".proteon-son");
    CHECK (lab.saveSound (file).wasOk(), "enregistrer un son");
    lab.addManual();
    const int other = lab.selected;
    CHECK (lab.loadSound (file).wasOk(), "charger un son");
    CHECK (lab.selected == other && lab.current()->chain.size() == 4, "les modules du son");
    lab.addModule ("modular.filter");
    std::set<int> all;
    for (int id : ids())
        all.insert (id);
    CHECK (all.size() == 5, "deux modules d'une piste portent le meme numero");
    lab.undo();
    file.deleteFile();

    // figer : un WAV dans la bibliotheque, puis sur une piste neuve
    CHECK (settle (lab), "calculs avant de figer");
    const auto files = [] { return Lab::frozenFolder().findChildFiles (juce::File::findFiles, false, "*.wav"); };
    const auto before = files();
    lab.select (0);
    lab.freeze (Lab::Freeze::Everything, true);
    for (int i = 0; i < 4000 && lab.project.tracks[2].c == nullptr; ++i)
    {
        lab.forceTick();
        juce::Thread::sleep (5);
    }
    CHECK (lab.project.tracks[2].c && lab.project.tracks[2].c->source == SourceKind::Wave, "la piste figee manque");
    CHECK (lab.project.tracks[0].mute, "l'original n'est pas muet");
    CHECK (settle (lab), "calcul de la piste figee");
    if (const auto& x = lab.project.tracks[2].assets[0]; x && lab.project.tracks[0].assets[0])
    {
        CHECK (std::abs (x->len16 - lab.project.tracks[0].assets[0]->len16) < 0.01, "duree du son fige " << x->len16);
        CHECK (rms (x) > -50, "le son fige est muet");
    }
    for (auto& f : files())
        if (! before.contains (f))
            f.deleteFile();

    // un geste enregistre sur un tour
    lab.select (0);
    lab.assignMacro (2, { lab.current()->chain[0].id, 0 });
    lab.setMacro (2, "", [] (Macro& m) { m.value = 0; });
    lab.setDirect (false);
    CHECK (settle (lab), "avant le geste");
    lab.play (true);
    lab.recordGesture (2);
    const double tour = lab.current()->loopLen16 (0) * 60 / lab.project.bpm / 4;
    for (int i = 0; i < 40 && lab.gestureMacro() == 2; ++i)
    {
        lab.set ({ kMacroBlock, 2 }, std::min (1.0f, (float) i / 20));
        listen (lab, tour / 18);
    }
    const auto& g = lab.current()->macros[2];
    CHECK (g.move == Move::Gesture && ! g.gesture.empty(), "le geste n'est pas garde");
    CHECK (! g.gesture.empty() && g.gesture.at (0.85) > g.gesture.at (0.2) + 0.3f, "le geste ne suit pas la main");
}
} // namespace

void testMotion()
{
    testDrawings();
    testMacroMotion();
    testMotionSound();
    testGlue();
    testMovesAndLibrary();
    // les valeurs a l'ecran
    ParamInfo p;
    p.unit = "s";
    p.min = -8;
    p.max = 5;
    p.scale = Scale::Doubling;
    CHECK (p.text (-4) == "62,5 ms" && std::abs (p.parse ("62,5 ms") + 4) < 0.01, "duree Surge : " << p.text (-4));
    p.unit = "Hz";
    p.min = -60;
    p.max = 70;
    p.scale = Scale::Semitones;
    CHECK (p.text (0) == "440 Hz" && std::abs (p.parse ("880") - 12) < 0.01, "frequence Surge : " << p.text (0));
    CHECK (calm (U8 ("RÉSONANCE")) == U8 ("Résonance") && calm ("Mix") == "Mix", "noms calmes");
    int bare = 0;
    for (auto& i : catalog())
        if (i.insertable && (i.title.isEmpty() || ! moduleFamilies().contains (i.family)))
        {
            ++bare;
            std::cout << "  sans nom ou sans famille : " << i.type << std::endl;
        }
    CHECK (bare == 0, bare << " modules mal ranges");
    std::cout << "Mouvements, Vie, colle, bibliotheque : verifies" << std::endl;
}
