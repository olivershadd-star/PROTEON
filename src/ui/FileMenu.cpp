// PROTEON - ANKS Labs
// Le menu des fichiers : ouvrir, enregistrer, exporter.
#include "Editor.h"

namespace proteon::ui
{
static std::unique_ptr<juce::FileChooser> chooser;

void fileMenu (State& st, juce::Component* at)
{
    juce::PopupMenu m;
    m.addItem (1, "Nouveau projet");
    m.addItem (2, U8 ("Ouvrir…"));
    m.addItem (3, "Enregistrer", st.lab.file != juce::File());
    m.addItem (4, U8 ("Enregistrer sous…"));
    m.addSeparator();
    m.addItem (5, U8 ("Exporter les boucles calculées (WAV)…"));
    m.addItem (6, U8 ("Exporter le morceau arrangé (WAV)…"));
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (at),
        [&st] (int r)
        {
            auto& lab = st.lab;
            auto report = [&lab] (const juce::Result& x, const String& ok)
            {
                if (x.failed())
                    juce::AlertWindow::showMessageBoxAsync (
                        juce::MessageBoxIconType::WarningIcon, "PROTEON", x.getErrorMessage());
                else if (ok.isNotEmpty())
                    lab.say (ok);
            };
            Lab::folder().createDirectory();
            const int save = juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                             | juce::FileBrowserComponent::warnAboutOverwriting;
            if (r == 1)
                lab.newProject();
            if (r == 2)
            {
                chooser = std::make_unique<juce::FileChooser> ("Ouvrir un projet", Lab::folder(), "*.proteon");
                chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                    [&lab, report] (const juce::FileChooser& c)
                    {
                        if (c.getResult() != juce::File())
                            report (lab.open (c.getResult()), {});
                    });
            }
            if (r == 3)
                report (lab.save (lab.file), {});
            if (r == 4)
            {
                chooser = std::make_unique<juce::FileChooser> (
                    "Enregistrer le projet", Lab::folder().getChildFile (lab.project.name + ".proteon"), "*.proteon");
                chooser->launchAsync (save,
                    [&lab, report] (const juce::FileChooser& c)
                    {
                        if (c.getResult() != juce::File())
                            report (lab.save (c.getResult().withFileExtension ("proteon")), {});
                    });
            }
            if (r == 5)
            {
                int n = 0;
                const auto dir = Lab::folder().getChildFile ("Exports").getChildFile (
                    juce::File::createLegalFileName (lab.project.name) + "_"
                    + juce::Time::getCurrentTime().formatted ("%Y-%m-%d_%H-%M-%S"));
                const auto x = lab.exportLoops (dir, n);
                report (x, String (n) + U8 (" boucles exportées."));
                if (x.wasOk() && n > 0)
                    dir.revealToUser();
            }
            if (r == 6)
            {
                if (! lab.core.arrangement)
                    lab.setArrangement (true);
                if (! lab.allReady())
                {
                    lab.say (
                        U8 ("Certains sons de l'arrangement ne sont pas encore calculés : réessaie dans un instant."));
                    return;
                }
                chooser = std::make_unique<juce::FileChooser> (
                    "Exporter le morceau", Lab::folder().getChildFile (lab.project.name + ".wav"), "*.wav");
                chooser->launchAsync (save,
                    [&lab, report] (const juce::FileChooser& c)
                    {
                        if (c.getResult() != juce::File())
                            report (lab.exportMix (c.getResult().withFileExtension ("wav")), U8 ("Morceau exporté."));
                    });
            }
        });
}
} // namespace proteon::ui
