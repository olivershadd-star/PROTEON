// PROTEON - ANKS Labs
// Les huit macros : cibles, LFO, dessin, geste enregistre, potards d'un controleur MIDI.
#include "Lab.h"

namespace proteon
{
void Lab::assignMacro (int m, Target t)
{
    auto* c = current();
    if (! c || t.block == kMacroBlock || t.block == kOutBlock)
        return;
    remember ("macro");
    auto& v = c->macros[(size_t) m].targets;
    v.erase (std::remove_if (v.begin(), v.end(), [t] (auto& x) { return x.t == t; }), v.end());
    // de la valeur actuelle jusqu'au bout de la course
    const auto blocks = blocksOf (*c);
    const auto* i = paramInfo (blocks, t);
    v.push_back ({ t, i ? i->toNorm (get (t)) : 0.0f, 1.0f });
    if (i)
        say ("Macro " + String (m + 1) + " > " + i->shown());
    edited (true);
}

void Lab::setMacro (int m, const char* tag, const std::function<void (Macro&)>& f)
{
    auto* c = current();
    if (! c)
        return;
    remember (tag + String (m));
    f (c->macros[(size_t) m]);
    edited (true);
}

void Lab::clearMacro (int m)
{
    setMacro (m, "macro-",
        [] (Macro& x)
        {
            const auto name = x.name;
            x = {};
            x.name = name;
        });
}

void Lab::stopMotion (int m)
{
    if (gesture.macro == m)
        gesture = {};
    setMacro (m, "geste-",
        [] (Macro& x)
        {
            if (x.move == Move::Gesture)
                x.gesture.clear();
            x.move = Move::Hand;
        });
}

// ---------------------------------------------------------------------- geste enregistre
void Lab::recordGesture (int m)
{
    auto* c = current();
    if (gesture.macro == m || ! c)
    {
        const bool kept = gesture.running;
        const auto done = gesture;
        gesture = {};
        if (kept && c && done.track == selected)
            setMacro (m, "geste",
                [&done] (Macro& x)
                {
                    x.gesture = done.drawing;
                    x.move = Move::Gesture;
                });
        sendChangeMessage();
        return;
    }
    if (c->macros[(size_t) m].targets.empty())
    {
        say (U8 ("Relie d'abord ce macro : clic droit sur un potard, puis « Relier au macro ") + String (m + 1)
             + U8 (" »."));
        return;
    }
    setMacro (m, "geste", [] (Macro& x) { x.move = Move::Hand; });
    gesture = {};
    gesture.macro = m;
    gesture.track = selected;
    gesture.drawing.shape = Drawing::Free;
    gesture.drawing.bars = juce::jlimit (1, Drawing::kMaxBars, (int) std::lround (c->loopLen16 (variant()) / 16));
    gesture.drawing.fill (c->macros[(size_t) m].value);
    say (core.playing ? U8 ("Tourne le potard : ton geste est enregistré sur un tour de boucle.")
                      : U8 ("Le geste s'enregistrera dès que tu lances la lecture."));
    sendChangeMessage();
}

void Lab::followGesture()
{
    if (gesture.macro < 0)
        return;
    auto* c = current();
    if (! c || gesture.track != selected)
    {
        gesture = {};
        return;
    }
    if (! core.playing)
    {
        if (gesture.running)
            recordGesture (gesture.macro); // arret : ce qui est deja joue reste
        return;
    }
    auto& d = gesture.drawing;
    const int n = (int) d.v.size();
    const float now = c->macros[(size_t) gesture.macro].value;
    const double pos = core.pos16;
    const auto point = [n] (double p) { return (int) (((juce::int64) std::floor (p * Drawing::kPerStep)) % n); };
    if (! gesture.running || pos < gesture.start)
    {
        gesture.running = true;
        gesture.start = pos;
        gesture.last = point (pos);
        gesture.value = now;
        d.fill (now);
        sendChangeMessage();
        return;
    }
    const int at = point (pos), far = (at - gesture.last + n) % n;
    for (int i = 1; i <= far; ++i)
        d.v[(size_t) ((gesture.last + i) % n)] = gesture.value + (now - gesture.value) * (float) i / (float) far;
    gesture.last = at;
    gesture.value = now;
    if (pos - gesture.start >= d.length16() - 0.5)
        recordGesture (gesture.macro); // un tour complet : c'est fini
}

// ---------------------------------------------------------------------- controleur MIDI
void Lab::learn (int m)
{
    learnMacro = learnMacro == m ? -1 : m;
    AudioCore::Turned x;
    while (core.popTurned (x))
    {
    }
    if (learnMacro >= 0)
        say (U8 ("Tourne un potard de ton contrôleur : il commandera le macro ") + String (m + 1)
             + U8 (" de la piste choisie."));
    sendChangeMessage();
}

void Lab::forgetController (int m)
{
    macroCc[(size_t) m] = -1;
    learnMacro = -1;
    writeSettings();
    sendChangeMessage();
}

void Lab::drainControllers()
{
    AudioCore::Turned x;
    std::array<float, kMacros> last;
    last.fill (-1);
    while (core.popTurned (x))
    {
        const int code = x.channel * 1000 + x.cc;
        if (learnMacro >= 0)
        {
            for (auto& c : macroCc)
                if (c == code)
                    c = -1; // un potard ne commande qu'un macro
            macroCc[(size_t) learnMacro] = code;
            say ("Macro " + String (learnMacro + 1) + U8 (" : potard CC ") + String (x.cc) + ".");
            learnMacro = -1;
            writeSettings();
            sendChangeMessage();
        }
        for (size_t m = 0; m < kMacros; ++m)
            if (macroCc[m] == code)
                last[m] = x.value;
    }
    for (int m = 0; m < kMacros; ++m)
        if (last[(size_t) m] >= 0 && current())
        {
            remember ("macroval" + String (m));
            set ({ kMacroBlock, m }, last[(size_t) m]);
        }
}
} // namespace proteon
