// PROTEON - ANKS Labs
// L'editeur de courbe d'automation.
#pragma once
#include "Editor.h"

namespace proteon::ui
{
struct Curve final : juce::Component, juce::SettableTooltipClient
{
    State& st;
    Lab& lab;
    std::vector<juce::Point<float>> pts;
    int drag = -1;
    bool pencil = false;
    Btn target { "", [this] { pick(); } },
        free { U8 ("CRAYON"),
            [this]
            {
                pencil = ! pencil;
                free.setOn (pencil);
            },
            U8 ("Dessin à main levée") },
        clear { "EFFACER", [this]
            {
                if (st.lane.block >= 0)
                {
                    lab.remember ("courbe");
                    lab.setLane (st.lane, {});
                }
            } };

    explicit Curve (State& s) : st (s), lab (s.lab)
    {
        target.menu = true;
        for (auto* b : { &target, &free, &clear })
        {
            b->size = 11;
            addAndMakeVisible (b);
        }
    }

    juce::Rectangle<float> area () const
    {
        return getLocalBounds()
            .toFloat()
            .withTrimmedTop (32)
            .withTrimmedLeft (30)
            .withTrimmedBottom (18)
            .withTrimmedRight (6);
    }

    void resized () override
    {
        target.setBounds (90, 2, getWidth() - 226, 24);
        free.setBounds (getWidth() - 132, 2, 62, 24);
        clear.setBounds (getWidth() - 66, 2, 64, 24);
    }

    void pick ()
    {
        juce::PopupMenu m;
        int id = 1;
        std::vector<Target> ids;
        for (int i = 0; i < 4; ++i)
        {
            m.addItem (id++, "Macro " + String (i + 1));
            ids.push_back ({ kMacroBlock, i });
        }
        for (auto& b : st.blocks)
        {
            if (b.id == kOutBlock)
                continue;
            juce::PopupMenu s;
            for (int p = 0; p < (int) b.params.size(); ++p)
            {
                if (b.params[(size_t) p].hidden || b.params[(size_t) p].rebuild)
                    continue;
                s.addItem (id++, b.params[(size_t) p].name);
                ids.push_back ({ b.id, p });
            }
            m.addSubMenu (b.title, s);
        }
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&target),
            [this, ids] (int r)
            {
                if (r > 0)
                {
                    st.lane = ids[(size_t) r - 1];
                    st.refresh();
                }
            });
    }

    void rebuild ()
    {
        auto* c = lab.current();
        bool ok = false;
        if (c)
        {
            ok = st.lane.block == kMacroBlock;
            for (auto& b : st.blocks)
                ok |= b.id == st.lane.block;
        }
        if (! ok)
        {
            st.lane = {};
            if (c && ! c->lanes.empty())
                st.lane = c->lanes.front().target;
        }
        pts.clear();
        if (c)
            for (auto& l : c->lanes)
                if (l.target == st.lane)
                    pts = l.points;
        String n = U8 ("choisir un réglage");
        if (st.lane.block == kMacroBlock)
            n = "Macro " + String (st.lane.param + 1);
        else
            for (auto& b : st.blocks)
                if (b.id == st.lane.block && st.lane.param < (int) b.params.size())
                    n = b.title + " / " + b.params[(size_t) st.lane.param].name;
        target.setText (n);
        repaint();
    }

    juce::Point<float> toScreen (juce::Point<float> p) const
    {
        const auto a = area();
        return { a.getX() + p.x * a.getWidth(), a.getBottom() - p.y * a.getHeight() };
    }

    juce::Point<float> toData (juce::Point<float> p) const
    {
        const auto a = area();
        return { juce::jlimit (0.0f, 1.0f, (p.x - a.getX()) / a.getWidth()),
            juce::jlimit (0.0f, 1.0f, (a.getBottom() - p.y) / a.getHeight()) };
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (! area().expanded (6).contains (e.position) || ! lab.current())
            return;
        if (st.lane.block < 0)
        {
            pick();
            return;
        }
        drag = -1;
        if (pencil)
        {
            drag = -2;
            mouseDrag (e);
            return;
        }
        for (int i = 0; i < (int) pts.size(); ++i)
            if (toScreen (pts[(size_t) i]).getDistanceFrom (e.position) < 9)
                drag = i;
        if (e.mods.isPopupMenu())
        {
            if (drag >= 0)
            {
                pts.erase (pts.begin() + drag);
                drag = -1;
                commit();
            }
            return;
        }
        if (drag < 0)
        {
            const auto p = toData (e.position);
            auto it = std::lower_bound (pts.begin(), pts.end(), p, [] (auto a, auto b) { return a.x < b.x; });
            drag = (int) (it - pts.begin());
            pts.insert (it, p);
        }
        repaint();
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        const auto p = toData (e.position);
        if (drag == -2)
        {
            const float w = 1.0f / 96;
            const float x = std::round (p.x / w) * w;
            pts.erase (std::remove_if (pts.begin(), pts.end(), [&] (auto q) { return std::abs (q.x - x) < w * 0.9f; }),
                pts.end());
            pts.push_back ({ x, p.y });
            std::sort (pts.begin(), pts.end(), [] (auto a, auto b) { return a.x < b.x; });
        }
        else if (drag >= 0 && drag < (int) pts.size())
        {
            const float lo = drag > 0 ? pts[(size_t) drag - 1].x : 0,
                        hi = drag + 1 < (int) pts.size() ? pts[(size_t) drag + 1].x : 1;
            pts[(size_t) drag] = { juce::jlimit (lo, hi, p.x), p.y };
        }
        repaint();
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        if (drag != -1)
            commit();
        drag = -1;
    }

    void commit ()
    {
        lab.remember ("courbe");
        lab.setLane (st.lane, pts);
    }

    float head = -1;

    void tick ()
    {
        float h = -1;
        if (auto* c = lab.current(); c && lab.core.playing)
        {
            const double x = lab.core.pos16 / c->loopLen16 (lab.variant());
            h = (float) (x - std::floor (x));
        }
        if (std::abs (h - head) > 0.004f)
        {
            head = h;
            if (! pts.empty())
                repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        g.setColour (col::text);
        g.setFont (font (11.5f, true));
        g.drawText ("AUTOMATION", 4, 2, 86, 24, juce::Justification::centredLeft);
        const auto a = area();
        g.setColour (col::well);
        g.fillRect (a);
        const auto* c = lab.current();
        const int bars = c ? std::max (1, (int) std::lround (c->loopLen16 (lab.variant()) / 16)) : 4;
        g.setFont (font (10));
        for (int i = 0; i <= bars; ++i)
        {
            const float x = a.getX() + a.getWidth() * (float) i / (float) bars;
            g.setColour (col::line);
            g.drawVerticalLine ((int) x, a.getY(), a.getBottom());
            if (i < bars)
            {
                g.setColour (col::dim);
                g.drawText (String (i + 1), (int) x + 3, (int) a.getBottom() + 2, 30, 14, juce::Justification::left);
            }
        }
        for (int i = 0; i <= 4; ++i)
        {
            const float y = a.getY() + a.getHeight() * (float) i / 4;
            g.setColour (col::line);
            g.drawHorizontalLine ((int) y, a.getX(), a.getRight());
            g.setColour (col::dim);
            g.drawText (String (100 - i * 25), 0, (int) y - 7, 26, 14, juce::Justification::right);
        }
        if (pts.empty())
        {
            g.setColour (col::dim);
            g.setFont (font (12));
            g.drawFittedText (st.lane.block < 0
                                  ? U8 ("Clic droit sur un potard, puis « Dessiner son automation ».")
                                  : U8 ("Clique pour poser des points. Clic droit sur un point : le retirer."),
                a.toNearestInt().reduced (20), juce::Justification::centred, 2);
            return;
        }
        juce::Path p;
        p.startNewSubPath (a.getX(), toScreen (pts.front()).y);
        for (auto& q : pts)
            p.lineTo (toScreen (q));
        p.lineTo (a.getRight(), toScreen (pts.back()).y);
        auto fill = p;
        fill.lineTo (a.getBottomRight());
        fill.lineTo (a.getBottomLeft());
        fill.closeSubPath();
        g.setGradientFill (
            { col::red.withAlpha (0.5f), 0, a.getY(), col::red.withAlpha (0.06f), 0, a.getBottom(), false });
        g.fillPath (fill);
        g.setColour (col::redHi);
        g.strokePath (p, juce::PathStrokeType (1.8f));
        if (! pencil)
            for (auto& q : pts)
                g.fillEllipse (juce::Rectangle<float> (7, 7).withCentre (toScreen (q)));
        if (head >= 0)
        {
            g.setColour (col::text);
            g.drawVerticalLine ((int) (a.getX() + head * a.getWidth()), a.getY(), a.getBottom());
        }
    }
};
} // namespace proteon::ui
