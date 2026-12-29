// PROTEON - ANKS Labs
// L'ecran complet : place les panneaux, les rafraichit, lit les touches du clavier.
#include "Editor.h"

namespace proteon::ui
{
Root::Root (Lab& l) : st (l), lab (l)
{
    setSize (kWidth, kHeight);
    setOpaque (true);
    st.refresh = [safe = juce::Component::SafePointer<Root> (this)]
    {
        if (safe != nullptr) // appele aussi un peu plus tard, quand la fenetre a pu se fermer
            safe->refresh();
    };
    auto add = [this] (PartPtr p, int x, int y, int w, int h, std::function<bool()> visible = nullptr)
    {
        addAndMakeVisible (*p);
        p->setBounds (x, y, w, h);
        parts.push_back ({ std::move (p), std::move (visible) });
    };
    const auto rackSide = [this] { return ! st.mixing; };
    const auto when = [this] (View v) { return [this, v] { return ! st.mixing && ! st.choosing && st.view == v; }; };
    add (makeBrand (st), 10, 10, 380, 170);
    add (makeScreen (st, 2), 1490, 10, 380, 170);
    add (makeScreen (st, 0), 400, 10, 410, 298, rackSide);
    add (makeScreen (st, 1), 1070, 10, 410, 298, rackSide);
    add (makeCore (st), 816, 10, 248, 298, rackSide);
    add (makeTracks (st), 10, 190, 380, 760, rackSide);
    add (makeNav (st), 400, 318, 1080, 24, rackSide);
    add (makeRack (st), 400, 348, 1080, 484, when (View::Rack));
    add (makeKinetakt (st), 400, 348, 1080, 484, when (View::Kinetakt));
    add (makeDraw (st), 400, 348, 1080, 484, when (View::Draw));
    add (makeSong (st), 400, 348, 1080, 484, when (View::Song));
    add (makeChooser (st), 400, 348, 1080, 484, [this] { return ! st.mixing && st.choosing; });
    add (makeMacros (st), 1490, 190, 380, 760, rackSide);
    add (makeMixer (st), 10, 10, 1860, 822, [this] { return st.mixing; });
    add (makeStrip (st), 400, 840, 1080, 110);
    strip = parts.back().part.get();
    setWantsKeyboardFocus (true);
    lab.addChangeListener (this);
    refresh();
    startTimerHz (25);
}

Root::~Root()
{
    stopTimer();
    lab.removeChangeListener (this);
}

void Root::paint (juce::Graphics& g)
{
    g.fillAll (col::back);
    g.setColour (juce::Colour (0xff1b181d));
    for (int y = 0; y < kHeight; y += 24)
        for (int x = 0; x < kWidth; x += 24)
        {
            g.fillRect (x, y, 3, 1);
            g.fillRect (x, y, 1, 3);
        }
}

void Root::refresh()
{
    pending = false;
    if (st.heldFor != std::make_pair (lab.selected, lab.variant()) || ! lab.current())
        st.held.clear();
    st.blocks.clear();
    if (const auto* c = lab.current())
        st.blocks = blocksOf (*c);
    else
        st.choosing = false;
    if (st.choosing && st.chooseId != 0 && st.block (st.chooseId) == nullptr)
        st.choosing = false;
    st.firstTrack = juce::jlimit (0, kTracks - 8, st.firstTrack);
    const auto wide = juce::Rectangle<int> (10, 840, 1860, 110), narrow = juce::Rectangle<int> (400, 840, 1080, 110);
    strip->setBounds (st.mixing ? wide : narrow);
    bool changed = false;
    for (auto& p : parts)
    {
        const bool v = ! p.visible || p.visible();
        changed |= v != p.part->isVisible();
        p.part->setVisible (v);
    }
    if (changed && isShowing() && ! st.choosing)
        grabKeyboardFocus();
    for (auto& p : parts)
        if (p.part->isVisible())
            p.part->rebuild();
}

void Root::tickAll()
{
    for (auto& p : parts)
        if (p.part->isVisible())
            p.part->tick();
}

bool Root::keyPressed (const juce::KeyPress& k)
{
    using K = juce::KeyPress;
    const auto ctrl = juce::ModifierKeys::commandModifier;
    if (k == K::spaceKey)
    {
        lab.play (! lab.core.playing);
        return true;
    }
    if (k == K ('z', ctrl, 0))
    {
        lab.undo();
        return true;
    }
    if (k == K ('y', ctrl, 0))
    {
        lab.redo();
        return true;
    }
    if (k == K ('s', ctrl, 0))
    {
        saveFile (st, this);
        return true;
    }
    if (k == K::escapeKey)
    {
        if (st.choosing)
            st.choosing = false;
        else if (! st.held.empty())
            st.held.clear();
        else if (st.mixing)
            st.mixing = false;
        else
            return false;
        refresh();
        return true;
    }
    auto* c = st.view == View::Kinetakt && ! st.mixing && ! st.choosing ? lab.current() : nullptr;
    const bool side = k == K::leftKey || k == K::rightKey, up = k == K::upKey || k == K::downKey,
               del = k == K::deleteKey;
    if (! c || ! (side || up || del))
        return false;
    // comme sur KINETAKT : fleches = decalage et roulement du pas choisi, Suppr = ses locks
    auto p = c->patterns[(size_t) lab.variant()];
    const auto steps = st.held.empty() ? std::set<int> { st.step } : st.held;
    for (int i : steps)
    {
        auto& s = p.steps[(size_t) i];
        if (side)
            s.micro = juce::jlimit (-23, 23, s.micro + (k == K::rightKey ? 1 : -1));
        if (up)
            s.retrig = juce::jlimit (1, 8, s.retrig + (k == K::upKey ? 1 : -1));
        if (del)
            s.clearLocks();
    }
    lab.remember ("touche");
    lab.setPattern (p);
    refresh();
    return true;
}

bool Root::keyStateChanged (bool)
{
    const bool down = juce::KeyPress::isKeyCurrentlyDown ('f') || juce::KeyPress::isKeyCurrentlyDown ('F');
    if (down == fillKey)
        return false;
    fillKey = down;
    lab.core.fill = down;
    return true;
}
} // namespace proteon::ui

ProteonEditor::ProteonEditor (ProteonProcessor& p) : AudioProcessorEditor (p), root (p.lab), tips (this, 600)
{
    using proteon::ui::Root;
    setLookAndFeel (&look);
    juce::LookAndFeel::setDefaultLookAndFeel (&look);
    addAndMakeVisible (root);
    setResizable (true, true);
    setResizeLimits (Root::kWidth / 2, Root::kHeight / 2, Root::kWidth * 2, Root::kHeight * 2);
    getConstrainer()->setFixedAspectRatio ((double) Root::kWidth / Root::kHeight);
    double s = 1;
    if (const auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        s = std::min ({ 1.0, d->userArea.getWidth() * 0.99 / Root::kWidth,
            (d->userArea.getHeight() - 40) * 0.99 / Root::kHeight });
    setSize ((int) (Root::kWidth * s), (int) (Root::kHeight * s));
}

ProteonEditor::~ProteonEditor()
{
    juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
    setLookAndFeel (nullptr);
}

void ProteonEditor::resized()
{
    root.setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) proteon::ui::Root::kWidth));
    root.setTopLeftPosition (0, 0);
}

juce::AudioProcessorEditor* ProteonProcessor::createEditor()
{
    return new ProteonEditor (*this);
}
