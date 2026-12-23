#pragma once
#include "OscTypes.h"
#include <array>
#include <cstddef>
namespace anks {
// 1.16.0 : les 16 reglages (page Forme) de chaque type d'oscillateur. Chaque type a ses propres reglages
// du plug-in (oa_an_01 ... ob_ex_16) : changer de type puis revenir retrouve les valeurs, et Ableton les
// automatise comme les autres. Le type Historique garde les anciens reglages (osc_morph, oa_width...).
// Les noms sont en UTF-8 (accents) : l'interface les lit avec juce::String::fromUTF8.
enum class OscUnit {
    Percent,
    Bipolar,
    Hz,
    Cents,
    Ms,
    Seconds,
    Count,
    Choice,
    Semis,
    Db,
    Ratio
};
struct OscKnob {
    const char* label;
    float min, max, step, initial, skew;
    OscUnit unit;
    const char* const* names = nullptr; // noms des choix (unite Choice)
};
inline constexpr int oscKnobCount = 16;
using OscKnobs = std::array<OscKnob, oscKnobCount>;
using OscValues = std::array<double, oscKnobCount>;
namespace oscnames {
inline constexpr const char* pwmShape[] = {"Sinus", "Hasard doux"};
inline constexpr const char* tables[] = {"Classique", "Scie > carré", "Impulsion", "Sync",    "Repli",
                                         "Formant",   "Growl",        "Métal",     "Digital", "Creux",
                                         "Crush",     "Réso",         "Bruit",     "Ma table"};
inline constexpr int tableCount = 14;
inline constexpr const char* motion[] = {"Triangle", "Hasard", "Un passage"};
inline constexpr const char* reading[] = {"Lissée", "Escalier"};
inline constexpr const char* fmRatios[] = {"0,5",  "1",    "1,5",  "2",    "2,5",  "3",    "3,5",  "4",
                                           "5",    "6",    "7",    "8",    "9",    "11",   "13",   "1,41",
                                           "1,73", "2,24", "2,76", "3,14", "3,59", "4,19", "5,40", "7,13"};
inline constexpr double fmRatioValues[] = {0.5, 1,  1.5,  2,    2.5,  3,    3.5,  4,    5,    6,    7,   8, 9,
                                           11,  13, 1.41, 1.73, 2.24, 2.76, 3.14, 3.59, 4.19, 5.40, 7.13};
inline constexpr const char* fmRouting[] = {"M1 > P", "M2 > M1 > P", "M1 + M2 > P"};
inline constexpr const char* yesNo[] = {"Non", "Oui"};
inline constexpr const char* fmShape[] = {"Sinus", "Triangle", "Scie"};
inline constexpr const char* formantModel[] = {"Formant", "VOSIM", "Voyelles"};
inline constexpr const char* noiseColor[] = {"Blanc", "Rose", "Brun", "Crépitement", "Métal"};
inline constexpr const char* dirtyShape[] = {"Scie",  "Impulsion", "Triangle",
                                             "Sinus", "Escalier",  "Chiptune"};
inline constexpr const char* arpeggio[] = {
    "Aucun", "Octave", "Quinte", "Tierce majeure", "Tierce mineure", "Accord majeur", "Accord mineur"};
inline constexpr const char* exciteType[] = {"Clic",       "Impulsion", "Coup de bruit",
                                             "Coup de FM", "Balayage",  "Claques"};
inline constexpr const char* superShape[] = {"Scie", "Carré", "Sinus"};
inline constexpr const char* octaveSwap[] = {"0", "+1", "-1"};
inline constexpr const char* foldStart[] = {"Triangle à pente", "Sinus", "Scie"};
inline constexpr const char* shaper[] = {"Aucun", "Tanh",           "Doux asymétrique", "Dur",
                                         "Sinus", "Plis multiples", "Redresseur",       "Bits"};
inline constexpr const char* czShape[] = {"Scie",         "Carré",           "Impulsion",
                                          "Double sinus", "Scie-impulsion",  "Réso 1 (scie)",
                                          "Réso 2 (tri)", "Réso 3 (trapèze)"};
inline constexpr const char* phases[] = {"Alignées", "Dispersées"};
inline constexpr const char* stringExcite[] = {"Bruit",       "Clic",       "Doux",        "Frottement",
                                               "Salve sinus", "Salve scie", "Salve carré", "Balayage"};
inline constexpr const char* metalModel[] = {"Cloche", "Gong",  "Plaque",    "Tuyau",
                                             "Barre",  "Fêlée", "Fer-blanc", "Enclume"};
inline constexpr const char* metalExcite[] = {"Clic", "Bruit", "Doux"};
inline constexpr const char* chord[] = {"Aucun",         "Quinte",        "Octave", "Quinte + octave",
                                        "Accord mineur", "Accord majeur", "Quarte"};
inline constexpr const char* oversample[] = {"Non", "x2"};
} // namespace oscnames
// Analogique : triangle > scie > carre, largeur sur toute la course (forme variable facon Plaits).
inline constexpr OscKnobs analogKnobs{{
    {"Forme", 0, 1, .001f, .5f, 1, OscUnit::Percent},
    {"Largeur", .05f, .95f, .001f, .5f, 1, OscUnit::Percent},
    {"PWM vitesse", .02f, 20, .01f, .5f, .3f, OscUnit::Hz},
    {"PWM quantité", 0, 1, .001f, 0, 1, OscUnit::Percent},
    {"PWM forme", 0, 1, .001f, 0, 1, OscUnit::Percent},
    {"Repli", 0, 1, .001f, 0, 1, OscUnit::Percent},
    {"Asymétrie", -1, 1, .001f, 0, 1, OscUnit::Bipolar},
    {"Brillance", 0, 1, .001f, 1, 1, OscUnit::Percent},
    {"Saturation", 0, 1, .001f, 0, 1, OscUnit::Percent},
    {"Unisson voix", 1, 4, 1, 1, 1, OscUnit::Count},
    {"Unisson écart", 0, 50, .1f, 12, 1, OscUnit::Cents},
    {"Unisson phases", 0, 1, .001f, 1, 1, OscUnit::Percent},
    {"Env vers Forme", -1, 1, .001f, 0, 1, OscUnit::Bipolar},
    {"Env vers Largeur", -1, 1, .001f, 0, 1, OscUnit::Bipolar},
    {"Instabilité", 0, 1, .001f, 0, 1, OscUnit::Percent},
    {"Dérive de forme", 0, 1, .001f, 0, 1, OscUnit::Percent},
}};
// Table d'onde : 12 tables calculees de RMC7, la table classique de MODULAR et la table de l'utilisateur.
inline constexpr OscKnobs tableKnobs{{
    {"Table", 0, 13, 1, 1, 1, OscUnit::Choice, oscnames::tables},
    {"Position", 0, 1, .001f, 0, 1, OscUnit::Percent},
    {"Mouvement vitesse", .02f, 10, .01f, .3f, .3f, OscUnit::Hz},
    {"Mouvement quantité", 0, 1, .001f, 0, 1, OscUnit::Percent},
    {"Mouvement forme", 0, 2, 1, 0, 1, OscUnit::Choice, oscnames::motion},
    {"Env vers Position", -1, 1, .001f, 0, 1, OscUnit::Bipolar},
    {"Lecture", 0, 1, 1, 0, 1, OscUnit::Choice, oscnames::reading},
    {"Inclinaison horizontale", -1, 1, .001f, 0, 1, OscUnit::Bipolar},
    {"Inclinaison verticale", -1, 1, .001f, 0, 1, OscUnit::Bipolar},
    {"Formant", 0, 1, .001f, 0, 1, OscUnit::Percent},
    {"Saturation", 0, 1, .001f, 0, 1, OscUnit::Percent},
    {"Repli", 0, 1, .001f, 0, 1, OscUnit::Percent},
    {"Brillance", 0, 1, .001f, 1, 1, OscUnit::Percent},
    {"Unisson voix", 1, 4, 1, 1, 1, OscUnit::Count},
    {"Unisson écart", 0, 50, .1f, 12, 1, OscUnit::Cents},
    {"Unisson phases", 0, 1, .001f, 1, 1, OscUnit::Percent},
}};
// FM : une porteuse (P) et deux modulateurs (M1, M2), une enveloppe propre a l'intensite.
inline constexpr OscKnobs fmKnobs{{
    {"Rapport M1", 0, 23, 1, 3, 1, OscUnit::Choice, oscnames::fmRatios},
    {"Rapport fin M1", -100, 100, .1f, 0, 1, OscUnit::Cents},
    {"Intensité M1", 0, 8, .001f, 1.5f, .6f, OscUnit::Ratio},
    {"Rapport M2", 0, 23, 1, 1, 1, OscUnit::Choice, oscnames::fmRatios},
    {"Intensité M2", 0, 8, .001f, 0, .6f, OscUnit::Ratio},
    {"Branchement", 0, 2, 1, 0, 1, OscUnit::Choice, oscnames::fmRouting},
    {"Retour", 0, 1, .001f, 0, 1, OscUnit::Percent},
    {"Fréquence fixe M1", 0, 1, 1, 0, 1, OscUnit::Choice, oscnames::yesNo},
    {"Attaque intensité", 0, 2, .001f, 0, .4f, OscUnit::Seconds},
    {"Déclin intensité", .005f, 8, .001f, .6f, .4f, OscUnit::Seconds},
    {"Maintien intensité", 0, 1, .001f, 1, 1, OscUnit::Percent},
    {"Vélocité vers intensité", 0, 1, .001f, 0, 1, OscUnit::Percent},
    {"Forme du modulateur", 0, 2, 1, 0, 1, OscUnit::Choice, oscnames::fmShape},
    {"Suivi clavier intensité", -1, 1, .001f, 0, 1, OscUnit::Bipolar},
    {"Brillance", 0, 1, .001f, 1, 1, OscUnit::Percent},
    {"Phase des opérateurs", 0, 1, .001f, 0, 1, OscUnit::Percent},
}};
// Formant : formant simple, VOSIM (deux formants) ou trois formants de voyelles (a, e, i, o, u).
inline constexpr OscKnobs formantKnobs{{
    {"Modèle", 0, 2, 1, 2, 1, OscUnit::Choice, oscnames::formantModel},
    {"Formant 1", 100, 4000, 1, 700, .3f, OscUnit::Hz},
    {"Formant 2", 100, 5000, 1, 1200, .3f, OscUnit::Hz},
    {"Voyelle", 0, 4, .001f, 0, 1, OscUnit::Ratio},
    {"Largeur des formants", 0, 1, .001f, .5f, 1, OscUnit::Percent},
    {"Suivi de la note", 0, 1, .001f, .3f, 1, OscUnit::Percent},
    {"Forme de la fenêtre", 0, 1, .001f, .5f, 1, OscUnit::Percent},
    {"Brillance", 0, 1, .001f, 1, 1, OscUnit::Percent},
    {"Mouvement voyelle vitesse", .02f, 10, .01f, .4f, .3f, OscUnit::Hz},
    {"Mouvement voyelle quantité", 0, 1, .001f, 0, 1, OscUnit::Percent},
    {"Env vers Voyelle", -1, 1, .001f, 0, 1, OscUnit::Bipolar},
    {"Env vers Formant 1", -1, 1, .001f, 0, 1, OscUnit::Bipolar},
    {"Souffle", 0, 1, .001f, 0, 1, OscUnit::Percent},
    {"Unisson voix", 1, 4, 1, 1, 1, OscUnit::Count},
    {"Unisson écart", 0, 50, .1f, 12, 1, OscUnit::Cents},
    {"Saturation", 0, 1, .001f, 0, 1, OscUnit::Percent},
}};
// Bruit : cinq couleurs, filtre qui peut suivre la note, bruit echantillonne (horloge).
inline constexpr OscKnobs noiseKnobs{{
    {"Couleur", 0, 4, 1, 0, 1, OscUnit::Choice, oscnames::noiseColor},
    {"Filtre centre", 20, 18000, 1, 2000, .25f, OscUnit::Hz},
    {"Filtre largeur", 0, 1, .001f, 1, 1, OscUnit::Percent},
    {"Filtre résonance", 0, 1, .001f, .2f, 1, OscUnit::Percent},
    {"Suivi de la note", 0, 1, .001f, 0, 1, OscUnit::Percent},
    {"Horloge", 0, 1, .001f, 0, 1, OscUnit::Percent},
    {"Corrélation", 0, 1, .001f, 0, 1, OscUnit::Percent},
    {"Densité du crépitement", 0, 1, .001f, .3f, 1, OscUnit::Percent},
    {"Hauteur du métal", .25f, 4, .001f, 1, .5f, OscUnit::Ratio},
    {"Étirement du métal", 0, 1, .001f, 0, 1, OscUnit::Percent},
    {"Env vers filtre", -1, 1, .001f, 0, 1, OscUnit::Bipolar},
    {"Mouvement filtre vitesse", .02f, 10, .01f, .3f, .3f, OscUnit::Hz},
    {"Mouvement filtre quantité", 0, 1, .001f, 0, 1, OscUnit::Percent},
    {"Coupe-bas", 20, 2000, 1, 20, .3f, OscUnit::Hz},
    {"Coupe-haut", 500, 20000, 1, 20000, .3f, OscUnit::Hz},
    {"Gain", -12, 12, .1f, 0, 1, OscUnit::Db},
}};
// Numerique sale : formes volontairement non lissees, repli, masque de bits, reduction de bits.
inline constexpr OscKnobs dirtyKnobs{{
    {"Forme", 0, 5, 1, 0, 1, OscUnit::Choice, oscnames::dirtyShape},
    {"Repli", 0, 1, .001f, 0, 1, OscUnit::Percent},
    {"Masque de bits", 0, 255, 1, 0, 1, OscUnit::Count},
    {"Seuil", 0, 1, .001f, 0, 1, OscUnit::Percent},
    {"Réduction de bits", 1, 16, 1, 16, 1, OscUnit::Count},
    {"Réduction de fréquence", 0, 1, .001f, 0, 1, OscUnit::Percent},
    {"Marches", 2, 64, 1, 16, 1, OscUnit::Count},
    {"Largeur", .05f, .95f, .001f, .5f, 1, OscUnit::Percent},
    {"Arpège", 0, 6, 1, 0, 1, OscUnit::Choice, oscnames::arpeggio},
    {"Arpège vitesse", 1, 60, .1f, 15, .5f, OscUnit::Hz},
    {"Env vers Masque", -1, 1, .001f, 0, 1, OscUnit::Bipolar},
    {"Env vers Repli", -1, 1, .001f, 0, 1, OscUnit::Bipolar},
    {"Mouvement vitesse", .02f, 10, .01f, .3f, .3f, OscUnit::Hz},
    {"Mouvement quantité", 0, 1, .001f, 0, 1, OscUnit::Percent},
    {"Coupe-haut", 500, 20000, 1, 20000, .3f, OscUnit::Hz},
    {"Gain", -12, 12, .1f, 0, 1, OscUnit::Db},
}};
// Excitation : le marteau du Double corps. Un coup court a chaque note, une tenue en option.
inline constexpr OscKnobs exciteKnobs{{
    {"Type", 0, 5, 1, 2, 1, OscUnit::Choice, oscnames::exciteType},
    {"Durée", .5f, 200, .1f, 5, .4f, OscUnit::Ms},
    {"Couleur", 0, 1, .001f, .7f, 1, OscUnit::Percent},
    {"Hauteur du coup", -48, 48, .01f, 0, 1, OscUnit::Semis},
    {"Chute de hauteur", 0, 48, .01f, 12, 1, OscUnit::Semis},
    {"Temps de chute", 1, 500, .1f, 30, .4f, OscUnit::Ms},
    {"Nombre de claques", 1, 6, 1, 1, 1, OscUnit::Count},
    {"Écart entre claques", 2, 40, .1f, 10, 1, OscUnit::Ms},
    {"Hasard des claques", 0, 1, .001f, .3f, 1, OscUnit::Percent},
    {"Déclin des claques", 1, 100, .1f, 8, .5f, OscUnit::Ms},
    {"Tenue", 0, 1, .001f, 0, 1, OscUnit::Percent},
    {"Couleur de la tenue", 0, 1, .001f, .5f, 1, OscUnit::Percent},
    {"Vélocité vers couleur", 0, 1, .001f, 0, 1, OscUnit::Percent},
    {"Vélocité vers durée", 0, 1, .001f, 0, 1, OscUnit::Percent},
    {"Coupe-bas", 20, 2000, 1, 20, .3f, OscUnit::Hz},
    {"Coupe-haut", 500, 20000, 1, 20000, .3f, OscUnit::Hz},
}};
// 1.16.1, Super : jusqu'a 7 voix desaccordees (supersaw), essaim de voix qui apparaissent au hasard.
inline constexpr OscKnobs superKnobs{{
    {"Forme", 0, 2, 1, 0, 1, OscUnit::Choice, oscnames::superShape},
    {"Voix", 1, 7, 1, 7, 1, OscUnit::Count},
    {"Écart", 0, 100, .1f, 25, 1, OscUnit::Cents},
    {"Courbe de l'écart", 0, 1, .001f, .5f, 1, OscUnit::Percent},
    {"Niveau du centre", 0, 1, .001f, .7f, 1, OscUnit::Percent},
    {"Niveau des côtés", 0, 1, .001f, .8f, 1, OscUnit::Percent},
    {"Dérive des voix", 0, 1, .001f, .2f, 1, OscUnit::Percent},
    {"Phases au hasard", 0, 1, .001f, 1, 1, OscUnit::Percent},
    {"Largeur d'impulsion", .05f, .95f, .001f, .5f, 1, OscUnit::Percent},
    {"Mouvement écart vitesse", .02f, 10, .01f, .3f, .3f, OscUnit::Hz},
    {"Mouvement écart quantité", 0, 1, .001f, 0, 1, OscUnit::Percent},
    {"Octave une voix sur deux", 0, 2, 1, 0, 1, OscUnit::Choice, oscnames::octaveSwap},
    {"Brillance", 0, 1, .001f, 1, 1, OscUnit::Percent},
    {"Saturation", 0, 1, .001f, 0, 1, OscUnit::Percent},
    {"Densité (essaim)", 0, 1, .001f, 0, 1, OscUnit::Percent},
    {"Durée des grains", 5, 500, .1f, 80, .4f, OscUnit::Ms},
}};
// 1.16.1, Replieur : triangle a pente, sinus ou scie plies, facon Buchla 259 / Metalizer ; faconneur ensuite.
inline constexpr OscKnobs folderKnobs{{
    {"Onde de départ", 0, 2, 1, 0, 1, OscUnit::Choice, oscnames::foldStart},
    {"Pente", 0, 1, .001f, .5f, 1, OscUnit::Percent},
    {"Repli", 0, 1, .001f, .3f, 1, OscUnit::Percent},
    {"Symétrie", -1, 1, .001f, 0, 1, OscUnit::Bipolar},
    {"Façonneur", 0, 7, 1, 0, 1, OscUnit::Choice, oscnames::shaper},
    {"Quantité du façonneur", 0, 1, .001f, .5f, 1, OscUnit::Percent},
    {"Gain d'entrée", 0, 2, .001f, 1, 1, OscUnit::Ratio},
    {"Niveau de sortie", -12, 12, .1f, 0, 1, OscUnit::Db},
    {"Env vers Repli", -1, 1, .001f, 0, 1, OscUnit::Bipolar},
    {"Mouvement repli vitesse", .02f, 10, .01f, .3f, .3f, OscUnit::Hz},
    {"Mouvement repli quantité", 0, 1, .001f, 0, 1, OscUnit::Percent},
    {"Limite automatique", 0, 1, .001f, .7f, 1, OscUnit::Percent},
    {"Grave protégé", 0, 1, .001f, 0, 1, OscUnit::Percent},
    {"Brillance", 0, 1, .001f, 1, 1, OscUnit::Percent},
    {"Décalage continu", -1, 1, .001f, 0, 1, OscUnit::Bipolar},
    {"Suréchantillonnage", 0, 1, 1, 1, 1, OscUnit::Choice, oscnames::oversample},
}};
// 1.16.1, Distorsion de phase : formes et resonances facon Casio CZ, triangle qui module la phase (Plaits).
inline constexpr OscKnobs phaseKnobs{{
    {"Forme CZ", 0, 7, 1, 0, 1, OscUnit::Choice, oscnames::czShape},
    {"Quantité", 0, 1, .001f, .6f, 1, OscUnit::Percent},
    {"Résonance", 1, 16, .01f, 4, .5f, OscUnit::Ratio},
    {"Asymétrie", -1, 1, .001f, 0, 1, OscUnit::Bipolar},
    {"Env vers Quantité", -1, 1, .001f, 0, 1, OscUnit::Bipolar},
    {"Env vers Résonance", -1, 1, .001f, 0, 1, OscUnit::Bipolar},
    {"Fenêtre", 0, 1, .001f, 0, 1, OscUnit::Percent},
    {"Brillance", 0, 1, .001f, 1, 1, OscUnit::Percent},
    {"Triangle sur la phase", 0, 1, .001f, 0, 1, OscUnit::Percent},
    {"Rapport du triangle", .5f, 8, .01f, 2, .5f, OscUnit::Ratio},
    {"Mouvement vitesse", .02f, 10, .01f, .3f, .3f, OscUnit::Hz},
    {"Mouvement quantité", 0, 1, .001f, 0, 1, OscUnit::Percent},
    {"Saturation", 0, 1, .001f, 0, 1, OscUnit::Percent},
    {"Unisson voix", 1, 4, 1, 1, 1, OscUnit::Count},
    {"Unisson écart", 0, 50, .1f, 12, 1, OscUnit::Cents},
    {"Phase de départ", 0, 1, .001f, 0, 1, OscUnit::Percent},
}};
// 1.16.1, Additif : jusqu'a 32 harmoniques sinus, pente, paires / impaires, bosse, etirement, trous.
inline constexpr OscKnobs additiveKnobs{{
    {"Harmoniques", 1, 32, 1, 16, 1, OscUnit::Count},
    {"Pente", 0, 1, .001f, .5f, 1, OscUnit::Percent},
    {"Paires / impaires", -1, 1, .001f, 0, 1, OscUnit::Bipolar},
    {"Bosse centre", 1, 32, .01f, 8, 1, OscUnit::Ratio},
    {"Bosse largeur", 0, 1, .001f, 0, 1, OscUnit::Percent},
    {"Étirement", -1, 1, .001f, 0, 1, OscUnit::Bipolar},
    {"Trous", 1, 8, 1, 1, 1, OscUnit::Count},
    {"Niveau du fondamental", 0, 1, .001f, 1, 1, OscUnit::Percent},
    {"Balayage bosse vitesse", .02f, 10, .01f, .3f, .3f, OscUnit::Hz},
    {"Balayage bosse quantité", 0, 1, .001f, 0, 1, OscUnit::Percent},
    {"Env vers Pente", -1, 1, .001f, 0, 1, OscUnit::Bipolar},
    {"Env vers Bosse", -1, 1, .001f, 0, 1, OscUnit::Bipolar},
    {"Phases", 0, 1, 1, 0, 1, OscUnit::Choice, oscnames::phases},
    {"Scintillement", 0, 1, .001f, 0, 1, OscUnit::Percent},
    {"Brillance", 0, 1, .001f, 1, 1, OscUnit::Percent},
    {"Octave dessous", 0, 1, .001f, 0, 1, OscUnit::Percent},
}};
// 1.16.1, Corde : corde pincee ou frottee (Karplus-Strong, d'apres Pluck de RMC7), deuxieme corde.
inline constexpr OscKnobs stringKnobs{{
    {"Excitation", 0, 7, 1, 0, 1, OscUnit::Choice, oscnames::stringExcite},
    {"Durée de l'excitation", .5f, 100, .1f, 5, .4f, OscUnit::Ms},
    {"Brillance de l'excitation", 0, 1, .001f, .7f, 1, OscUnit::Percent},
    {"Déclin", .05f, 20, .01f, 2, .4f, OscUnit::Seconds},
    {"Raideur", 0, 1, .001f, 0, 1, OscUnit::Percent},
    {"Position du pincement", 0, 1, .001f, .2f, 1, OscUnit::Percent},
    {"Amortissement des aigus", 0, 1, .001f, .3f, 1, OscUnit::Percent},
    {"Frottement continu", 0, 1, .001f, 0, 1, OscUnit::Percent},
    {"2e corde niveau", 0, 1, .001f, 0, 1, OscUnit::Percent},
    {"2e corde désaccord", -50, 50, .1f, 7, 1, OscUnit::Cents},
    {"2e corde déclin", .25f, 2, .001f, 1, 1, OscUnit::Ratio},
    {"Couplage", 0, 1, .001f, 0, 1, OscUnit::Percent},
    {"Vélocité vers brillance", 0, 1, .001f, .3f, 1, OscUnit::Percent},
    {"Saturation dans la boucle", 0, 1, .001f, 0, 1, OscUnit::Percent},
    {"Hauteur instable", 0, 1, .001f, 0, 1, OscUnit::Percent},
    {"Coupe-bas", 20, 2000, 1, 20, .3f, OscUnit::Hz},
}};
// 1.16.1, Metal : resonances modales, 8 modeles de RMC7 (cloche, gong, plaque, tuyau, barre, felee...).
inline constexpr OscKnobs metalKnobs{{
    {"Modèle", 0, 7, 1, 0, 1, OscUnit::Choice, oscnames::metalModel},
    {"Déclin", .05f, 10, .01f, 1.5f, .4f, OscUnit::Seconds},
    {"Brillance", 0, 1, .001f, .5f, 1, OscUnit::Percent},
    {"Inharmonicité", 0, 1, .001f, 0, 1, OscUnit::Percent},
    {"Résonances", 2, 8, 1, 8, 1, OscUnit::Count},
    {"Excitation", 0, 2, 1, 0, 1, OscUnit::Choice, oscnames::metalExcite},
    {"Dureté du coup", 0, 1, .001f, .6f, 1, OscUnit::Percent},
    {"Amortissement des aigus", 0, 1, .001f, .3f, 1, OscUnit::Percent},
    {"Étirement des rapports", -1, 1, .001f, 0, 1, OscUnit::Bipolar},
    {"Battements", 0, 1, .001f, 0, 1, OscUnit::Percent},
    {"Vélocité vers dureté", 0, 1, .001f, .3f, 1, OscUnit::Percent},
    {"Tenue", 0, 1, .001f, 0, 1, OscUnit::Percent},
    {"Position de frappe", 0, 1, .001f, .3f, 1, OscUnit::Percent},
    {"Dérive lente", 0, 1, .001f, 0, 1, OscUnit::Percent},
    {"Saturation", 0, 1, .001f, 0, 1, OscUnit::Percent},
    {"Coupe-bas", 20, 2000, 1, 20, .3f, OscUnit::Hz},
}};
// 1.16.1, Machine a cordes : registres d'octaves (table de Plaits), accord fixe, ensemble facon Solina.
inline constexpr OscKnobs machineKnobs{{
    {"Registre", 0, 1, .001f, 0, 1, OscUnit::Percent},
    {"Niveau 16'", 0, 1, .001f, 0, 1, OscUnit::Percent},
    {"Niveau 8'", 0, 1, .001f, 1, 1, OscUnit::Percent},
    {"Niveau 4'", 0, 1, .001f, .5f, 1, OscUnit::Percent},
    {"Niveau 2'", 0, 1, .001f, 0, 1, OscUnit::Percent},
    {"Largeur du carré", .05f, .95f, .001f, .5f, 1, OscUnit::Percent},
    {"Brillance", 0, 1, .001f, .7f, 1, OscUnit::Percent},
    {"Ensemble quantité", 0, 1, .001f, .6f, 1, OscUnit::Percent},
    {"Ensemble vitesse", .1f, 8, .01f, .6f, .5f, OscUnit::Hz},
    {"Attaque douce", 0, 2, .001f, 0, .4f, OscUnit::Seconds},
    {"Paraphonie", 0, 6, 1, 0, 1, OscUnit::Choice, oscnames::chord},
    {"Niveau de l'accord", 0, 1, .001f, .7f, 1, OscUnit::Percent},
    {"Saturation", 0, 1, .001f, 0, 1, OscUnit::Percent},
    {"Bruit d'archet", 0, 1, .001f, 0, 1, OscUnit::Percent},
    {"Dérive", 0, 1, .001f, .2f, 1, OscUnit::Percent},
    {"Coupe-bas", 20, 1000, 1, 40, .3f, OscUnit::Hz},
}};
// Reglages d'un type ; nullptr pour Historique (il garde ses anciens reglages).
inline const OscKnobs* oscKnobs(OscType t) {
    switch (t) {
        case OscType::Analogique:
            return &analogKnobs;
        case OscType::TableOnde:
            return &tableKnobs;
        case OscType::Fm:
            return &fmKnobs;
        case OscType::Formant:
            return &formantKnobs;
        case OscType::Bruit:
            return &noiseKnobs;
        case OscType::NumeriqueSale:
            return &dirtyKnobs;
        case OscType::Excitation:
            return &exciteKnobs;
        case OscType::Super:
            return &superKnobs;
        case OscType::Replieur:
            return &folderKnobs;
        case OscType::DistorsionPhase:
            return &phaseKnobs;
        case OscType::Additif:
            return &additiveKnobs;
        case OscType::Corde:
            return &stringKnobs;
        case OscType::Metal:
            return &metalKnobs;
        case OscType::MachineCordes:
            return &machineKnobs;
        case OscType::Historique:
            break;
    }
    return nullptr;
}
// Reglage principal (Forme) et secondaire (Largeur) de chaque type, vises par la Poly Mod (-1 : aucun).
struct OscMainKnobs {
    int shape, width;
};
inline OscMainKnobs oscMainKnobs(OscType t) {
    switch (t) {
        case OscType::Analogique:
            return {0, 1};
        case OscType::TableOnde:
            return {1, 7};
        case OscType::Fm:
            return {2, 4};
        case OscType::Formant:
            return {1, 3};
        case OscType::Bruit:
            return {1, 2};
        case OscType::NumeriqueSale:
            return {1, 7};
        case OscType::Excitation:
            return {2, 1};
        case OscType::Super:
            return {2, 8};
        case OscType::Replieur:
            return {2, 3};
        case OscType::DistorsionPhase:
            return {1, 3};
        case OscType::Additif:
            return {1, 2};
        case OscType::Corde:
            return {2, 5};
        case OscType::Metal:
            return {3, 12};
        case OscType::MachineCordes:
            return {0, 5};
        case OscType::Historique:
            break;
    }
    return {-1, -1};
}
inline OscValues oscDefaults(OscType t) {
    OscValues v{};
    if (const auto* k = oscKnobs(t))
        for (size_t i = 0; i < size_t(oscKnobCount); ++i)
            v[i] = (*k)[i].initial;
    return v;
}
} // namespace anks
