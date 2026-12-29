// PROTEON - ANKS Labs
// Les noms montres a l'ecran, en francais. Les noms d'origine restent ceux des recettes et des projets.
#include "Catalog.h"
#include <map>

namespace proteon
{
namespace
{
struct Name
{
    const char *title, *family;
};

const std::map<String, Name>& titles()
{
    static const std::map<String, Name> t { // MODULAR
        { "modular.filter", { "Filtre / EQ", "Filtres" } }, { "modular.semi", { "Semi-modulaire", "Filtres" } },
        { "modular.lpg", { "Porte passe-bas", "Filtres" } }, { "modular.resonator", { "Double corps", "Résonance" } },
        { "modular.comb", { "Peigne", "Résonance" } }, { "modular.combulator", { "Trois peignes", "Résonance" } },
        { "modular.granular", { "Granulaire", "Texture" } }, { "modular.freeze", { "Gel du son", "Texture" } },
        { "modular.slew", { "Usure (slew)", "Texture" } }, { "modular.tape", { "Bande magnétique", "Texture" } },
        { "modular.saturation", { "Saturation", "Distorsion" } }, { "modular.crusher", { "Bitcrusher", "Distorsion" } },
        { "modular.waveshaper", { "Formes Surge", "Distorsion" } },
        { "modular.power", { "Saturation à mémoire", "Distorsion" } }, { "modular.chorus", { "Chorus", "Modulation" } },
        { "modular.shifter", { "Décalage de fréquence", "Modulation" } },
        { "modular.ring", { "Ring mod", "Modulation" } }, { "modular.phaser", { "Phaser", "Modulation" } },
        { "modular.fm", { "FM", "Modulation" } }, { "modular.wavetable", { "Table d'onde", "Modulation" } },
        { "modular.treemonster", { "Treemonster", "Modulation" } },
        { "modular.rotary", { "Cabine tournante", "Modulation" } }, { "modular.delay", { "Delay", "Espace" } },
        { "modular.fxrack", { "FX Rack", "Espace" } }, { "modular.kick", { "Kick", "Rythme, niveau" } },
        // RANDOMIZER X, modules de la chaine
        { "rx.VCF", { "Filtre MS1", "Filtres" } }, { "rx.FILTER", { "Filtres Surge", "Filtres" } },
        { "rx.LPG", { "Porte vactrol", "Filtres" } }, { "rx.SEMI", { "Semi-modulaire RX", "Filtres" } },
        { "rx.AUTOWAH", { "Auto-wah", "Filtres" } }, { "rx.FMFILTER", { "Filtre FM", "Filtres" } },
        { "rx.MORPHEQ", { "Égaliseur mouvant", "Filtres" } }, { "rx.TILTEQ", { "Sombre / clair", "Filtres" } },
        { "rx.STRINGRES", { "Cordes résonantes", "Résonance" } }, { "rx.RES4", { "Résonateur 4 voix", "Résonance" } },
        { "rx.RESONATOR", { "Deux corps RX", "Résonance" } }, { "rx.COMBULATOR", { "Trois peignes RX", "Résonance" } },
        { "rx.GRANULAR", { "Granulaire RX", "Texture" } }, { "rx.FREEZE", { "Gel RX", "Texture" } },
        { "rx.FRAGMENT", { "Fragment", "Texture" } }, { "rx.NOISEAM", { "Souffle haché", "Texture" } },
        { "rx.DIST", { "Distorsion 4 courbes", "Distorsion" } }, { "rx.FOLD", { "Replieur d'onde", "Distorsion" } },
        { "rx.CRUSH", { "Réducteur simple", "Distorsion" } }, { "rx.BITCRUSH", { "Bitcrusher Surge", "Distorsion" } },
        { "rx.SLEWER", { "Pente limitée", "Distorsion" } }, { "rx.SHAPER", { "Formes Surge XT", "Distorsion" } },
        { "rx.CHORUS", { "Chorus MS1", "Modulation" } }, { "rx.SCHORUS", { "Chorus Surge", "Modulation" } },
        { "rx.PHASER", { "Phaser MS1", "Modulation" } }, { "rx.SPHASER", { "Phaser Surge", "Modulation" } },
        { "rx.FLANGER", { "Flanger", "Modulation" } }, { "rx.FREQSHIFT", { "Décalage Surge", "Modulation" } },
        { "rx.RINGMOD", { "Ring Surge", "Modulation" } }, { "rx.TREEMONSTER", { "Treemonster RX", "Modulation" } },
        { "rx.PHASEMOD", { "Phase", "Modulation" } }, { "rx.SHEPARD", { "Montée sans fin", "Modulation" } },
        { "rx.TREMOLO", { "Trémolo", "Modulation" } }, { "rx.DELAY", { "Delay simple", "Espace" } },
        { "rx.DUBDELAY", { "Delay dub", "Espace" } }, { "rx.SHORTDELAY", { "Delay court", "Espace" } },
        { "rx.SDELAY", { "Delay Surge", "Espace" } }, { "rx.REVERB", { "Réverbe MS1", "Espace" } },
        { "rx.REVERB1", { "Réverbe 1", "Espace" } }, { "rx.REVERB2", { "Réverbe 2", "Espace" } },
        { "rx.SPRING", { "Ressort", "Espace" } }, { "rx.WIDENER", { "Élargisseur", "Espace" } },
        { "rx.MICROGATE", { "Petits bouts", "Rythme, niveau" } }, { "rx.SCATTER", { "Bégaiement", "Rythme, niveau" } },
        { "rx.COMP", { "Compresseur", "Rythme, niveau" } }, { "rx.MFX", { "Effets RMC7", "Rythme, niveau" } },
        // RANDOMIZER X, briques des voix
        { "rx.CLOCK", { "Horloge", "" } }, { "rx.TRIGSEQ", { "Séquence de coups", "" } },
        { "rx.STEPSEQ", { "Séquence de notes", "" } }, { "rx.EUCLID", { "Rythme euclidien", "" } },
        { "rx.HARMONY", { "Harmonie", "" } }, { "rx.RANDOM", { "Notes au hasard", "" } },
        { "rx.VCO", { "Oscillateur", "" } }, { "rx.SUPER", { "Sept scies", "" } }, { "rx.ACID", { "Voix acid", "" } },
        { "rx.FMVOICE", { "Voix FM", "" } }, { "rx.NOISE", { "Bruit", "" } }, { "rx.DRIFT", { "Nappe", "" } },
        { "rx.KICK", { "Kick", "" } }, { "rx.SNARE", { "Caisse claire", "" } }, { "rx.CLAP", { "Clap", "" } },
        { "rx.HATS", { "Charleston", "" } }, { "rx.FMPERC", { "Percussion FM", "" } },
        { "rx.ADSR", { "Enveloppe", "" } }, { "rx.STEPLFO", { "LFO à pas", "" } },
        { "rx.MACRO", { "Mouvement lent", "" } }, { "rx.FOLLOW", { "Suiveur", "" } }, { "rx.LFO", { "LFO", "" } },
        { "rx.VCA", { "Volume commandé", "" } }, { "rx.TURING", { "Machine de Turing", "" } },
        { "rx.ARP", { "Arpégiateur", "" } }, { "rx.FORMANT", { "Voix sombre", "" } },
        { "rx.REESE", { "Basse reese", "" } }, { "rx.OUT", { "Sortie RX", "" } },
        { "rx.OSC", { "Oscillateur Surge", "" } }, { "rx.FM3", { "FM 3 opérateurs", "" } },
        { "rx.EXCITER", { "Excitation", "" } }, { "rx.WTABLE", { "Table d'onde", "" } },
        { "rx.PLAITS", { "Plaits", "" } }, { "rx.MS1", { "Synthé MS1", "" } }, { "rx.TONE", { "Ligne TONE", "" } },
        { "rx.KIT", { "Kit de batterie", "" } }, { "rx.FXR", { "Rack d'effets MS1", "" } },
        { "rx.RESO", { "Corps frappé", "" } }
    };
    return t;
}

// "module/nom" d'abord, puis le nom seul
const std::map<String, const char*>& words()
{
    static const std::map<String, const char*> w { // accents et longueurs, MODULAR
        { "Corps 1 : Resonance", "1 Résonance" }, { "Corps 1 : Brillance", "1 Brillance" },
        { "Corps 1 : Position", "1 Position" }, { "Corps 1 : Accord cents", "1 Accord" },
        { "Corps 1 : Niveau", "1 Niveau" }, { "Corps 1 : Actif", "1 Actif" }, { "Corps 1 : Impair", "1 Impair" },
        { "Corps 2 : Resonance", "2 Résonance" }, { "Corps 2 : Brillance", "2 Brillance" },
        { "Corps 2 : Position", "2 Position" }, { "Corps 2 : Accord cents", "2 Accord" },
        { "Corps 2 : Niveau", "2 Niveau" }, { "Corps 2 : Actif", "2 Actif" }, { "Corps 2 : Impair", "2 Impair" },
        { "Balance : 0=A / 1=B", "Balance A/B" }, { "Frequence", "Fréquence" }, { "Resonance Q", "Résonance" },
        { "Resonance", "Résonance" }, { "Suivi entree octaves", "Suivi entrée" }, { "Mode filtre / EQ", "Type" },
        { "LFO sinus / triangle", "Forme LFO" }, { "LFO synchronise", "LFO en mesure" },
        { "LFO duree en temps", "Durée LFO" }, { "Deplacement EQ demi-tons", "Déplacer l'EQ" }, { "EQ 1 :", "EQ 1" },
        { "EQ 2 :", "EQ 2" }, { "EQ 3 :", "EQ 3" }, { "EQ 4 :", "EQ 4" }, { "EQ 1 : Q", "Q 1" }, { "EQ 2 : Q", "Q 2" },
        { "EQ 3 : Q", "Q 3" }, { "EQ 4 : Q", "Q 4" }, { "Asymetrie", "Asymétrie" },
        { "Coupe-bas avant disto", "Coupe-bas" }, { "Type disto", "Type" }, { "Grains / seconde", "Grains / s" },
        { "Hauteur demi-tons", "Hauteur" }, { "Largeur grains", "Largeur" }, { "Douceur enveloppe", "Douceur" },
        { "Granulaire : Classique Live Nuage Sync", "Mode" }, { "Vitesse parcours", "Parcours" },
        { "Grains inverses", "À l'envers" }, { "Gel memoire grains", "Gel" }, { "Fenetre grains", "Fenêtre" },
        { "Feedback", "Retour" }, { "Saturation boucle", "Saturation" }, { "Ecart stereo delay", "Écart stéréo" },
        { "Delai chorus", "Délai" }, { "Largeur chorus", "Largeur" }, { "Repartition chorus", "Répartition" },
        { "Feedback chorus", "Retour" }, { "Decalage", "Décalage" }, { "Profondeur mouvement", "Amplitude" },
        { "Feedback shifter", "Retour" }, { "Fondu capture", "Entrée" }, { "Fondu liberation", "Libération" },
        { "Coupe-bas freeze", "Coupe-bas" }, { "Capturer / maintenir", "Capturer" }, { "VCF frequence", "Fréquence" },
        { "VCF resonance", "Résonance" }, { "VCF drive", "Drive" }, { "EG attaque", "Attaque" },
        { "EG relachement", "Relâchement" }, { "Patch 1 dosage", "Patch 1" }, { "Patch 2 dosage", "Patch 2" },
        { "VCF passe-haut", "Passe-haut" }, { "EG declin", "Déclin" }, { "EG maintien", "Maintien" },
        { "VCA ouvert / drone", "Drone" }, { "Patch 1 source : 0 off 1 LFO 2 EG 3 suivi", "Patch 1 source" },
        { "Patch 1 destination : 0 VCF 1 VCA", "Patch 1 vers" },
        { "Patch 2 source : 0 off 1 LFO 2 EG 3 suivi", "Patch 2 source" },
        { "Patch 2 destination : 0 VCF 1 VCA", "Patch 2 vers" }, { "Frequence FX", "Fréquence" },
        { "Forme porteuse", "Porteuse" }, { "Ring vers AM", "Ring / AM" }, { "Resolution bits", "Bits" },
        { "Reduction echantillonnage", "Réduction" }, { "Instabilite horloge", "Instabilité" },
        { "Entree crusher", "Entrée" }, { "Feedback FX", "Retour" }, { "Etalement etages", "Étalement" },
        { "Decalage stereo", "Écart stéréo" }, { "FM / entree intensite", "Intensité" },
        { "FM entree modulation", "Modulation" }, { "FM filtre entree", "Filtre entrée" },
        { "Accord demi-tons", "Accord" }, { "FM declin modulation", "Déclin" },
        { "FM maintien modulation", "Maintien" }, { "FM rapport", "Rapport" }, { "FM feedback", "Retour" },
        { "Wavetable position", "Position" }, { "Wavetable mouvement", "Mouvement" },
        { "Wavetable mouvement profondeur", "Amplitude" }, { "Wavetable couleur", "Couleur" },
        { "Forme Surge", "Forme" }, { "Seuil detection", "Seuil" }, { "Vitesse suivi", "Suivi" },
        { "Transposition suivie", "Transposition" }, { "Rapport rotor", "Rotor" }, { "Tremolo", "Trémolo" },
        { "Accord fondamental", "Accord" }, { "Accord peigne 2", "Accord 2" }, { "Accord peigne 3", "Accord 3" },
        { "Resonance peignes", "Résonance" }, { "Bruit suivi", "Bruit" }, { "Ecart stereo", "Écart stéréo" },
        { "Decroissance", "Décroissance" }, { "Couplage timbre", "Couplage" }, { "Fuite des aigus", "Fuite aigus" },
        { "Ouverture minimum", "Ouverture min" }, { "Courbe optique", "Courbe" }, { "Frappe / tenu", "Frappe" },
        { "Contour montant", "Montée" }, { "Contour descendant", "Descente" }, { "Separation", "Séparation" },
        { "Suivi dynamique", "Suivi" }, { "Traitement graves", "Graves" }, { "Entree", "Entrée" },
        { "Decharge", "Décharge" }, { "Recuperation", "Récupération" }, { "Sensibilite", "Sensibilité" },
        { "Liaison stereo", "Lien stéréo" }, { "Courbe reservoir", "Réservoir" }, { "Reserve minimum", "Réserve min" },
        { "Relachement", "Relâchement" }, { "Wow", "Pleurage" }, { "Flutter", "Scintillement" }, { "Abime", "Abîmé" },
        { "Vitesse bande", "Vitesse" }, { "Balayage demi-tons", "Balayage" }, { "Temps de chute", "Chute" },
        { "Effet 1", "Effet 1" },
        // RANDOMIZER X et Surge
        { "Steps", "Pas" }, { "Hits", "Coups" }, { "ROT", "Rotation" }, { "Shift", "Décalage" },
        { "Gatelen", "Longueur" }, { "DIV", "Division" }, { "Change", "Mutation" }, { "Dens", "Densité" },
        { "Range", "Étendue" }, { "Densite", "Densité" }, { "Etendue", "Étendue" }, { "PW", "Largeur" },
        { "Fmamt", "Dose FM" }, { "Warp", "Déformation" }, { "Wmode", "Type déform." }, { "Drift", "Dérive" },
        { "Umode", "Mode" }, { "Envmod", "Enveloppe" }, { "Ftype", "Filtre" }, { "Idecay", "Déclin FM" },
        { "Bright", "Brillance" }, { "Ptime", "Chute" }, { "Snappy", "Timbre peau" }, { "Metal", "Métal" },
        { "Amount", "Dose" }, { "SYM", "Symétrie" }, { "Smooth", "Lissage" }, { "Bars", "Mesures" },
        { "Bias", "Biais" }, { "WOW", "Pleurage" }, { "Choeur", "Chœur" }, { "CUT", "Coupure" }, { "Delay", "Délai" },
        { "Mediums", "Médiums" }, { "Modele", "Modèle" }, { "Desaccord", "Désaccord" }, { "Derive", "Dérive" },
        { "Sample Rate", "Échantillons" }, { "Bit Depth", "Bits" }, { "Zero Point", "Point zéro" },
        { "Cutoff", "Coupure" }, { "Filter Engage", "Filtre" }, { "I1", "Type filtre" }, { "Pre Gain", "Gain avant" },
        { "Pre Freq", "Fréq. avant" }, { "Pre BW", "Larg. avant" }, { "Slew Rate", "Pente" },
        { "Post Gain", "Gain après" }, { "Post Freq", "Fréq. après" }, { "Post BW", "Larg. après" },
        { "Threshold", "Seuil" }, { "Speed", "Vitesse" }, { "Pitch", "Hauteur" },
        { "Ring Modulation Amount", "Dose ring" }, { "Sensitivity", "Sensibilité" }, { "Depth", "Profondeur" },
        { "Center Freq", "Centre" }, { "Ratio", "Rapport" }, { "Attack", "Attaque" }, { "Release", "Relâchement" },
        { "Makeup Gain", "Compensation" }, { "SC Tilt", "Écoute" }, { "Tilt Freq", "Fréq. écoute" },
        { "Detector", "Détecteur" }, { "Morph", "Morphologie" }, { "Freq 1", "Fréquence 1" },
        { "Freq 2", "Fréquence 2" }, { "BW Offset", "Largeur" }, { "Preset 1", "Forme 1" }, { "Preset 2", "Forme 2" },
        { "Frequency", "Fréquence" }, { "Tilt", "Bascule" }, { "Level One", "Corde 1" }, { "Level Two", "Corde 2" },
        { "Frequency Offset One", "Accord 1" }, { "Frequency Offset Two", "Accord 2" }, { "rx.STRINGRES/P4", "Côté 1" },
        { "rx.STRINGRES/P5", "Côté 2" }, { "Decay", "Déclin" }, { "Stiffness", "Raideur" }, { "Stereo", "Stéréo" },
        { "Dual String", "Double corde" }, { "Base Freq", "Fréquence" }, { "Polarity", "Polarité" },
        { "Chord", "Accord" }, { "Tuning", "Accordage" }, { "Time", "Temps" }, { "rx.SHORTDELAY/Time", "Temps G" },
        { "rx.SHORTDELAY/P1", "Temps D" }, { "rx.SHORTDELAY/P3", "Croisement" }, { "Lo Cut", "Coupe-bas" },
        { "Hi Cut", "Coupe-haut" }, { "Repeats", "Répétitions" }, { "Repeat Length", "Longueur" },
        { "Thru Level", "Son direct" }, { "Source (M/S)", "Source M/S" }, { "Pre-Delay", "Avance" },
        { "Size", "Taille" }, { "Decay Time", "Durée" }, { "HF Damping", "Amorti aigu" }, { "Low Cut", "Coupe-bas" },
        { "Peak Freq", "Fréq. bosse" }, { "Peak Gain", "Bosse" }, { "High Cut", "Coupe-haut" },
        { "Room Shape", "Forme salle" }, { "Room Size", "Taille" }, { "Buildup", "Montée" },
        { "LF Damping", "Amorti grave" }, { "Left", "Gauche" }, { "Right", "Droite" }, { "Crossfeed", "Croisement" },
        { "Rate", "Vitesse" }, { "Base Delay", "Délai" }, { "LFO shape", "Forme LFO" }, { "FM Depth", "Dose FM" },
        { "Modulator Tuning", "Accord FM" }, { "rx.FMFILTER/P1", "Écart coupure" }, { "Fine", "Finesse" },
        { "Coarse", "Décalage" }, { "Frequency Offset", "Fréquence" }, { "Lowpass Offset", "Passe-bas" },
        { "Spacing", "Espacement" }, { "Center Frequency", "Centre" }, { "Start Freq", "Départ" },
        { "End Freq", "Arrivée" }, { "Peaks", "Bosses" }, { "Crossover", "Séparation" }, { "Harmonic", "Harmonique" },
        { "Op2 Freq", "Fréq. 2" }, { "Op3 Freq", "Fréq. 3" }, { "Op2 Feedback", "Retour 2" },
        { "Op3 Feedback", "Retour 3" }, { "1->2 Depth", "Dose 1 > 2" }, { "1->3 Depth", "Dose 1 > 3" },
        { "2->3 Depth", "Dose 2 > 3" }, { "Op2 Level", "Niveau 2" }, { "Op3 Level", "Niveau 3" },
        { "Depart", "Départ" }, { "Decay 2", "Déclin 2" }, { "Ecart 2", "Écart 2" }, { "Scatter", "Dispersion" },
        { "Inverse", "À l'envers" }, { "Highpass", "Passe-haut" }, { "Lfoamt", "Dose LFO" }, { "Envamt", "Dose env." },
        { "Freq", "Fréquence" }, { "Offset2", "Accord 2" }, { "Offset3", "Accord 3" }, { "Rafraichir", "Rafraîchir" },
        { "Repete", "Répéter" }, { "rx.FRAGMENT/P1", "Pas 1" }, { "rx.FRAGMENT/P2", "Pas 2" },
        { "rx.FRAGMENT/P3", "Pas 3" }, { "rx.FRAGMENT/P4", "Pas 4" }, { "rx.MFX/P1", "Réglage 1" },
        { "rx.MFX/P2", "Réglage 2" }, { "Harmonics", "Harmoniques" }, { "Declin", "Déclin" },
        { "Relache", "Relâchement" }, { "Kind", "Corps" }, { "EXC", "Excitation" },
        { "Enveloppe > filtre", "Env. > filtre" }, { "rx.SCATTER/ON", "Actif" }
    };
    return w;
}
} // namespace

void nameInFrench (std::vector<ModuleInfo>& all)
{
    for (auto& m : all)
    {
        const auto it = titles().find (m.type);
        m.title = it == titles().end() ? m.name : U8 (it->second.title);
        m.family = it == titles().end() ? String() : U8 (it->second.family);
        for (auto& p : m.params)
        {
            auto w = words().find (m.type + "/" + p.name);
            if (w == words().end())
                w = words().find (p.name);
            if (w != words().end())
                p.label = U8 (w->second);
        }
    }
}

String accented (String s)
{
    static const std::array<std::pair<const char*, const char*>, 5> pairs { { { "carree", "carrée" },
        { "suedoise", "suédoise" }, { "melodique", "mélodique" }, { "Electro", "Électro" },
        { "ELECTRO", "ÉLECTRO" } } };
    for (auto& [from, to] : pairs)
        s = s.replace (from, U8 (to));
    return s;
}

const juce::StringArray& moduleFamilies()
{
    static const juce::StringArray f { "Filtres", U8 ("Résonance"), "Texture", "Distorsion", "Modulation", "Espace",
        "Rythme, niveau" };
    return f;
}
} // namespace proteon
