// PROTEON - ANKS Labs
// La bibliotheque : sons enregistres, dossiers de WAV, pre-ecoute, sons figes.
#include "Lab.h"
#include "../engines/ModularBridge.h"

namespace proteon
{
juce::File Lab::soundsFolder()
{
    return folder().getChildFile ("Sons");
}

juce::File Lab::frozenFolder()
{
    return folder().getChildFile (U8 ("Sons figés"));
}

// Ce qui ne depend pas du projet : dossiers de la bibliotheque, potards appris
void Lab::readSettings()
{
    const auto v = juce::JSON::parse (folder().getChildFile ("Reglages.json"));
    if (auto* a = v["dossiers"].getArray())
        for (auto& x : *a)
            folders.addIfNotAlreadyThere (juce::File (x.toString()));
    if (auto* a = v["macros"].getArray())
        for (int i = 0; i < std::min (kMacros, a->size()); ++i)
            macroCc[(size_t) i] = (*a)[i];
}

void Lab::writeSettings() const
{
    juce::Array<juce::var> f, m;
    for (auto& x : folders)
        f.add (x.getFullPathName());
    for (int c : macroCc)
        m.add (c);
    juce::DynamicObject::Ptr o = new juce::DynamicObject();
    o->setProperty ("dossiers", f);
    o->setProperty ("macros", m);
    folder().createDirectory();
    folder().getChildFile ("Reglages.json").replaceWithText (juce::JSON::toString (juce::var (o.get())));
}

void Lab::addLibrary (const juce::File& f)
{
    if (f.isDirectory() && folders.addIfNotAlreadyThere (f))
        writeSettings();
}

void Lab::removeLibrary (const juce::File& f)
{
    folders.removeAllInstancesOf (f);
    writeSettings();
}

juce::Result Lab::saveSound (const juce::File& f)
{
    if (! current())
        return juce::Result::fail (U8 ("Cette piste est vide."));
    f.getParentDirectory().createDirectory();
    if (! f.replaceWithText (
            juce::JSON::toString (Project::soundToVar (*current(), f.getFileNameWithoutExtension()), true)))
        return juce::Result::fail (U8 ("Impossible d'écrire ") + f.getFullPathName());
    say (U8 ("Son enregistré : ") + f.getFileNameWithoutExtension());
    return juce::Result::ok();
}

juce::Result Lab::loadSound (const juce::File& f)
{
    String name, error;
    auto c = Project::soundFromVar (juce::JSON::parse (f), name, error);
    if (! c)
        return juce::Result::fail (error);
    loadWaveAudio (*c);
    // un module ajoute ensuite sur cette piste aura un numero libre
    for (auto& m : c->chain)
    {
        project.nextId = std::max (project.nextId, m.id + 1);
        for (auto& k : m.kids)
            project.nextId = std::max (project.nextId, k.id + 1);
    }
    remember ("son" + f.getFileName());
    auto& t = track();
    Track n;
    n.gainDb = t.gainDb;
    n.pan = t.pan;
    n.sendA = t.sendA;
    n.sendB = t.sendB;
    n.tone = t.tone;
    n.blocks = t.blocks;
    n.variant = t.variant;
    n.name = f.getFileNameWithoutExtension().toUpperCase().substring (0, 12);
    n.c = std::move (c);
    t = std::move (n);
    if (core.wanted[(size_t) selected] < 0 && ! core.arrangement)
        core.wanted[(size_t) selected] = track().variant;
    replaced();
    say (U8 ("Son chargé sur la piste ") + String (selected + 1) + " : " + f.getFileNameWithoutExtension());
    return juce::Result::ok();
}

void Lab::hear (const juce::File& f)
{
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    const std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (f));
    if (! r || r->lengthInSamples < 2)
    {
        say (U8 ("Son illisible : ") + f.getFileName());
        return;
    }
    const int n = (int) std::min<juce::int64> (r->lengthInSamples, (juce::int64) (r->sampleRate * 30));
    auto a = std::make_shared<juce::AudioBuffer<float>> ((int) std::min (2u, r->numChannels), n);
    r->read (a.get(), 0, n, 0, true, true);
    auto p = std::make_unique<Preview>();
    p->rate = r->sampleRate;
    p->gain = std::min (1.0f, 0.5f / std::max (0.05f, a->getMagnitude (0, n)));
    p->audio = std::move (a);
    core.setPreview (std::move (p));
}

void Lab::hush()
{
    core.setPreview (nullptr);
}

// ---------------------------------------------------------------------- figer
int Lab::freeTrack() const
{
    for (int t = 0; t < kTracks; ++t)
        if (! project.tracks[(size_t) t].c)
            return t;
    return -1;
}

void Lab::freeze (Freeze kind, bool load)
{
    if (! current())
        return;
    if (load && kind != Freeze::Note && freeTrack() < 0)
    {
        say (U8 ("Les 16 pistes sont prises : libère-en une pour y mettre le son figé."));
        return;
    }
    freezing = { true, load, kind, selected, variant(), track().name };
    latched = false;
    stopLive();
    say (U8 ("Calcul du son figé…"));
    sendChangeMessage();
}

// Le calcul est fini : le WAV va dans la bibliotheque, puis dans une piste si on l'a demande
void Lab::frozen (const RenderRequest& q, const AssetPtr& a)
{
    const auto job = freezing;
    freezing = {};
    if (! a)
        return;
    auto audio = a->audio;
    int n = audio.getNumSamples();
    if (job.kind == Freeze::Note)
    {
        // la queue silencieuse est coupee
        while (n > 2400 && audio.getMagnitude (n - 480, 480) < 0.0005f)
            n -= 480;
        audio.setSize (2, n, true);
        audio.applyGainRamp (n - 240, 240, 1, 0);
    }
    const float top = audio.getMagnitude (0, n);
    if (top < 0.0001f)
    {
        say (U8 ("Ce son est muet : rien n'a été figé."));
        return;
    }
    audio.applyGain (0.89f / top);
    const char* const tags[] = { "note", "source", "boucle" };
    const auto name = juce::File::createLegalFileName (
        job.name + "_" + String::charToString ((juce::juce_wchar) kVariantNames[job.variant]) + "_"
        + tags[(int) job.kind]
        + (job.kind == Freeze::Note ? String() : "_" + String (juce::roundToInt (a->bpm)) + "bpm"));
    frozenFolder().createDirectory();
    const auto file = frozenFolder().getNonexistentChildFile (name, ".wav", false);
    if (const auto r = writeWav (file, audio, a->rate, 24); r.failed())
    {
        say (r.getErrorMessage());
        return;
    }
    if (! job.load)
    {
        say (U8 ("Figé dans la bibliothèque : ") + file.getFileName());
        sendChangeMessage();
        return;
    }
    if (job.kind == Freeze::Note)
    {
        // la note figee devient la source de la meme piste ; ses modules et ses motifs restent
        select (job.track);
        if (! current())
            return;
        loadWave (file);
        auto& w = current()->wave;
        w = defaultsOf (waveInfos());
        w[2] = (float) q.c->patterns[0].steps[0].note;
        edited (true);
        say (U8 ("Figé et chargé : la source est maintenant ") + file.getFileName());
        return;
    }
    const int to = freeTrack();
    if (to < 0)
        return;
    remember ("figer");
    Track t;
    t.name = job.name.substring (0, 8) + " FIG";
    t.c = std::make_unique<Construction>();
    auto& c = *t.c;
    c.role = q.c->role;
    c.source = SourceKind::Wave;
    c.wave = defaultsOf (waveInfos());
    c.wave[4] = 1; // elle tourne
    c.waveFile = file.getFullPathName();
    loadWaveAudio (c);
    if (job.kind == Freeze::Source)
        c.chain = project.tracks[(size_t) job.track].c->chain;
    c.sheet.notes.add (U8 ("Son figé : ") + file.getFileName());
    for (int m = 0; m < kMacros; ++m)
        c.macros[(size_t) m].name = "MACRO " + String (m + 1);
    // une seule note, de la longueur de la boucle
    Pattern p;
    const int slow = a->len16 > 128 ? 3 : (a->len16 > 64 ? 2 : 1);
    p.speed = slow;
    p.length = juce::jlimit (1, kMaxSteps, (int) std::lround (a->len16 * speedFactor (slow)));
    p.steps[0].on = true;
    p.steps[0].note = 48;
    p.steps[0].len = p.length;
    c.patterns.fill (p);
    project.tracks[(size_t) to] = std::move (t);
    project.tracks[(size_t) job.track].mute = true;
    selected = to;
    if (! core.arrangement)
        core.wanted[(size_t) to] = 0;
    replaced();
    say (U8 ("Figé sur la piste ") + String (to + 1) + U8 (". L'original est rendu muet (M)."));
}
} // namespace proteon
