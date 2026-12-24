// Le catalogue, le rendu, les locks, la sauvegarde.
#include "Outils.h"

void testCatalog()
{
    int modular = 0, rx = 0, usable = 0;
    std::atomic<bool> no { false };
    for (auto& i : catalog())
    {
        (i.origin == Origin::Modular ? modular : rx)++;
        if (! i.insertable)
            continue;
        ++usable;
        auto m = createModule (i.type, {});
        CHECK (m != nullptr, "module absent " << i.type);
        if (! m)
            continue;
        m->prepare (48000);
        double sum = 0;
        bool finite = true;
        juce::Random r (4);
        BlockCtx c;
        c.playing = true;
        c.gate = true;
        for (int b = 0; b < 1500; ++b)
        {
            float L[kBlock], R[kBlock];
            for (int k = 0; k < kBlock; ++k)
            {
                L[k] = R[k] = 0.3f * std::sin (0.02f * (float) (b * kBlock + k)) + 0.05f * (r.nextFloat() - 0.5f);
            }
            c.pos16 = b * kBlock * 120 / 15.0 / 48000;
            c.strike = b == 0;
            m->process (L, R, kBlock, c);
            for (int k = 0; k < kBlock; ++k)
            {
                finite &= std::isfinite (L[k]) && std::isfinite (R[k]);
                sum += std::abs (L[k]);
            }
        }
        CHECK (finite, "son invalide " << i.type);
        CHECK (sum / (1500 * kBlock) > 1e-5, "silence " << i.type);
        CHECK (sum / (1500 * kBlock) < 4, "niveau demesure " << i.type << " " << sum / (1500 * kBlock));
    }
    std::cout << "Catalogue : " << modular << " MODULAR, " << rx << " RANDOMIZER X, " << usable << " inserables"
              << std::endl;
    CHECK (modular == 29, "29 types MODULAR attendus");
    CHECK (rx == 84, "84 types RX attendus");
}

static float bandDb (const AssetPtr& a, double from16, double to16)
{
    const double per = a->audio.getNumSamples() / a->len16;
    const int s = (int) (from16 * per), n = (int) ((to16 - from16) * per);
    return juce::Decibels::gainToDecibels (a->audio.getRMSLevel (0, s, n), -120.0f);
}

void testLocks()
{
    // un lock ne touche que son pas, sur chaque famille de reglage
    std::atomic<bool> no { false };
    Project p;
    auto& tr = p.tracks[0];
    tr.c = std::make_unique<Construction>();
    auto& c = *tr.c;
    c.role = "BASS";
    initSource (c, SourceKind::Oscillators);
    c.source = SourceKind::Oscillators;
    c.osc[opAttack] = c.osc[opAttack];
    for (int i : { 0, 4, 8, 12 })
    {
        auto& s = c.patterns[0].steps[(size_t) i];
        s.on = true;
        s.len = 2;
        s.note = 48;
    }
    c.chain.push_back (makeInst (p, "modular.filter"));
    c.chain.push_back (makeRack (p, { "rx.DIST", "rx.PHASER" }, "Duo"));
    const auto blocks = blocksOf (c);
    auto params = [&] (int id)
    {
        for (auto& b : blocks)
            if (b.id == id)
                return b;
        return BlockView();
    };
    c.macros[0].targets.push_back ({ { c.chain[0].id, params (c.chain[0].id).face[0] }, 0.1f, 0.9f });
    const auto plain = renderAsset (request (p, 0, 0), no);
    auto difference = [&] (const AssetPtr& a, double from, double to)
    {
        const double per = plain->audio.getNumSamples() / plain->len16;
        float m = 0;
        for (int i = (int) (from * per); i < (int) (to * per); ++i)
            m = std::max (m, std::abs (a->audio.getSample (0, i) - plain->audio.getSample (0, i)));
        return m;
    };

    struct Case
    {
        const char* name;
        int block;
    };

    int heard = 0;
    for (auto& k : { Case { "oscillateurs", kOscBlock }, Case { "module MODULAR", c.chain[0].id },
             Case { "sous-rack", c.chain[1].id }, Case { "brique RX", c.chain[1].kids[0].id },
             Case { "macro", kMacroBlock } })
    {
        float best = 0;
        int count = 0;
        const auto b = params (k.block);
        for (int i = 0; i < (k.block == kMacroBlock ? 1 : std::min (12, (int) b.params.size())); ++i)
        {
            const Target t { k.block, i };
            if (k.block != kMacroBlock && ! lockable (b.params[(size_t) i], t))
                continue;
            for (float v : { 0.05f, 0.95f })
            {
                c.patterns[0].steps[4].setLock (t, v);
                const auto a = renderAsset (request (p, 0, 0), no);
                best = std::max (best, difference (a, 4.05, 6));
                c.patterns[0].steps[4].removeLock (t);
                ++count;
                CHECK (std::isfinite (a->rmsDb), "lock invalide " << k.name);
            }
        }
        CHECK (best > 0.003f, "lock sans effet : " << k.name << " " << best);
        heard += best > 0.003f;
    }
    // niveau de l'oscillateur A coupe sur un seul pas : les autres ne changent pas
    for (int x : { (int) opLevelA, (int) opLevelB, (int) opSub })
        c.patterns[0].steps[4].setLock ({ kOscBlock, x }, 0);
    c.chain.clear();
    const auto cut = renderAsset (request (p, 0, 0), no);
    for (int bar = 0; bar < 4; ++bar)
        CHECK (bandDb (cut, bar * 16 + 4.3, bar * 16 + 5.6) < bandDb (cut, bar * 16 + 8.3, bar * 16 + 9.6) - 12
                   && std::abs (
                          bandDb (cut, bar * 16 + 0.3, bar * 16 + 1.6) - bandDb (cut, bar * 16 + 8.3, bar * 16 + 9.6))
                          < 3,
            "le lock deborde " << bandDb (cut, bar * 16 + 0.3, bar * 16 + 1.6) << " "
                               << bandDb (cut, bar * 16 + 4.3, bar * 16 + 5.6) << " "
                               << bandDb (cut, bar * 16 + 8.3, bar * 16 + 9.6));
    // LFO de piste
    c.patterns[0].steps[4].clearLocks();
    const auto still = renderAsset (request (p, 0, 0), no);
    c.patterns[0].lfo = { 0, 6, 0, 100, { kOscBlock, opLevelA } };
    const auto moving = renderAsset (request (p, 0, 0), no);
    float d = 0;
    for (int i = 0; i < std::min (still->audio.getNumSamples(), moving->audio.getNumSamples()); ++i)
        d = std::max (d, std::abs (still->audio.getSample (0, i) - moving->audio.getSample (0, i)));
    CHECK (d > 0.01f, "LFO sans effet " << d);
    std::cout << "Locks : " << heard << " familles sur 5 entendues, LFO " << d << std::endl;
}

void testSave()
{
    Project p;
    drawSong (p, { "TECHNO_SUEDE", 42 });
    p.tracks[0].c->chain.push_back (makeInst (p, "modular.granular"));
    {
        auto& m = p.tracks[1].c->patterns[2];
        m.steps[3].setLock ({ kRxBlock, 1 }, 0.25f);
        m.steps[3].setLock ({ kMacroBlock, 2 }, 0.75f);
        m.steps[5].cond = condNei;
        m.lfo = { 3, 4, 1, -40, { kRxBlock, 0 } };
        m.arp = { 3, 2, 2, 70, false, { 3, 7, kNoChord } };
        p.tracks[1].kept = 5;
        p.tracks[1].tone = { 180, 9000, -4, 2, 6 };
        p.buses[0].tone.lowCut = 250;
        p.limiterLoud = true;
        p.ceilingDb = -2;
        p.pushDb = 3;
    }
    p.tracks[0].c->chain.push_back (makeRack (p, { "rx.DIST", "rx.PHASER", "rx.DELAY" }, "Trio"));
    const auto text = juce::JSON::toString (p.toVar());
    Project q;
    String err;
    CHECK (q.fromVar (juce::JSON::parse (text), err), "relecture " << err);
    const auto again = juce::JSON::toString (q.toVar());
    if (again != text)
    {
        int k = 0;
        while (text[k] == again[k])
            ++k;
        std::cout << text.substring (k - 80, k + 60) << "\n---\n" << again.substring (k - 80, k + 60) << std::endl;
    }
    CHECK (again == text, "le projet relu differe");
    for (size_t t = 0; t < kTracks; ++t)
        if (p.tracks[t].c)
            for (size_t v = 0; v < kVariants; ++v)
                CHECK (p.tracks[t].c->patterns[v] == q.tracks[t].c->patterns[v], "motif relu different");
    CHECK (q.tracks[1].kept == 5, "verrous de variantes");
    CHECK (q.tracks[1].tone == p.tracks[1].tone && q.buses[0].tone == p.buses[0].tone && q.limiterLoud
               && q.ceilingDb == -2 && q.pushDb == 3,
        "table de mixage relue differente");
    {
        // un projet de la 0.1.0 (sans locks, LFO ni arpege) s'ouvre toujours
        auto old = juce::JSON::parse (text);
        for (auto* k : { "limiteurFort", "plafond", "pousser" })
            old.getDynamicObject()->removeProperty (k);
        for (auto* list : { "pistes", "bus" })
            for (auto& t : *old[list].getArray())
                t.getDynamicObject()->removeProperty ("filtres");
        for (auto& t : *old["pistes"].getArray())
            if (t.hasProperty ("construction"))
                for (auto& m : *t["construction"]["motifs"].getArray())
                {
                    auto* o = m.getDynamicObject();
                    for (auto* k : { "chance", "lfo", "arpege" })
                        o->removeProperty (k);
                    for (auto& e : *m["pas"].getArray())
                        e.getArray()->resize (11);
                }
        Project was;
        CHECK (was.fromVar (old, err) && was.tracks[0].c->patterns[0].steps == p.tracks[0].c->patterns[0].steps
                   && was.tracks[1].tone == Tone() && was.ceilingDb == -1 && ! was.limiterLoud
                   && ! was.tracks[1].c->patterns[2].lfo.active(),
            "projet 0.1.0 illisible " << err);
    }
    std::atomic<bool> no { false };
    for (int t : { 0, 1 })
    {
        auto a = renderAsset (request (p, t, 0), no), b = renderAsset (request (q, t, 0), no);
        CHECK (std::abs (a->rmsDb - b->rmsDb) < 0.5, "son relu different " << a->rmsDb << " " << b->rmsDb);
    }
    std::cout << "Projet : " << text.length() / 1024 << " Ko" << std::endl;
}
