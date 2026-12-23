// Tests de PROTEON : tirage, sequence, rendu, comparaison au moteur RANDOMIZER X d'origine.
#include "../src/Editor.h"
#include <iostream>
#include <thread>
using namespace proteon;
static int failures = 0;
#define CHECK(x, msg) do { if (! (x)) { ++failures; std::cout << "ECHEC : " << msg << std::endl; } } while (0)

static RenderRequest request (const Project& p, int t, int v)
{
    RenderRequest q;
    q.c = std::make_unique<Construction> (*p.tracks[(size_t) t].c);
    q.helpers = helperPatterns (p, *q.c);
    q.track = t; q.variant = v; q.bpm = p.bpm;
    return q;
}

static void testCatalog()
{
    int modular = 0, rx = 0, usable = 0;
    std::atomic<bool> no { false };
    for (auto& i : catalog())
    {
        (i.origin == Origin::Modular ? modular : rx)++;
        if (! i.insertable) continue;
        ++usable;
        auto m = createModule (i.type, {});
        CHECK (m != nullptr, "module absent " << i.type);
        if (! m) continue;
        m->prepare (48000);
        double sum = 0; bool finite = true;
        juce::Random r (4);
        BlockCtx c; c.playing = true; c.gate = true;
        for (int b = 0; b < 1500; ++b)
        {
            float L[kBlock], R[kBlock];
            for (int k = 0; k < kBlock; ++k) { L[k] = R[k] = 0.3f * std::sin (0.02f * (float) (b * kBlock + k)) + 0.05f * (r.nextFloat() - 0.5f); }
            c.pos16 = b * kBlock * 120 / 15.0 / 48000; c.strike = b == 0;
            m->process (L, R, kBlock, c);
            for (int k = 0; k < kBlock; ++k) { finite &= std::isfinite (L[k]) && std::isfinite (R[k]); sum += std::abs (L[k]); }
        }
        CHECK (finite, "son invalide " << i.type);
        CHECK (sum / (1500 * kBlock) > 1e-5, "silence " << i.type);
        CHECK (sum / (1500 * kBlock) < 4, "niveau demesure " << i.type << " " << sum / (1500 * kBlock));
    }
    std::cout << "Catalogue : " << modular << " MODULAR, " << rx << " RANDOMIZER X, " << usable << " inserables" << std::endl;
    CHECK (modular == 29, "29 types MODULAR attendus");
    CHECK (rx == 84, "84 types RX attendus");
}

static void testSequence()
{
    // toutes les notes sortent, au bon endroit, quel que soit le point de depart
    Pattern p; p.length = 16;
    for (int i : { 0, 4, 7, 8 }) { p.steps[(size_t) i].on = true; p.steps[(size_t) i].note = 40 + i; }
    p.steps[7].slide = true; p.steps[8].retrig = 2;
    for (double start : { 0.0, 16.0, 4.0, 1600.0 })
    {
        SequencePlayer s; s.setPattern (p);
        std::vector<std::pair<double, int>> on; int off = 0, legato = 0;
        const double inc = 130 / 15.0 / 48000; double pos = start; NoteEv e[24];
        for (int b = 0; pos < start + 31.9; ++b)
        {
            const int n = s.process (pos, 32, 48000, 130, true, e, 24);
            for (int i = 0; i < n; ++i) if (e[i].on) { on.emplace_back (pos + e[i].offset * inc - start, e[i].note); legato += e[i].legato; } else ++off;
            pos += 32 * inc;
        }
        CHECK (on.size() == 10, "notes attendues 10, recues " << on.size() << " depart " << start);
        if (! on.empty()) CHECK (on[0].first < 0.02, "premiere note en retard " << on[0].first << " depart " << start);
        CHECK (legato == 2, "glisses " << legato);
        CHECK (off >= 9, "fins de note " << off);
    }
}

static void testDraws (int seeds)
{
    std::atomic<bool> no { false };
    double seconds = 0, audio = 0; int rendered = 0, silent = 0;
    std::map<String, int> types;
    for (auto& st : styles())
        for (int s = 1; s <= seeds; ++s)
        {
            Project p;
            drawSong (p, { st.id, (juce::uint32) (s * 7919) });
            int n = 0;
            for (int t = 0; t < kTracks; ++t)
            {
                auto& tr = p.tracks[(size_t) t];
                if (! tr.c) continue;
                ++n;
                auto a = renderAsset (request (p, t, 0), no);
                int onsets = 0;
                const float ref = rxReferenceDb (p, tr.part, 0, a->len16, onsets);
                int mine = 0;
                const auto& pat = tr.c->patterns[0];
                for (int k = 0; k < 64; ++k) { const auto& x = pat.steps[(size_t) (k % pat.length)]; if (x.on) mine += x.retrig; }
                types[rxNoteType (*tr.c)]++;
                ++rendered; seconds += a->renderSeconds; audio += a->audio.getNumSamples() / a->rate;
                if (a->rmsDb < -70) ++silent;
                const bool bad = std::abs (a->rmsDb - ref) > 3 && std::max (a->rmsDb, ref) > -55;
                if (bad || a->renderSeconds > 6)
                    std::cout << st.id << " graine " << s << " " << tr.c->role << " (" << rxNoteType (*tr.c) << ") PROTEON " << a->rmsDb << " dB, original " << ref << " dB, notes " << mine << "/" << onsets
                              << " long " << pat.length << " len16 " << a->len16 << " rendu " << a->renderSeconds << " s" << (tr.c->driven ? "" : " tenu") << std::endl;
                CHECK (std::isfinite (a->rmsDb), "rendu invalide");
            }
            CHECK (n >= 3, "tirage trop pauvre " << st.id);
        }
    std::cout << rendered << " sons rendus, " << silent << " muets, " << audio / seconds << " x le temps reel, " << seconds / rendered << " s par son" << std::endl;
    for (auto& [k, v] : types) std::cout << "  " << k << " " << v << std::endl;
}

static void testSave()
{
    Project p;
    drawSong (p, { "TECHNO_SUEDE", 42 });
    p.tracks[0].c->chain.push_back (makeInst (p, "modular.granular"));
    p.tracks[0].c->chain.push_back (makeRack (p, { "rx.DIST", "rx.PHASER", "rx.DELAY" }, "Trio"));
    const auto text = juce::JSON::toString (p.toVar());
    Project q; String err;
    CHECK (q.fromVar (juce::JSON::parse (text), err), "relecture " << err);
    const auto again = juce::JSON::toString (q.toVar());
    if (again != text) { int k = 0; while (text[k] == again[k]) ++k; std::cout << text.substring (k - 80, k + 60) << "\n---\n" << again.substring (k - 80, k + 60) << std::endl; }
    CHECK (again == text, "le projet relu differe");
    std::atomic<bool> no { false };
    for (int t : { 0, 1 })
    {
        auto a = renderAsset (request (p, t, 0), no), b = renderAsset (request (q, t, 0), no);
        CHECK (std::abs (a->rmsDb - b->rmsDb) < 0.5, "son relu different " << a->rmsDb << " " << b->rmsDb);
    }
    std::cout << "Projet : " << text.length() / 1024 << " Ko" << std::endl;
}

static float listen (Lab& lab, double seconds, std::vector<float>* keep = nullptr, bool realtime = false)
{
    float l[256], r[256]; double sum = 0; int n = 0;
    for (int k = 0; k < seconds * 48000 / 256; ++k)
    {
        lab.core.process (l, r, 256);
        for (int i = 0; i < 256; ++i) { sum += l[i] * l[i]; ++n; if (keep) keep->push_back (l[i]); if (! std::isfinite (l[i])) { ++failures; return -999; } }
        if (k % 6 == 0) { lab.forceTick(); if (realtime) juce::Thread::sleep (2); }
    }
    return (float) (10 * std::log10 (sum / n + 1e-12));
}
static bool settle (Lab& lab, int ms = 120000)
{
    const auto t0 = juce::Time::getMillisecondCounter();
    float l[256], r[256];
    while (juce::Time::getMillisecondCounter() - t0 < (juce::uint32) ms) { lab.forceTick(); lab.core.process (l, r, 256); if (lab.allReady()) return true; juce::Thread::sleep (2); }
    return false;
}
static float jump (const std::vector<float>& x) { float m = 0; for (size_t i = 2; i < x.size(); ++i) m = std::max (m, std::abs (x[i] - 2 * x[i - 1] + x[i - 2])); return m; }

static void testLab()
{
    Lab lab;
    lab.prepare (48000);
    lab.draw.styleId = "INDUS_TECHNO";
    lab.hybrid = { 0.9f, 0.5f, 0.6f };
    for (int round = 0; round < 3; ++round)
    {
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        lab.random();
        lab.play (true);
        double first = 0;
        while (first == 0 && juce::Time::getMillisecondCounterHiRes() - t0 < 60000) { lab.forceTick(); juce::Thread::sleep (1); for (int t = 0; t < kTracks; ++t) if (lab.project.tracks[(size_t) t].assets[0]) first = juce::Time::getMillisecondCounterHiRes() - t0; }
        CHECK (settle (lab), "les rendus ne finissent pas");
        int n = 0; for (auto& t : lab.project.tracks) n += t.c != nullptr;
        const float db = listen (lab, 8);
        std::cout << "Tirage : " << n << " pistes, premier son " << (int) first << " ms, complet " << (int) (juce::Time::getMillisecondCounterHiRes() - t0) << " ms, mix " << db << " dB, crete " << lab.core.masterPeak[0] << std::endl;
        CHECK (db > -35 && db < -5, "niveau du mix " << db);
    }
    for (int t = 0; t < kTracks; ++t) if (auto& c = lab.project.tracks[(size_t) t].c) std::cout << "  " << lab.project.tracks[(size_t) t].name << " niveau " << c->trimDb << " : " << c->sheet.notes.joinIntoString (" ") << std::endl;

    // edition : le direct prend la place du clip, puis un nouveau rendu le remplace
    lab.select (1);
    const auto blocks = blocksOf (*lab.current());
    std::vector<float> x;
    listen (lab, 1, &x);
    const float calm = jump (x); x.clear();
    lab.set ({ blocks[0].id, blocks[0].face[0] }, blocks[0].params[(size_t) blocks[0].face[0]].fromNorm (0.6f));
    CHECK (lab.liveActive(), "le direct ne demarre pas");
    listen (lab, 1, &x, true);
    CHECK (lab.core.liveTrack == 1, "piste en direct absente");
    lab.addModule ("modular.granular"); lab.addRack (2);
    listen (lab, 1, &x, true);
    CHECK (lab.cell (1, 0) == Lab::Cell::Stale, "clip perime non signale");
    lab.setDirect (false);
    CHECK (settle (lab), "pas de nouveau rendu");
    CHECK (lab.cell (1, 0) == Lab::Cell::Ready, "clip pas a jour");
    listen (lab, 1, &x);
    std::cout << "Raccords : saut max " << jump (x) << " (repos " << calm << ")" << std::endl;
    lab.undo(); lab.undo();
    CHECK (settle (lab), "annulation");
    CHECK (lab.current()->chain.size() + 2 >= 2, "chaine");

    // tempo : vitesse variable puis nouveaux rendus
    lab.setBpm (lab.project.bpm + 7); listen (lab, 1);
    juce::Thread::sleep (500);
    CHECK (settle (lab), "tempo");
    // variantes et arrangement
    lab.launchRow (2); CHECK (settle (lab), "variante C"); CHECK (listen (lab, 4) > -45, "variante C muette");
    lab.setLength (32); lab.structure(); lab.setArrangement (true);
    CHECK (settle (lab), "arrangement");
    CHECK (listen (lab, 20) > -45, "arrangement muet");
    // fichiers
    const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("proteon_test");
    dir.deleteRecursively(); dir.createDirectory();
    CHECK (lab.save (dir.getChildFile ("essai.proteon")).wasOk(), "enregistrement");
    CHECK (lab.exportMix (dir.getChildFile ("mix.wav")).wasOk(), "export du mix");
    int count = 0;
    CHECK (lab.exportLoops (dir.getChildFile ("boucles"), count).wasOk() && count > 5, "export des boucles");
    Lab other; other.prepare (48000);
    const auto opened = other.open (dir.getChildFile ("essai.proteon"));
    CHECK (opened.wasOk(), "ouverture " << opened.getErrorMessage());
    CHECK (other.allReady() || other.cell (0, other.project.tracks[0].variant) == Lab::Cell::Ready, "rendus non retrouves");
    juce::AudioFormatManager fm; fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (dir.getChildFile ("mix.wav")));
    juce::Range<float> range[2]; if (r) r->readMaxLevels (0, r->lengthInSamples, range, 2);
    std::cout << "Export : " << count << " boucles, mix " << (r ? r->lengthInSamples / r->sampleRate : 0) << " s, crete " << range[0].getEnd() << std::endl;
    CHECK (range[0].getEnd() > 0.05f, "mix exporte muet");
    // tout deverrouille/verrouille
    lab.setArrangement (false);
    lab.project.tracks[0].locked = true;
    const auto rev = lab.project.tracks[0].revision;
    lab.random();
    CHECK (lab.project.tracks[0].revision == rev, "la piste verrouillee a change");
    lab.redrawSelected(); lab.addTrack ("BASS"); lab.addManual();
    CHECK (settle (lab), "ajouts");
    for (auto k : { SourceKind::Zcr, SourceKind::Wave, SourceKind::Oscillators }) { lab.setSource (k); }
    CHECK (settle (lab), "sources");
}

// Actions au hasard pendant que le son tourne sur son propre fil, interface ouverte
static void fuzz (int steps)
{
    ProteonProcessor proc;
    auto& lab = proc.lab;
    lab.prepare (48000);
    std::unique_ptr<ProteonEditor> ed (dynamic_cast<ProteonEditor*> (proc.createEditor()));
    auto& st = ed->root.st;
    std::atomic<bool> quit { false }, bad { false }; std::atomic<float> worst { 0 }; std::atomic<int> blocks { 0 };
    std::thread audio ([&]
    {
        juce::AudioBuffer<float> b (2, 256); juce::MidiBuffer m;
        while (! quit) { proc.processBlock (b, m); for (int c = 0; c < 2; ++c) for (int i = 0; i < 256; ++i) if (! std::isfinite (b.getSample (c, i))) bad = true; worst = std::max (worst.load(), b.getMagnitude (0, 256)); ++blocks; juce::Thread::sleep (2); }
    });
    juce::Random r (77);
    auto pump = [&] (int ms) { const auto t0 = juce::Time::getMillisecondCounter(); while (juce::Time::getMillisecondCounter() - t0 < (juce::uint32) ms) { lab.forceTick(); ed->root.tickAll(); juce::Thread::sleep (3); } };
    for (int i = 0; i < steps; ++i)
    {
        const int a = i == 0 ? 0 : r.nextInt (26);
        std::vector<BlockView> bl; if (lab.current()) bl = blocksOf (*lab.current());
        if (a == 0 && (i == 0 || r.nextInt (4) == 0)) { lab.draw.styleId = styles()[(size_t) r.nextInt ((int) styles().size())].id; lab.hybrid = { r.nextFloat(), r.nextFloat(), r.nextFloat() }; lab.random(); }
        if (a == 1) lab.redrawSelected();
        if (a == 2) lab.addTrack (roles()[r.nextInt (roles().size())]);
        if (a == 3) lab.select (r.nextInt (16));
        if (a >= 4 && a <= 9 && ! bl.empty()) { auto& b = bl[(size_t) r.nextInt ((int) bl.size())]; if (! b.params.empty()) { const int p = r.nextInt ((int) b.params.size()); lab.set ({ b.id, p }, b.params[(size_t) p].fromNorm (r.nextFloat()), b.params[(size_t) p].rebuild); } }
        if (a == 10) { std::vector<String> t; for (auto& c : catalog()) if (c.insertable) t.push_back (c.type); lab.addModule (t[(size_t) r.nextInt ((int) t.size())]); }
        if (a == 11) lab.addRack (r.nextInt (rackNames().size()));
        if (a == 12 && ! bl.empty()) lab.removeModule (bl[(size_t) r.nextInt ((int) bl.size())].id);
        if (a == 13 && ! bl.empty()) lab.moveModule (bl[(size_t) r.nextInt ((int) bl.size())].id, r.nextBool() ? 1 : -1);
        if (a == 14) lab.launch (r.nextInt (16), r.nextInt (8));
        if (a == 15) lab.launchRow (r.nextInt (8));
        if (a == 16) lab.undo();
        if (a == 17) lab.redo();
        if (a == 18) lab.setArrangement (r.nextBool());
        if (a == 19) lab.structure();
        if (a == 20) lab.setBpm (90 + r.nextInt (80));
        if (a == 21 && lab.current()) { auto p = lab.current()->patterns[(size_t) lab.variant()]; p.length = 1 + r.nextInt (64); p.speed = r.nextInt (5); p.steps[(size_t) r.nextInt (64)].on = true; lab.setPattern (p); }
        if (a == 22 && ! bl.empty()) { auto& b = bl[(size_t) r.nextInt ((int) bl.size())]; if (! b.params.empty()) lab.setLane ({ b.id, r.nextInt ((int) b.params.size()) }, { { 0.1f, r.nextFloat() }, { 0.8f, r.nextFloat() } }); }
        if (a == 23) lab.setSource ((SourceKind) r.nextInt (4));
        if (a == 24) { lab.key (30 + r.nextInt (40), 0.8f, true); lab.setDirect (r.nextBool()); }
        if (a == 25) { if (r.nextInt (5) == 0) lab.removeTrack (r.nextInt (16)); else lab.play (r.nextBool()); }
        st.tab = r.nextInt (5); st.gridArrange = r.nextBool(); st.bank = r.nextBool() ? 8 : 0;
        ed->root.refresh();
        if (i % 9 == 0) ed->createComponentSnapshot (ed->getLocalBounds(), true, 0.6f);
        pump (15 + r.nextInt (120));
    }
    lab.setDirect (false); lab.play (false);
    pump (200);
    CHECK (settle (lab, 400000), "les calculs ne finissent pas apres l'essai");
    quit = true; audio.join();
    CHECK (! bad, "son invalide pendant l'essai");
    CHECK (worst < 1.01f, "le limiteur laisse passer " << worst);
    std::cout << "Essai de resistance : " << steps << " actions, " << blocks << " blocs, crete " << worst << std::endl;
}

// Images de l'interface, pour controler la mise en page
static void screenshots (const juce::File& dir)
{
    ProteonProcessor proc;
    proc.lab.prepare (48000);
    std::unique_ptr<ProteonEditor> ed (dynamic_cast<ProteonEditor*> (proc.createEditor()));
    ed->setSize (1600, 900);
    auto& lab = proc.lab;
    auto& st = ed->root.st;
    auto shot = [&] (const String& n)
    {
        ed->root.refresh(); ed->root.tickAll();
        const auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        juce::FileOutputStream os (dir.getChildFile (n + ".png")); os.setPosition (0); os.truncate();
        juce::PNGImageFormat().writeImageToStream (img, os);
    };
    shot ("0_depart");
    lab.draw.styleId = "INDUS_TECHNO"; lab.hybrid = { 0.8f, 0.6f, 0.4f };
    lab.random(); settle (lab); listen (lab, 3.3f);
    st.tab = 0; shot ("1_recherche");
    lab.select (2); for (auto& m : lab.current()->chain) if (m.type == "rack") st.open.insert (m.id);
    lab.setLane ({ kMacroBlock, 0 }, { { 0, 0.1f }, { 0.3f, 0.7f }, { 0.6f, 0.4f }, { 1, 0.9f } }); settle (lab); listen (lab, 2);
    st.tab = 1; shot ("2_construction");
    st.tab = 2; for (int t = 0; t < kTracks; ++t) if (lab.project.tracks[(size_t) t].c && lab.project.tracks[(size_t) t].c->role == "BASS") lab.select (t); shot ("3_sequence");
    st.tab = 3; shot ("4_macros");
    lab.setArrangement (true); st.gridArrange = true; settle (lab); listen (lab, 6); st.tab = 4; shot ("5_arrangement");
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc > 2 && String (argv[1]) == "images") { screenshots (juce::File (String (argv[2]))); return 0; }
    if (argc > 1 && String (argv[1]) == "fuzz") { fuzz (argc > 2 ? atoi (argv[2]) : 200); std::cout << (failures ? "ECHECS" : "TOUT EST BON") << std::endl; return failures ? 1 : 0; }
    const int seeds = argc > 1 ? atoi (argv[1]) : 1;
    testCatalog();
    testSequence();
    testSave();
    testLab();
    if (seeds > 0) testDraws (seeds);
    std::cout << (failures ? "ECHECS : " + std::to_string (failures) : std::string ("TOUT EST BON")) << std::endl;
    return failures ? 1 : 0;
}
