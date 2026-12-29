// PROTEON - ANKS Labs
// Le chef d'orchestre : naissance, messages, etat montre a l'ecran.
#include "Lab.h"

namespace proteon
{
Lab::Lab() : juce::Thread ("PROTEON rendu")
{
    draw.styleId = project.styleId;
    macroCc.fill (-1);
    readSettings();
    loadBadDraws (folder().getChildFile ("MauvaisTirages.json"));
    syncMix();
    startThread (juce::Thread::Priority::low);
    startTimer (30);
}

Lab::~Lab()
{
    stopTimer();
    cancel = true;
    signalThreadShouldExit();
    wake.signal();
    stopThread (8000);
}

juce::File Lab::folder()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
        .getChildFile ("ANKS Labs")
        .getChildFile ("PROTEON");
}

void Lab::say (const String& s)
{
    message = s;
    messageTime = now();
}

void Lab::prepare (double rate)
{
    core.prepare (rate);
    if (rate != sr)
    {
        sr = rate;
        live = false;
        core.setLive (nullptr, -1, 0);
    }
    publishBuses();
}

Lab::Cell Lab::cell (int t, int v) const
{
    const auto& tr = project.tracks[(size_t) t];
    if (! tr.c)
        return Cell::Empty;
    if (busy && t == jobTrack && v == jobVariant)
        return Cell::Rendering;
    const auto& a = tr.assets[(size_t) v];
    if (! a)
        return Cell::Waiting;
    return a->key == project.assetKey (t, v, sr) ? Cell::Ready : Cell::Stale;
}

bool Lab::allReady()
{
    RenderRequest q;
    return ! busy && ! live && ! nextRequest (q, true);
}

String Lab::status() const
{
    if (now() - messageTime < 5000 && message.isNotEmpty())
        return message;
    const auto name = [this] (int t)
    { return String (t + 1).paddedLeft ('0', 2) + " " + project.tracks[(size_t) t].name; };
    if (live)
        return U8 ("ÉCOUTE DIRECTE : ") + name (selected)
               + (waitingCount > 0 ? U8 ("  ·  ") + String (waitingCount) + U8 (" rendu(s) en attente") : String());
    if (busy && jobTrack < 0)
        return U8 ("CALCUL : son figé");
    if (busy)
        return "CALCUL : " + name (std::max (0, jobTrack)) + " "
               + String::charToString ((juce::juce_wchar) kVariantNames[std::max (0, jobVariant)])
               + (waitingCount > 1 ? U8 ("  ·  encore ") + String (waitingCount - 1) : String());
    return U8 ("UNE CONSTRUCTION ACTIVE : ")
           + (project.tracks[(size_t) selected].c ? name (selected) : String ("aucune"));
}
} // namespace proteon
