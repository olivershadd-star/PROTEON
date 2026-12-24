// VARIER, GENERER et les tirages complets.
#include "Outils.h"

void testVary (int seeds)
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

// SALETE a zero : aucun module qui salit ; elle en ajoute de plus en plus
void testDirt()
{
    static const juce::StringArray dirty { "modular.saturation", "modular.waveshaper", "modular.power", "modular.tape",
        "modular.slew", "modular.crusher", "modular.ring", "modular.treemonster", "modular.fxrack", "rx.SHAPER",
        "rx.RINGMOD", "rx.CRUSH", "rx.DIST" };
    std::array<int, 3> found {}, all {};
    for (auto& st : styles())
        for (size_t k = 0; k < 3; ++k)
        {
            Project p;
            drawSong (p, { st.id, 4242 });
            for (int t = 0; t < kTracks; ++t)
            {
                hybridize (p, t, { 1, 1, 0.3f, (float) k * 0.5f }, 4242);
                if (const auto& c = p.tracks[(size_t) t].c)
                    for (auto& m : c->chain)
                    {
                        found[k] += dirty.contains (m.type);
                        ++all[k];
                        for (auto& kid : m.kids)
                            found[k] += dirty.contains (kid.type);
                    }
            }
        }
    CHECK (found[0] == 0, "salete a zero : " << found[0] << " modules sales");
    CHECK (found[1] > 0 && found[2] > found[1], "la salete ne monte pas");
    CHECK (all[0] > all[2] * 3 / 4, "a zero, le tirage ajoute trop peu de modules");
    std::cout << "Salete 0 / 50 / 100 % : " << found[0] << " / " << found[1] << " / " << found[2] << " modules sales"
              << std::endl;
}

void testDraws (int seeds)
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
