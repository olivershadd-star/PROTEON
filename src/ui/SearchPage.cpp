// PROTEON - ANKS Labs
// RECHERCHE : style, dosage de l'hybride, tirage et fiche du son.
#include "Editor.h"

namespace proteon::ui
{
struct Search final : Page
{
    std::vector<std::unique_ptr<Btn>> buttons;
    std::array<Knob, 6> k;
    Btn go { "TIRER UN MORCEAU", [this] { lab.random(); },
        U8 ("Tire une fiche et une construction par piste, puis calcule les sons l'un après l'autre. Les pistes "
            "verrouillées restent.") },
        again { "REFAIRE LA PISTE", [this] { lab.redrawSelected(); },
            U8 ("Nouveau tirage pour la piste choisie seulement") },
        add { "AJOUTER UNE PISTE", [this] { addMenu(); } },
        bad { "MAUVAIS TIRAGE", [this] { lab.badDraw(); },
            U8 ("Ce mélange de style et de surprises sortira moins souvent") };

    explicit Search (State& s) : Page (s)
    {
        for (auto& x : styles())
        {
            auto b = std::make_unique<Btn> (
                x.name,
                [this, id = x.id]
                {
                    lab.draw.styleId = id;
                    rebuild();
                },
                x.description);
            b->size = 12.5f;
            addAndMakeVisible (*b);
            buttons.push_back (std::move (b));
        }
        auto make = [] (const char* n, float lo, float hi, float d, float step = 0, juce::StringArray c = {})
        {
            ParamInfo p;
            p.name = U8 (n);
            p.min = lo;
            p.max = hi;
            p.def = d;
            p.step = step;
            p.choices = std::move (c);
            return p;
        };
        juce::StringArray open { "Auto" }, sur { "Auto", "0", "1", "2", "3", "4", "5", "6" };
        for (int i = 0; i <= 10; ++i)
            open.add (String (i * 10) + " %");
        k[0].set (make ("OUVERTURE", 0, 11, 0, 1, open), 0);
        k[1].set (make ("SURPRISES", 0, 7, 0, 1, sur), 0);
        k[2].set (make ("+ MODULAR", 0, 1, 0.5f), lab.hybrid.modules);
        k[3].set (make ("SOUS-RACKS", 0, 1, 0.25f), lab.hybrid.racks);
        k[4].set (make ("SOURCES", 0, 1, 0.25f), lab.hybrid.sources);
        k[5].set (make ("SALETÉ", 0, 1, 0), lab.hybrid.dirt);
        k[5].setTooltip (
            U8 ("À zéro, le tirage n'ajoute aucun module qui salit. Plus tu montes, plus il peut en sortir."));
        k[0].onChange = [this] (float v) { lab.draw.openness = v < 0.5f ? -1.0f : (v - 1) / 10; };
        k[1].onChange = [this] (float v) { lab.draw.surprises = v < 0.5f ? -1 : (int) v - 1; };
        k[2].onChange = [this] (float v) { lab.hybrid.modules = v; };
        k[3].onChange = [this] (float v) { lab.hybrid.racks = v; };
        k[4].onChange = [this] (float v) { lab.hybrid.sources = v; };
        k[5].onChange = [this] (float v) { lab.hybrid.dirt = v; };
        for (auto& x : k)
        {
            x.showValue = false;
            addAndMakeVisible (x);
        }
        for (size_t i = 2; i < 6; ++i)
            k[i].accent = col::amber;
        go.on = true;
        go.size = 17;
        for (auto* b : { &go, &again, &add, &bad })
            addAndMakeVisible (b);
        for (auto* b : { &again, &add, &bad })
            b->size = 12;
        add.menu = true;
    }

    void addMenu()
    {
        juce::PopupMenu m;
        for (int i = 0; i < roles().size(); ++i)
            m.addItem (1 + i, roleName (roles()[i]));
        m.addSeparator();
        m.addItem (99, "Construction manuelle (oscillateurs MODULAR)");
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&add),
            [this] (int r)
            {
                if (r == 99)
                    lab.addManual();
                else if (r > 0)
                    lab.addTrack (roles()[r - 1]);
            });
    }

    void resized() override
    {
        String fam;
        int x = 10, y = 0;
        size_t i = 0;
        for (auto& s : styles())
        {
            if (s.family != fam)
            {
                if (fam.isNotEmpty())
                    x += 128;
                fam = s.family;
                y = 34;
            }
            buttons[i++]->setBounds (x, y, 120, 30);
            y += 34;
        }
        for (int n = 0; n < 6; ++n)
            k[(size_t) n].setBounds (670 + n * 69, 34, 64, 78);
        go.setBounds (672, 132, 402, 58);
        again.setBounds (672, 200, 130, 32);
        add.setBounds (808, 200, 142, 32);
        bad.setBounds (956, 200, 118, 32);
    }

    void rebuild() override
    {
        size_t i = 0;
        for (auto& s : styles())
            buttons[i++]->setOn (s.id == lab.draw.styleId);
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        String fam;
        int x = 10;
        g.setFont (font (11, true));
        for (auto& s : styles())
            if (s.family != fam)
            {
                if (fam.isNotEmpty())
                    x += 128;
                fam = s.family;
                g.setColour (col::amber);
                g.drawText (fam, x, 8, 124, 18, juce::Justification::left);
            }
        g.setColour (col::dim);
        g.setFont (font (11));
        g.drawText (U8 ("RECETTE RANDOMIZER X"), 672, 8, 170, 18, juce::Justification::left);
        g.setColour (col::amber);
        g.drawText (U8 ("HYBRIDATION"), 810, 8, 200, 18, juce::Justification::left);
        const juce::Rectangle<int> r (1100, 6, getWidth() - 1110, getHeight() - 14);
        frame (g, r.toFloat(), col::well, col::line);
        auto in = r.reduced (14, 10);
        const auto* c = lab.current();
        g.setColour (col::text);
        g.setFont (titleFont (15));
        g.drawText (
            c ? "FICHE  " + String (lab.selected + 1).paddedLeft ('0', 2) + " " + lab.track().name : String ("FICHE"),
            in.removeFromTop (22), juce::Justification::left);
        g.setFont (font (12.5f));
        if (! c)
        {
            g.setColour (col::dim);
            g.drawFittedText (U8 ("Choisis un style puis TIRER UN MORCEAU. La fiche de chaque piste dira d'où vient "
                                  "son son et ce qui y a été ajouté."),
                in, juce::Justification::topLeft, 5);
            return;
        }
        const auto& s = c->sheet;
        auto line = [&] (const String& a, const String& b)
        {
            if (b.isEmpty())
                return;
            auto l = in.removeFromTop (18);
            g.setColour (col::dim);
            g.drawText (a, l.removeFromLeft (86), juce::Justification::left);
            g.setColour (col::text);
            g.drawText (b, l, juce::Justification::left, true);
        };
        line ("Style", s.styleName.isEmpty()
                           ? U8 ("Construction manuelle")
                           : s.styleName + (s.variante.isNotEmpty() ? U8 ("  ·  ") + s.variante : String()));
        line ("Technique", s.description);
        line ("Surprise", s.surprise == "son"
                              ? String ("carte de son")
                              : (s.surprise == "jeu" ? String ("carte de jeu")
                                                     : s.surprise.fromFirstOccurrenceOf ("fragment:", false, false)));
        if (s.seed)
            line ("Graine",
                String (s.seed)
                    + (s.ouverture > 0 ? "   ouverture " + String (juce::roundToInt (s.ouverture * 100)) + " %"
                                       : String()));
        in.removeFromTop (4);
        g.setColour (col::dim);
        g.setFont (font (11.5f));
        juce::AttributedString t;
        for (auto& n : s.notes)
            t.append (U8 ("• ") + n + "\n", font (11.5f),
                n.startsWith ("Ajout") || n.startsWith ("Source") ? col::amber : col::dim);
        t.draw (g, in.toFloat());
    }
};

std::unique_ptr<Page> makeSearchPage (State& s)
{
    return std::make_unique<Search> (s);
}
} // namespace proteon::ui
