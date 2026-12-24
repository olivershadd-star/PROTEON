// PROTEON - ANKS Labs
// La ligne d'etat du bas.
#include "Editor.h"

namespace proteon::ui
{
struct Status final : Part
{
    String shown;
    int mode = -1;
    Btn direct { U8 ("ÉCOUTE DIRECTE"), [this] { lab.setDirect (! lab.directLatched()); },
        U8 ("La construction choisie joue en direct (clavier MIDI compris). Les calculs attendent.") };

    explicit Status (State& s) : Part (s)
    {
        header = 0;
        direct.size = 11;
        direct.onColour = col::amber;
        addAndMakeVisible (direct);
    }

    void resized () override { direct.setBounds (getWidth() - 440, 5, 130, 22); }

    void rebuild () override { direct.setOn (lab.liveActive()); }

    void tick () override
    {
        const auto s = lab.status();
        const int m = lab.liveActive() ? 2 : (lab.rendering() ? 1 : 0);
        direct.setOn (lab.liveActive());
        if (s != shown || m != mode)
        {
            shown = s;
            mode = m;
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        frame (g, getLocalBounds().toFloat(), col::panel, col::line);
        g.setColour (mode == 2 ? col::redHi : (mode == 1 ? col::amber : col::faint));
        g.fillEllipse (14, (float) getHeight() / 2 - 4, 8, 8);
        g.setColour (col::text);
        g.setFont (font (12.5f));
        g.drawText (shown, 32, 0, getWidth() - 490, getHeight(), juce::Justification::centredLeft);
        g.setColour (col::dim);
        g.setFont (font (11.5f));
        g.drawText (U8 ("PROTEON  ·  LABORATOIRE GÉNÉRATIF"), getWidth() - 290, 0, 276, getHeight(),
            juce::Justification::centredRight);
    }
};

std::unique_ptr<Part> makeStatus (State& s)
{
    return std::make_unique<Status> (s);
}
} // namespace proteon::ui
