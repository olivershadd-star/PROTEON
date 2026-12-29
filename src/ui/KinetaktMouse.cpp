// PROTEON - ANKS Labs
// La vue KINETAKT a la souris : poser, allonger, velocites, ligne LOCK, liste des locks.
#include "Kinetakt.h"

namespace proteon::ui
{
namespace
{
String stamp (const char* tag)
{
    return tag + String (juce::Time::getMillisecondCounter());
}
} // namespace

void Kinetakt::mouseDown (const juce::MouseEvent& e)
{
    drag = Drag::None;
    offOnRelease = false;
    const auto* p = model.pat();
    if (! p)
        return;
    if (e.y >= kFootY)
    {
        pressList (e, *p);
        return;
    }
    if (lockName().contains (e.getPosition()))
    {
        model.chooseLock (nullptr);
        return;
    }
    const int s = stepUnder (e.x);
    if (e.y < kGridY || s < model.first() || s >= lastStep (*p))
        return;
    const bool right = e.mods.isPopupMenu();
    if (kLock.has (e.y))
    {
        if (! model.paramOf (st.lockParam))
        {
            model.chooseLock (nullptr);
            return;
        }
        lab.remember (stamp ("ligne"));
        drag = Drag::Lock;
        erase = right;
        mouseDrag (e);
        return;
    }
    if (! model.driven())
        return;
    lab.remember (stamp ("motif"));
    st.step = dragStep = s;
    if (e.y >= kVel.y - 4 && e.y < kVel.bottom() + 4)
    {
        drag = Drag::Velocity;
        mouseDrag (e);
    }
    else if (kNotes.has (e.y))
        pressNote (*p, s, noteAt (e.y), right);
}

void Kinetakt::pressNote (const Pattern& p, int s, int note, bool right)
{
    auto q = p;
    auto& x = q.steps[(size_t) s];
    if (right)
        x.on = false;
    else if (x.on && x.note == note)
        offOnRelease = true;
    else
    {
        x.on = true;
        x.note = note;
    }
    drag = right ? Drag::None : Drag::Note;
    lab.setPattern (q);
    st.refresh();
}

void Kinetakt::pressList (const juce::MouseEvent& e, const Pattern& p)
{
    const auto& s = p.steps[(size_t) model.shownStep()];
    for (int k = 0; k < 4 && firstLock + k < s.locks; ++k)
    {
        const auto r = lockCell (k);
        if (! r.contains (e.getPosition()))
            continue;
        const auto t = s.lock[(size_t) (firstLock + k)].t;
        lab.remember (stamp ("locks"));
        if (e.x > r.getRight() - 24)
        {
            lab.unlockSteps (model.steps(), t); // la croix
            st.refresh();
            return;
        }
        st.lockParam = t;
        dragLock = firstLock + k;
        drag = Drag::List;
        repaint();
        return;
    }
}

void Kinetakt::mouseDrag (const juce::MouseEvent& e)
{
    const auto* p = model.pat();
    if (! p || drag == Drag::None)
        return;
    const int s = juce::jlimit (model.first(), lastStep (*p) - 1, stepUnder (e.x));
    if (drag == Drag::List)
        slideLock (e, *p);
    else if (drag == Drag::Lock)
    {
        const auto* i = model.paramOf (st.lockParam);
        if (! i)
            return;
        if (erase)
            lab.unlockSteps ({ s }, st.lockParam);
        else
            lab.lockSteps ({ s }, st.lockParam, i->fromNorm ((float) (kLock.bottom() - e.y) / (float) kLock.h));
        st.step = s;
        rebuild();
    }
    else if (drag == Drag::Velocity)
    {
        auto q = *p;
        st.step = s;
        q.steps[(size_t) s].vel = juce::jlimit (1, 127, 127 * (kVel.bottom() - e.y) / kVel.h);
        lab.setPattern (q);
        st.refresh();
    }
    else if (e.mouseWasDraggedSinceMouseDown())
        dragNote (*p, s, noteAt (e.y));
}

void Kinetakt::slideLock (const juce::MouseEvent& e, const Pattern& p)
{
    const auto& s = p.steps[(size_t) model.shownStep()];
    if (dragLock >= s.locks || ! e.mouseWasDraggedSinceMouseDown())
        return;
    const auto t = s.lock[(size_t) dragLock].t;
    const auto r = lockCell (0);
    if (const auto* i = model.paramOf (t))
        lab.lockSteps (model.steps(), t, i->fromNorm ((float) (e.x - r.getX() - 6) / (float) (r.getWidth() - 36)));
    rebuild();
}

// En hauteur : la note ; en largeur : sa duree
void Kinetakt::dragNote (const Pattern& p, int s, int note)
{
    auto q = p;
    auto& x = q.steps[(size_t) dragStep];
    const int len = juce::jlimit (1, q.length - dragStep, s - dragStep + 1);
    if (! x.on || (x.note == note && x.len == len))
        return;
    offOnRelease = false;
    x.note = note;
    if (s >= dragStep)
    {
        if (x.len != len)
            x.gate = 100;
        x.len = len;
    }
    lab.setPattern (q);
    st.refresh();
}

void Kinetakt::mouseUp (const juce::MouseEvent&)
{
    if (const auto* p = model.pat(); p && offOnRelease)
    {
        auto q = *p;
        q.steps[(size_t) dragStep].on = false;
        lab.setPattern (q);
    }
    const bool was = drag != Drag::None;
    offOnRelease = false;
    drag = Drag::None;
    dragLock = -1;
    if (was)
        st.refresh();
}

void Kinetakt::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const auto* p = model.pat();
    if (! p)
        return;
    if (e.y >= kFootY)
    {
        firstLock = juce::jlimit (
            0, std::max (0, p->steps[(size_t) model.shownStep()].locks - 4), firstLock + (w.deltaY > 0 ? -1 : 1));
        repaint();
    }
    else if (kLock.has (e.y))
        wheelLock (*p, stepUnder (e.x), w.deltaY);
    else if (e.y >= kGridY)
    {
        model.low = juce::jlimit (0, 127 - SeqModel::kRows, model.low + (w.deltaY > 0 ? 2 : -2));
        repaint();
    }
}

// comme sur KINETAKT : la molette sur un pas verrouille le reglage montre
void Kinetakt::wheelLock (const Pattern& p, int s, float dy)
{
    const auto* i = model.paramOf (st.lockParam);
    if (! i || s < model.first() || s >= lastStep (p) || std::abs (dy) < 0.001f)
        return;
    const auto& x = p.steps[(size_t) s];
    const int k = x.findLock (st.lockParam);
    const float now = k >= 0 ? x.lock[(size_t) k].v : i->toNorm (lab.get (st.lockParam));
    const float by = i->step > 0 && i->max > i->min ? std::max (0.04f, i->step / (i->max - i->min)) : 0.04f;
    lab.remember ("molette");
    lab.lockSteps ({ s }, st.lockParam, i->fromNorm (now + (dy > 0 ? by : -by)));
    st.step = s;
    st.refresh();
}
} // namespace proteon::ui
