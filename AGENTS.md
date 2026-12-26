# PROTEON : regles et carte du code

A lire avant toute modification (Claude, Codex...). Le proprietaire n'est pas developpeur ; il juge a l'oreille.

## Regles
1. Pas de code sans son accord. Etudier, decider avec lui, puis coder.
2. Ne jamais modifier `third_party/` : ce sont des copies epinglees de MODULAR 1.16.8 et RANDOMIZER X 0.2.1.
3. **Une seule construction lourde a la fois** : `Lab` arbitre entre le direct et le rendu. Aucun autre calcul cache.
4. Rien d'alloue, de verrouille ou de lu sur disque dans `AudioCore::process` ni `ConstructionEngine::process`.
5. Toute adaptation (motif tronque, source remplacee) s'ecrit dans la fiche (`Sheet::notes`). Jamais de repli silencieux.
6. Versions : 0.x experimental. Troisieme chiffre pour un ajout ou une correction, deuxieme pour un changement du moteur.
   Un nouveau numero dans `CMakeLists.txt` pousse sur `main` publie une version.

## Carte (`src/`)
Chaque dossier ne connait que ceux qui sont au-dessus de lui dans ce tableau.

| Dossier | Fichiers | Role |
|---|---|---|
| `core/` | `Catalog` | contrat commun des modules : reglages, unites, provenance (`modular.*`, `rx.*`) |
| | `Pattern` | un motif : pas, locks, LFO, arpege, conditions, et **le** calcul de duree d'une boucle (`clipLength`) |
| | `Project` | toutes les donnees d'un morceau et la sauvegarde (`.proteon`, JSON) |
| | `Sequence` | le sequenceur KINETAKT de PROTEON : trigs, conditions, hasard, roulements, arpege |
| | `Variation`, `Generate`, `PatternTools` | VARIER (une fonction par recette), GENERER (une par ligne du menu), outils communs |
| | `Hybrid`, `Blocks` | hybridation du tirage et sous-racks ; blocs reglables d'une construction |
| `engines/` | `ModularBridge` | seul fichier qui voit les moteurs de MODULAR |
| | `KinetaktBridge` | noms, valeurs et lecteur d'origine de KINETAKT (pour la comparaison) |
| | `RxBridge` | seul fichier qui voit RANDOMIZER X : tirage, isolement d'une partie, motifs, voix, structure |
| `audio/` | `Voice`, `Render`, `Audio` | construction en marche ; rendu d'une boucle ; horloge, clips, bus |
| | `Console` | table de mixage : filtres d'une tranche, limiteur, niveau de depart (`autoLevel`) |
| `lab/` | `Lab` et un fichier par metier | arbitre, rendus (`LabRender`), tirage (`LabDraw`), motifs (`LabPattern`), reglages (`LabEdit`), session et arrangement (`LabSession`), fichiers (`LabFiles`) |
| `ui/` | un fichier par panneau | `Root` place tout ; `State` est partage ; `Ui` = boutons, potards, couleurs |
| | `SeqPage` | place `VaryPanel`, `StepPanel`, `SidePanel` ; `SeqModel` est ce qu'ils partagent |
| | `Mixer`, `Fader` | la table de mixage en grand ; un volume avec sa mesure et son chiffre |
| `app/` | `Processor` | entree du programme, carte son, MIDI |

Seule entorse : `Blocks` et `Hybrid` appellent les moteurs dans leur `.cpp`, jamais dans leur `.h`.

## Ecriture
- Un fichier par sujet, 600 lignes environ au plus ; une fonction fait une chose. Exceptions connues : `RxBridge.cpp` et
  `ModularBridge.cpp`, longs mais isoles.
- Mise en page : `.clang-format` (120 colonnes). `clang-format -i $(find src tests -name '*.cpp' -o -name '*.h')`.

## Points etablis
- Une partie RX est isolee avec le seul sequenceur des pistes qui agissent sur elle (kick pour la pompe, liens).
- Les notes viennent toujours de `SequencePlayer` ; le sequenceur RX est remplace par ses entrees MIDI.
- `SequencePlayer` ne depend que de la position : meme jeu en direct et en boucle calculee. Il est compare aux departs
  du lecteur KINETAKT d'origine par `testKinetakt` (`kinetaktReference`).
- Un lock vise un `Target` quelconque de la construction, valeur 0..1. Le moteur pose locks et LFO par-dessus la valeur de
  fond (`ConstructionEngine::overlay`). Une note sans lock rend sa valeur au reglage.
- `clipLength` allonge la boucle calculee (256 doubles-croches au plus) ; les automations gardent `loopLen16`.
  C'est le seul calcul de duree. Une voisine ecoutee par NEI voyage avec sa duree exacte (`Neighbour`) : `testNeighbour`.
- FILL = une deuxieme boucle calculee (`Track::fills`), la lecture passe de l'une a l'autre.
- `Step` a un constructeur ecrit a la main : GCC 13 initialisait mal les grands tableaux de pas.
- La progression harmonique est suivie par `Construction::transpose` et allonge la boucle.
- Un rendu est perime quand sa cle (`Project::assetKey`) change : construction, motif, tempo, frequence, motif du kick lie, motif et duree de la voisine ecoutee par NEI.

- Chemin d'une piste : niveau du son (`trimDb`), filtres, volume (`gainDb`), pan, envois. A plat, les filtres ne touchent
  pas un seul echantillon ; sous le plafond, le limiteur non plus (il retarde de 5 ms : `AudioCore::latency`).
- `autoLevel` borne la crete, pas seulement la moyenne : sans cela, les sons courts depassaient 0 dB et le limiteur salissait
  tout (mesure sur 34 morceaux). Modules sales du tirage : aucun par defaut, `HybridOptions::dirt` (potard SALETE) les ajoute.

- Le menu d'un composant recree par `rebuild()` (ex. `BlockBox`) ne capture jamais ce composant : seulement `State` et l'identifiant.
  Sinon le programme se ferme si l'ecran est redessine pendant que le menu est ouvert (`testModuleMenu`).

## Tests
Un fichier par sujet dans `tests/`. `proteon_tests 0` (rapide), `proteon_tests 2` (17 styles compares au moteur RX
d'origine), `proteon_tests fuzz 300`, `proteon_tests images DOSSIER`, `proteon_tests souris` (gestes sur la page SEQUENCE et la table), `proteon_tests table`.

`proteon_tests empreinte DOSSIER` reduit motifs, sons, lecture, ecrans et editions a des nombres : a faire avant et apres un
rangement, puis comparer les deux `empreinte.txt`. Il faut une horloge figee. ELECTRO et ELECTRO_INDUS varient d'un calcul a
l'autre meme sans rien changer (le moteur RX d'origine a une part de hasard).

## Aller vite
Changer le numero de version recompile tout. Donc : tous les controles d'abord, le numero en dernier.

## Fabrication Windows locale

Si GitHub Actions est indisponible : voir `outils/windows_local/LISEZMOI.md`.
