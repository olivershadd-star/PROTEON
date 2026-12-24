// Les pas : conditions, hasard, comparaison au vrai lecteur KINETAKT.
#include "Outils.h"
#include "../src/engines/KinetaktBridge.h"

void testSequence()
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
    const Neighbours* above = nullptr, bool fill = false, int block = 32)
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

void testKinetakt()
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
        const double clip = clipLength (p, p.baseLen16());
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
    const Neighbours above { { up, clipLength (up, 64) } };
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
                const double x = clipLength (q, q.baseLen16(), &above);
                CHECK (x > 0 && x <= 256.001, "boucle " << x);
            }
}

// NEI doit entendre exactement ce que la voisine joue, tour apres tour, meme si sa boucle est plus longue
void testNeighbour()
{
    int longest = 0;
    while (lfoSteps (longest) < 256)
        ++longest;
    int asked = 0, wrong = 0;
    for (int kind = 0; kind < 4; ++kind) // simple, LFO long, harmonie de 16 mesures, voisine de voisine
        for (int seed = 1; seed <= 20; ++seed)
        {
            Project project;
            for (int t = 0; t < 3; ++t)
            {
                auto c = std::make_unique<Construction>();
                auto& p = c->patterns[0];
                p.seed = seed * 10 + t;
                for (int i = t; i < 16; i += 4)
                {
                    p.steps[(size_t) i].on = true;
                    p.steps[(size_t) i].prob = t == 0 ? 50 : 100;
                    p.steps[(size_t) i].cond = t == 0 ? condNone : condNei;
                }
                project.tracks[(size_t) t].c = std::move (c);
            }
            auto& up = *project.tracks[0].c;
            if (kind == 1)
            {
                up.patterns[0].lfo.cycle = longest;
                up.patterns[0].lfo.depth = 50;
                up.patterns[0].lfo.dest = { 1, 0 };
            }
            if (kind == 2)
            {
                up.transpose.assign (16, 0);
                up.harmonyBars = 16;
            }
            const int listener = kind == 3 ? 2 : 1;
            auto heard = [&project] (int t)
            {
                const auto above = project.above (t, 0);
                const auto& c = *project.tracks[(size_t) t].c;
                std::set<int> on;
                for (const auto& [at, note] : play (c.patterns[0], c.clipLen16 (0, &above), 0, 512, &above))
                    on.insert ((int) std::lround (at) - t);
                return on;
            };
            const auto truth = heard (0), copy = heard (listener);
            for (int k = 0; k < 512; k += 4)
            {
                ++asked;
                wrong += truth.count (k) != copy.count (k);
            }
        }
    CHECK (wrong == 0, "NEI n'entend pas sa vraie voisine : " << wrong << " fois sur " << asked);
    std::cout << "NEI : " << asked << " ecoutes de la voisine, " << wrong << " desaccord" << std::endl;
}
