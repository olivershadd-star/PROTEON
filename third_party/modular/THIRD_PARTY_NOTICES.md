# Licences et crédits

Modular intégrant les traitements de Surge est distribué depuis la version 1.9 sous GNU Affero GPL version 3 ou ultérieure. Le texte complet figure dans LICENSE. Les sources correspondant aux versions distribuées sont disponibles dans les tags du dépôt https://github.com/olivershadd-star/MODULAR et dans les archives Source code de chaque release. Les scripts de compilation et les versions exactes des dépendances y sont inclus.

- Surge Synth Team et contributeurs, Vember Audio / Claes Johanson : DSP de Surge XT et bibliothèques SST. GPL-3.0-or-later. Sources, versions, modifications et licences dans third_party/surge/.
- fmt, Victor Zverovich et contributeurs : formatage utilisé par les métadonnées SST. Licence dans third_party/surge/licenses/fmt.txt.
- JUCE 8.0.6, Raw Material Software / JUCE et contributeurs : interface audio et graphique. Utilisation sous AGPLv3 ; sources officielles à https://github.com/juce-framework/JUCE/tree/51a8a6d7aeae7326956d747737ccf1575e61e209 . Le script Construire_Windows.ps1 télécharge cette révision. Avis et licences propres à JUCE dans cette distribution source.

Les adaptations et réglages de Modular ne sont pas validés ni soutenus par les auteurs de ces projets.

## Simple audition line — Modular 1.11

The standalone 16-step audition line is native Modular code. KINETAKT timing,
MLG generation, their UI and the vendored MLG files have been removed from this
version. Their source remains in the historical 1.9/1.10 release tags.

## RMC7 TONE integration — Modular 1.10

Aniki Shad / ANKS Labs, RMC7 commit 0d897157fe6123ecb15bae1a7b186b71beb07bb8.
https://github.com/olivershadd-star/RMC7 — AGPL-3.0-or-later.
Native TONE DSP, parameter model and six adapted preset recipes. Modifications
and source mapping in third_party/rmc/README.md. Full licence in LICENSE.
This independent engine is not proprietary Roland ZEN-Core.

## Modules natifs légers — Modular 1.11.1

LPG, Texture slew, Saturation à mémoire et Suiveur assignable sont des
implémentations natives de Modular. Les principes étudiés incluent les low-pass
gates de Mutable Instruments, les traitements Slew et PowerSag d'Airwindows
(Chris Johnson), ainsi que les suiveurs d'enveloppe de Bogaudio. Aucun de ces
quatre modules n'est un portage littéral ou une reproduction de leur circuit.
Leur code ne contient pas de source copiée de ces projets.

Références : https://github.com/pichenettes/eurorack ,
https://github.com/airwindows/airwindows et https://github.com/bogaudio/BogaudioModules .
Ces auteurs n'ont pas validé ces adaptations indépendantes.

La banque d'excitations intégrée a été retirée en 1.11.1. Les anciens états
peuvent conserver leur audio incorporé et leurs anciennes sources en compatibilité.

## FX Rack Airwindows — Modular 1.11.2

Chris Johnson / Airwindows, MIT, copyright 2016/2018. Huit traitements repris du
code utilise dans Kick, revision 168d7fa735ee46606e8f3c8e17c563d37eed0098,
experiments/kicklab/source/vendor/AudIO/airwindows. Originaux et licence dans
third_party/airwindows/reference et third_party/airwindows/LICENSE.
Adaptations : classe DSP native double precision sans enveloppe VST/AudIO, graines
aleatoires deterministes, historique a generations pour les grands retards,
parametres lisses, suspension et transitions dans le FX Rack. Pas de copie du
wrapper AudIO ; seuls le DSP et les initialisations MIT sont adaptes.
Generation reproductible : tools/generate_airwindows_adapter.py.
Cette adaptation n'est pas validee par Airwindows.

## Modules de vie Dérive et Bande — Modular 1.12.0

Dérive et Bande magnétique sont des implémentations natives de Modular, écrites
à partir de descriptions publiques, sans code copié. Principes étudiés : la
dérive d'oscillateur de Surge XT (hasard qui revient au centre, voix d'unisson
qui démarrent déjà décalées), la cible aléatoire décrite pour le Behringer
DeepMind, la variation par voix (« slop ») des polyphoniques analogiques, et la
chaîne de CHOW Tape de Jatin Chowdhury (pousser, hystérésis, pertes de tête selon
la vitesse, wow et flutter, souffle, grave réinjecté intact).

Références : https://github.com/surge-synthesizer/surge et
https://github.com/jatinchowdhury18/AnalogTapeModel .
Ces auteurs n'ont pas validé ces adaptations indépendantes.

## Oscillateurs a types — Modular 1.16.0 et 1.16.1

Les types d'oscillateur (src/osc/, src/OscillatorSlot.h) sont des implementations
natives de Modular. Reprises et adaptations :

- Emilie Gillet / Mutable Instruments, Plaits et stmlib, licence MIT
  (third_party/plaits/LICENSE) : fonctions de correction des sauts (polyblep.h,
  ThisBlep / NextBlep et versions integrees), principe de l'oscillateur a forme
  variable (triangle > scie > carre, largeur sur toute la course, sync corrigee),
  oscillateur VOSIM ; 1.16.1 : idee de la table de registres de la machine a cordes et
  du triangle qui module la phase. Reecrits en double precision, sans copie des moteurs.
- Aniki Shad / ANKS Labs, RMC7 (AGPL, deja cite plus haut) : formules des douze
  tables d'onde (third_party/rmc/DSP/Wavetables.cpp), bruit (rose, brun, crepitement,
  metal), rapports FM, excitations ; 1.16.1 : rapports des 8 modeles de Metal et
  formules de leurs resonances, corde pincee (Pluck). Recalcules en double precision.
- Surge XT (GPL 3, deja cite plus haut) : idees de l'oscillateur Alias (repli, masque
  de bits, seuil) et des excitations de l'oscillateur String ; 1.16.1 : idees du
  supersaw et de la corde, reecrites sans copie.

Ces auteurs n'ont pas valide ces adaptations.


## Séquenceur Kinétakt — Modular 1.16.5

Présentation, modèle de patterns, fonctions de conditions et de valeurs : KINETAKT,
ANKS Labs / Aniki Shad, AGPL-3.0-or-later.
Source : https://github.com/olivershadd-star/KINETAKT
Référence : c6cc6903a2018aeece4c55e0fb92da176384021a.
Fichiers conservés/adaptés : third_party/kinetakt/engine.hpp, ui.hpp, ui.cpp,
JucePainter.h et sequence_helpers.cpp. Licence : third_party/kinetakt/UPSTREAM-LICENSE.
sequence_facade.cpp adapte cette interface au transport, aux pistes et aux projets
Modular. KinetaktSequence.h adapte le séquençage à une file d'événements bornée.
Le moteur audio, les samples, les inserts et les effets partagés de Kinétakt ne sont
pas embarqués : Modular produit l'audio avec son moteur et ses lecteurs existants.


## Dynamique du master — Modular 1.16.7

Le limiteur stereo sans latence reprend le principe de KICK Lab (ANKS Labs, AGPL),
reference 88024788d42cdbe05f5eea4543e4578dabfe20b4,
experiments/kicklab/source/src/engine.cpp : gain commun aux canaux, action immediate
sur les cretes d'echantillons et retour progressif. Implementation propre a Modular
dans src/MasterDynamics.h, avec compression douce et lecture des reglages en blocs.
Source : https://github.com/olivershadd-star/KICK

## ZCR — Modular 1.16.8

ANKS Labs / Aniki Shad, RMC7, AGPL-3.0-or-later.
Reference: 3ff4f52e24bba14481e61c678176edb82e0a433c.
https://github.com/olivershadd-star/RMC7
200 dark-bank source recipes adapted from Source/Core/Presets.cpp; original names,
order and source parameters retained. MFX excluded. Existing native ToneEngine
adaptation retained with bounded preset-unison capacity. ZCR is this project's
independent engine name, not a Roland ZEN-Core implementation or Roland sound bank.
