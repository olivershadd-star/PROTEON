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
| Fichier | Role |
|---|---|
| `Catalog` | contrat commun des modules : reglages, unites, provenance (`modular.*`, `rx.*`) |
| `ModularBridge` | seul fichier qui voit MODULAR : modules, oscillateurs, ZCR, wave, noms et valeurs de KINETAKT, master |
| `Sequence` | le sequenceur KINETAKT de PROTEON : trigs, conditions, hasard, roulements, arpege |
| `Variation` | VARIER (B a H depuis un motif) et GENERER |
| `RxBridge` | seul fichier qui voit RANDOMIZER X : tirage, isolement d'une partie, lecture des motifs, voix, structure |
| `Hybrid` | hybridation du tirage, sous-racks, macros reliees |
| `Project` | donnees et sauvegarde (`.proteon`, JSON) |
| `Voice` | la construction en marche et le rendu d'une boucle ou d'une transition |
| `Audio` | horloge, lecture des clips, console, bus, passage sans verrou |
| `Lab` | editions, arbitre, file de rendus, annulation, fichiers |
| `Ui`, `Editor`, `Bottom`, `SeqPage` | interface (plan 1600 x 900) |

## Points etablis
- Une partie RX est isolee avec le seul sequenceur des pistes qui agissent sur elle (kick pour la pompe, liens).
- Les notes viennent toujours de `SequencePlayer` ; le sequenceur RX est remplace par ses entrees MIDI.
- `SequencePlayer` ne depend que de la position : meme jeu en direct et en boucle calculee. Il est compare aux departs
  du lecteur KINETAKT d'origine par `testKinetakt` (`kinetaktReference`).
- Un lock vise un `Target` quelconque de la construction, valeur 0..1. Le moteur pose locks et LFO par-dessus la valeur de
  fond (`ConstructionEngine::overlay`). Une note sans lock rend sa valeur au reglage.
- `clipLength` allonge la boucle calculee (256 doubles-croches au plus) ; les automations gardent `loopLen16`.
- FILL = une deuxieme boucle calculee (`Track::fills`), la lecture passe de l'une a l'autre.
- `Step` a un constructeur ecrit a la main : GCC 13 initialisait mal les grands tableaux de pas.
- La progression harmonique est suivie par `Construction::transpose` et allonge la boucle.
- Un rendu est perime quand sa cle (`Project::assetKey`) change : construction, motif, tempo, frequence, motif du kick lie, motif de la voisine ecoutee par NEI.

## Tests
`proteon_tests 0` (rapide), `proteon_tests 2` (17 styles compares au moteur RX d'origine), `proteon_tests fuzz 300`,
`proteon_tests images DOSSIER`.

## Fabrication Windows locale

Si GitHub Actions est indisponible : voir `outils/windows_local/LISEZMOI.md`.
