# PROTEON — cadrage du laboratoire génératif modulaire

Document de conception du 23 décembre 2026. **Aucun développement autorisé par ce document.**
Nom retenu par le propriétaire : **PROTEON**, inspiré de Protée et de ses multiples formes.
Le futur programme sera développé et testé dans un dépôt privé, non créé à ce stade.

## Demande du propriétaire

Créer un **troisième programme autonome**, avec une interface nouvelle et cohérente.
Il ne s'agit ni d'ajouter Randomizer X à l'interface actuelle de Modular, ni de modifier
Randomizer X pour lui ajouter quelques fonctions de Modular. Les deux projets existants
doivent continuer à vivre séparément. Le nouveau programme sera d'abord un laboratoire
privé de test, dont les résultats pourront ensuite nourrir les deux projets.

Randomizer X doit apporter sa méthode de recherche, ses recettes/fiches techniques
applicables et son système d'arrangement. Modular doit apporter sa synthèse, ses sources,
ses traitements riches et son système de séquençage.

L'objectif est de produire rapidement des résultats auditifs à partir des techniques
de Randomizer X, puis de découvrir ce que des constructions sonores plus complexes
permettent de réinjecter dans Randomizer X. L'écoute aléatoire des résultats fait partie
du travail souhaité. Le logiciel ne choisit pas les « meilleurs sons » pour le musicien.

## Exigences acquises

- Nouveau programme et nouveau design ; pas de collage des deux anciennes interfaces.
- Bibliothèques de modules distinctes : provenance et fonctionnement restent identifiables.
- Modules Modular individuels, modules Randomizer X individuels, et petits sous-racks
  Randomizer X contenant deux ou trois modules préassemblés, ouvrables et modifiables.
- Inventorier les doublons avant de porter l'ensemble des bibliothèques. Aucun retrait
  ou choix artistique unilatéral. Un nom identique ne suffit pas à établir un doublon.
- Conserver le système de séquençage de Modular et étudier la reprise de l'arrangeur
  de Randomizer X. Leur présentation peut être entièrement repensée.
- **Une seule voix de synthèse musicale active dans tout le programme**, et non une
  voix par piste. La recette ne doit pas créer huit chaînes lourdes simultanées.
- Le nombre de notes n'est pas le budget complet : partiels, unison, grains, retards,
  filtres, modulation, lecture des boucles et master doivent aussi être pris en compte.
- Surfaces : Akai MIDI Mix, APC mini à grille de 64 boutons, Akai LPD8,
  **WORLDE EasyControl.9**. Versions exactes APC mini/LPD8 et messages MIDI à vérifier.
- Pas de sélection de presets à la place du propriétaire. La source ZCR de Modular
  comporte les 200 presets de sa banque RMC7, sans MFX RMC7.

## Organisation d'exécution proposée — consolidée après les deux audits

```mermaid
flowchart LR
    R[Recherche et fiches Randomizer X] --> C[Validation et résolution des fiches]
    C --> P[Plan sonore concret et sauvegardable]
    P --> L[Laboratoire sonore : une voix]
    L --> B[Rendu audio avec fiche conservée]
    B --> A[Arrangement : audio déjà calculé]
    A --> M[Mixage et master]
    L --> M
```

Un résultat comporte sa fiche d'origine, la construction exacte effectivement appliquée,
les versions des moteurs, les graines aléatoires utiles, les médias référencés et son audio.
On doit pouvoir revenir d'une boucle à sa construction, la modifier, puis produire un
nouveau rendu sans perdre l'ancien par accident.

Le travail d'une série de sons est **successif** : préparer une construction, la rendre,
conserver le résultat, puis passer à la suivante. Plusieurs constructions peuvent exister
comme données sans que plusieurs moteurs DSP soient actifs.

Un rendu en arrière-plan consomme aussi du CPU. Il ne faut pas autoriser discrètement
une deuxième chaîne lourde sous prétexte qu'elle est « hors ligne ». L'arbitrage entre
jeu direct, rendu et lecture de l'arrangement doit être explicite. La comparaison A/B
peut utiliser des audios pré-rendus plutôt que deux racks lourds en direct.

## Seize pistes : précision nécessaire

Modular 1.16.8 a actuellement **15 pistes audio et une piste synthé** dans son séquenceur.
Cela constitue une base de seize tranches à étudier. Si le propriétaire veut seize pistes
audio **plus** la piste synthé, il faudra prévoir dix-sept tranches : ne pas masquer cette
différence sous l'expression « mixage 16 pistes ».

La lecture simultanée de plusieurs WAV n'est pas la même chose que la polyphonie du
synthétiseur, mais elle consomme des ressources. Les traitements de piste et le time-stretch
éventuel doivent entrer dans le budget global.

## Interface et surfaces — hypothèse de travail

| Surface | Rôle envisagé, à vérifier avec les appareils |
|---|---|
| MIDI Mix | 24 potards pour le son ; huit faders de pistes et commande master selon mapping |
| APC mini | Grille séquenceur/arrangeur ; huit autres faders de pistes selon génération |
| LPD8 | Huit commandes complémentaires et huit pads pour le jeu des notes |
| EasyControl.9 | Plan de montage, navigation et arrangement ; affectation après lecture de sa documentation |

L'interface doit toujours afficher la fonction des commandes physiques : page, module,
banque et mode de grille. Le changement de page doit prévoir le rattrapage des potards
absolus pour éviter les sauts. Ne pas inventer les CC ni supposer que tous les appareils
acceptent le retour MIDI ou que leurs contrôles ont les mêmes capacités.

## Décisions encore ouvertes

Les contrats de fiches et le modèle d’exécution sont maintenant proposés dans `05_PLAN_COMPLET_PROTEON.md`. Restent à confirmer : nombre de pistes audio ; priorité
des notes en mono et comportement légato ; conservation des queues d'effets ; premier
ensemble de modules à porter après comparaison ; profondeur des sous-racks ; politique
de budget et de rendu ; mapping matériel réel ; plateforme et formats du premier banc.

Ces décisions doivent être exposées au propriétaire dans le nouveau fil, et non prises
silencieusement. Les deux audits ont été confrontés. Voir `04_ETUDE_RANDOMIZER_X.md`, `05_PLAN_COMPLET_PROTEON.md` et la matrice des modules. RX déclare 84 types distincts à la révision auditée, contre 89 annoncés dans la discussion ; aucun retrait de cinq modules n’a été décidé.
