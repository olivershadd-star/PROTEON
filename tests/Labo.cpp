// Le chef d'orchestre : gestes, lecture, et gestes au hasard (fuzz).
#include "Outils.h"

static float jump (const std::vector<float>& x)
{
    float m = 0;
    for (size_t i = 2; i < x.size(); ++i)
        m = std::max (m, std::abs (x[i] - 2 * x[i - 1] + x[i - 2]));
    return m;
}

void testLab()
{
    Lab lab;
    lab.prepare (48000);
    lab.draw.styleId = "INDUS_TECHNO";
    lab.hybrid = { 0.9f, 0.5f, 0.6f, 1 };
    for (int round = 0; round < 3; ++round)
    {
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        lab.random();
        lab.play (true);
        double first = 0;
        while (first == 0 && juce::Time::getMillisecondCounterHiRes() - t0 < 60000)
        {
            lab.forceTick();
            juce::Thread::sleep (1);
            for (int t = 0; t < kTracks; ++t)
                if (lab.project.tracks[(size_t) t].assets[0])
                    first = juce::Time::getMillisecondCounterHiRes() - t0;
        }
        CHECK (settle (lab), "les rendus ne finissent pas");
        int n = 0;
        for (auto& t : lab.project.tracks)
            n += t.c != nullptr;
        const float db = listen (lab, 8);
        std::cout << "Tirage : " << n << " pistes, premier son " << (int) first << " ms, complet "
                  << (int) (juce::Time::getMillisecondCounterHiRes() - t0) << " ms, mix " << db << " dB, crete "
                  << lab.core.masterPeak[0] << std::endl;
        CHECK (db > -35 && db < -5, "niveau du mix " << db);
    }
    for (int t = 0; t < kTracks; ++t)
        if (auto& c = lab.project.tracks[(size_t) t].c)
            std::cout << "  " << lab.project.tracks[(size_t) t].name << " niveau " << c->trimDb << " : "
                      << c->sheet.notes.joinIntoString (" ") << std::endl;

    // edition : le direct prend la place du clip, puis un nouveau rendu le remplace
    lab.select (1);
    const auto blocks = blocksOf (*lab.current());
    std::vector<float> x;
    listen (lab, 1, &x);
    const float calm = jump (x);
    x.clear();
    lab.set ({ blocks[0].id, blocks[0].face[0] }, blocks[0].params[(size_t) blocks[0].face[0]].fromNorm (0.6f));
    CHECK (lab.liveActive(), "le direct ne demarre pas");
    listen (lab, 1, &x, true);
    CHECK (lab.core.liveTrack == 1, "piste en direct absente");
    lab.addModule ("modular.granular");
    lab.addRack (2);
    listen (lab, 1, &x, true);
    CHECK (lab.cell (1, 0) == Lab::Cell::Stale, "clip perime non signale");
    lab.setDirect (false);
    CHECK (settle (lab), "pas de nouveau rendu");
    CHECK (lab.cell (1, 0) == Lab::Cell::Ready, "clip pas a jour");
    listen (lab, 1, &x);
    std::cout << "Raccords : saut max " << jump (x) << " (repos " << calm << ")" << std::endl;
    lab.undo();
    lab.undo();
    CHECK (settle (lab), "annulation");
    CHECK (lab.current()->chain.size() + 2 >= 2, "chaine");

    // VARIER, locks, FILL
    lab.setArrangement (false);
    lab.selectVariant (0);
    int piece = 0;
    while (piece < kTracks
           && ! (lab.project.tracks[(size_t) piece].c && lab.project.tracks[(size_t) piece].c->driven
                 && lab.project.tracks[(size_t) piece].c->role != "KICK"))
        ++piece;
    lab.select (piece);
    lab.selectVariant (0);
    const auto kick =
        lab.project.tracks[0].c->role == "KICK" ? lab.project.tracks[0].c->patterns : std::array<Pattern, kVariants>();
    lab.keepVariant (3);
    const auto d3 = lab.current()->patterns[3], a0 = lab.current()->patterns[0];
    lab.varySteps (true, 0.5f);
    CHECK (lab.current()->patterns[3] == d3 && lab.current()->patterns[0] == a0,
        "VARIER a touche une variante verrouillee");
    CHECK (! (lab.current()->patterns[1] == a0), "VARIER n'a rien fait");
    if (lab.project.tracks[0].c->role == "KICK")
        CHECK (kick == lab.project.tracks[0].c->patterns, "le kick techno a change");
    const auto v0 = juce::Time::getMillisecondCounterHiRes();
    CHECK (settle (lab, 300000), "rendus des variations");
    std::cout << "VARIER le morceau : " << (int) (juce::Time::getMillisecondCounterHiRes() - v0)
              << " ms de calcul en fond" << std::endl;
    for (int v = 1; v < kVariants; ++v)
    {
        lab.launchRow (v);
        CHECK (settle (lab), "ligne " << v);
        CHECK (listen (lab, 3) > -45, "ligne muette " << v);
    }
    lab.launchRow (0);
    CHECK (settle (lab), "retour a A");
    listen (lab, 2);
    lab.generateSteps (15, {});
    lab.setDirect (false);
    CHECK (settle (lab), "rendu du fill");
    CHECK (lab.project.usesFill (piece, 0) && lab.track().fills[0] != nullptr, "pas de boucle FILL");
    x.clear();
    listen (lab, 1, &x);
    lab.core.fill = true;
    listen (lab, 2, &x);
    lab.core.fill = false;
    listen (lab, 1, &x);
    std::cout << "FILL : saut max " << jump (x) << std::endl;
    {
        // LIVE REC : deux notes jouees au clavier se posent sur les pas
        auto empty = lab.current()->patterns[0];
        empty.steps = {};
        empty.length = 16;
        empty.speed = 1;
        lab.setPattern (empty);
        lab.setRecording (true);
        listen (lab, 0.5, nullptr, true);
        for (int n : { 50, 55 })
        {
            lab.core.keyboard (n, 0.8f, true);
            listen (lab, 0.3, nullptr, true);
            lab.core.keyboard (n, 0, false);
            listen (lab, 0.3, nullptr, true);
        }
        lab.setRecording (false);
        std::set<int> got;
        for (auto& e : lab.current()->patterns[0].steps)
            if (e.on)
                got.insert (e.note);
        CHECK (got == (std::set<int> { 50, 55 }), "LIVE REC : " << got.size() << " notes");
    }
    while (lab.canUndo() && ! (lab.project.tracks[(size_t) piece].c->patterns[1] == lab.current()->patterns[0]))
    {
        const int left = (int) lab.canUndo();
        lab.undo();
        if (! left || lab.project.tracks[(size_t) piece].kept == 0)
            break;
    }
    CHECK (settle (lab), "annulation de VARIER");

    // tempo : vitesse variable puis nouveaux rendus
    lab.setBpm (lab.project.bpm + 7);
    listen (lab, 1);
    juce::Thread::sleep (500);
    CHECK (settle (lab), "tempo");
    // variantes et arrangement
    lab.launchRow (2);
    CHECK (settle (lab), "variante C");
    CHECK (listen (lab, 4) > -45, "variante C muette");
    lab.setLength (32);
    lab.structure();
    lab.setArrangement (true);
    CHECK (settle (lab), "arrangement");
    CHECK (listen (lab, 20) > -45, "arrangement muet");
    // fichiers
    const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("proteon_test");
    dir.deleteRecursively();
    dir.createDirectory();
    CHECK (lab.save (dir.getChildFile ("essai.proteon")).wasOk(), "enregistrement");
    CHECK (lab.exportMix (dir.getChildFile ("mix.wav")).wasOk(), "export du mix");
    int count = 0;
    CHECK (lab.exportLoops (dir.getChildFile ("boucles"), count).wasOk() && count > 5, "export des boucles");
    Lab other;
    other.prepare (48000);
    const auto opened = other.open (dir.getChildFile ("essai.proteon"));
    CHECK (opened.wasOk(), "ouverture " << opened.getErrorMessage());
    CHECK (other.allReady() || other.cell (0, other.project.tracks[0].variant) == Lab::Cell::Ready,
        "rendus non retrouves");
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (dir.getChildFile ("mix.wav")));
    juce::Range<float> range[2];
    if (r)
        r->readMaxLevels (0, r->lengthInSamples, range, 2);
    std::cout << "Export : " << count << " boucles, mix " << (r ? r->lengthInSamples / r->sampleRate : 0)
              << " s, crete " << range[0].getEnd() << std::endl;
    CHECK (range[0].getEnd() > 0.05f, "mix exporte muet");
    // tout deverrouille/verrouille
    lab.setArrangement (false);
    lab.project.tracks[0].locked = true;
    const auto rev = lab.project.tracks[0].revision;
    lab.random();
    CHECK (lab.project.tracks[0].revision == rev, "la piste verrouillee a change");
    lab.redrawSelected();
    lab.addTrack ("BASS");
    lab.addManual();
    CHECK (settle (lab), "ajouts");
    for (auto k : { SourceKind::Zcr, SourceKind::Wave, SourceKind::Oscillators })
    {
        lab.setSource (k);
    }
    CHECK (settle (lab), "sources");
}

// Actions au hasard pendant que le son tourne sur son propre fil, interface ouverte

// macros, Vie, transposition, ordre des modules : ce que la 0.4.0 ajoute
static void fuzzMotion (Lab& lab, juce::Random& r, const std::vector<BlockView>& bl)
{
    const auto* c = lab.current();
    if (! c || r.nextInt (3) != 0)
        return;
    const int m = r.nextInt (kMacros);
    if (! bl.empty() && r.nextBool())
        lab.assignMacro (m, { bl[(size_t) r.nextInt ((int) bl.size())].id, 0 });
    lab.setMacro (m, "essai",
        [&r] (Macro& x)
        {
            x.value = r.nextFloat();
            x.move = (Move) r.nextInt (4);
            x.wave = r.nextInt (6);
            x.cycle = r.nextInt (macroCycles().size());
            x.depth = r.nextFloat();
            x.drawing.shape = r.nextInt (3);
            x.drawing.wave (r.nextInt (6), 1 + r.nextInt (8));
            x.drawing.setBars (1 << r.nextInt (5));
            x.drawing.vary (0.3f, r);
        });
    if (r.nextInt (6) == 0)
        lab.recordGesture (m);
    if (r.nextInt (6) == 0)
        lab.setLife (
            [&r] (Life& x)
            {
                x = { r.nextBool(), r.nextInt (lifeCharacters().size()), r.nextFloat(), 1 + r.nextFloat() * 15,
                    r.nextFloat(), r.nextFloat() };
            });
    if (r.nextInt (6) == 0)
        lab.setTune (r.nextFloat() * 24 - 12);
    if (const auto n = (int) c->chain.size(); n > 1 && r.nextInt (3) == 0)
        lab.placeModule (c->chain[(size_t) r.nextInt (n)].id, r.nextInt (n + 1));
}

// n'importe quelle page, n'importe quand
static void fuzzScreen (ui::State& st, juce::Random& r)
{
    st.side = r.nextInt (3);
    st.view = (ui::View) r.nextInt (4);
    st.drawMacro = r.nextInt (kMacros + 1);
    st.pageA = r.nextInt (ui::paModule);
    st.pageB = r.nextInt (ui::pbMore);
    st.pageM = r.nextInt (4);
    st.firstTrack = r.nextBool() ? 8 : 0;
    st.choosing = false;
    if (! st.blocks.empty() && r.nextInt (3) == 0)
        st.showModule (st.blocks[(size_t) r.nextInt ((int) st.blocks.size())].id);
    if (r.nextInt (5) == 0)
        st.choose (0, -1, r.nextInt (4));
}

void fuzz (int steps)
{
    ProteonProcessor proc;
    auto& lab = proc.lab;
    lab.prepare (48000);
    std::unique_ptr<ProteonEditor> ed (dynamic_cast<ProteonEditor*> (proc.createEditor()));
    auto& st = ed->root.st;
    std::atomic<bool> quit { false }, bad { false };
    std::atomic<float> worst { 0 };
    std::atomic<int> blocks { 0 };
    std::thread audio (
        [&]
        {
            juce::AudioBuffer<float> b (2, 256);
            juce::MidiBuffer m;
            while (! quit)
            {
                proc.processBlock (b, m);
                for (int c = 0; c < 2; ++c)
                    for (int i = 0; i < 256; ++i)
                        if (! std::isfinite (b.getSample (c, i)))
                            bad = true;
                worst = std::max (worst.load(), b.getMagnitude (0, 256));
                ++blocks;
                juce::Thread::sleep (2);
            }
        });
    juce::Random r (77);
    auto pump = [&] (int ms)
    {
        const auto t0 = juce::Time::getMillisecondCounter();
        while (juce::Time::getMillisecondCounter() - t0 < (juce::uint32) ms)
        {
            lab.forceTick();
            ed->root.tickAll();
            juce::Thread::sleep (3);
        }
    };
    for (int i = 0; i < steps; ++i)
    {
        const int a = i == 0 ? 0 : r.nextInt (37);
        std::vector<BlockView> bl;
        if (lab.current())
            bl = blocksOf (*lab.current());
        if (a == 0 && (i == 0 || r.nextInt (4) == 0))
        {
            lab.draw.styleId = styles()[(size_t) r.nextInt ((int) styles().size())].id;
            lab.hybrid = { r.nextFloat(), r.nextFloat(), r.nextFloat(), r.nextFloat() };
            lab.random();
        }
        if (a == 1)
            lab.redrawSelected();
        if (a == 2)
            lab.addTrack (roles()[r.nextInt (roles().size())]);
        if (a == 3)
            lab.select (r.nextInt (16));
        if (a >= 4 && a <= 9 && ! bl.empty())
        {
            auto& b = bl[(size_t) r.nextInt ((int) bl.size())];
            if (! b.params.empty())
            {
                const int p = r.nextInt ((int) b.params.size());
                lab.set ({ b.id, p }, b.params[(size_t) p].fromNorm (r.nextFloat()), b.params[(size_t) p].rebuild);
            }
        }
        if (a == 10)
        {
            std::vector<String> t;
            for (auto& c : catalog())
                if (c.insertable)
                    t.push_back (c.type);
            lab.addModule (t[(size_t) r.nextInt ((int) t.size())]);
        }
        if (a == 11)
            lab.addRack (r.nextInt (rackNames().size()));
        if (a == 12 && ! bl.empty())
            lab.removeModule (bl[(size_t) r.nextInt ((int) bl.size())].id);
        if (a == 13 && ! bl.empty())
            lab.moveModule (bl[(size_t) r.nextInt ((int) bl.size())].id, r.nextBool() ? 1 : -1);
        if (a == 14)
            lab.launch (r.nextInt (16), r.nextInt (8));
        if (a == 15)
            lab.launchRow (r.nextInt (8));
        if (a == 16)
            lab.undo();
        if (a == 17)
            lab.redo();
        if (a == 18)
            lab.setArrangement (r.nextBool());
        if (a == 19)
            lab.structure();
        if (a == 20)
            lab.setBpm (90 + r.nextInt (80));
        if (a == 21 && lab.current())
        {
            auto p = lab.current()->patterns[(size_t) lab.variant()];
            p.length = 1 + r.nextInt (64);
            p.speed = r.nextInt (5);
            p.steps[(size_t) r.nextInt (64)].on = true;
            lab.setPattern (p);
        }
        if (a == 22 && ! bl.empty())
        {
            auto& b = bl[(size_t) r.nextInt ((int) bl.size())];
            if (! b.params.empty())
                lab.setLane (
                    { b.id, r.nextInt ((int) b.params.size()) }, { { 0.1f, r.nextFloat() }, { 0.8f, r.nextFloat() } });
        }
        if (a == 23)
            lab.setSource ((SourceKind) r.nextInt (4));
        if (a == 24)
        {
            lab.key (30 + r.nextInt (40), 0.8f, true);
            lab.setDirect (r.nextBool());
        }
        if (a == 25)
        {
            if (r.nextInt (5) == 0)
                lab.removeTrack (r.nextInt (16));
            else
                lab.play (r.nextBool());
        }
        if (a == 26)
            lab.varySteps (r.nextInt (4) == 0, r.nextFloat());
        if (a == 27 && ! bl.empty())
        {
            const auto& g = generators()[(size_t) r.nextInt ((int) generators().size())];
            if (g.id)
                lab.generateSteps (g.id, { bl[0].id, 0 });
        }
        if (a >= 28 && a <= 30 && ! bl.empty())
        {
            auto& b = bl[(size_t) r.nextInt ((int) bl.size())];
            if (! b.params.empty())
            {
                const int k = r.nextInt ((int) b.params.size());
                lab.lockSteps (
                    { r.nextInt (16), r.nextInt (16) }, { b.id, k }, b.params[(size_t) k].fromNorm (r.nextFloat()));
                st.lockParam = { b.id, k };
            }
        }
        if (a == 31 && lab.current())
        {
            auto p = lab.current()->patterns[(size_t) lab.variant()];
            for (int k = 0; k < 6; ++k)
            {
                auto& s = p.steps[(size_t) r.nextInt (32)];
                s.on = true;
                s.cond = r.nextInt (conditionNames().size());
                s.prob = 30 + r.nextInt (71);
                s.slide = r.nextBool();
                s.retrig = 1 + r.nextInt (8);
                s.micro = r.nextInt (47) - 23;
            }
            if (! bl.empty())
                p.lfo = { r.nextInt (6), r.nextInt (10), r.nextInt (3), r.nextInt (201) - 100, { bl[0].id, 0 } };
            p.arp = { r.nextInt (6), r.nextInt (6), 1 + r.nextInt (4), 5 + r.nextInt (96), r.nextBool(),
                { r.nextInt (24), 7, kNoChord } };
            p.length = 1 + r.nextInt (64);
            lab.setPattern (p);
        }
        if (a == 32)
            lab.core.fill = r.nextBool();
        if (a == 33)
        {
            lab.setRecording (r.nextBool());
            st.hold (r.nextInt (16));
            lab.keepVariant (r.nextInt (8));
        }
        if (a >= 34)
        {
            // la table de mixage : n'importe quel reglage, n'importe quand
            st.mixing = r.nextBool();
            lab.setMix (r.nextInt (16),
                [&r] (Track& t)
                {
                    t.gainDb = r.nextFloat() * 66 - 60;
                    t.pan = r.nextFloat() * 2 - 1;
                    t.sendA = r.nextFloat();
                    t.sendB = r.nextFloat();
                    t.tone = { 20 + r.nextFloat() * 980, 1000 + r.nextFloat() * 19000, r.nextFloat() * 30 - 15,
                        r.nextFloat() * 30 - 15, r.nextFloat() * 30 - 15 };
                });
            lab.setBus (r.nextInt (2),
                [&r] (BusState& b)
                {
                    b.db = r.nextFloat() * 66 - 60;
                    b.tone.lowCut = 20 + r.nextFloat() * 980;
                });
            lab.setMasterSettings (
                [&r] (Project& p)
                {
                    p.limiterLoud = r.nextBool();
                    p.pushDb = r.nextFloat() * 12;
                });
            if (r.nextInt (4) == 0)
                lab.levelAll();
        }
        fuzzMotion (lab, r, bl);
        fuzzScreen (st, r);
        ed->root.refresh();
        if (i % 9 == 0)
            ed->createComponentSnapshot (ed->getLocalBounds(), true, 0.6f);
        pump (15 + r.nextInt (120));
    }
    lab.setDirect (false);
    lab.play (false);
    pump (200);
    quit = true;
    audio.join(); // settle fait avancer le son lui-meme : jamais deux fils a la fois
    CHECK (settle (lab, 400000), "les calculs ne finissent pas apres l'essai");
    CHECK (! bad, "son invalide pendant l'essai");
    CHECK (worst < 1.01f, "le limiteur laisse passer " << worst);
    std::cout << "Essai de resistance : " << steps << " actions, " << blocks << " blocs, crete " << worst << std::endl;
}
