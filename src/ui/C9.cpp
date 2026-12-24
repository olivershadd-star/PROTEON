// PROTEON - ANKS Labs
// C9 : les sections du morceau et leur lecture en boucle.
#include "Editor.h"

namespace proteon::ui
{
struct C9 final : Part
{
    int first = 0, playing = -1;

    explicit C9 (State& s) : Part (s)
    {
        title = "C9";
        subtitle = "MONTAGE / NAVIGATION";
    }

    juce::Rectangle<int> row (int i) const { return { 8, 40 + i * 21, 250, 20 }; }

    void rebuild () override
    {
        first = juce::jlimit (0, std::max (0, (int) lab.project.sections.size() - 6), first);
        repaint();
    }

    void tick () override
    {
        int p = -1;
        if (lab.core.arrangement && lab.core.playing)
            for (int i = 0; i < (int) lab.project.sections.size(); ++i)
            {
                const auto& s = lab.project.sections[(size_t) i];
                const int bar = (int) (lab.core.pos16 / 16);
                if (bar >= s.from && bar < s.from + s.len)
                    p = i;
            }
        if (p != playing)
        {
            playing = p;
            repaint();
        }
    }

    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
    {
        first += w.deltaY > 0 ? -1 : 1;
        rebuild();
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto& s = lab.project.sections;
        for (int i = 0; i < 6; ++i)
            if (row (i).contains (e.getPosition()) && first + i < (int) s.size())
            {
                const auto& x = s[(size_t) (first + i)];
                const bool looped = lab.core.loopEnd > lab.core.loopStart && lab.core.loopStart == x.from
                                    && lab.core.loopEnd == x.from + x.len;
                if (e.mods.isPopupMenu() || looped)
                {
                    lab.core.loopStart = 0;
                    lab.core.loopEnd = 0;
                }
                else
                {
                    lab.core.loopStart = x.from;
                    lab.core.loopEnd = x.from + x.len;
                }
                if (! looped)
                {
                    lab.setArrangement (true);
                    lab.play (true);
                }
                lab.say (looped ? U8 ("Boucle retirée : tout le morceau défile.")
                                : U8 ("Boucle sur ") + x.name + U8 (" : reclique pour la retirer."));
                repaint();
            }
    }

    void paint (juce::Graphics& g) override
    {
        Panel::paint (g);
        const auto& s = lab.project.sections;
        g.setFont (font (12));
        if (s.empty())
        {
            g.setColour (col::dim);
            g.drawFittedText (U8 ("Les sections du morceau apparaîtront ici après un tirage."), 14, 46, 240, 40,
                juce::Justification::topLeft, 2);
        }
        for (int i = 0; i < 6 && first + i < (int) s.size(); ++i)
        {
            const auto& x = s[(size_t) (first + i)];
            const auto r = row (i).toFloat();
            const bool loop = lab.core.loopEnd > lab.core.loopStart && lab.core.loopStart == x.from;
            if (loop || first + i == playing)
            {
                g.setColour (loop ? col::red : col::redDim);
                g.fillRoundedRectangle (r, 2);
            }
            g.setColour (col::text);
            juce::Path p;
            p.addTriangle (r.getX() + 8, r.getY() + 6, r.getX() + 8, r.getY() + 14, r.getX() + 15, r.getY() + 10);
            g.fillPath (p);
            g.drawText ("C9-" + String (first + i + 1).paddedLeft ('0', 2), r.withTrimmedLeft (24),
                juce::Justification::centredLeft);
            g.drawText (x.name, r.withTrimmedLeft (84), juce::Justification::centredLeft);
            g.setColour (col::dim);
            g.drawText (String (x.len) + " mes.", r.withTrimmedRight (8), juce::Justification::centredRight);
        }
        int n = 0;
        for (auto& t : lab.project.tracks)
            n += t.c != nullptr;
        g.setColour (col::line);
        g.drawVerticalLine (268, 44, (float) getHeight() - 10);
        g.setColour (col::dim);
        g.setFont (font (11.5f));
        g.drawText (String (n) + " pistes", 280, 46, 110, 18, juce::Justification::left);
        g.drawText (String (lab.project.length) + " mesures", 280, 66, 110, 18, juce::Justification::left);
        g.drawText (String (lab.project.bpm, 0) + " BPM  4/4", 280, 86, 110, 18, juce::Justification::left);
        g.setColour (col::text);
        g.drawText (lab.project.name, 280, 112, 112, 18, juce::Justification::left);
    }
};

std::unique_ptr<Part> makeC9 (State& s)
{
    return std::make_unique<C9> (s);
}
} // namespace proteon::ui
