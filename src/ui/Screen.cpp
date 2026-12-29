#include "Screen.h"

namespace proteon::ui
{
// ====================================================================== l'ecran
struct Screen final : Part
{
    const int which; // 0 : A, 1 : B, 2 : Voix & Master
    Btn less { Icon::Left, [this] { nudge (-1); }, U8 ("Valeur précédente") }, ok { "OK", [this] { confirm(); } },
        more { Icon::Right, [this] { nudge (1); }, "Valeur suivante" },
        mixer { "Mixage", [this] { st.showMixer (! st.mixing); }, "La table de mixage en grand" };
    Rows rows;
    String name;
    int cursor = -1, count = 0;
    float scroll = 0, dragFrom = 0;
    bool dragging = false, lists = false, moved = false;
    std::pair<int, int> shown { -1, -1 }; // page et piste affichees
    juce::uint32 lastWheel = 0;
    float level = 0, top = -100;

    Screen (State& s, int w) : Part (s), which (w)
    {
        ok.on = true;
        for (auto* b : { &less, &ok, &more })
            addAndMakeVisible (b);
        if (which == 2)
            addAndMakeVisible (mixer);
    }

    // ---- mise en place
    juce::Rectangle<float> screen() const
    {
        return { 12, 34, (float) getWidth() - 68, which == 2 ? 108.0f : (float) getHeight() - 46 };
    }

    juce::Rectangle<float> list() const { return screen().withTrimmedTop (31).withTrimmedBottom (4); }

    void resized() override
    {
        const int x = getWidth() - 46, h = which == 2 ? 26 : 28, gap = which == 2 ? 3 : 4,
                  y = (int) screen().getCentreY() - (h * 3 + gap * 2) / 2;
        less.setBounds (x, y, 34, h);
        ok.setBounds (x, y + h + gap, 34, h);
        more.setBounds (x, y + (h + gap) * 2, 34, h);
        mixer.setBounds (getWidth() - 76, 7, 64, 22);
    }

    juce::StringArray tabs() const { return which == 0 ? pagesOfA() : (which == 1 ? pagesOfB() : pagesOfMaster()); }

    int page() const { return which == 0 ? st.pageA : (which == 1 ? st.pageB : st.pageM); }

    juce::Rectangle<float> tab (int i) const
    {
        const auto names = tabs();
        const auto f = mono (12);
        float x = screen().getX() + 8;
        for (int k = 0; k < i; ++k)
            x += widthOf (f, names[k]) + 13;
        return { x, screen().getY() + 6, widthOf (f, names[i]) + 10, 17 };
    }

    // ---- contenu
    void load()
    {
        lists = false;
        if (which == 2)
        {
            rows = pageMaster (st, st.pageM);
            name = "VOIX & MASTER";
            return;
        }
        if (which == 0 || st.pageB == pbMore)
        {
            auto p = pageA (st, st.pageA);
            rows = std::move (which == 0 ? p.a : p.b);
            name = which == 0 ? p.titleA : p.titleB;
            lists = p.lists;
            return;
        }
        rows = pageB (st, st.pageB, name);
    }

    void rebuild() override
    {
        load();
        const std::pair<int, int> now { page() * 1000 + (page() == paModule ? st.detail % 1000 : 0), lab.selected };
        if (now != shown)
        {
            shown = now;
            scroll = 0;
            cursor = -1;
            showMarked();
        }
        if (cursor >= (int) rows.size() || (cursor >= 0 && ! rows[(size_t) cursor].usable()))
            cursor = -1;
        for (int i = 0; cursor < 0 && i < (int) rows.size(); ++i)
            if (rows[(size_t) i].usable() && (! lists || rows[(size_t) i].marked))
                cursor = i;
        limitScroll();
        mixer.setOn (st.mixing);
        mixer.setText (st.mixing ? "Rack" : "Mixage");
        repaint();
    }

    void showMarked()
    {
        float y = 0;
        for (auto& r : rows)
        {
            if (r.marked && y > list().getHeight() - 30)
                scroll = y - list().getHeight() / 2;
            y += r.height();
        }
    }

    void tick() override
    {
        if (which == 2)
        {
            const float l = std::max (lab.core.masterPeak[0].load(), lab.core.masterPeak[1].load());
            const float t = juce::Decibels::gainToDecibels (lab.core.masterHold.load(), -100.0f);
            if (std::abs (l - level) > 0.004f || std::abs (t - top) > 0.05f)
            {
                level = l;
                top = t;
                repaint (0, getHeight() - 24, getWidth(), 14);
                repaint (180, 6, 122, 22);
            }
        }
        if (++count % 4 != 0 || dragging)
            return;
        // une valeur a pu changer ailleurs : potard, macro, controleur
        const auto old = rows;
        load();
        bool same = old.size() == rows.size();
        for (size_t i = 0; same && i < rows.size(); ++i)
            same = old[i].value == rows[i].value && old[i].name == rows[i].name && old[i].marked == rows[i].marked;
        if (! same)
        {
            limitScroll();
            repaint (screen().toNearestInt());
        }
    }

    float total() const
    {
        float h = 0;
        for (auto& r : rows)
            h += r.height();
        return h;
    }

    void limitScroll() { scroll = juce::jlimit (0.0f, std::max (0.0f, total() - list().getHeight()), scroll); }

    int rowAt (float y) const
    {
        float top_ = list().getY() - scroll;
        for (int i = 0; i < (int) rows.size(); ++i)
        {
            const float h = rows[(size_t) i].height();
            if (y >= top_ && y < top_ + h)
                return i;
            top_ += h;
        }
        return -1;
    }

    // ---- gestes
    void set (int i, float v)
    {
        auto& r = rows[(size_t) i];
        v = r.info.snap (v);
        if (v == r.v)
            return;
        r.v = v;
        r.value = r.info.text (v);
        const auto f = r.change;
        repaint (screen().toNearestInt());
        if (f)
            f (v);
    }

    void begin (int i) const
    {
        if (const auto f = rows[(size_t) i].start)
            f();
    }

    void step (int i, float by, bool fine)
    {
        const auto& r = rows[(size_t) i];
        if (r.info.step > 0)
            set (i, r.v + (by > 0 ? r.info.step : -r.info.step));
        else
            set (i, r.info.fromNorm (r.info.toNorm (r.v) + by * (fine ? 0.2f : 1.0f)));
    }

    void nudge (int d)
    {
        if (cursor < 0 || cursor >= (int) rows.size())
            return;
        if (rows[(size_t) cursor].kind == Row::Param)
        {
            begin (cursor);
            step (cursor, (float) d * 0.02f, false);
            return;
        }
        // dans une liste : la ligne d'avant ou d'apres
        for (int i = cursor + d; i >= 0 && i < (int) rows.size(); i += d)
            if (rows[(size_t) i].usable())
            {
                cursor = i;
                float y = 0;
                for (int k = 0; k < i; ++k)
                    y += rows[(size_t) k].height();
                scroll = juce::jlimit (y + 18 - list().getHeight(), y, scroll);
                limitScroll();
                if (lists)
                    if (const auto f = rows[(size_t) i].act)
                        f();
                repaint();
                return;
            }
    }

    void confirm()
    {
        if (cursor < 0 || cursor >= (int) rows.size())
            return;
        const auto r = rows[(size_t) cursor];
        if (r.confirm)
            r.confirm();
        else
            click (cursor);
    }

    void click (int i)
    {
        const auto r = rows[(size_t) i];
        if (r.act)
        {
            r.act();
            return;
        }
        if (r.kind != Row::Param)
            return;
        if (! r.info.choices.isEmpty())
            choose (i);
        else if (r.info.step == 1 && r.info.min == 0 && r.info.max == 1)
        {
            begin (i);
            set (i, r.v > 0.5f ? 0.0f : 1.0f);
        }
    }

    juce::PopupMenu::Options here() const
    {
        return juce::PopupMenu::Options().withTargetScreenArea (
            juce::Rectangle<int> (1, 1).withPosition (juce::Desktop::getMousePosition()));
    }

    // Applique une valeur choisie dans un menu. La page a pu etre refaite entre-temps : on vise le reglage
    static std::function<void (float)> setter (const Row& r)
    {
        return [start = r.start, change = r.change] (float v)
        {
            if (start)
                start();
            if (change)
                change (v);
        };
    }

    void choose (int i)
    {
        const auto& r = rows[(size_t) i];
        juce::PopupMenu m;
        for (int k = 0; k < r.info.choices.size(); ++k)
        {
            if (k > 0 && k % 40 == 0)
                m.addColumnBreak();
            m.addItem (k + 1, r.info.choices[k], true, k == (int) std::lround (r.v - r.info.min));
        }
        m.showMenuAsync (here(),
            [set = setter (r), lo = r.info.min, &s = st] (int x)
            {
                if (x == 0)
                    return;
                set (lo + (float) (x - 1));
                s.refresh();
            });
    }

    void menu (int i)
    {
        const auto r = rows[(size_t) i];
        if (r.right)
        {
            r.right();
            return;
        }
        if (r.kind != Row::Param)
            return;
        juce::PopupMenu m;
        m.addSectionHeader (r.name + " : " + r.value);
        m.addItem (1, U8 ("Valeur de départ"));
        m.addItem (2, U8 ("Taper une valeur…"), r.info.choices.isEmpty());
        if (r.target.block >= 0)
            st.extend (m, r.target);
        m.showMenuAsync (here(),
            [set = setter (r), r, &s = st] (int x)
            {
                if (x == 1)
                {
                    set (r.info.def);
                    s.refresh();
                }
                if (x == 2)
                    ask (r.name, U8 ("Entre ") + r.info.text (r.info.min) + " et " + r.info.text (r.info.max), r.value,
                        [set, r, &s] (const String& typed)
                        {
                            set (r.info.parse (typed));
                            s.refresh();
                        });
                if (x >= 100)
                    s.chosen (r.target, x);
            });
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        dragging = moved = false;
        for (int i = 0; i < tabs().size(); ++i)
            if (tab (i).expanded (1, 4).contains (e.position))
            {
                if (which == 0)
                    st.showA (i);
                else if (which == 1)
                    st.showB (i);
                else
                {
                    st.pageM = i;
                    rebuild();
                }
                return;
            }
        if (! list().contains (e.position))
            return;
        if (e.position.x > screen().getRight() - 16 && total() > list().getHeight())
        {
            scroll += (e.position.y < list().getCentreY() ? -1.0f : 1.0f) * (list().getHeight() - 18);
            limitScroll();
            repaint();
            return;
        }
        const int i = rowAt (e.position.y);
        if (i < 0 || ! rows[(size_t) i].usable())
            return;
        cursor = i;
        repaint();
        if (e.mods.isPopupMenu())
        {
            menu (i);
            return;
        }
        dragging = true;
        if (rows[(size_t) i].kind == Row::Param)
        {
            dragFrom = rows[(size_t) i].info.toNorm (rows[(size_t) i].v);
            begin (i);
        }
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! dragging || cursor < 0 || cursor >= (int) rows.size() || rows[(size_t) cursor].kind != Row::Param
            || ! e.mouseWasDraggedSinceMouseDown())
            return;
        moved = true;
        const float reach = e.mods.isShiftDown() ? 1500.0f : 240.0f;
        set (cursor, rows[(size_t) cursor].info.fromNorm (
                         dragFrom + (float) (e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY()) / reach));
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        if (! dragging)
            return;
        dragging = false;
        if (! moved && cursor >= 0 && cursor < (int) rows.size())
            click (cursor);
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const int i = list().contains (e.position) ? rowAt (e.position.y) : -1;
        if (i < 0)
            return;
        const auto r = rows[(size_t) i];
        if (r.confirm)
            r.confirm();
        else if (r.kind == Row::Param && ! r.act && r.info.choices.isEmpty() && r.info.step != 1)
        {
            begin (i);
            set (i, r.info.def);
        }
    }

    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        const int i = list().contains (e.position) ? rowAt (e.position.y) : -1;
        const bool band = e.position.x > screen().getRight() - 40 && total() > list().getHeight();
        if (lists || band || i < 0 || rows[(size_t) i].kind != Row::Param)
        {
            scroll -= w.deltaY * 160;
            limitScroll();
            repaint (screen().toNearestInt());
            return;
        }
        const auto now = juce::Time::getMillisecondCounter();
        if (now - lastWheel > 800)
            begin (i);
        lastWheel = now;
        cursor = i;
        step (i, w.deltaY * 0.12f, e.mods.isShiftDown());
    }

    // ---- dessin
    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        frame (g, r, 18, col::panel, col::edge);
        accents (g, r, 18, which == 2 ? col::red : juce::Colour (0xff8a6223));
        g.setFont (title (12.5f, Weight::Bold));
        g.setColour (col::redText);
        const String head = which == 0 ? U8 ("ÉCRAN A") : (which == 1 ? U8 ("ÉCRAN B") : name);
        g.drawText (head, 14, 8, 200, 18, juce::Justification::centredLeft);
        if (which != 2)
        {
            g.setColour (col::text);
            g.setFont (title (12.5f));
            const int x = 14 + (int) widthOf (title (12.5f, Weight::Bold), head) + 14;
            g.drawFittedText (name, x, 8, getWidth() - x - 14, 18, juce::Justification::centredLeft, 1, 0.8f);
        }
        else
        {
            g.setColour (top > -0.9f ? col::redText : col::amberText);
            g.setFont (title (11.5f));
            g.drawText (top < -60 ? String ("silence") : decibels (top) + " dBFS", 180, 8, 114, 18,
                juce::Justification::centredRight);
            const float db = juce::Decibels::gainToDecibels (level, -60.0f);
            segments (
                g, { 14, (float) getHeight() - 20, 330, 8 }, juce::jlimit (0.0f, 1.0f, (db + 48) / 48), 60, col::amber);
        }
        paintScreen (g);
    }

    void paintScreen (juce::Graphics& g)
    {
        const auto s = screen();
        glass (g, s);
        const auto names = tabs();
        for (int i = 0; i < names.size(); ++i)
        {
            const auto t = tab (i);
            const bool on = i == page();
            if (on)
            {
                g.setColour (col::amber);
                g.fillRect (t);
            }
            g.setColour (on ? juce::Colour (0xff1a1003) : col::glassTab);
            g.setFont (mono (12));
            g.drawText (names[i], t, juce::Justification::centred, false);
        }
        g.setColour (juce::Colour (0xff5b4118));
        g.fillRect (s.getX() + 8, s.getY() + 26, s.getWidth() - 16, 1.0f);

        const juce::Graphics::ScopedSaveState state (g);
        const auto l = list();
        g.reduceClipRegion (l.toNearestInt());
        const bool longer = total() > l.getHeight() + 1;
        float y = l.getY() - scroll;
        for (int i = 0; i < (int) rows.size(); ++i)
        {
            const auto& r = rows[(size_t) i];
            const juce::Rectangle<float> line (l.getX() + 5, y, l.getWidth() - 10, r.height());
            y += r.height();
            if (line.getBottom() < l.getY() || line.getY() > l.getBottom() || r.kind == Row::Gap)
                continue;
            paintRow (g, r, line, i == cursor, longer ? 12.0f : 0.0f);
        }
        if (! longer)
            return;
        const auto bar = juce::Rectangle<float> (l.getRight() - 9, l.getY() + 2, 3, l.getHeight() - 6);
        g.setColour (juce::Colour (0xff3a2b14));
        g.fillRect (bar);
        g.setColour (col::glassTab);
        const float part = l.getHeight() / total();
        g.fillRect (bar.getX(), bar.getY() + bar.getHeight() * scroll / total(), 3.0f, bar.getHeight() * part);
    }

    static void paintRow (juce::Graphics& g, const Row& r, juce::Rectangle<float> line, bool chosen, float right)
    {
        if (chosen || r.marked)
        {
            g.setColour (chosen ? col::glassRow : juce::Colour (0xff2a1e0c));
            g.fillRect (line);
        }
        auto in = line.reduced (6, 0).withTrimmedRight (right);
        auto c = r.colour.isTransparent() ? col::amberText : r.colour;
        if (r.kind == Row::Head)
            c = col::glassTab;
        if (chosen || r.marked)
            c = r.colour.isTransparent() ? col::hot : r.colour;
        if (r.marked)
        {
            g.setColour (col::amber);
            g.fillRect (line.getX(), line.getY() + 3, 3.0f, line.getHeight() - 6);
        }
        g.setColour (c);
        const auto f = mono (13);
        g.setFont (f);
        const float vw = std::min (in.getWidth() * 0.7f, widthOf (f, r.value) + 2);
        const bool bar = r.kind == Row::Param && r.info.choices.isEmpty() && r.info.step == 0
                         && (r.info.asPercent() || r.info.unit == "%") && r.info.min >= 0;
        const auto value = in.removeFromRight (bar ? 46 : vw);
        if (r.value.isNotEmpty())
            g.drawFittedText (r.value, value.toNearestInt(), juce::Justification::centredRight, 1, 0.75f);
        if (bar)
        {
            const auto b = in.removeFromRight (66).withSizeKeepingCentre (62, 8);
            const float n = r.info.toNorm (r.v);
            for (int i = 0; i < 12; ++i)
            {
                g.setColour ((float) i + 0.5f < n * 12 ? col::amber : juce::Colour (0xff3a2b14));
                g.fillRect (b.getX() + (float) i * 5.17f, b.getY(), 3.8f, 8.0f);
            }
            g.setColour (c);
        }
        g.drawFittedText (r.name, in.withTrimmedRight (6).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
        if (r.kind == Row::Head)
        {
            const float x = in.getX() + widthOf (f, r.name) + 8;
            g.setColour (juce::Colour (0xff5b4118));
            g.fillRect (x, line.getCentreY(), std::max (0.0f, line.getRight() - 6 - right - x), 1.0f);
        }
    }
};

PartPtr makeScreen (State& s, int which)
{
    return std::make_unique<Screen> (s, which);
}
} // namespace proteon::ui
