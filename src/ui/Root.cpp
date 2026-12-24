// PROTEON - ANKS Labs
// L'ecran complet : place les panneaux, les rafraichit, lit les touches du clavier.
#include "Editor.h"

namespace proteon::ui
{
Root::Root (Lab& l) : st (l), lab (l)
{
    setSize (1600, 900);
    st.refresh = [this] { refresh(); };
    auto add = [this] (std::unique_ptr<Part> p, int x, int y, int w, int h)
    {
        addAndMakeVisible (*p);
        p->setBounds (x, y, w, h);
        parts.push_back (std::move (p));
    };
    add (makeTop (st), 0, 0, 1600, 53);
    add (makeMidiMix (st), 6, 60, 392, 314);
    add (makeC9 (st), 6, 380, 392, 172);
    add (makeSession (st), 404, 60, 828, 492);
    add (makeGrid (st), 1238, 60, 356, 304);
    add (makeBeatStep (st), 1238, 370, 356, 182);
    add (makeBottom (st), 6, 558, 1588, 302);
    add (makeStatus (st), 6, 866, 1588, 30);
    add (makeMixer (st), 6, 60, 1588, 800);
    mixer = parts.back().get();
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

void Root::refresh()
{
    if (st.heldFor != std::make_pair (lab.selected, lab.variant()) || ! lab.current())
        st.held.clear();
    st.blocks.clear();
    if (auto* c = lab.current())
        for (auto& b : blocksOf (*c))
            if (b.parent == 0 || st.open.count (b.parent))
                st.blocks.push_back (b);
    st.firstBlock = juce::jlimit (0, std::max (0, (int) st.blocks.size() - 3), st.firstBlock);
    if (mixer->isVisible() != st.mixing)
    {
        mixer->setVisible (st.mixing);
        if (isShowing())
            grabKeyboardFocus();
    }
    for (auto& p : parts)
        p->rebuild();
}

void Root::tickAll()
{
    for (auto& p : parts)
        p->tick();
}

bool Root::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::spaceKey)
    {
        lab.play (! lab.core.playing);
        return true;
    }
    if (k == juce::KeyPress ('z', juce::ModifierKeys::commandModifier, 0))
    {
        lab.undo();
        return true;
    }
    if (k == juce::KeyPress ('y', juce::ModifierKeys::commandModifier, 0))
    {
        lab.redo();
        return true;
    }
    if (k == juce::KeyPress::escapeKey && st.mixing)
    {
        st.showMixer (false);
        return true;
    }
    if (k == juce::KeyPress::escapeKey && ! st.held.empty())
    {
        st.held.clear();
        refresh();
        return true;
    }
    auto* c = st.tab == 2 && ! st.mixing ? lab.current() : nullptr;
    const bool side = k == juce::KeyPress::leftKey || k == juce::KeyPress::rightKey,
               up = k == juce::KeyPress::upKey || k == juce::KeyPress::downKey, del = k == juce::KeyPress::deleteKey;
    if (c && (side || up || del))
    {
        // comme sur KINETAKT : fleches = decalage et roulement du pas choisi, Suppr = ses locks
        auto p = c->patterns[(size_t) lab.variant()];
        const auto steps = st.held.empty() ? std::set<int> { st.step } : st.held;
        for (int i : steps)
        {
            auto& s = p.steps[(size_t) i];
            if (side)
                s.micro = juce::jlimit (-23, 23, s.micro + (k == juce::KeyPress::rightKey ? 1 : -1));
            if (up)
                s.retrig = juce::jlimit (1, 8, s.retrig + (k == juce::KeyPress::upKey ? 1 : -1));
            if (del)
                s.clearLocks();
        }
        lab.remember ("touche");
        lab.setPattern (p);
        refresh();
        return true;
    }
    if (k == juce::KeyPress ('s', juce::ModifierKeys::commandModifier, 0))
    {
        if (lab.file != juce::File())
            lab.save (lab.file);
        else
            fileMenu (st, this);
        return true;
    }
    return false;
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
    setLookAndFeel (&look);
    juce::LookAndFeel::setDefaultLookAndFeel (&look);
    addAndMakeVisible (root);
    setResizable (true, true);
    setResizeLimits (960, 540, 3200, 1800);
    getConstrainer()->setFixedAspectRatio (1600.0 / 900.0);
    double s = 1;
    if (const auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        s = std::min ({ 1.25, d->userArea.getWidth() * 0.97 / 1600.0, (d->userArea.getHeight() - 50) * 0.97 / 900.0 });
    setSize ((int) (1600 * s), (int) (900 * s));
}

ProteonEditor::~ProteonEditor()
{
    juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
    setLookAndFeel (nullptr);
}

void ProteonEditor::resized()
{
    root.setTransform (juce::AffineTransform::scale ((float) getWidth() / 1600.0f));
    root.setTopLeftPosition (0, 0);
}

juce::AudioProcessorEditor* ProteonProcessor::createEditor()
{
    return new ProteonEditor (*this);
}
