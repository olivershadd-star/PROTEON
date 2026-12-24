// PROTEON - ANKS Labs
// BEATSTEP : vitesse, swing, porte, probabilite et 16 pas.
#include "Editor.h"

namespace proteon::ui
{
struct BeatStep final : Part
{
    std::array<Knob, 4> k;
    Btn page { "",
        [this]
        {
            if (auto* c = lab.current())
            {
                const int n = (c->patterns[(size_t) lab.variant()].length + 15) / 16;
                st.stepPage = (st.stepPage + 1) % std::max (1, n);
                st.refresh();
            }
        },
        "Pages de 16 pas" };
    int head = -1;
    bool painting = false;

    explicit BeatStep (State& s) : Part (s)
    {
        title = "BEATSTEP";
        auto make = [] (const char* n, float lo, float hi, float d, juce::StringArray c = {}, const char* u = "")
        {
            ParamInfo p;
            p.name = n;
            p.min = lo;
            p.max = hi;
            p.def = d;
            p.step = 1;
            p.choices = std::move (c);
            p.unit = u;
            return p;
        };
        const ParamInfo infos[4] = { make ("VITESSE", 0, 4, 1, { "x2", "x1", "1/2", "1/4", "1/8" }),
            make ("SWING", 50, 80, 50, {}, "%"), make ("PORTE", 10, 100, 100, {}, "%"),
            make ("PROBA.", 0, 100, 100, {}, "%") };
        for (size_t i = 0; i < 4; ++i)
        {
            k[i].set (infos[i], infos[i].def);
            k[i].onStart = [this] { lab.remember ("motif"); };
            k[i].onChange = [this, i] (float v)
            {
                if (auto* c = lab.current())
                {
                    auto p = c->patterns[(size_t) lab.variant()];
                    (i == 0 ? p.speed : (i == 1 ? p.swing : (i == 2 ? p.gate : p.prob))) = (int) v;
                    lab.setPattern (p);
                    st.refresh();
                }
            };
            addAndMakeVisible (k[i]);
        }
        page.size = 11;
        addAndMakeVisible (page);
    }

    void resized () override
    {
        for (int i = 0; i < 4; ++i)
            k[(size_t) i].setBounds (16 + i * 84, 38, 66, 60);
        page.setBounds (getWidth() - 74, 7, 64, 23);
    }

    juce::Rectangle<float> cell (int i) const
    {
        const float w = ((float) getWidth() - 18) / 16;
        return { 9 + (float) i * w, 124, w - 3, (float) getHeight() - 134 };
    }

    Pattern* pat () const
    {
        auto* c = lab.current();
        return c && c->driven ? &c->patterns[(size_t) lab.variant()] : nullptr;
    }

    void rebuild () override
    {
        auto* p = pat();
        for (auto& x : k)
            x.setVisible (p != nullptr);
        subtitle = lab.current() ? lab.track().name + "  " + letter (lab.variant()) : String();
        if (p)
        {
            const float v[4] = { (float) p->speed, (float) p->swing, (float) p->gate, (float) p->prob };
            for (size_t i = 0; i < 4; ++i)
                k[i].update (v[i]);
            st.stepPage = std::min (st.stepPage, (p->length - 1) / 16);
            page.setText (String (st.stepPage * 16 + 1) + "-" + String (st.stepPage * 16 + 16));
        }
        repaint();
    }

    void tick () override
    {
        int h = -1;
        if (auto* p = pat(); p && lab.core.playing && (lab.core.sounding[(size_t) lab.selected] == lab.variant()))
            h = (int) std::floor (lab.core.pos16 * speedFactor (p->speed)) % p->length;
        if (h != head)
        {
            head = h;
            repaint (0, 100, getWidth(), getHeight() - 100);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        painting = false;
        hit (e, true);
    }

    void mouseDrag (const juce::MouseEvent& e) override { hit (e, false); }

    int lastHit = -1;

    void hit (const juce::MouseEvent& e, bool first)
    {
        auto* p = pat();
        if (! p)
            return;
        for (int i = 0; i < 16; ++i)
        {
            const int s = st.stepPage * 16 + i;
            if (! cell (i).contains (e.position) || s >= p->length || (! first && s == lastHit))
                continue;
            lab.remember ("motif");
            auto q = *p;
            auto& x = q.steps[(size_t) s];
            if (first)
                painting = ! x.on;
            if (painting && ! x.on)
            {
                // reprend la note posee juste avant
                for (int b = 1; b <= q.length; ++b)
                    if (const auto& o = q.steps[(size_t) ((s - b + q.length) % q.length)]; o.on)
                    {
                        x = o;
                        x.clearLocks();
                        x.len = 1;
                        x.micro = 0;
                        x.slide = false;
                        break;
                    }
                x.on = true;
            }
            else if (! painting)
                x.on = false;
            lastHit = s;
            st.step = s;
            lab.setPattern (q);
            st.refresh();
        }
    }

    void paint (juce::Graphics& g) override
    {
        Panel::paint (g);
        const auto* p = pat();
        if (! p)
        {
            g.setColour (col::dim);
            g.setFont (font (12));
            g.drawFittedText (lab.current() ? U8 ("Ce son est tenu par son module d'origine : pas de pas à programmer.")
                                            : U8 ("Aucune piste choisie."),
                getLocalBounds().withTrimmedTop (40).reduced (16), juce::Justification::centred, 3);
            return;
        }
        for (int i = 0; i < 16; ++i)
        {
            const int s = st.stepPage * 16 + i;
            const auto r = cell (i);
            const bool in = s < p->length;
            g.setColour (i % 4 == 0 ? col::text : col::dim);
            g.setFont (font (9.5f));
            g.drawText (String (s + 1), r.withY (107).withHeight (14).expanded (3, 0), juce::Justification::centred);
            const auto& x = p->steps[(size_t) s];
            g.setColour (! in
                             ? col::well
                             : (x.on ? (x.vel > 110 ? col::amber
                                                    : col::redHi.withMultipliedBrightness (0.45f + (float) x.vel / 230))
                                     : (i % 4 == 0 ? juce::Colour (0xff303036) : col::raised)));
            g.fillRoundedRectangle (r, 2);
            if (s == head)
            {
                g.setColour (col::text);
                g.drawRoundedRectangle (r.reduced (0.7f), 2, 1.6f);
            }
        }
    }
};

std::unique_ptr<Part> makeBeatStep (State& s)
{
    return std::make_unique<BeatStep> (s);
}
} // namespace proteon::ui
