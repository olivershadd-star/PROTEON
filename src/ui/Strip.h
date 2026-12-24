// PROTEON - ANKS Labs
// Une piste de la console : ses quatre cases, ses envois, son volume.
#pragma once
#include "Editor.h"
#include "Fader.h"

namespace proteon::ui
{
struct Strip final : juce::Component
{
    State& st;
    Lab& lab;
    int slot;
    Knob pan, a, b;
    Btn solo { "S", [this] { edit ([] (Track& t) { t.solo = ! t.solo; }); }, "Solo" },
        mute { "M", [this] { edit ([] (Track& t) { t.mute = ! t.mute; }); }, "Muet" };
    std::array<Lab::Cell, 4> cells {};
    std::array<int, 2> run { -1, -1 };
    std::array<float, 2> peak {};
    std::map<juce::uint64, std::vector<float>> thumbs;
    bool dragFader = false;
    float faderAt = 0; // place precise du volume pendant le geste
    int lastY = 0;

    Strip (State& s, int i) : st (s), lab (s.lab), slot (i)
    {
        auto make = [] (const char* n, float lo, float hi)
        {
            ParamInfo p;
            p.name = n;
            p.min = lo;
            p.max = hi;
            return p;
        };
        pan.set (make ("PAN", -1, 1), 0);
        a.set (make ("ENV. A", 0, 1), 0);
        b.set (make ("ENV. B", 0, 1), 0);
        pan.onChange = [this] (float v) { edit ([v] (Track& t) { t.pan = v; }); };
        a.onChange = [this] (float v) { edit ([v] (Track& t) { t.sendA = v; }); };
        b.onChange = [this] (float v) { edit ([v] (Track& t) { t.sendB = v; }); };
        for (auto* k : { &pan, &a, &b })
        {
            k->compact = true;
            k->onStart = [this] { lab.remember ("mix"); };
            addAndMakeVisible (k);
        }
        a.accent = b.accent = col::amber;
        a.setTooltip (U8 ("Envoi vers la réverbe"));
        b.setTooltip ("Envoi vers le delay");
        solo.size = mute.size = 11;
        solo.onColour = col::amber;
        addAndMakeVisible (solo);
        addAndMakeVisible (mute);
    }

    int track() const { return st.bank + slot; }

    Track& data() const { return lab.project.tracks[(size_t) track()]; }

    void edit (std::function<void (Track&)> f)
    {
        lab.setMix (track(), std::move (f));
        rebuild();
    }

    juce::Rectangle<int> cellRect (int i) const { return { 3, 44 + i * 41, getWidth() - 6, 38 }; }

    juce::Rectangle<int> faderRect() const { return { 50, 296, 26, getHeight() - 296 - 30 }; }

    void resized() override
    {
        const int w = getWidth();
        pan.setBounds (3, 211, 32, 42);
        a.setBounds (w / 2 - 16, 211, 32, 42);
        b.setBounds (w - 35, 211, 32, 42);
        solo.setBounds (w / 2 - 28, 262, 26, 22);
        mute.setBounds (w / 2 + 2, 262, 26, 22);
    }

    void rebuild()
    {
        const auto& t = data();
        const bool on = t.c != nullptr;
        pan.update (t.pan);
        a.update (t.sendA);
        b.update (t.sendB);
        solo.setOn (t.solo);
        mute.setOn (t.mute);
        for (auto* k : { &pan, &a, &b })
            k->setVisible (on);
        solo.setVisible (on);
        mute.setVisible (on);
        tick (true);
        if (thumbs.size() > 24)
            thumbs.clear();
        repaint();
    }

    void tick (bool force = false)
    {
        const int t = track();
        bool redraw = false;
        for (int i = 0; i < 4; ++i)
        {
            const auto c = lab.cell (t, st.cells + i);
            if (c != cells[(size_t) i])
            {
                cells[(size_t) i] = c;
                redraw = true;
            }
        }
        const std::array<int, 2> r { lab.core.sounding[(size_t) t].load(),
            lab.core.arrangement ? lab.core.sounding[(size_t) t].load() : lab.core.wanted[(size_t) t].load() };
        if (r != run)
        {
            run = r;
            redraw = true;
        }
        if (redraw && ! force)
            repaint (0, 40, getWidth(), 170);
        const float pl = lab.core.peaks[(size_t) t * 2], pr = lab.core.peaks[(size_t) t * 2 + 1];
        if (std::abs (pl - peak[0]) > 0.003f || std::abs (pr - peak[1]) > 0.003f)
        {
            peak = { pl, pr };
            repaint (8, 290, 36, getHeight() - 316);
        }
    }

    static float toY (float db)
    {
        return db <= -60 ? 1.0f : (db > 6 ? 0.0f : (6 - db) / (db > -24 ? 48.0f : 48.0f + (-24 - db) * 0.35f));
    }

    float faderPos (float db) const
    {
        const float n = juce::jlimit (0.0f, 1.0f, std::pow ((juce::jlimit (-60.0f, 6.0f, db) + 60) / 66.0f, 2.2f));
        return 1 - n;
    }

    float dbAt (float y) const { return std::pow (juce::jlimit (0.0f, 1.0f, 1 - y), 1 / 2.2f) * 66 - 60; }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto p = e.getPosition();
        const bool has = data().c != nullptr;
        if (p.y < 42 || p.y > getHeight() - 28)
        {
            if (e.mods.isPopupMenu())
            {
                menu();
                return;
            }
            lab.select (track());
            return;
        }
        for (int i = 0; i < 4; ++i)
            if (cellRect (i).contains (p))
            {
                if (! has)
                {
                    lab.select (track());
                    return;
                }
                if (e.mods.isPopupMenu())
                {
                    cellMenu (st.cells + i);
                    return;
                }
                lab.select (track());
                lab.launch (track(), st.cells + i);
                return;
            }
        if (has && faderRect().expanded (10, 8).contains (p))
        {
            lab.remember ("mix");
            dragFader = true;
            faderAt = faderPos (data().gainDb);
            lastY = e.y;
        }
        else
            lab.select (track());
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! dragFader)
            return;
        const float speed = e.mods.isShiftDown() ? 0.12f : 1.0f;
        faderAt = juce::jlimit (0.0f, 1.0f, faderAt + speed * (float) (e.y - lastY) / (float) faderRect().getHeight());
        lastY = e.y;
        const float db = std::round (dbAt (faderAt) * 10) / 10;
        edit ([db] (Track& t) { t.gainDb = db; });
    }

    void mouseUp (const juce::MouseEvent&) override { dragFader = false; }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (faderRect().expanded (10, 8).contains (e.getPosition()))
            edit ([] (Track& t) { t.gainDb = 0; });
    }

    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        if (e.y > 40 && e.y < 210)
        {
            const int n = w.deltaY > 0 ? 0 : 4;
            if (n != st.cells)
            {
                st.cells = n;
                st.refresh();
            }
        }
        else if (e.y > 290 && data().c)
        {
            const float step = e.mods.isShiftDown() ? 0.1f : 0.5f;
            lab.remember ("mix");
            edit ([&] (Track& t) { t.gainDb = juce::jlimit (-60.0f, 6.0f, t.gainDb + (w.deltaY > 0 ? step : -step)); });
        }
    }

    void cellMenu (int v)
    {
        juce::PopupMenu m, copy;
        for (int i = 0; i < kVariants; ++i)
            copy.addItem (10 + i, "Variante " + letter (i), i != v);
        m.addSectionHeader (data().name + "  " + letter (v));
        m.addSubMenu ("Copier vers", copy);
        m.showMenuAsync ({},
            [this, v] (int r)
            {
                if (r >= 10)
                {
                    lab.select (track());
                    lab.copyVariant (v, r - 10);
                }
            });
    }

    void menu()
    {
        juce::PopupMenu m, add, copy;
        const bool has = data().c != nullptr;
        for (int i = 0; i < roles().size(); ++i)
            add.addItem (100 + i, roleName (roles()[i]));
        add.addSeparator();
        add.addItem (199, "Construction manuelle (oscillateurs MODULAR)");
        for (int i = 0; i < kTracks; ++i)
            if (i != track())
                copy.addItem (200 + i,
                    String (i + 1).paddedLeft ('0', 2) + "  "
                        + (lab.project.tracks[(size_t) i].c ? lab.project.tracks[(size_t) i].name : String ("(vide)")));
        m.addSectionHeader (String (track() + 1).paddedLeft ('0', 2) + "  " + (has ? data().name : String ("(vide)")));
        m.addItem (1, U8 ("Verrouiller : TIRER n'y touche plus"), has, data().locked);
        m.addItem (2, "Refaire cette piste", has && data().part >= 0);
        m.addItem (3, "Renommer", has);
        m.addSubMenu ("Copier cette construction vers", copy, has);
        m.addItem (4, "Retirer la piste", has);
        m.addSeparator();
        m.addSubMenu ("Ajouter une piste", add);
        m.showMenuAsync ({},
            [this] (int r)
            {
                if (r == 0)
                    return;
                if (r == 1)
                {
                    data().locked = ! data().locked;
                    st.refresh();
                }
                if (r == 2)
                {
                    lab.select (track());
                    lab.redrawSelected();
                }
                if (r == 4)
                    lab.removeTrack (track());
                if (r >= 100 && r < 199)
                    lab.addTrack (roles()[r - 100]);
                if (r == 199)
                    lab.addManual();
                if (r >= 200)
                {
                    lab.select (track());
                    lab.copySoundTo (r - 200);
                }
                if (r == 3)
                {
                    auto* w = new juce::AlertWindow ("Nom de la piste", {}, juce::MessageBoxIconType::NoIcon);
                    w->addTextEditor ("n", data().name);
                    w->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
                    w->addButton ("Annuler", 0, juce::KeyPress (juce::KeyPress::escapeKey));
                    w->enterModalState (true,
                        juce::ModalCallbackFunction::create (
                            [this, w, t = track()] (int ok)
                            {
                                if (ok == 1)
                                {
                                    lab.project.tracks[(size_t) t].name =
                                        w->getTextEditorContents ("n").substring (0, 14);
                                    st.refresh();
                                }
                            }),
                        true);
                }
            });
    }

    void drawWave (juce::Graphics& g, juce::Rectangle<float> r, const AssetPtr& a)
    {
        auto& v = thumbs[a->key];
        if (v.empty())
        {
            const int n = 40, f = a->audio.getNumSamples();
            float top = 1e-5f;
            for (int i = 0; i < n; ++i)
            {
                v.push_back (a->audio.getMagnitude ((int) ((juce::int64) f * i / n), std::max (1, f / n)));
                top = std::max (top, v.back());
            }
            for (auto& x : v)
                x /= top;
        }
        const float w = r.getWidth() / (float) v.size();
        for (size_t i = 0; i < v.size(); ++i)
        {
            const float h = std::max (1.5f, v[i] * r.getHeight());
            g.fillRect (r.getX() + (float) i * w, r.getCentreY() - h / 2, std::max (1.0f, w - 0.7f), h);
        }
    }

    void drawNotes (juce::Graphics& g, juce::Rectangle<float> r, const Pattern& p)
    {
        int lo = 127, hi = 0;
        for (int i = 0; i < p.length; ++i)
            if (p.steps[(size_t) i].on)
            {
                lo = std::min (lo, p.steps[(size_t) i].note);
                hi = std::max (hi, p.steps[(size_t) i].note);
            }
        const float w = r.getWidth() / (float) p.length;
        for (int i = 0; i < p.length; ++i)
        {
            const auto& s = p.steps[(size_t) i];
            if (! s.on)
                continue;
            const float y = hi == lo ? 0.5f : 1 - (float) (s.note - lo) / (float) (hi - lo);
            g.fillRect (r.getX() + (float) i * w, r.getY() + y * (r.getHeight() - 3),
                std::max (1.5f, w * (float) std::min (s.len, p.length - i) - 0.8f), 3.0f);
        }
    }

    void paint (juce::Graphics& g) override
    {
        const auto& t = data();
        const bool sel = lab.selected == track();
        frame (g, getLocalBounds().toFloat(), col::well, sel ? col::red : col::line);
        if (sel)
        {
            g.setGradientFill ({ col::redDim, 0, 0, col::redDim.withAlpha (0.0f), 0, 90, false });
            g.fillRect (1, 1, getWidth() - 2, 90);
        }
        g.setColour (t.c ? col::text : col::faint);
        g.setFont (titleFont (15));
        g.drawText (String (track() + 1).paddedLeft ('0', 2), 9, 4, 40, 18, juce::Justification::left);
        g.setFont (font (11.5f, true));
        g.drawText (t.c ? t.name : U8 ("—"), 9, 22, getWidth() - 14, 16, juce::Justification::left);
        if (t.locked)
        {
            g.setColour (col::amber);
            g.setFont (font (9.5f, true));
            g.drawText ("VERROU", 30, 5, getWidth() - 36, 14, juce::Justification::right);
        }
        for (int i = 0; i < 4; ++i)
        {
            const int v = st.cells + i;
            const auto r = cellRect (i).toFloat();
            const auto c = cells[(size_t) i];
            const bool playing = run[0] == v, queued = ! playing && run[1] == v && lab.core.playing;
            frame (g, r, playing ? col::red.withMultipliedBrightness (0.62f) : col::raised,
                playing ? col::redHi : (queued ? col::amber : col::line));
            g.setColour (playing || queued ? col::text : col::dim);
            g.setFont (font (9.5f, true));
            g.drawText (letter (v), r.reduced (4, 3), juce::Justification::topLeft);
            if (! t.c)
                continue;
            juce::Path p;
            p.addTriangle (r.getX() + 5, r.getY() + 19, r.getX() + 5, r.getY() + 28, r.getX() + 12, r.getY() + 23.5f);
            g.fillPath (p);
            const auto in = r.withTrimmedLeft (18).reduced (3, 7);
            const auto& a = t.assets[(size_t) v];
            g.setColour ((playing ? col::text : (c == Lab::Cell::Ready ? juce::Colour (0xffc9c6c0) : col::faint)));
            if (a && c != Lab::Cell::Waiting)
                drawWave (g, in, a);
            else
                drawNotes (g, in, t.c->patterns[(size_t) v]);
            if (c == Lab::Cell::Rendering)
            {
                g.setColour (col::amber);
                g.fillRect (r.getX() + 2, r.getBottom() - 3, r.getWidth() - 4, 2.0f);
            }
            else if (c == Lab::Cell::Stale)
            {
                g.setColour (col::amber);
                g.fillEllipse (r.getRight() - 9, r.getY() + 4, 5, 5);
            }
        }
        if (! t.c)
            return;
        const auto f = faderRect().toFloat();
        for (int ch = 0; ch < 2; ++ch)
        {
            const float n =
                juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (peak[(size_t) ch], -60.0f) + 48) / 48);
            const int segs = (int) f.getHeight() / 6;
            for (int k = 0; k < segs; ++k)
            {
                const float q = (float) k / (float) segs;
                g.setColour (q < n ? (q > 0.93f ? col::redHi : col::amber) : col::raised);
                g.fillRect (12.0f + (float) ch * 11, f.getBottom() - 5 - (float) k * 6, 9.0f, 4.0f);
            }
        }
        g.setColour (col::back);
        g.fillRoundedRectangle (f.getCentreX() - 2, f.getY(), 4, f.getHeight(), 2);
        g.setFont (font (9.5f));
        for (int db : { 6, 0, -6, -12, -24, -48 })
        {
            const float y = f.getY() + faderPos ((float) db) * f.getHeight();
            g.setColour (col::faint);
            g.drawHorizontalLine ((int) y, f.getRight() - 4, f.getRight() + 1);
            g.setColour (col::dim);
            g.drawText (String (db), (int) f.getRight() + 5, (int) y - 6, 20, 12, juce::Justification::left);
        }
        const auto cap = juce::Rectangle<float> (26, 13).withCentre (
            { f.getCentreX(), f.getY() + faderPos (t.gainDb) * f.getHeight() });
        g.setGradientFill (
            { juce::Colour (0xff6a6a70), 0, cap.getY(), juce::Colour (0xff2b2b30), 0, cap.getBottom(), false });
        g.fillRoundedRectangle (cap, 2);
        g.setColour (col::redHi);
        g.fillRect (cap.withSizeKeepingCentre (24, 2));
        const juce::Rectangle<float> foot (3, (float) getHeight() - 25, (float) getWidth() - 6, 22);
        frame (g, foot, sel ? col::red : col::raised, sel ? col::redHi : col::line);
        g.setColour (col::text);
        g.setFont (font (12, true));
        g.drawText (decibels (t.gainDb) + " dB", foot, juce::Justification::centred);
    }
};
} // namespace proteon::ui
