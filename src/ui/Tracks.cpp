// PROTEON - ANKS Labs
// A gauche : huit pistes visibles sur seize. Chacune a son rack, ses variantes A a H et son volume.
#include "Editor.h"

namespace proteon::ui
{
// ====================================================================== petites images d'un son
void paintWave (juce::Graphics& g, juce::Rectangle<float> r, const AssetPtr& a, int bars)
{
    static std::map<std::pair<juce::uint64, int>, std::vector<float>> cache;
    auto& v = cache[{ a->key, bars }];
    if (v.empty())
    {
        const int f = a->audio.getNumSamples();
        float top = 1e-5f;
        for (int i = 0; i < bars; ++i)
        {
            v.push_back (a->audio.getMagnitude ((int) ((juce::int64) f * i / bars), std::max (1, f / bars)));
            top = std::max (top, v.back());
        }
        for (auto& x : v)
            x = std::pow (x / top, 0.75f);
        if (cache.size() > 200)
        {
            const auto keep = v;
            cache.clear();
            cache[{ a->key, bars }] = keep;
            paintWave (g, r, a, bars);
            return;
        }
    }
    const float w = r.getWidth() / (float) bars;
    juce::RectangleList<float> list;
    list.ensureStorageAllocated (bars);
    for (int i = 0; i < bars; ++i)
    {
        const float h = std::max (1.4f, v[(size_t) i] * r.getHeight());
        list.addWithoutMerging ({ r.getX() + (float) i * w, r.getCentreY() - h / 2, std::max (1.0f, w - 1.2f), h });
    }
    g.fillRectList (list);
}

void paintPattern (juce::Graphics& g, juce::Rectangle<float> r, const Pattern& p)
{
    int lo = 127, hi = 0;
    for (int i = 0; i < p.length; ++i)
        if (const auto& s = p.steps[(size_t) i]; s.on)
        {
            lo = std::min (lo, s.note);
            hi = std::max (hi, s.note);
        }
    const float w = r.getWidth() / (float) p.length;
    for (int i = 0; i < p.length; ++i)
    {
        const auto& s = p.steps[(size_t) i];
        if (! s.on)
            continue;
        const float y = hi == lo ? 0.5f : 1 - (float) (s.note - lo) / (float) (hi - lo);
        g.fillRect (r.getX() + (float) i * w, r.getY() + y * (r.getHeight() - 4),
            std::max (2.0f, w * (float) std::min (s.len, p.length - i) - 1.5f), 4.0f);
    }
}

// ====================================================================== une piste
struct Lane final : juce::Component, juce::SettableTooltipClient
{
    static constexpr int kPads = 10, kPad = 21;
    State& st;
    Lab& lab;
    const int slot;
    Btn keep { Icon::Lock, [this] { edit ("verrou", [] (Track& t) { t.locked = ! t.locked; }); },
        U8 ("Garder cette piste : TIRER n'y touche plus") },
        solo { "S", [this] { edit ("mix", [] (Track& t) { t.solo = ! t.solo; }); }, "Solo" },
        mute { "M", [this] { edit ("mix", [] (Track& t) { t.mute = ! t.mute; }); }, "Muet" },
        more { Icon::More, [this] { trackMenu (st, track()); }, "Menu de la piste" };
    std::array<Lab::Cell, kVariants> cells {};
    int playing = -1, wanted = -1, head = -1, count = 0;
    bool blink = false, dragging = false;
    float place = 0;
    int lastX = 0;

    Lane (State& s, int i) : st (s), lab (s.lab), slot (i)
    {
        keep.colour = solo.colour = col::amber;
        for (auto* b : { &keep, &solo, &mute, &more })
            addAndMakeVisible (b);
    }

    int track() const { return st.firstTrack + slot; }

    Track& data() const { return lab.project.tracks[(size_t) track()]; }

    void edit (const char* tag, std::function<void (Track&)> f)
    {
        lab.remember (tag);
        lab.setMix (track(), std::move (f));
        st.refresh();
    }

    void resized() override
    {
        keep.setBounds (262, 6, 24, 20);
        solo.setBounds (290, 6, 24, 20);
        mute.setBounds (318, 6, 24, 20);
        more.setBounds (346, 6, 16, 20);
    }

    juce::Rectangle<int> pad (int v) const { return { kPads + v * kPad, 59, 19, 18 }; }

    juce::Rectangle<float> wave() const { return { 10, 30, 348, 24 }; }

    juce::Rectangle<float> fader() const { return { 188, 68, 118, 1 }; }

    static float toPlace (float db) { return std::pow ((juce::jlimit (-60.0f, 6.0f, db) + 60) / 66, 2.2f); }

    static float toDb (float p) { return std::pow (juce::jlimit (0.0f, 1.0f, p), 1 / 2.2f) * 66 - 60; }

    void rebuild()
    {
        const auto& t = data();
        const bool has = t.c != nullptr;
        for (auto* b : { &keep, &solo, &mute })
            b->setVisible (has);
        keep.setOn (t.locked);
        solo.setOn (t.solo);
        mute.setOn (t.mute);
        read();
        repaint();
    }

    bool read()
    {
        const int t = track();
        bool changed = false;
        auto put = [&changed] (auto& x, auto v)
        {
            changed |= x != v;
            x = v;
        };
        for (int v = 0; v < kVariants; ++v)
            put (cells[(size_t) v], lab.cell (t, v));
        put (playing, lab.core.sounding[(size_t) t].load());
        put (wanted, lab.core.arrangement || ! lab.core.playing ? playing : lab.core.wanted[(size_t) t].load());
        return changed;
    }

    void tick()
    {
        bool dirty = read();
        if (++count % 8 == 0)
        {
            blink = ! blink;
            dirty |= wanted != playing;
        }
        if (dirty)
        {
            repaint();
            return;
        }
        int now = -1;
        const auto& t = data();
        if (t.c && playing >= 0)
        {
            const double x = lab.core.pos16 / t.c->loopLen16 (playing);
            now = (int) (wave().getX() + (x - std::floor (x)) * wave().getWidth());
        }
        if (now == head)
            return;
        for (int x : { head, now })
            if (x >= 0)
                repaint (x - 2, 28, 5, 28);
        head = now;
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        dragging = false;
        if (! data().c)
        {
            if (e.mods.isPopupMenu())
                trackMenu (st, track());
            else
                addTrackMenu (st, nullptr);
            return;
        }
        for (int v = 0; v < kVariants; ++v)
            if (pad (v).contains (e.getPosition()))
            {
                if (e.mods.isPopupMenu())
                {
                    padMenu (v);
                    return;
                }
                lab.select (track());
                lab.launch (track(), v);
                return;
            }
        if (e.y > 56 && e.x > 182)
        {
            lab.remember ("mix");
            dragging = true;
            place = toPlace (data().gainDb);
            lastX = e.x;
            return;
        }
        if (e.mods.isPopupMenu())
        {
            trackMenu (st, track());
            return;
        }
        lab.select (track());
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! dragging)
            return;
        place = juce::jlimit (
            0.0f, 1.0f, place + (float) (e.x - lastX) / fader().getWidth() * (e.mods.isShiftDown() ? 0.15f : 1.0f));
        lastX = e.x;
        volume (toDb (place));
    }

    void volume (float db)
    {
        db = std::round (juce::jlimit (-60.0f, 6.0f, db) * 10) / 10;
        lab.setMix (track(), [db] (Track& t) { t.gainDb = db; });
        repaint();
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (! data().c)
            return;
        if (e.y > 56 && e.x > 182)
            volume (0);
        else if (e.y < 28 && e.x < 116)
            ask ("Renommer la piste", {}, data().name,
                [&s = st, t = track()] (const String& name)
                {
                    if (name.trim().isEmpty())
                        return;
                    s.lab.remember ("nom");
                    s.lab.project.tracks[(size_t) t].name = name.trim().substring (0, 14);
                    s.refresh();
                });
    }

    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        if (e.y > 56 && e.x > 182 && data().c)
        {
            const float step = e.mods.isShiftDown() ? 0.1f : 0.5f;
            lab.remember ("mix");
            volume (data().gainDb + (w.deltaY > 0 ? step : -step));
            return;
        }
        Component::mouseWheelMove (e, w);
    }

    void padMenu (int v)
    {
        juce::PopupMenu m, copy;
        for (int i = 0; i < kVariants; ++i)
            copy.addItem (10 + i, "Variante " + letter (i), i != v);
        m.addSectionHeader (data().name + "  " + letter (v));
        m.addItem (1, U8 ("Garder : VARIER n'y touche plus"), true, (data().kept >> v & 1) != 0);
        m.addSubMenu ("Copier vers", copy);
        m.showMenuAsync ({},
            [&s = st, v, t = track()] (int r)
            {
                if (r == 0)
                    return;
                s.lab.select (t);
                if (r == 1)
                    s.lab.keepVariant (v);
                else
                    s.lab.copyVariant (v, r - 10);
                s.refresh();
            });
    }

    void paint (juce::Graphics& g) override
    {
        const auto& t = data();
        const bool chosen = lab.selected == track() && t.c;
        const auto r = getLocalBounds().toFloat();
        frame (g, r, 14, chosen ? col::redDark : col::well, chosen ? col::red : col::edge);
        g.setColour (t.c ? (chosen ? col::hot : col::redText) : col::faint);
        g.setFont (title (17, Weight::Bold));
        g.drawText (String (track() + 1).paddedLeft ('0', 2), 14, 4, 26, 24, juce::Justification::centredLeft);
        g.setFont (title (15));
        g.setColour (t.c ? col::text : col::faint);
        g.drawFittedText (t.c ? t.name : String ("libre"), 42, 4, 72, 24, juce::Justification::centredLeft, 1, 0.62f);
        if (! t.c)
        {
            g.setColour (col::faint);
            g.setFont (body (12.5f));
            g.drawText (U8 ("Clique pour ajouter une piste"), 0, 30, getWidth(), 24, juce::Justification::centred);
            return;
        }
        paintOrigins (g, t);
        paintSound (g, t);
        for (int v = 0; v < kVariants; ++v)
            paintPad (g, t, v);
        paintVolume (g, t);
    }

    void paintOrigins (juce::Graphics& g, const Track& t) const
    {
        static const char* const tags[] = { "RX", "OSC", "ZCR", "WAVE" };
        const auto o = t.c->source == SourceKind::Rx ? Origin::RandomizerX : Origin::Modular;
        const String tag = tags[(int) t.c->source];
        g.setFont (title (10.5f));
        const float w = widthOf (title (10.5f), tag) + 11;
        g.setColour (col::of (o));
        g.drawRect (juce::Rectangle<float> (117, 8, w, 17), 1);
        g.setColour (col::textOf (o));
        g.drawText (tag, juce::Rectangle<float> (117, 8, w, 17), juce::Justification::centred);
        float x = 117 + w + 8;
        for (auto& m : t.c->chain)
        {
            g.setColour ((m.type.startsWith ("modular.") ? col::red : col::amber).withAlpha (m.on ? 1.0f : 0.3f));
            g.fillRect (x, 13.0f, 7.0f, 7.0f);
            x += 10;
        }
    }

    void paintSound (juce::Graphics& g, const Track& t) const
    {
        const int v = playing >= 0 ? playing : t.variant;
        const auto& a = t.assets[(size_t) v];
        const auto c = t.c->source == SourceKind::Rx ? col::amber : col::red;
        const bool live = lab.liveActive() && lab.selected == track();
        g.setColour (c.withAlpha (t.mute ? 0.3f : (a ? 0.8f : 0.45f)));
        if (a)
            paintWave (g, wave(), a, 116);
        else
            paintPattern (g, wave().reduced (0, 3), t.c->patterns[(size_t) v]);
        if (cells[(size_t) v] == Lab::Cell::Rendering || live)
        {
            g.setColour (live ? col::red : col::amber);
            g.fillRect (wave().getX(), 55.0f, wave().getWidth(), 1.5f);
        }
        if (playing < 0)
            return;
        const double x = lab.core.pos16 / t.c->loopLen16 (playing);
        g.setColour (col::hot);
        g.fillRect (wave().getX() + (float) (x - std::floor (x)) * wave().getWidth() - 0.8f, 29.0f, 1.6f, 26.0f);
    }

    void paintPad (juce::Graphics& g, const Track& t, int v) const
    {
        const auto r = pad (v).toFloat().reduced (0.5f);
        const auto c = cells[(size_t) v];
        const bool on = playing == v, queued = ! on && wanted == v, leaving = on && wanted != v;
        const bool ready = c == Lab::Cell::Ready || c == Lab::Cell::Stale;
        auto fill = ready ? juce::Colour (0xff2b262d) : col::well;
        auto edge = ready ? col::lineHi : juce::Colour (0xff3a343a);
        if (on && ! (leaving && blink))
        {
            fill = col::redFill;
            edge = col::red;
        }
        else if (queued)
        {
            edge = col::amber;
            fill = blink ? juce::Colour (0xff5a3c12) : fill;
        }
        else if (! lab.core.playing && t.variant == v)
            edge = col::red;
        g.setColour (fill);
        g.fillRect (r);
        g.setColour (edge);
        g.drawRect (r, 1);
        g.setColour (on ? juce::Colours::white : (ready || queued ? col::text : col::faint));
        g.setFont (title (11));
        g.drawText (letter (v), r, juce::Justification::centred);
        if (c == Lab::Cell::Rendering)
        {
            g.setColour (col::amber);
            g.fillRect (r.getX() + 2, r.getBottom() - 2.5f, r.getWidth() - 4, 2.0f);
        }
        if (c == Lab::Cell::Stale || (t.kept >> v & 1))
        {
            g.setColour ((t.kept >> v & 1) ? col::hot : col::amber);
            g.fillRect (r.getRight() - 4.5f, r.getY() + 1.5f, 3.0f, 3.0f);
        }
    }

    void paintVolume (juce::Graphics& g, const Track& t) const
    {
        const auto f = fader();
        const auto c = t.c->source == SourceKind::Rx ? col::amber : col::red;
        const float x = f.getX() + toPlace (t.gainDb) * f.getWidth(), y = f.getY();
        g.setColour (juce::Colour (0xff3d363d));
        g.fillRect (f.getX(), y - 1.5f, f.getWidth(), 3.0f);
        g.setColour (t.mute ? col::faint : c);
        g.fillRect (f.getX(), y - 1.5f, x - f.getX(), 3.0f);
        juce::Path cap;
        cap.startNewSubPath (x - 2, y - 6.5f);
        cap.lineTo (x + 6, y - 6.5f);
        cap.lineTo (x + 2, y + 6.5f);
        cap.lineTo (x - 6, y + 6.5f);
        cap.closeSubPath();
        g.setColour (col::hot);
        g.fillPath (cap);
        g.setColour (col::text);
        g.setFont (title (12, Weight::Medium));
        g.drawText (decibels (t.gainDb) + " dB", 306, 59, 56, 18, juce::Justification::centredRight);
    }
};

// ====================================================================== la colonne
struct Tracks final : Part
{
    std::array<std::unique_ptr<Lane>, 8> lanes;
    std::array<Btn, kVariants> all;
    Btn up { Icon::Up, [this] { roll (-1); }, U8 ("Pistes précédentes") },
        down { Icon::Down, [this] { roll (1); }, "Pistes suivantes" },
        halt { U8 ("Tout arrêter"), [this] { lab.stopAll(); } },
        add { "+ Piste", [this] { addTrackMenu (st, &add); },
            U8 ("Une piste de plus, tirée dans le style du morceau") };

    explicit Tracks (State& s) : Part (s)
    {
        for (int i = 0; i < 8; ++i)
        {
            lanes[(size_t) i] = std::make_unique<Lane> (s, i);
            addAndMakeVisible (*lanes[(size_t) i]);
            auto& b = all[(size_t) i];
            b.text = letter (i);
            b.size = 11;
            b.onClick = [this, i] { lab.launchRow (i); };
            b.setTooltip ("Toutes les pistes en variante " + letter (i));
            addAndMakeVisible (b);
        }
        for (auto* b : { &up, &down, &halt, &add })
            addAndMakeVisible (b);
        halt.size = add.size = 10.5f;
    }

    void resized() override
    {
        up.setBounds (318, 8, 26, 18);
        down.setBounds (347, 8, 26, 18);
        for (int i = 0; i < 8; ++i)
        {
            all[(size_t) i].setBounds (56 + i * 21, 30, 19, 17);
            lanes[(size_t) i]->setBounds (6, 52 + i * 88, 368, 84);
        }
        halt.setBounds (229, 30, 78, 17);
        add.setBounds (312, 30, 61, 17);
    }

    void roll (int d)
    {
        st.firstTrack = juce::jlimit (0, 8, st.firstTrack + d);
        st.refresh();
    }

    void rebuild() override
    {
        up.setEnabled (st.firstTrack > 0);
        down.setEnabled (st.firstTrack < 8);
        for (auto& l : lanes)
            l->rebuild();
        repaint (0, 0, getWidth(), 52);
    }

    void tick() override
    {
        int row = -1;
        for (int t = 0; t < kTracks; ++t)
            if (track (t).c)
            {
                const int v = lab.core.sounding[(size_t) t];
                row = row == -1 || row == v ? v : -2;
            }
        for (int i = 0; i < 8; ++i)
            all[(size_t) i].setOn (row == i);
        for (auto& l : lanes)
            l->tick();
    }

    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
    {
        if (std::abs (w.deltaY) > 0.01f)
            roll (w.deltaY > 0 ? -1 : 1);
    }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        frame (g, r, 18, col::panel, col::edge);
        accents (g, r, 18, col::red);
        g.setColour (col::text);
        g.setFont (title (16, Weight::Bold));
        g.drawText ("PISTES", 14, 6, 80, 22, juce::Justification::centredLeft);
        g.setColour (col::dim);
        g.setFont (body (11.5f));
        g.drawText ("un rack complet par piste", 84, 9, 160, 18, juce::Justification::centredLeft);
        g.drawText (String (st.firstTrack + 1) + "-" + String (st.firstTrack + 8) + " / 16", 262, 9, 50, 18,
            juce::Justification::centredRight);
        g.drawText ("Tout en", 14, 30, 42, 17, juce::Justification::centredLeft);
    }
};

PartPtr makeTracks (State& s)
{
    return std::make_unique<Tracks> (s);
}
} // namespace proteon::ui
