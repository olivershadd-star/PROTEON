// Tests de PROTEON : tirage, sequence, rendu, comparaison au moteur RANDOMIZER X d'origine.
#include "Outils.h"
int failures = 0;

RenderRequest request (const Project& p, int t, int v)
{
    RenderRequest q;
    q.c = std::make_unique<Construction> (*p.tracks[(size_t) t].c);
    q.context = contextOf (p, t);
    q.track = t;
    q.variant = v;
    q.bpm = p.bpm;
    return q;
}

static void testCatalog ()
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

static void testSequence ()
{
    {
        Pattern p;
        for (auto& s : p.steps)
            CHECK (s == Step() && s.prob == 100 && s.lock[7].t.block == -1, "pas neuf mal initialise");
        std::array<Pattern, 8> many;
        for (auto& q : many)
            for (auto& s : q.steps)
                CHECK (s.vel == 100, "motif neuf");
    }
    // toutes les notes sortent, au bon endroit, quel que soit le point de depart
    Pattern p;
    p.length = 16;
    for (int i : { 0, 4, 7, 8 })
    {
        p.steps[(size_t) i].on = true;
        p.steps[(size_t) i].note = 40 + i;
    }
    p.steps[7].slide = true;
    p.steps[8].retrig = 2;
    for (double start : { 0.0, 16.0, 4.0, 1600.0 })
    {
        SequencePlayer s;
        s.setPattern (p, 64);
        std::vector<std::pair<double, int>> on;
        int off = 0, legato = 0;
        const double inc = 130 / 15.0 / 48000;
        double pos = start;
        NoteEv e[24];
        for (int b = 0; pos < start + 31.9; ++b)
        {
            const int n = s.process (pos, 32, 48000, 130, true, e, 24);
            for (int i = 0; i < n; ++i)
                if (e[i].on)
                {
                    on.emplace_back (pos + e[i].offset * inc - start, e[i].note);
                    legato += e[i].legato;
                }
                else
                    ++off;
            pos += 32 * inc;
        }
        CHECK (on.size() == 10, "notes attendues 10, recues " << on.size() << " depart " << start);
        if (! on.empty())
            CHECK (on[0].first < 0.02, "premiere note en retard " << on[0].first << " depart " << start);
        CHECK (legato == 2, "glisses " << legato);
        CHECK (off >= 9, "fins de note " << off);
    }
}

static std::vector<std::pair<double, int>> play (const Pattern& p, double clip, double from, double len,
    const std::vector<Pattern>* above = nullptr, bool fill = false, int block = 32)
{
    SequencePlayer s;
    s.setPattern (p, clip, above);
    s.setFill (fill);
    std::vector<std::pair<double, int>> on;
    NoteEv e[64];
    const double inc = 120 / 15.0 / 48000;
    int down = 0;
    for (juce::int64 k = 0; k * block * inc < len; ++k)
    {
        const double pos = from + (double) (k * block) * inc;
        const int n = s.process (pos, block, 48000, 120, true, e, 64);
        for (int i = 0; i < n; ++i)
            if (e[i].on)
            {
                on.emplace_back (pos + e[i].offset * inc, e[i].note);
                down += ! e[i].legato;
            }
            else
                --down;
        CHECK (down <= 2 && down >= -1, "notes empilees " << down);
    }
    return on;
}

static void testKinetakt ()
{
    // memes departs que le lecteur KINETAKT : conditions A:B, decalage, swing, roulements, vitesses, longueurs, arpeges
    juce::Random r (5);
    int compared = 0, wrong = 0;
    for (int round = 0; round < 400; ++round)
    {
        Pattern p;
        p.length = 1 + r.nextInt (32);
        p.speed = r.nextInt (4);
        p.swing = 50 + r.nextInt (31);
        const bool arp = round % 4 == 0;
        if (arp)
        {
            static const int modes[] = { 1, 2, 3, 5 };
            p.arp.mode = modes[r.nextInt (4)];
            p.arp.speed = r.nextInt (6);
            p.arp.octaves = 1 + r.nextInt (3);
            p.arp.hold = false;
            p.arp.notes = { 3, r.nextBool() ? 7 : kNoChord, kNoChord };
            p.swing = 50;
        }
        for (int i = 0; i < p.length; ++i)
        {
            auto& st = p.steps[(size_t) i];
            st.on = r.nextFloat() < 0.45f;
            st.note = 30 + r.nextInt (40);
            st.vel = 100;
            if (! arp)
            {
                st.micro = r.nextInt (6) == 0 ? r.nextInt (12) : 0;
                st.retrig = r.nextInt (5) == 0 ? 1 + r.nextInt (8) : 1;
            }
            if (r.nextInt (4) == 0)
                st.cond = condCycles + r.nextInt (9);
        }
        const double clip =
            clipLength (p, p.lengthIn16() * std::max (1.0, std::ceil (64 / p.lengthIn16() - 1e-9)), nullptr);
        if (! arp && std::llround (clip * speedFactor (p.speed)) % 2)
            continue; // le swing d'un tour impair ne boucle pas pareil
        auto a = play (p, clip, 0, clip), b = kinetaktReference (p, clip);
        for (auto* x : { &a, &b })
            while (! x->empty() && x->back().first > clip - 0.01)
                x->pop_back(); // la note du tour suivant ne compte pas
        if (! arp)
        {
            // une seule voix : un roulement encore en cours s'arrete quand la note suivante part
            auto known = [&] (const std::pair<double, int>& x)
            {
                for (auto& y : b)
                    if (std::abs (x.first - y.first) < 0.002 && x.second == y.second)
                        return true;
                return false;
            };
            for (auto& x : a)
                if (! known (x))
                    ++wrong;
            if (p.swing == 50)
            {
                bool plain = true;
                for (auto& st : p.steps)
                    plain &= st.micro == 0;
                if (plain && a.size() != b.size())
                    ++wrong;
            }
        }
        else
        {
            if (a.size() != b.size())
                ++wrong;
            else
                for (size_t i = 0; i < a.size(); ++i)
                    if (std::abs (a[i].first - b[i].first) > 0.002 || a[i].second != b[i].second)
                    {
                        ++wrong;
                        break;
                    }
        }
        ++compared;
    }
    CHECK (wrong == 0, wrong << " ecarts avec KINETAKT");
    std::cout << "KINETAKT : " << compared << " motifs compares, " << wrong << " ecarts" << std::endl;

    auto at = [] (std::initializer_list<int> on)
    {
        Pattern p;
        for (int i : on)
            p.steps[(size_t) i].on = true;
        return p;
    };
    // FILL
    auto p = at ({ 0, 4, 8 });
    p.steps[4].cond = condFill;
    p.steps[8].cond = condNotFill;
    CHECK (play (p, 64, 0, 16).size() == 2 && play (p, 64, 0, 16, nullptr, true).size() == 2, "FILL");
    CHECK (std::abs (play (p, 64, 0, 16, nullptr, true)[1].first - 4) < 0.01, "FILL joue le mauvais pas");
    // PRE et !PRE : l'un ou l'autre, jamais les deux
    p = at ({ 0, 4, 8, 12 });
    p.steps[4].prob = 50;
    p.steps[8].cond = condPre;
    p.steps[12].cond = condNotPre;
    int pre = 0, not_ = 0, base = 0;
    for (auto& x : play (p, 256, 0, 256))
    {
        const int k = (int) std::lround (x.first) % 16;
        base += k == 4;
        pre += k == 8;
        not_ += k == 12;
    }
    CHECK (pre == base && not_ == 16 - base && base > 2 && base < 14, "PRE " << base << " " << pre << " " << not_);
    // NEI ecoute la voisine
    auto up = at ({ 0, 2 });
    up.steps[2].cond = condCycles + 1; // 2:2
    p = at ({ 4 });
    p.steps[4].cond = condNei;
    const std::vector<Pattern> above { up };
    CHECK (play (p, 64, 0, 64, &above).size() == 2, "NEI " << play (p, 64, 0, 64, &above).size());
    p.steps[4].cond = condNotNei;
    CHECK (play (p, 64, 0, 64, &above).size() == 2, "!NEI");
    p.steps[4].cond = condFirst;
    CHECK (play (p, 64, 0, 128).size() == 2, "1ST");
    // le hasard ne depend que de la position : meme jeu en direct, en boucle, et avec d'autres tailles de bloc
    p = at ({ 0, 1, 2, 3, 5, 7, 8, 11, 13, 15 });
    for (auto& st : p.steps)
        st.prob = 55;
    const double clip = clipLength (p, 64, nullptr);
    CHECK (clip == 128, "boucle du hasard " << clip);
    const auto one = play (p, clip, 0, clip), two = play (p, clip, clip, clip),
               late = play (p, clip, 37.3, clip - 37.3), wide = play (p, clip, 0, clip, nullptr, false, 128);
    CHECK (one.size() == two.size() && one.size() == wide.size(), "hasard different au tour suivant");
    size_t from = 0;
    while (from < one.size() && one[from].first < 37.3)
        ++from;
    CHECK (late.size() == one.size() - from || late.size() == one.size() - from + 1, "depart au milieu");
    bool turns = false;
    for (auto& x : one)
        if (x.first < 64)
        {
            bool again = false;
            for (auto& y : one)
                again |= std::abs (y.first - x.first - 64) < 0.01;
            turns |= ! again;
        }
    CHECK (turns, "le hasard ne change pas d'un tour a l'autre");
    // une note longue est reprise quand on arrive au milieu
    p = at ({ 0 });
    p.length = 64;
    p.steps[0].len = 64;
    CHECK (play (p, 64, 24, 8).size() == 1, "note longue non reprise");
    // toutes les longueurs de boucle restent raisonnables
    for (int c = 0; c < conditionNames().size(); ++c)
        for (int len : { 1, 7, 16, 33, 64 })
            for (int sp = 0; sp < 5; ++sp)
            {
                Pattern q = at ({ 0 });
                q.length = len;
                q.speed = sp;
                q.steps[0].cond = c;
                const double x =
                    clipLength (q, q.lengthIn16() * std::max (1.0, std::ceil (64 / q.lengthIn16() - 1e-9)), &above);
                CHECK (x > 0 && x <= 256.001, "boucle " << x);
            }
}

static float bandDb (const AssetPtr& a, double from16, double to16)
{
    const double per = a->audio.getNumSamples() / a->len16;
    const int s = (int) (from16 * per), n = (int) ((to16 - from16) * per);
    return juce::Decibels::gainToDecibels (a->audio.getRMSLevel (0, s, n), -120.0f);
}

static void testLocks ()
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

static void testVary (int seeds)
{
    std::atomic<bool> no { false };
    int made = 0, silent = 0, wild = 0, same = 0;
    double seconds = 0;
    for (auto& st : styles())
        for (int s = 1; s <= seeds; ++s)
        {
            Project p;
            drawSong (p, { st.id, (juce::uint32) (s * 104729) });
            juce::Random r (s * 31 + 7);
            for (int t = 0; t < kTracks; ++t)
            {
                auto& tr = p.tracks[(size_t) t];
                if (! tr.c)
                    continue;
                hybridize (p, t, {}, (juce::uint32) s);
                auto& c = *tr.c;
                const auto source = c.patterns[0];
                const auto choices = lockChoices (c, 0);
                const auto ref = renderAsset (request (p, t, 0), no);
                for (int v = 1; v < kVariants; ++v)
                    for (float amount : { 0.1f, 0.5f, 1.0f })
                    {
                        const auto q = vary (source, v, amount, choices, ! c.driven, r);
                        auto x = q;
                        x.seed = source.seed;
                        if (x == source)
                            ++same;
                        int on = 0;
                        for (int i = 0; i < q.length; ++i)
                        {
                            const auto& e = q.steps[(size_t) i];
                            on += e.on;
                            CHECK (e.locks <= kMaxLocks && e.note >= 0 && e.note < 128 && e.vel > 0 && e.vel < 128
                                       && e.len >= 1,
                                "pas hors limites");
                        }
                        int before = 0;
                        for (int i = 0; i < source.length; ++i)
                            before += source.steps[(size_t) i].on;
                        CHECK (on > 0 || before == 0, "variation vide " << st.id << " " << c.role << " " << v);
                        ++made;
                        if ((made + v) % 23)
                            continue;
                        c.patterns[(size_t) v] = q;
                        const auto a = renderAsset (request (p, t, v), no);
                        seconds += a->renderSeconds;
                        CHECK (std::isfinite (a->rmsDb), "variation invalide");
                        if (ref->rmsDb > -60 && a->rmsDb < -75)
                            ++silent;
                        if (a->peakDb > ref->peakDb + 18 && a->peakDb > 0)
                        {
                            ++wild;
                            std::cout << "  fort : " << st.id << " " << c.role << " " << v << " " << ref->peakDb
                                      << " > " << a->peakDb << std::endl;
                        }
                    }
            }
        }
    CHECK (same == 0, same << " variations identiques");
    CHECK (silent <= made / 23 / 20 + 1, silent << " variations muettes");
    std::cout << "VARIER : " << made << " variations, " << same << " identiques, " << silent << " muettes, " << wild
              << " trop fortes" << std::endl;
}

static void testDraws (int seeds)
{
    std::atomic<bool> no { false };
    double seconds = 0, audio = 0;
    int rendered = 0, silent = 0;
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
                if (! tr.c)
                    continue;
                ++n;
                auto a = renderAsset (request (p, t, 0), no);
                int onsets = 0;
                const float ref = rxReferenceDb (p, tr.part, 0, a->len16, onsets);
                int mine = 0;
                const auto& pat = tr.c->patterns[0];
                for (int k = 0; k < 64; ++k)
                {
                    const auto& x = pat.steps[(size_t) (k % pat.length)];
                    if (x.on)
                        mine += x.retrig;
                }
                types[rxNoteType (*tr.c)]++;
                ++rendered;
                seconds += a->renderSeconds;
                audio += a->audio.getNumSamples() / a->rate;
                if (a->rmsDb < -70)
                    ++silent;
                const bool bad = std::abs (a->rmsDb - ref) > 3 && std::max (a->rmsDb, ref) > -55;
                if (bad || a->renderSeconds > 6)
                    std::cout << st.id << " graine " << s << " " << tr.c->role << " (" << rxNoteType (*tr.c)
                              << ") PROTEON " << a->rmsDb << " dB, original " << ref << " dB, notes " << mine << "/"
                              << onsets << " long " << pat.length << " len16 " << a->len16 << " rendu "
                              << a->renderSeconds << " s" << (tr.c->driven ? "" : " tenu") << std::endl;
                CHECK (std::isfinite (a->rmsDb), "rendu invalide");
            }
            CHECK (n >= 3, "tirage trop pauvre " << st.id);
        }
    std::cout << rendered << " sons rendus, " << silent << " muets, " << audio / seconds << " x le temps reel, "
              << seconds / rendered << " s par son" << std::endl;
    for (auto& [k, v] : types)
        std::cout << "  " << k << " " << v << std::endl;
}

static void testSave ()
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
    {
        // un projet de la 0.1.0 (sans locks, LFO ni arpege) s'ouvre toujours
        auto old = juce::JSON::parse (text);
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

float listen (Lab& lab, double seconds, std::vector<float>* keep, bool realtime)
{
    float l[256], r[256];
    double sum = 0;
    int n = 0;
    for (int k = 0; k < seconds * 48000 / 256; ++k)
    {
        lab.core.process (l, r, 256);
        for (int i = 0; i < 256; ++i)
        {
            sum += l[i] * l[i];
            ++n;
            if (keep)
                keep->push_back (l[i]);
            if (! std::isfinite (l[i]))
            {
                ++failures;
                return -999;
            }
        }
        if (k % 6 == 0)
        {
            lab.forceTick();
            if (realtime)
                juce::Thread::sleep (2);
        }
    }
    return (float) (10 * std::log10 (sum / n + 1e-12));
}

bool settle (Lab& lab, int ms)
{
    const auto t0 = juce::Time::getMillisecondCounter();
    float l[256], r[256];
    while (juce::Time::getMillisecondCounter() - t0 < (juce::uint32) ms)
    {
        lab.forceTick();
        lab.core.process (l, r, 256);
        if (lab.allReady())
            return true;
        juce::Thread::sleep (2);
    }
    return false;
}

static float jump (const std::vector<float>& x)
{
    float m = 0;
    for (size_t i = 2; i < x.size(); ++i)
        m = std::max (m, std::abs (x[i] - 2 * x[i - 1] + x[i - 2]));
    return m;
}

static void testLab ()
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
static void fuzz (int steps)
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
        const int a = i == 0 ? 0 : r.nextInt (34);
        std::vector<BlockView> bl;
        if (lab.current())
            bl = blocksOf (*lab.current());
        if (a == 0 && (i == 0 || r.nextInt (4) == 0))
        {
            lab.draw.styleId = styles()[(size_t) r.nextInt ((int) styles().size())].id;
            lab.hybrid = { r.nextFloat(), r.nextFloat(), r.nextFloat() };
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
        st.side = r.nextInt (4);
        st.tab = r.nextInt (5);
        st.gridArrange = r.nextBool();
        st.bank = r.nextBool() ? 8 : 0;
        ed->root.refresh();
        if (i % 9 == 0)
            ed->createComponentSnapshot (ed->getLocalBounds(), true, 0.6f);
        pump (15 + r.nextInt (120));
    }
    lab.setDirect (false);
    lab.play (false);
    pump (200);
    CHECK (settle (lab, 400000), "les calculs ne finissent pas apres l'essai");
    quit = true;
    audio.join();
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
        ed->root.refresh();
        ed->root.tickAll();
        const auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        juce::FileOutputStream os (dir.getChildFile (n + ".png"));
        os.setPosition (0);
        os.truncate();
        juce::PNGImageFormat().writeImageToStream (img, os);
    };
    shot ("0_depart");
    lab.draw.styleId = "INDUS_TECHNO";
    lab.hybrid = { 0.8f, 0.6f, 0.4f };
    lab.random();
    settle (lab);
    listen (lab, 3.3f);
    st.tab = 0;
    shot ("1_recherche");
    lab.select (2);
    for (auto& m : lab.current()->chain)
        if (m.type == "rack")
            st.open.insert (m.id);
    lab.setLane ({ kMacroBlock, 0 }, { { 0, 0.1f }, { 0.3f, 0.7f }, { 0.6f, 0.4f }, { 1, 0.9f } });
    settle (lab);
    listen (lab, 2);
    st.tab = 1;
    shot ("2_construction");
    st.tab = 2;
    for (int t = 0; t < kTracks; ++t)
        if (lab.project.tracks[(size_t) t].c && lab.project.tracks[(size_t) t].c->role == "BASS")
            lab.select (t);
    shot ("3_sequence");
    {
        auto p = lab.current()->patterns[0];
        p.length = 16;
        p.speed = 1;
        for (int i : { 0, 4, 6, 10, 12 })
        {
            auto& s = p.steps[(size_t) i];
            s.on = true;
            s.note = 36 + (i == 6 ? 3 : (i == 10 ? 1 : 0));
            s.len = 1;
        }
        p.steps[6].cond = conditionNames().indexOf ("1:4");
        p.steps[6].retrig = 3;
        p.steps[10].prob = 75;
        p.steps[12].cond = condNotFill;
        std::vector<Target> ts;
        for (auto& c : lockChoices (*lab.current(), 0))
            ts.push_back (c.t);
        for (int i : { 0, 4, 6, 8, 10, 12 })
            p.steps[(size_t) i].setLock (ts[0], 0.2f + 0.05f * (float) i);
        for (size_t k = 1; k < 4 && k < ts.size(); ++k)
            p.steps[6].setLock (ts[k], 0.3f * (float) k);
        p.lfo = { 0, 6, 0, 45, ts[1] };
        p.arp = { 3, 1, 2, 60, true, { 3, 7, 12 } };
        lab.setPattern (p);
        st.lockParam = ts[0];
        st.step = 6;
        lab.setDirect (false);
        settle (lab);
        listen (lab, 1);
        lab.keepVariant (2);
        shot ("3a_trig");
        st.hold (6);
        st.side = 1;
        shot ("3b_locks");
        st.held.clear();
        st.side = 2;
        shot ("3c_lfo");
        st.side = 3;
        shot ("3d_arp");
        st.side = 0;
        p.arp = {};
        lab.setPattern (p);
        lab.setDirect (false);
        for (int t = 0; t < kTracks; ++t)
            if (lab.project.tracks[(size_t) t].c && ! lab.project.tracks[(size_t) t].c->driven)
            {
                lab.select (t);
                st.side = 1;
                shot ("3e_tenu");
                break;
            }
        lab.varySteps (true, 0.5f);
        settle (lab);
        lab.launchRow (1);
        settle (lab);
        listen (lab, 3);
        shot ("3f_varier");
        st.side = 0;
    }
    st.tab = 3;
    shot ("4_macros");
    lab.setArrangement (true);
    st.gridArrange = true;
    settle (lab);
    listen (lab, 6);
    st.tab = 4;
    shot ("5_arrangement");
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc > 2 && String (argv[1]) == "images")
    {
        screenshots (juce::File (String (argv[2])));
        return 0;
    }
    if (argc > 2 && String (argv[1]) == "empreinte")
    {
        fingerprint (juce::File (String (argv[2])));
        return 0;
    }
    if (argc > 1 && String (argv[1]) == "fuzz")
    {
        fuzz (argc > 2 ? atoi (argv[2]) : 200);
        std::cout << (failures ? "ECHECS" : "TOUT EST BON") << std::endl;
        return failures ? 1 : 0;
    }
    const int seeds = argc > 1 ? atoi (argv[1]) : 1;
    testCatalog();
    testSequence();
    testKinetakt();
    testLocks();
    testSave();
    testVary (std::max (1, seeds));
    testLab();
    if (seeds > 0)
        testDraws (seeds);
    std::cout << (failures ? "ECHECS : " + std::to_string (failures) : std::string ("TOUT EST BON")) << std::endl;
    return failures ? 1 : 0;
}
