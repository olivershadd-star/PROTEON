// PROTEON - ANKS Labs
// Les menus partages : reglages, pistes, styles, sources, GENERER, options.
#include "Editor.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>

namespace proteon::ui
{
static juce::PopupMenu::Options at (juce::Component* c)
{
    // pose sur l'ecran, pas sur le composant : il peut etre redessine pendant que le menu est ouvert
    return c ? juce::PopupMenu::Options().withTargetScreenArea (c->getScreenBounds()) : juce::PopupMenu::Options();
}

void targetMenu (State& st, juce::Component* where, Target now, bool none, std::function<void (Target)> done)
{
    auto* c = st.lab.current();
    if (! c)
        return;
    std::vector<Target> all;
    juce::PopupMenu m;
    if (none)
        m.addItem (1, "Aucun", true, now.block < 0);
    // d'abord ce qui est deja verrouille dans ce motif
    const auto& p = c->patterns[(size_t) st.lab.variant()];
    std::vector<Target> used;
    for (auto& s : p.steps)
        for (int k = 0; k < s.locks; ++k)
            if (std::find (used.begin(), used.end(), s.lock[(size_t) k].t) == used.end())
                used.push_back (s.lock[(size_t) k].t);
    auto item = [&] (juce::PopupMenu& to, Target t, const String& name)
    {
        all.push_back (t);
        to.addItem (99 + (int) all.size(), name, true, t == now);
    };
    for (auto t : used)
        if (const auto* i = paramInfo (st.blocks, t))
        {
            const auto* b = st.block (t.block);
            item (m, t, b ? b->title + " : " + i->shown() : "Macro " + String (t.param + 1));
        }
    if (! used.empty())
        m.addSeparator();
    for (auto& b : st.blocks)
    {
        juce::PopupMenu sub;
        int n = 0;
        for (int i = 0; i < (int) b.params.size(); ++i)
            if (! b.params[(size_t) i].hidden && lockable (b.params[(size_t) i], { b.id, i }))
            {
                item (sub, { b.id, i }, b.params[(size_t) i].shown());
                if (++n % 30 == 0)
                    sub.addColumnBreak();
            }
        if (n)
            m.addSubMenu ((b.parent ? "   " : "") + b.title, sub);
    }
    juce::PopupMenu macros;
    for (int i = 0; i < kMacros; ++i)
        item (macros, { kMacroBlock, i }, String (i + 1) + "  " + c->macros[(size_t) i].name);
    m.addSubMenu ("Macros", macros);
    m.showMenuAsync (at (where),
        [all, done] (int r)
        {
            if (r == 1)
                done ({});
            else if (r >= 100)
                done (all[(size_t) r - 100]);
        });
}

static void fillRoles (juce::PopupMenu& m, int first)
{
    for (int i = 0; i < roles().size(); ++i)
        m.addItem (first + i, roleName (roles()[i]));
    m.addSeparator();
    m.addItem (first + 99, "Construction manuelle (oscillateurs MODULAR)");
}

static void addChosen (State& st, int i)
{
    if (i == 99)
        st.lab.addManual();
    else if (i >= 0 && i < roles().size())
        st.lab.addTrack (roles()[i]);
    st.firstTrack = juce::jlimit (0, 8, std::max (st.firstTrack, st.lab.selected - 7));
}

void addTrackMenu (State& st, juce::Component* where)
{
    juce::PopupMenu m;
    fillRoles (m, 1);
    m.showMenuAsync (at (where),
        [&st] (int r)
        {
            if (r)
                addChosen (st, r - 1);
        });
}

void trackMenu (State& st, int t)
{
    auto& lab = st.lab;
    const auto& tr = lab.project.tracks[(size_t) t];
    const bool has = tr.c != nullptr;
    juce::PopupMenu m, add, copy;
    fillRoles (add, 100);
    for (int i = 0; i < kTracks; ++i)
        if (i != t)
        {
            const auto& o = lab.project.tracks[(size_t) i];
            copy.addItem (300 + i, String (i + 1).paddedLeft ('0', 2) + "  " + (o.c ? o.name : String ("(libre)")));
        }
    m.addSectionHeader (String (t + 1).paddedLeft ('0', 2) + "  " + (has ? tr.name : String ("(libre)")));
    m.addItem (1, U8 ("Garder cette piste : TIRER n'y touche plus"), has, tr.locked);
    m.addItem (2, "Refaire cette piste", has && tr.part >= 0);
    m.addItem (3, "Renommer", has);
    m.addSubMenu ("Copier cette construction vers", copy, has);
    m.addItem (4, "Retirer la piste", has);
    m.addSeparator();
    m.addSubMenu ("Ajouter une piste", add);
    m.showMenuAsync ({},
        [&st, t] (int r)
        {
            auto& l = st.lab;
            if (r == 1)
            {
                l.remember ("verrou");
                l.setMix (t, [] (Track& x) { x.locked = ! x.locked; });
                st.refresh();
            }
            if (r == 2)
            {
                l.select (t);
                l.redrawSelected();
            }
            if (r == 3)
                ask ("Renommer la piste", {}, l.project.tracks[(size_t) t].name,
                    [&st, t] (const String& name)
                    {
                        if (name.trim().isEmpty())
                            return;
                        st.lab.remember ("nom");
                        st.lab.project.tracks[(size_t) t].name = name.trim().substring (0, 14);
                        st.refresh();
                    });
            if (r == 4)
                l.removeTrack (t);
            if (r >= 100 && r < 300)
                addChosen (st, r - 100);
            if (r >= 300)
            {
                l.select (t);
                l.copySoundTo (r - 300);
            }
        });
}

void styleMenu (State& st, juce::Component* where)
{
    juce::PopupMenu m;
    String family;
    int id = 1;
    for (auto& s : styles())
    {
        if (s.family != family)
        {
            family = s.family;
            m.addSectionHeader (accented (family));
        }
        m.addItem (id++, s.name, true, s.id == st.lab.draw.styleId);
    }
    m.showMenuAsync (at (where),
        [&st] (int r)
        {
            if (r == 0)
                return;
            st.lab.draw.styleId = styles()[(size_t) r - 1].id;
            st.refresh();
        });
}

static std::unique_ptr<juce::FileChooser> wavChooser;

void sourceMenu (State& st, juce::Component* where)
{
    auto* c = st.lab.current();
    if (! c)
        return;
    juce::PopupMenu m;
    m.addItem (1, "Voix RANDOMIZER X (celle du tirage)", (bool) c->rx, c->source == SourceKind::Rx);
    m.addItem (2, "Oscillateurs A / B de MODULAR", true, c->source == SourceKind::Oscillators);
    m.addItem (3, "ZCR : les 200 sons de MODULAR", true, c->source == SourceKind::Zcr);
    m.addItem (4, U8 ("Wave : charger un son (WAV)…"), true, c->source == SourceKind::Wave);
    m.showMenuAsync (at (where),
        [&st] (int r)
        {
            static const SourceKind kinds[] = { SourceKind::Rx, SourceKind::Oscillators, SourceKind::Zcr };
            if (r >= 1 && r <= 3)
            {
                st.lab.setSource (kinds[r - 1]);
                st.showSource();
            }
            if (r != 4)
                return;
            wavChooser = std::make_unique<juce::FileChooser> ("Choisir un son",
                juce::File::getSpecialLocation (juce::File::userMusicDirectory), "*.wav;*.aif;*.aiff;*.flac");
            wavChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                [&st] (const juce::FileChooser& f)
                {
                    if (f.getResult() == juce::File())
                        return;
                    st.lab.loadWave (f.getResult());
                    st.showSource();
                });
        });
}

void generateMenu (State& st, juce::Component* where)
{
    juce::PopupMenu m;
    String knob;
    const auto* info = paramInfo (st.blocks, st.touched);
    if (info && lockable (*info, st.touched))
        knob = " : " + info->shown();
    for (auto& g : generators())
        if (g.id == 0)
            m.addSeparator();
        else
            m.addItem (g.id,
                U8 (g.name) + (g.id == genLocks ? (knob.isEmpty() ? " (touche d'abord un potard)" : knob) : String()),
                st.lab.current() != nullptr);
    m.showMenuAsync (at (where),
        [&st] (int r)
        {
            if (r <= 0)
                return;
            st.lab.generateSteps (r, st.touched);
            if (r == genLocks)
                st.lockParam = st.touched;
            st.refresh();
        });
}

static void help()
{
    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::NoIcon, "PROTEON " PROTEON_VERSION,
        U8 ("MODULAR et RANDOMIZER X dans un seul rack - ANKS Labs. Version expérimentale.\n\n"
            "1. TIRER, au centre en haut : un morceau entier. Le nom du style est dans le bouton.\n"
            "2. Clique une piste à gauche : son rack s'affiche au centre, comme dans MODULAR.\n"
            "3. Rouge = MODULAR, ambre = RANDOMIZER X.\n"
            "4. Le nom d'un module ouvre le menu des 81 modules. Glisse sa lettre pour le déplacer.\n"
            "5. Écrans ambre : molette sur une ligne pour la régler, clic pour la choisir.\n"
            "6. Clic droit sur un potard : macro, automation, valeur précise. Double-clic : valeur de départ. Maj : "
            "fin.\n"
            "7. Clic droit sur un pas, puis un potard : ce pas seulement (lock).\n"
            "8. Macros : Rec enregistre ton geste, le crayon le dessine, MIDI apprend un potard de ton contrôleur.\n\n"
            "Espace : lecture. F tenu : FILL. Échap : revenir. Ctrl+Z / Ctrl+Y : annuler, refaire.\n\n"
            "Construit avec MODULAR 1.16.8, RANDOMIZER X 0.2.1 et les règles de KINETAKT 0.10.0 (GPL-3 / AGPL-3), "
            "Surge XT, Plaits, Airwindows, JUCE."));
}

void optionsMenu (State& st, juce::Component* where)
{
    juce::PopupMenu m, size;
    static const int percents[] = { 60, 75, 85, 100, 125, 150 };
    const auto* editor = where->findParentComponentOfClass<ProteonEditor>();
    const int now = editor ? juce::roundToInt (editor->getWidth() * 100.0 / Root::kWidth) : 100;
    for (int p : percents)
        size.addItem (100 + p, String (p) + " %", true, std::abs (p - now) < 3);
    m.addItem (1, "Carte son et claviers MIDI", juce::StandalonePluginHolder::getInstance() != nullptr);
    m.addSubMenu (U8 ("Taille de la fenêtre"), size);
    m.addSeparator();
    m.addItem (2, U8 ("Écoute directe de la piste choisie"), st.lab.current() != nullptr, st.lab.directLatched());
    m.addItem (3, U8 ("Oublier les potards MIDI des macros"));
    m.addSeparator();
    m.addItem (4, "Mode d'emploi");
    m.showMenuAsync (at (where),
        [&st, safe = juce::Component::SafePointer<juce::Component> (where)] (int r)
        {
            if (r == 1)
                if (auto* h = juce::StandalonePluginHolder::getInstance())
                    h->showAudioSettingsDialog();
            if (r == 2)
                st.lab.setDirect (! st.lab.directLatched());
            if (r == 3)
                for (int i = 0; i < kMacros; ++i)
                    st.lab.forgetController (i);
            if (r == 4)
                help();
            if (r >= 100 && safe)
                if (auto* e = safe->findParentComponentOfClass<ProteonEditor>())
                    e->setSize (Root::kWidth * (r - 100) / 100, Root::kHeight * (r - 100) / 100);
        });
}
} // namespace proteon::ui
