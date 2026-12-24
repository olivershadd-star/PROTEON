// Traduction des fenetres fournies par JUCE (carte son, MIDI, messages)
#pragma once
#include <juce_core/juce_core.h>

inline void installFrench ()
{
    juce::LocalisedStrings::setCurrentMappings (
        new juce::LocalisedStrings (juce::String::fromUTF8 (R"fr(language: French
countries: be fr ch lu

"Audio/MIDI Settings" = "Carte son et MIDI"
"Audio/MIDI Settings..." = "Carte son et MIDI..."
"(no audio input channels found)" = "(aucune entrée audio)"
"(no audio output channels found)" = "(aucune sortie audio)"
"Active MIDI inputs:" = "Claviers MIDI actifs :"
"Active input channels:" = "Entrées actives :"
"Active output channels:" = "Sorties actives :"
"Audio buffer size:" = "Taille du tampon :"
"Audio device type:" = "Type de carte son :"
"Bluetooth MIDI" = "MIDI Bluetooth"
"Control Panel" = "Panneau de la carte"
"Couldn't read from the specified file!" = "Impossible de lire ce fichier."
"Couldn't write to the specified file!" = "Impossible d'écrire ce fichier."
"Device:" = "Appareil :"
"Error when trying to open audio device!" = "La carte son ne s'ouvre pas."
"Error whilst loading" = "Erreur à l'ouverture"
"Error whilst saving" = "Erreur à l'enregistrement"
"Input:" = "Entrée :"
"Load a saved state" = "Ouvrir un état"
"Load a saved state..." = "Ouvrir un état..."
"MIDI Output:" = "Sortie MIDI :"
"No MIDI inputs available" = "Aucun clavier MIDI branché"
"OK" = "OK"
"Opens the device's own control panel" = "Ouvre le panneau de réglage de la carte son"
"Output:" = "Sortie :"
"Plays a test tone" = "Joue un son de test"
"Reset Device" = "Relancer la carte"
"Reset to default state" = "Repartir d'un projet vide"
"Sample rate:" = "Fréquence :"
"Save current state" = "Enregistrer l'état"
"Save current state..." = "Enregistrer l'état..."
"Scan for bluetooth MIDI devices" = "Chercher des appareils MIDI Bluetooth"
"Show advanced settings..." = "Réglages avancés..."
"Test" = "Test"
"none" = "aucun"
"Cancel" = "Annuler"
"Yes" = "Oui"
"No" = "Non"
)fr"),
            false));
}
