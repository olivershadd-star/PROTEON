# PROTEON : provenance du code

PROTEON reunit des copies epinglees de deux programmes ANKS Labs, sans modifier leurs depots.

| Dossier | Origine | Version |
|---|---|---|
| `third_party/modular` | https://github.com/olivershadd-star/MODULAR | 1.16.8, `30403857808e9a978c060d974ca2b410a57184c4` |
| `third_party/randomizer-x` | https://github.com/olivershadd-star/RANDOMIZER-X | 0.2.1, `c6799d450abbd2eebb32a3429a93b632db3cc255` |

Aucun fichier de ces deux copies n'a ete modifie. RANDOMIZER X embarque d'anciennes copies de MODULAR et RMC7 :
leurs espaces de noms sont renommes a la compilation (voir `CMakeLists.txt`) pour que les deux versions cohabitent.
`src/engines/ModularMapping.inc` reprend la lecture des reglages de `plugin/PluginProcessor.cpp` de MODULAR.

Les regles du sequenceur viennent de KINETAKT 0.10.0 (https://github.com/olivershadd-star/KINETAKT, `c6cc690`, AGPL-3) :
`src/core/Sequence.cpp`, `Variation.cpp` et `Generate.cpp` les reecrivent pour PROTEON. Les noms et valeurs sont lus dans la copie de MODULAR.

Briques tierces et licences : `third_party/modular/THIRD_PARTY_NOTICES.md`,
`third_party/randomizer-x/External/SOURCES.md` (Surge XT en GPL-3, Plaits en MIT, Airwindows en MIT, RMC7 en AGPL-3).
JUCE 8.0.17 est utilise sous AGPL-3.

Polices de l'ecran, prises sur Google Fonts sans changement (`assets/fonts`, licence SIL OFL 1.1, textes a cote) :
Barlow Semi Condensed, Chakra Petch, Share Tech Mono.
