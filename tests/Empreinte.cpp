// Empreinte du programme : sons, motifs, lecture et ecran reduits a des nombres.
// Deux versions qui donnent le meme fichier se comportent pareil. Usage : proteon_tests empreinte DOSSIER
#include "Outils.h"
#include <fstream>

namespace
{
struct Hash
{
    juce::uint64 h = 1469598103934665603ull;

    void bytes (const void* p, size_t n)
    {
        auto* c = static_cast<const juce::uint8*> (p);
        for (size_t i = 0; i < n; ++i)
            h = (h ^ c[i]) * 1099511628211ull;
    }

    void text (const String& s) { bytes (s.toRawUTF8(), s.getNumBytesAsUTF8()); }

    void sound (const juce::AudioBuffer<float>& b)
    {
        for (int c = 0; c < b.getNumChannels(); ++c)
            bytes (b.getReadPointer (c), sizeof (float) * (size_t) b.getNumSamples());
    }
};

String describe (const Pattern& p)
{
    String s;
    s << p.length << "/" << p.speed << "/" << p.swing << "/" << p.gate << "/" << p.prob << "/" << p.seed;
    s << "|" << p.lfo.wave << "," << p.lfo.cycle << "," << p.lfo.mode << "," << p.lfo.depth << "," << p.lfo.dest.block
      << "," << p.lfo.dest.param;
    s << "|" << p.arp.mode << "," << p.arp.speed << "," << p.arp.octaves << "," << p.arp.gate << ","
      << (int) p.arp.hold;
    for (const auto& e : p.steps)
    {
        s << ";" << (int) e.on << "," << (int) e.slide << "," << e.note << "," << e.vel << "," << e.len << "," << e.gate
          << "," << e.prob << "," << e.cond << "," << e.micro << "," << e.retrig;
        for (int k = 0; k < e.locks; ++k)
            s << "," << e.lock[(size_t) k].t.block << ":" << e.lock[(size_t) k].t.param << "="
              << juce::String (e.lock[(size_t) k].v, 7);
    }
    return s;
}

void soundsAndPatterns (std::ofstream& out)
{
    std::atomic<bool> no { false };
    int index = 0;
    for (const auto& st : styles())
    {
        Project p;
        drawSong (p, { st.id, (juce::uint32) (++index * 7919) });
        Hash draw, varied, sound;
        juce::Random r (index * 31 + 7);
        for (int t = 0; t < kTracks; ++t)
        {
            if (! p.tracks[(size_t) t].c)
                continue;
            hybridize (p, t, { 0.5f, 0.25f, 0.25f, 1 }, (juce::uint32) index);
            auto& c = *p.tracks[(size_t) t].c;
            linkMacros (c);
            for (const auto& q : c.patterns)
                draw.text (describe (q));
            const auto source = c.patterns[0];
            const auto choices = lockChoices (c, 0);
            for (int v = 1; v < kVariants; ++v)
                for (float amount : { 0.0f, 0.35f, 0.7f, 1.0f })
                    varied.text (describe (vary (source, v, amount, choices, ! c.driven, r)));
            for (const auto& g : generators())
            {
                auto q = source;
                const auto said = generate (q, g.id, choices.empty() ? nullptr : &choices[0], r);
                varied.text (describe (q) + said);
            }
            // un son d'origine, puis un son varie avec locks, LFO et arpege
            sound.sound (renderAsset (request (p, t, 0), no)->audio);
            auto& q = c.patterns[1];
            q = vary (source, 1 + t % 7, 0.6f, choices, ! c.driven, r);
            if (! choices.empty())
                q.lfo = { t % 6, 5, t % 3, 35, choices[0].t };
            if (t % 3 == 0)
                q.arp = { 1 + t % 5, 1, 2, 60, true, { 3, 7, kNoChord } };
            sound.sound (renderAsset (request (p, t, 1), no)->audio);
        }
        out << st.id << " tirage " << draw.h << " variations " << varied.h << " sons " << sound.h << "\n";
        std::cout << "." << std::flush;
    }
}

void playbackAndScreen (std::ofstream& out, const juce::File& dir)
{
    juce::Random::getSystemRandom().setSeed (4242);
    ProteonProcessor proc;
    proc.lab.prepare (48000);
    std::unique_ptr<ProteonEditor> ed (dynamic_cast<ProteonEditor*> (proc.createEditor()));
    ed->setSize (1600, 900);
    auto& lab = proc.lab;
    auto& st = ed->root.st;
    // sons temoins : les vrais ont une part de hasard, seule la lecture est jugee ici
    auto witness = [&]
    {
        auto fill = [] (const AssetPtr& a, int t, int v)
        {
            if (! a)
                return;
            auto& audio = const_cast<juce::AudioBuffer<float>&> (a->audio);
            for (int c = 0; c < audio.getNumChannels(); ++c)
                for (int i = 0; i < audio.getNumSamples(); ++i)
                    audio.setSample (c, i,
                        0.2f * (float) std::sin (i * (0.01 + 0.003 * t + 0.0007 * v))
                            * (float) (1 - (i % 6000) / 6000.0));
        };
        settle (lab);
        for (int t = 0; t < kTracks; ++t)
        {
            auto& tr = lab.project.tracks[(size_t) t];
            if (! tr.c)
                continue;
            tr.c->trimDb = -3;
            tr.sendA = tr.sendB = 0; // les effets des bus ont aussi leur part de hasard
            for (int v = 0; v < kVariants; ++v)
            {
                fill (tr.assets[(size_t) v], t, v);
                fill (tr.fills[(size_t) v], t, v + 20);
            }
            for (auto& x : tr.transitions)
                fill (x.second, t, 40 + (int) (x.first & 15));
        }
        lab.syncMix();
    };
    auto run = [&] (double seconds, Hash* h)
    {
        std::array<float, 256> l, r;
        for (int i = 0; i < seconds * 48000 / 256; ++i)
        {
            lab.core.process (l.data(), r.data(), 256);
            if (h)
            {
                h->bytes (l.data(), sizeof (l));
                h->bytes (r.data(), sizeof (r));
            }
        }
    };
    auto rest = [&]
    {
        lab.play (false);
        lab.core.seek (0);
        run (8, nullptr);
        lab.core.masterPeak[0] = 0;
        lab.core.masterPeak[1] = 0;
        for (auto& x : lab.core.peaks)
            x = 0;
    };
    auto shot = [&] (const String& n)
    {
        lab.lastRenderSeconds = lab.lastRenderAudio = 0;
        lab.message = {};
        lab.core.cpu = 0;
        ed->root.refresh();
        ed->root.tickAll();
        const auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        Hash h;
        const juce::Image::BitmapData d (img, juce::Image::BitmapData::readOnly);
        for (int y = 0; y < d.height; ++y)
            h.bytes (d.getLinePointer (y), (size_t) (d.width * d.pixelStride));
        out << "ecran " << n << " " << h.h << "\n";
        juce::FileOutputStream os (dir.getChildFile (n + ".png"));
        os.setPosition (0);
        os.truncate();
        juce::PNGImageFormat().writeImageToStream (img, os);
    };
    auto sound = [&] (const String& n, double seconds)
    {
        Hash h;
        run (seconds, &h);
        out << "lecture " << n << " " << h.h << "\n";
    };

    shot ("0_vide");
    lab.draw.styleId = "INDUS_TECHNO";
    lab.hybrid = { 0.8f, 0.6f, 0.4f, 1 };
    lab.random();
    lab.play (false);
    witness();
    rest();
    lab.play (true);
    sound ("session", 4);
    lab.launchRow (1);
    witness();
    rest();
    lab.play (true);
    sound ("ligne B", 3);
    lab.core.fill = true;
    sound ("fill", 1);
    lab.core.fill = false;
    lab.core.metronome = true;
    sound ("metronome", 1);
    lab.core.metronome = false;
    rest();
    for (int t : { 0, 1, 2 })
    {
        lab.select (t);
        st.side = t;
        for (int tab = 0; tab < 5; ++tab)
        {
            st.tab = tab;
            shot ("piste" + String (t) + "_onglet" + String (tab));
        }
    }
    lab.selectVariant (0);
    lab.varySteps (true, 0.5f);
    witness();
    rest();
    st.tab = 2;
    st.side = 3;
    shot ("varier");
    Hash all;
    for (auto& tr : lab.project.tracks)
        if (tr.c)
            for (auto& q : tr.c->patterns)
                all.text (describe (q));
    out << "varier le morceau " << all.h << "\n";
    for (const auto& g : generators())
        if (g.id)
            lab.generateSteps (g.id, {});
    all.text (describe (lab.current()->patterns[0]));
    lab.setDirect (false);
    lab.undo();
    lab.toggleTransition (1, 0);
    lab.paintBlock (1, 3, 5, 4);
    lab.structure();
    lab.setArrangement (true);
    witness();
    rest();
    lab.play (true);
    sound ("arrangement", 9);
    rest();
    st.tab = 4;
    st.gridArrange = true;
    shot ("arrangement");
    for (auto& tr : lab.project.tracks)
        if (tr.c)
            for (auto& q : tr.c->patterns)
                all.text (describe (q));
    for (auto& tr : lab.project.tracks)
        for (auto& b : tr.blocks)
            all.text (
                String (b.from) + "," + String (b.len) + "," + String (b.slot) + "," + String ((int) b.transition));
    out << "editions " << all.h << "\n";
}
} // namespace

void fingerprint (const juce::File& dir)
{
    dir.createDirectory();
    std::ofstream out (dir.getChildFile ("empreinte.txt").getFullPathName().toStdString());
    soundsAndPatterns (out);
    playbackAndScreen (out, dir);
    std::cout << std::endl;
}
