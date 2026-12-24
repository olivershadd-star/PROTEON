// PROTEON - ANKS Labs
// Le bandeau du haut : transport, tempo, master, fichiers, annuler, reglages.
#include "Editor.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>

namespace proteon::ui
{
struct Top final : Part
{
    Btn stop, play, metro, open, save, undo, redo, setup, info, limit;
    Knob master;
    juce::Label bpm;
    float mp[2] {};
    int cpuShown = -1;

    explicit Top (State& s) : Part (s)
    {
        auto icon = [] (Btn& b, const char* svg) { b.icon = juce::Drawable::parseSVGPath (svg); };
        icon (stop, "M0 0h10v10h-10z");
        icon (play, "M0 0L10 6L0 12z");
        icon (metro, "M3 0h4l3 12h-10zM4.2 2L2.4 10h5.2L7.2 7L5 9L4.4 8.3L6.8 6L5.8 2z");
        icon (open, "M0 1h4l1 1.5h6v7.5h-11zM1.2 4v4.8h8.6v-4.8z");
        icon (save, "M0 0h9l2 2v9h-11zM2 1.2v3h5.5v-3zM2 6.2v3.6h7v-3.6z");
        icon (undo, "M4 0v2.5h3a4 4 0 0 1 0 8h-4v-1.6h4a2.4 2.4 0 0 0 0-4.8h-3v2.6l-4-3.4z");
        icon (redo, "M7 0v2.5h-3a4 4 0 0 0 0 8h4v-1.6h-4a2.4 2.4 0 0 1 0-4.8h3v2.6l4-3.4z");
        stop.onClick = [this] { lab.play (false); };
        play.onClick = [this] { lab.play (! lab.core.playing); };
        metro.onClick = [this] { lab.core.metronome = ! lab.core.metronome; };
        open.onClick = [this] { fileMenu (st, &open); };
        save.onClick = [this]
        {
            if (lab.file != juce::File())
            {
                if (const auto r = lab.save (lab.file); r.failed())
                    lab.say (r.getErrorMessage());
            }
            else
                fileMenu (st, &save);
        };
        undo.onClick = [this] { lab.undo(); };
        redo.onClick = [this] { lab.redo(); };
        icon (setup, "M4.2 0h1.6l.3 1.4l1.1.5l1.2-.8l1.2 1.2l-.8 1.2l.5 1.1l1.4.3v1.6l-1.4.3l-.5 1.1l.8 1.2l-1.2 "
                     "1.2l-1.2-.8l-1.1.5l-.3 "
                     "1.4h-1.6l-.3-1.4l-1.1-.5l-1.2.8l-1.2-1.2l.8-1.2l-.5-1.1l-1.4-.3v-1.6l1.4-.3l.5-1.1l-.8-1.2l1.2-1."
                     "2l1.2.8l1.1-.5zM5 3.6a1.6 1.6 0 1 0 .01 0z");
        setup.icon.setUsingNonZeroWinding (false);
        setup.onClick = []
        {
            if (auto* h = juce::StandalonePluginHolder::getInstance())
                h->showAudioSettingsDialog();
        };
        setup.setTooltip ("Carte son et claviers MIDI");
        info.text = "?";
        info.onClick = [this]
        {
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::NoIcon, "PROTEON " PROTEON_VERSION,
                U8 ("Laboratoire génératif modulaire - ANKS Labs. Version expérimentale.\n\n"
                    "1. RECHERCHE : choisis un style, puis TIRER UN MORCEAU.\n"
                    "2. Les cases passent au rouge quand un son est calculé.\n"
                    "3. Clique une piste pour ouvrir sa construction en bas.\n"
                    "4. Clic droit sur un potard : macro, automation, valeur précise.\n"
                    "5. Double-clic : valeur de départ. Maj : réglage fin.\n"
                    "6. Clic droit sur le nom d'une piste : verrouiller, refaire, copier.\n"
                    "7. SÉQUENCE : VARIER fabrique les autres variantes. Clic droit sur un pas, puis un potard : "
                    "lock.\n"
                    "8. TABLE DE MIXAGE : tous les volumes en grand. Clique un chiffre pour le taper.\n\n"
                    "Espace : lecture. F tenu : FILL. Échap : relâcher les pas. Ctrl+Z / Ctrl+Y : annuler, refaire.\n\n"
                    "Construit avec MODULAR 1.16.8, RANDOMIZER X 0.2.1 et les règles de KINETAKT 0.10.0 (GPL-3 / "
                    "AGPL-3), Surge XT, Plaits, Airwindows, JUCE."));
        };
        limit.text = "LIM";
        limit.onColour = col::amber;
        limit.onClick = [this]
        {
            lab.project.limiter = ! lab.project.limiter;
            lab.syncMix();
            limit.setOn (lab.project.limiter);
        };
        stop.setTooltip ("Stop");
        play.setTooltip ("Lecture (barre d'espace)");
        metro.setTooltip (U8 ("Métronome"));
        open.setTooltip ("Fichier : nouveau, ouvrir, exporter");
        save.setTooltip ("Enregistrer");
        undo.setTooltip ("Annuler (Ctrl+Z)");
        redo.setTooltip (U8 ("Refaire (Ctrl+Y)"));
        info.setTooltip ("Mode d'emploi");
        limit.setTooltip (U8 ("Limiteur général. Ses réglages sont dans la TABLE DE MIXAGE."));
        for (auto* b : { &stop, &play, &metro, &open, &save, &undo, &redo, &setup, &info, &limit })
            addAndMakeVisible (b);
        ParamInfo p;
        p.name = "MASTER";
        p.min = -60;
        p.max = 6;
        p.def = 0;
        p.skew = 2.5f;
        p.unit = "dB";
        master.compact = true;
        master.set (p, 0);
        master.onStart = [this] { lab.remember ("mix"); };
        master.onChange = [this] (float v) { lab.setMaster (v); };
        addAndMakeVisible (master);
        bpm.setEditable (true);
        bpm.setFont (font (17, true));
        bpm.setJustificationType (juce::Justification::centred);
        bpm.setColour (juce::Label::textColourId, col::text);
        bpm.setColour (juce::Label::backgroundColourId, col::well);
        bpm.setColour (juce::Label::outlineColourId, col::line);
        bpm.onTextChange = [this]
        {
            const double b = bpm.getText().replaceCharacter (',', '.').getDoubleValue();
            if (b >= 40 && b <= 250)
            {
                lab.remember ("tempo");
                lab.setBpm (b);
            }
            rebuild();
        };
        bpm.setTooltip (U8 (
            "Tempo : double-clic pour le taper, molette pour le régler. Les sons sont recalculés au nouveau tempo."));
        addAndMakeVisible (bpm);
        bpm.addMouseListener (this, false);
        header = 0;
    }

    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        if (e.eventComponent == &bpm)
        {
            lab.remember ("tempo");
            lab.setBpm (std::round (lab.project.bpm + (w.deltaY > 0 ? 1 : -1)));
        }
    }

    void resized() override
    {
        stop.setBounds (650, 9, 50, 34);
        play.setBounds (706, 9, 56, 34);
        bpm.setBounds (820, 9, 74, 34);
        metro.setBounds (904, 9, 40, 34);
        master.setBounds (1010, 3, 52, 46);
        limit.setBounds (1180, 13, 42, 26);
        open.setBounds (1276, 9, 42, 34);
        save.setBounds (1322, 9, 42, 34);
        undo.setBounds (1375, 9, 42, 34);
        redo.setBounds (1421, 9, 42, 34);
        setup.setBounds (1474, 9, 42, 34);
        info.setBounds (1520, 9, 34, 34);
    }

    void rebuild() override
    {
        play.setOn (lab.core.playing);
        bpm.setText (String (lab.project.bpm, lab.project.bpm == std::round (lab.project.bpm) ? 0 : 1),
            juce::dontSendNotification);
        undo.setEnabled (lab.canUndo());
        redo.setEnabled (lab.canRedo());
        undo.repaint();
        redo.repaint();
        limit.setOn (lab.project.limiter);
        master.update (lab.project.masterDb);
    }

    void tick() override
    {
        metro.setOn (lab.core.metronome);
        const float a = lab.core.masterPeak[0], b = lab.core.masterPeak[1];
        const int c = juce::roundToInt (lab.core.cpu * 100);
        if (std::abs (a - mp[0]) > 0.004f || std::abs (b - mp[1]) > 0.004f || c != cpuShown)
        {
            mp[0] = a;
            mp[1] = b;
            cpuShown = c;
            repaint (1064, 0, 200, 52);
        }
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (col::panel);
        g.setColour (col::line);
        g.drawHorizontalLine (getHeight() - 1, 0, (float) getWidth());
        juce::Path logo;
        logo.startNewSubPath (18, 40);
        logo.lineTo (35, 12);
        logo.lineTo (52, 40);
        logo.lineTo (44, 40);
        logo.lineTo (35, 25);
        logo.lineTo (26, 40);
        logo.closeSubPath();
        g.setColour (col::redHi);
        g.fillPath (logo);
        g.setColour (col::text);
        g.setFont (font (13, true));
        g.drawText ("ANKS", 60, 10, 60, 16, juce::Justification::left);
        g.drawText ("LABS", 60, 25, 60, 16, juce::Justification::left);
        g.setColour (col::red);
        g.fillRect (116, 13, 2, 26);
        g.setColour (col::text);
        g.setFont (titleFont (27));
        g.drawText ("PROTEON", 134, 0, 160, 52, juce::Justification::centredLeft);
        g.setColour (col::dim);
        g.setFont (font (11));
        g.drawText ("LABORATOIRE", 292, 12, 200, 14, juce::Justification::left);
        g.drawText (U8 ("GÉNÉRATIF MODULAIRE"), 292, 26, 200, 14, juce::Justification::left);
        g.drawText ("BPM", 782, 0, 34, 52, juce::Justification::centredLeft);
        for (int i = 0; i < 2; ++i)
        {
            const float db = juce::Decibels::gainToDecibels (mp[i], -60.0f),
                        n = juce::jlimit (0.0f, 1.0f, (db + 48) / 48);
            const juce::Rectangle<float> r (1068, 17.0f + (float) i * 10, 104, 7);
            g.setColour (col::well);
            g.fillRect (r);
            g.setColour (db > -1.2f ? col::redHi : col::amber);
            g.fillRect (r.withWidth (104 * n));
        }
        g.setColour (cpuShown > 70 ? col::redHi : col::dim);
        g.setFont (font (10));
        g.drawText ("CPU " + String (std::max (0, cpuShown)) + " %", 1226, 0, 46, 52, juce::Justification::centredLeft);
        g.setColour (col::dim);
        g.drawText ("v" PROTEON_VERSION, 1560, 0, 40, 52, juce::Justification::centredLeft);
    }
};

std::unique_ptr<Part> makeTop (State& s)
{
    return std::make_unique<Top> (s);
}
} // namespace proteon::ui
