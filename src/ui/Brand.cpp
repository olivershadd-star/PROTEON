// PROTEON - ANKS Labs
// En haut a gauche : la marque, les potards directs de la piste choisie, l'etat du programme.
#include "Editor.h"

namespace proteon::ui
{
struct Brand final : Part
{
    Btn undo { Icon::Undo, [this] { lab.undo(); }, "Annuler (Ctrl+Z)" },
        redo { Icon::Redo, [this] { lab.redo(); }, "Refaire (Ctrl+Y)" },
        file { Icon::Folder, [this] { fileMenu (st, &file); }, "Ouvrir, enregistrer, exporter" },
        options { Icon::Gear, [this] { optionsMenu (st, &options); }, U8 ("Carte son, taille de la fenêtre, aide") };
    std::array<Knob, 5> k; // sortie, relachement, vie, transposition, general
    Target release;        // le relachement de la source, s'il y en a un
    String status;
    int mode = -1, cpu = -1, peak = -1;

    explicit Brand (State& s) : Part (s)
    {
        for (auto* b : { &undo, &redo, &file, &options })
            addAndMakeVisible (b);
        for (auto& x : k)
        {
            x.radius = 15;
            x.valued = false;
            addAndMakeVisible (x);
        }
        ParamInfo out, life, tune, all;
        out.name = "Sortie";
        out.min = -30;
        out.max = 30;
        out.unit = "dB";
        life.name = "Vie";
        tune.name = "Transposition";
        tune.min = -24;
        tune.max = 24;
        tune.step = 1;
        tune.unit = "dt";
        all.name = U8 ("Général");
        all.min = -60;
        all.max = 6;
        all.skew = 2.5f;
        all.unit = "dB";
        k[0].set (out, 0);
        k[2].set (life, 0);
        k[3].set (tune, 0);
        k[4].set (all, 0);
        k[0].onStart = [this] { lab.remember ("sortie"); };
        k[0].onChange = [this] (float v) { lab.set ({ kOutBlock, 0 }, v); };
        k[2].onStart = [this] { lab.remember ("vie"); };
        k[2].onChange = [this] (float v)
        {
            lab.setLife (
                [v] (Life& l)
                {
                    l.on = v > 0;
                    l.amount = v;
                });
        };
        k[3].onStart = [this] { lab.remember ("transposition"); };
        k[3].onChange = [this] (float v) { lab.setTune ((int) v); };
        k[4].onStart = [this] { lab.remember ("mix"); };
        k[4].onChange = [this] (float v) { lab.setMaster (v); };
    }

    void resized() override
    {
        int x = 250;
        for (auto* b : { &undo, &redo, &file, &options })
        {
            b->setBounds (x, 13, 27, 24);
            x += 30;
        }
        for (int i = 0; i < 5; ++i)
            k[(size_t) i].setBounds (12 + i * 72, 58, 68, 53);
    }

    void rebuild() override
    {
        undo.setEnabled (lab.canUndo());
        redo.setEnabled (lab.canRedo());
        const bool has = lab.current() != nullptr;
        for (int i = 0; i < 4; ++i)
            k[(size_t) i].setAlpha (has ? 1.0f : 0.35f);
        for (int i = 0; i < 4; ++i)
            k[(size_t) i].setEnabled (has);
        findRelease();
        if (has)
            for (auto& x : k)
                x.accent = col::red;
        values();
    }

    // « Relâchement », sinon « Déclin », de la voix choisie
    void findRelease()
    {
        release = {};
        const ParamInfo* found = nullptr;
        for (auto* word : { "relâch", "relach", "déclin", "declin" })
            for (auto& b : st.blocks)
                for (int i = 0; b.isSource && ! found && i < (int) b.params.size(); ++i)
                    if (const auto& p = b.params[(size_t) i];
                        ! p.hidden && p.choices.isEmpty() && p.name.toLowerCase().contains (U8 (word)))
                    {
                        found = &p;
                        release = { b.id, i };
                    }
        ParamInfo none;
        none.name = U8 ("Relâchement");
        auto& x = k[1];
        if (! found)
        {
            x.set (none, 0);
            x.setAlpha (0.35f);
            x.setEnabled (false);
            x.setTooltip (U8 ("Cette source n'a pas de relâchement"));
            return;
        }
        auto p = *found;
        p.label = p.name.toLowerCase().contains (U8 ("décl")) || p.name.toLowerCase().contains ("decl")
                      ? U8 ("Déclin")
                      : U8 ("Relâchement");
        x.set (p, lab.get (release));
        x.onStart = [this] { st.start (release); };
        x.onChange = [this, p] (float v) { st.change (release, p, v); };
        x.extendMenu = [this] (juce::PopupMenu& m) { st.extend (m, release); };
        x.onMenu = [this] (int r) { st.chosen (release, r); };
    }

    void values()
    {
        if (const auto* c = lab.current())
        {
            k[0].update (c->trimDb);
            if (release.block >= 0)
                st.sync (k[1], release);
            k[2].update (c->life.on ? c->life.amount : 0);
            k[3].update ((float) c->tune);
        }
        k[4].update (lab.project.masterDb);
    }

    void tick() override
    {
        values();
        const auto s = lab.status();
        const int m = lab.liveActive() ? 2 : (lab.rendering() ? 1 : 0);
        const int c = juce::roundToInt (lab.core.cpu * 100), p = juce::roundToInt (lab.core.cpuMax * 100);
        if (s != status || m != mode)
        {
            status = s;
            mode = m;
            repaint (0, 138, getWidth(), 32);
        }
        if (c != cpu || p != peak)
        {
            cpu = c;
            peak = p;
            repaint (0, 112, getWidth(), 26);
        }
    }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        frame (g, r, 18, col::panel, col::edge);
        accents (g, r, 18, col::red);
        g.setColour (col::red);
        g.fillPath (logo (14, 12, 32));
        g.setColour (col::text);
        g.setFont (title (29, Weight::Bold));
        g.drawText ("PROTEON", 67, 5, 180, 34, juce::Justification::centredLeft);
        g.setColour (col::dim);
        g.setFont (title (10.5f).withExtraKerningFactor (0.2f));
        g.drawText ("ANKS LABS", 69, 39, 100, 13, juce::Justification::centredLeft);
        g.setFont (body (10.5f));
        g.drawText (PROTEON_VERSION, 158, 39, 60, 13, juce::Justification::centredLeft);
        g.setFont (body (11.5f));
        g.drawText ("Processeur " + String (std::max (0, cpu)) + " %  " + U8 ("·") + "  pic "
                        + String (std::max (0, peak)) + " %",
            14, 113, 200, 14, juce::Justification::centredLeft);
        segments (g, { 14, 129, 352, 6 }, (float) std::max (0, cpu) / 100, 64, col::amber);
        g.setColour (mode == 2 ? col::red : (mode == 1 ? col::amber : col::faint));
        g.fillRect (14, 145, 7, 7);
        g.setColour (mode == 0 ? col::dim : col::text);
        g.setFont (body (12));
        g.drawFittedText (status, 27, 138, 336, 29, juce::Justification::centredLeft, 2, 0.8f);
    }
};

PartPtr makeBrand (State& s)
{
    return std::make_unique<Brand> (s);
}
} // namespace proteon::ui
