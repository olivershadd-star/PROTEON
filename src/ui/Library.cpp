// PROTEON - ANKS Labs
// Les pages Bibliotheque et Projets des ecrans.
#include "Screen.h"

namespace proteon::ui
{
void fileAction (State&, int id);

namespace
{
// Ce qui est ouvert dans la bibliotheque. Le disque n'est relu que toutes les deux secondes
struct Shelf
{
    juce::File root, dir;
    juce::Array<juce::File> folders, files, projects;
    juce::File chosen, project;
    juce::uint32 read = 0;

    void look()
    {
        const auto now = juce::Time::getMillisecondCounter();
        if (read != 0 && now - read < 2000)
            return;
        read = std::max (1u, now);
        if (dir == juce::File())
            root = dir = Lab::frozenFolder();
        folders = dir.findChildFiles (juce::File::findDirectories, false);
        files = dir.findChildFiles (juce::File::findFiles, false, "*.wav;*.aif;*.aiff;*.flac;*.proteon-son");
        folders.sort();
        files.sort();
        projects = Lab::folder().findChildFiles (juce::File::findFiles, false, "*.proteon");
        std::sort (projects.begin(), projects.end(),
            [] (auto& a, auto& b) { return a.getLastModificationTime() > b.getLastModificationTime(); });
    }

    void open (const juce::File& r, const juce::File& d)
    {
        root = r;
        dir = d;
        chosen = juce::File();
        read = 0;
    }
};

Shelf& shelf()
{
    static Shelf s;
    return s;
}

std::unique_ptr<juce::FileChooser> chooser;

void report (Lab& lab, const juce::Result& r)
{
    if (r.failed())
        lab.say (r.getErrorMessage());
}

void loadFile (State& st, const juce::File& f)
{
    st.lab.hush();
    if (f.hasFileExtension ("proteon-son"))
        report (st.lab, st.lab.loadSound (f));
    else if (st.lab.current())
        st.lab.loadWave (f);
    else
    {
        st.lab.addManual();
        st.lab.loadWave (f);
    }
    st.refresh();
}
} // namespace

ScreenPage libraryPage (State& st)
{
    auto& s = shelf();
    s.look();
    ScreenPage p;
    p.lists = true;
    p.titleA = U8 ("Bibliothèque");
    p.titleB = s.dir.getFileName();
    auto folder = [&] (const String& name, const juce::File& root, const juce::File& dir, const String& value)
    {
        auto r = actionRow (name, value,
            [&st, root, dir]
            {
                shelf().open (root, dir);
                st.refresh();
            });
        r.marked = dir == s.dir;
        p.a.push_back (r);
    };
    folder ("Mes sons PROTEON", Lab::soundsFolder(), Lab::soundsFolder(), {});
    folder (U8 ("Sons figés"), Lab::frozenFolder(), Lab::frozenFolder(), {});
    for (auto& f : st.lab.libraries())
    {
        folder (f.getFileName(), f, f, {});
        p.a.back().right = [&st, f]
        {
            juce::PopupMenu m;
            m.addSectionHeader (f.getFullPathName());
            m.addItem (1, U8 ("Retirer de la liste (les fichiers restent sur l'ordinateur)"));
            m.showMenuAsync ({},
                [&st, f] (int r)
                {
                    if (r == 1)
                        st.lab.removeLibrary (f);
                    st.refresh();
                });
        };
    }
    if (s.dir != s.root || ! s.folders.isEmpty())
        p.a.push_back (headRow (s.dir.getFileName()));
    if (s.dir != s.root)
        folder ("..  remonter", s.root, s.dir.getParentDirectory(), {});
    for (auto& f : s.folders)
        folder ("   " + f.getFileName(), s.root, f, {});
    p.a.push_back (gapRow());
    p.a.push_back (actionRow (U8 ("+ Ajouter une bibliothèque"), "dossier",
        [&st]
        {
            chooser = std::make_unique<juce::FileChooser> (
                "Un dossier de sons", juce::File::getSpecialLocation (juce::File::userMusicDirectory));
            chooser->launchAsync (
                juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                [&st] (const juce::FileChooser& c)
                {
                    if (c.getResult() == juce::File())
                        return;
                    st.lab.addLibrary (c.getResult());
                    shelf().open (c.getResult(), c.getResult());
                    st.refresh();
                });
        }));
    if (st.lab.current())
        p.a.push_back (actionRow (U8 ("+ Enregistrer le son de cette piste"), {},
            [&st]
            {
                ask (U8 ("Enregistrer ce son"), U8 ("Voix, modules, macros et motifs de la piste choisie."),
                    st.lab.track().name,
                    [&st] (const String& name)
                    {
                        const auto n = juce::File::createLegalFileName (name.trim());
                        if (n.isEmpty())
                            return;
                        const auto dir = Lab::soundsFolder();
                        report (st.lab, st.lab.saveSound (dir.getChildFile (n + ".proteon-son")));
                        shelf().open (dir, dir);
                        st.refresh();
                    });
            }));
    if (s.files.isEmpty())
        p.b.push_back (
            textRow (s.dir.isDirectory() ? U8 ("Rien ici pour l'instant.") : U8 ("Ce dossier est vide."), {}));
    else
        p.b.push_back (textRow (U8 ("Clic : écouter. OK ou double-clic : charger."), {}, col::glassTab));
    for (auto& f : s.files)
    {
        const bool sound = f.hasFileExtension ("proteon-son");
        auto r = actionRow (f.getFileNameWithoutExtension(), sound ? "son" : f.getFileExtension().substring (1),
            [&st, f, sound]
            {
                shelf().chosen = f;
                if (! sound)
                    st.lab.hear (f);
                st.refresh();
            });
        r.confirm = [&st, f] { loadFile (st, f); };
        r.marked = f == s.chosen;
        p.b.push_back (r);
    }
    return p;
}

ScreenPage projectsPage (State& st)
{
    auto& s = shelf();
    s.look();
    auto& lab = st.lab;
    ScreenPage p;
    p.titleA = "Projets";
    p.titleB = "Documents / ANKS Labs / PROTEON";
    p.lists = true;
    p.a.push_back (textRow ("Morceau", lab.project.name));
    const int seconds = (int) std::lround (lab.project.length * 240.0 / lab.project.bpm);
    p.a.push_back (textRow (U8 ("Durée"), String (lab.project.length) + U8 (" mesures · ") + String (seconds / 60)
                                              + " min " + String (seconds % 60).paddedLeft ('0', 2)));
    p.a.push_back (gapRow());
    auto act = [&] (const char* name, const char* value, int id)
    {
        p.a.push_back (actionRow (U8 (name), U8 (value),
            [&st, id]
            {
                shelf().read = 0;
                fileAction (st, id);
            }));
    };
    act ("Nouveau projet", "", 1);
    act ("Ouvrir…", "", 2);
    act ("Enregistrer", "Ctrl+S", lab.file == juce::File() ? 4 : 3);
    act ("Enregistrer sous…", "", 4);
    p.a.push_back (gapRow());
    act ("Exporter le morceau", "WAV 24 bits", 6);
    act ("Exporter les boucles", "une par variante", 5);
    if (s.projects.isEmpty())
        p.b.push_back (textRow (U8 ("Aucun projet enregistré pour l'instant."), {}));
    else
        p.b.push_back (textRow ("Double-clic ou OK : ouvrir.", {}, col::glassTab));
    for (auto& f : s.projects)
    {
        auto r = actionRow (f.getFileNameWithoutExtension(), f.getLastModificationTime().formatted ("%d/%m/%Y"),
            [&st, f]
            {
                shelf().project = f;
                st.refresh();
            });
        r.confirm = [&st, f]
        {
            report (st.lab, st.lab.open (f));
            st.refresh();
        };
        r.marked = f == lab.file || (lab.file == juce::File() && f == s.project);
        p.b.push_back (r);
    }
    return p;
}
} // namespace proteon::ui
