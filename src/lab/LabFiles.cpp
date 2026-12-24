// PROTEON - ANKS Labs
// L'historique, les fichiers et les exports.
#include "Lab.h"

namespace proteon
{
void Lab::remember (const String& tag)
{
    if (tag == lastTag && now() - lastRemember < 900 && ! past.empty())
    {
        lastRemember = now();
        return;
    }
    lastTag = tag;
    lastRemember = now();
    past.push_back (project);
    future.clear();
    if (past.size() > 30)
        past.pop_front();
    if (past.size() > 5)
    {
        auto& old = past[past.size() - 6];
        for (auto& t : old.tracks)
        {
            t.assets = {};
            t.fills = {};
            t.transitions.clear();
        }
    }
}

void Lab::undo ()
{
    if (past.empty())
        return;
    future.push_back (std::move (project));
    project = std::move (past.back());
    past.pop_back();
    lastTag = {};
    core.bpm = project.bpm;
    replaced();
}

void Lab::redo ()
{
    if (future.empty())
        return;
    past.push_back (std::move (project));
    project = std::move (future.back());
    future.pop_back();
    lastTag = {};
    core.bpm = project.bpm;
    replaced();
}

void Lab::newProject ()
{
    remember ("nouveau");
    project = Project();
    file = juce::File();
    play (false);
    stopAll();
    core.bpm = project.bpm;
    replaced();
}

static juce::Result writeWav (const juce::File& f, const juce::AudioBuffer<float>& b, double rate, int bits)
{
    f.deleteFile();
    std::unique_ptr<juce::OutputStream> os (f.createOutputStream().release());
    if (! os)
        return juce::Result::fail (U8 ("Impossible d'écrire ") + f.getFullPathName());
    juce::WavAudioFormat wav;
    auto w = wav.createWriterFor (
        os, juce::AudioFormatWriterOptions()
                .withSampleRate (rate)
                .withNumChannels (2)
                .withBitsPerSample (bits)
                .withSampleFormat (bits == 32 ? juce::AudioFormatWriterOptions::SampleFormat::floatingPoint
                                              : juce::AudioFormatWriterOptions::SampleFormat::integral));
    if (! w || ! w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples()))
        return juce::Result::fail (U8 ("Écriture interrompue : ") + f.getFileName());
    return juce::Result::ok();
}

juce::Result Lab::save (const juce::File& f)
{
    project.name = f.getFileNameWithoutExtension();
    auto v = project.toVar();
    // les rendus a jour accompagnent le projet, dans un dossier du meme nom
    const auto dir = f.getSiblingFile (f.getFileNameWithoutExtension() + "_rendus");
    juce::Array<juce::var> list;
    for (int t = 0; t < kTracks; ++t)
        for (int k = 0; k < kVariants; ++k)
        {
            const auto& a = project.tracks[(size_t) t].assets[(size_t) k];
            if (! a || a->key != project.assetKey (t, k, sr))
                continue;
            dir.createDirectory();
            const auto name = String (t + 1).paddedLeft ('0', 2) + "_"
                              + String::charToString ((juce::juce_wchar) kVariantNames[k]) + ".wav";
            if (const auto r = writeWav (dir.getChildFile (name), a->audio, a->rate, 32); r.failed())
                return r;
            auto* o = new juce::DynamicObject();
            o->setProperty ("piste", t);
            o->setProperty ("variante", k);
            o->setProperty ("fichier", name);
            o->setProperty ("duree16", a->len16);
            o->setProperty ("bpm", a->bpm);
            list.add (juce::var (o));
        }
    v.getDynamicObject()->setProperty ("rendus", list);
    juce::TemporaryFile tmp (f);
    if (! f.getParentDirectory().createDirectory() || ! tmp.getFile().replaceWithText (juce::JSON::toString (v, true))
        || ! tmp.overwriteTargetFileWithTemporary())
        return juce::Result::fail (U8 ("Impossible d'enregistrer dans ce dossier."));
    file = f;
    say (U8 ("Enregistré : ") + f.getFileName());
    return juce::Result::ok();
}

juce::Result Lab::open (const juce::File& f)
{
    juce::var v;
    if (const auto r = juce::JSON::parse (f.loadFileAsString(), v); r.failed())
        return juce::Result::fail (U8 ("Fichier illisible."));
    Project p;
    String error;
    if (! p.fromVar (v, error))
        return juce::Result::fail (error);
    remember ("ouvrir");
    project = std::move (p);
    for (auto& t : project.tracks)
        if (t.c)
            loadWaveAudio (*t.c);
    const auto dir = f.getSiblingFile (f.getFileNameWithoutExtension() + "_rendus");
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    if (auto* a = v["rendus"].getArray())
        for (auto& x : *a)
        {
            const int t = x["piste"], k = x["variante"];
            if (t < 0 || t >= kTracks || k < 0 || k >= kVariants)
                continue;
            std::unique_ptr<juce::AudioFormatReader> r (
                fm.createReaderFor (dir.getChildFile (juce::File::createLegalFileName (x["fichier"].toString()))));
            if (! r || r->sampleRate != sr)
                continue; // absent ou autre frequence : il sera recalcule
            auto as = std::make_shared<AudioAsset>();
            as->audio.setSize (2, (int) r->lengthInSamples);
            r->read (&as->audio, 0, (int) r->lengthInSamples, 0, true, true);
            as->rate = r->sampleRate;
            as->len16 = x["duree16"];
            as->bpm = x["bpm"];
            as->key = project.assetKey (t, k, sr);
            project.tracks[(size_t) t].assets[(size_t) k] = as;
        }
    file = f;
    draw.styleId = project.styleId;
    play (false);
    for (int t = 0; t < kTracks; ++t)
        core.wanted[(size_t) t] = project.tracks[(size_t) t].c ? project.tracks[(size_t) t].variant : -1;
    core.bpm = project.bpm;
    replaced();
    say (U8 ("Ouvert : ") + f.getFileName());
    return juce::Result::ok();
}

juce::Result Lab::exportLoops (const juce::File& dir, int& count)
{
    count = 0;
    if (! dir.createDirectory())
        return juce::Result::fail (U8 ("Impossible de créer le dossier."));
    for (int t = 0; t < kTracks; ++t)
        for (int k = 0; k < kVariants; ++k)
        {
            const auto& tr = project.tracks[(size_t) t];
            const auto& a = tr.assets[(size_t) k];
            if (! tr.c || ! a)
                continue;
            for (auto& [x, tag] : { std::make_pair (a, ""), std::make_pair (tr.fills[(size_t) k], "_fill") })
            {
                if (! x)
                    continue;
                auto b = x->audio;
                b.applyGain (juce::Decibels::decibelsToGain (tr.c->trimDb));
                const auto name =
                    juce::File::createLegalFileName (String (t + 1).paddedLeft ('0', 2) + "_" + tr.name + "_"
                                                     + String::charToString ((juce::juce_wchar) kVariantNames[k]) + tag
                                                     + "_" + String (juce::roundToInt (x->bpm)) + "bpm.wav");
                if (const auto r = writeWav (dir.getChildFile (name), b, x->rate, 24); r.failed())
                    return r;
                ++count;
            }
        }
    return juce::Result::ok();
}

juce::Result Lab::exportMix (const juce::File& f)
{
    // seulement la lecture des clips deja calcules : aucune construction n'est relancee
    AudioCore c;
    c.prepare (sr);
    c.bpm = project.bpm;
    c.arrangement = true;
    c.masterGain = core.masterGain.load();
    c.limiter = core.limiter.load();
    for (size_t t = 0; t < kTracks; ++t)
    {
        c.mix[t].gain = core.mix[t].gain.load();
        c.mix[t].pan = core.mix[t].pan.load();
        c.mix[t].sendA = core.mix[t].sendA.load();
        c.mix[t].sendB = core.mix[t].sendB.load();
        c.mix[t].audible = core.mix[t].audible.load();
    }
    {
        auto p = std::make_unique<PlayPlan>();
        p->length = project.length;
        for (int t = 0; t < kTracks; ++t)
        {
            const auto& tr = project.tracks[(size_t) t];
            p->clips[(size_t) t] = tr.assets;
            p->bars[(size_t) t].assign ((size_t) project.length, (juce::int8) -1);
            for (int k = 0; k < (int) tr.blocks.size(); ++k)
            {
                const auto& b = tr.blocks[(size_t) k];
                for (int bar = std::max (0, b.from); bar < std::min (project.length, b.from + b.len); ++bar)
                    p->bars[(size_t) t][(size_t) bar] = (juce::int8) b.slot;
                int from = 0;
                if (project.transitionAt (t, k, from))
                    for (auto& [id, a] : tr.transitions)
                        if (id == transitionId (from, b.slot, b.len, b.from) && a)
                            p->transitions[(size_t) t].push_back ({ b.from, b.len, a });
            }
        }
        c.setPlan (std::move (p));
        auto bs = std::make_unique<BusSet>();
        for (size_t k = 0; k < 2; ++k)
            if (project.buses[k].type.isNotEmpty())
            {
                bs->fx[k] = createBus (project.buses[k]);
                if (bs->fx[k])
                    bs->fx[k]->prepare (sr);
                bs->gain[k] = juce::Decibels::decibelsToGain (project.buses[k].db);
            }
        c.setBuses (std::move (bs));
    }
    c.playing = true;
    const int total = (int) (project.length * 16.0 * 15.0 / project.bpm * sr), tail = (int) (4 * sr);
    juce::AudioBuffer<float> out (2, total + tail);
    out.clear();
    for (int d = 0; d < total + tail; d += 512)
    {
        if (d >= total)
            c.playing = false;
        const int n = std::min ({ 512, total + tail - d, d < total ? total - d : 512 });
        c.process (out.getWritePointer (0) + d, out.getWritePointer (1) + d, n);
        if (n < 512 && d < total)
            d -= 512 - n;
    }
    return writeWav (f, out, sr, 24);
}
} // namespace proteon
