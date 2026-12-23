# PROTEON — audit de RANDOMIZER-X

Étude de code du 23 décembre 2026. Aucun changement dans les programmes. Base examinée :
[RANDOMIZER-X, révision c6799d450abbd2eebb32a3429a93b632db3cc255](https://github.com/olivershadd-star/RANDOMIZER-X/tree/c6799d450abbd2eebb32a3429a93b632db3cc255), version déclarée 0.2.1.
Comparaison avec MODULAR 1.16.8, révision `30403857808e9a978c060d974ca2b410a57184c4`.
Ce rapport complète `01_ETUDE_MODULAR_ET_PLAN.md`. Le plan commun final est dans `05_PLAN_COMPLET_PROTEON.md`.

## 1. Conclusion d'architecture

La proposition PROTEON est réalisable comme **nouveau programme** : conserver les techniques de génération de RX, le séquençage de Modular et le modèle d'arrangement RX, en construisant une seule architecture d'exécution audio. Elle demande une adaptation réelle ; les générateurs RX connaissent actuellement les noms de modules, les câbles et les paramètres de leur propre moteur.

Le meilleur point de rencontre n'est pas le chargement de deux instruments complets. C'est un **plan sonore résolu**, décrit, sauvegardé, compilé pour une seule construction active, puis rendu en audio. L'arrangement organise ces résultats et leur contexte musical. Les variantes et les transitions restent éditables dans les fiches ; elles ne doivent pas devenir de simples WAV sans provenance.

Deux faits changent le chantier :

- RX contient déjà des adaptations de Modular. Les bibliothèques ne sont donc pas entièrement indépendantes sur le plan du code.
- Son arrangeur commande actuellement des racks calculés en direct. Le recopier tel quel multiplierait la charge, même avec une voix par piste. Il faut reprendre ses données et son fonctionnement musical, puis adapter son exécution aux rendus.

## 2. Inventaire réellement constaté

Le relevé des déclarations donne **84 identifiants de types distincts**, et non les 89 annoncés dans la discussion. Cela décrit cette révision précise ; ce n'est pas une décision de retirer cinq modules. Les modes internes ne sont pas de nouveaux types.

| Ensemble d'enregistrement | Nombre | Source |
|---|---:|---|
| Noyau natif | 39 | `Source/Core/Modules.h` |
| Adaptateurs historiques et autres moteurs | 8 | `Source/Engines/Engines.cpp` |
| Adaptateurs Modular et Fragment | 8 | `Source/Engines/ModularModules.cpp` |
| Plaits | 1 | `Source/Engines/PlaitsModule.cpp` |
| Adaptateurs Surge/SST | 28 | `Source/Engines/SurgeModules.cpp` |
| Total | **84** | Identifiants uniques |

Le comptage repose sur 39 descripteurs du noyau effectivement exécutés dans un extracteur sans JUCE, 19 autres déclarations statiques et 26 appels d'enregistrement génériques SST. Il ne prétend pas avoir exécuté le catalogue du plugin complet avec toutes ses dépendances.

`MS1`, `FXR`, `KIT` et `RESO` sont conservés pour compatibilité historique et ne font pas partie du tirage RANDOM ordinaire. Le catalogue contient aussi huit types de séquençage et six de contrôle/modulation ; 84 ne signifie donc pas 84 effets audio. Plaits expose 24 modes sous un même type ; SHAPER plusieurs courbes ; TONE une ancienne banque de 128 presets. La source ZCR actuelle de Modular en possède 200 : ne pas les confondre.

Fichiers livrés :

- `INVENTAIRE_RANDOMIZER_X.csv` : 84 types, familles, entrées/sorties, origines et références.
- `INVENTAIRE_RANDOMIZER_X.json` : métadonnées détaillées et méthode d'extraction.
- `PARAMETRES_RANDOMIZER_X.csv` : paramètres du noyau évalués ; déclarations externes conservées comme expressions C++ lorsqu'elles ne sont pas évaluées. Pour 26 adaptateurs SST, les métadonnées dynamiques restent à extraire avec les dépendances compilées. Aucune plage n'est inventée.
- `MATRICE_MODULES_PROTEON.csv` : rapprochement des 29 types Modular avec les familles RX.

## 3. Doublons : ce qui est prouvé et ce qui reste à comparer

`External/SOURCES.md` indique notamment une copie Modular `56fced0`, RMC7 `dceb31b`, MS1 `c27fd72` et Fragment `b298003`. Ce sont des versions importées ; suivre le dernier Modular dans un autre dépôt ne met pas automatiquement RX à jour.

Une comparaison lexicale, après retrait des commentaires et du formatage, donne :

| Fichier Modular importé dans RX | Comparaison au Modular étudié | Portée |
|---|---|---|
| `GranularV2.h` | Tokens C++ identiques | Noyau partagé ; pas preuve d'identité des interfaces ni du contexte sonore |
| `CreativeDsp.h` | Tokens C++ identiques | Même constat pour les briques créatives de ce fichier |
| `RackDsp.h` | Différent | Réévaluer intégration, modes, corrections et état |
| `RackTypes.h` | Différent | Ne pas réutiliser les anciens index comme contrat universel |
| `RackGenerators.h` | Différent | Générateurs et réglages à confronter |

L'adaptateur RX GRANULAR expose huit paramètres et fixe notamment `grainMode=2` (Nuage). Un même noyau peut donc présenter des possibilités différentes. FREEZE et SEMI réutilisent des briques communes avec leurs propres adaptateurs. Les filtres, saturations, retards, chorus, peignes ou traitements Surge appartiennent parfois aux mêmes familles mais leur équivalence sonore n'est pas démontrée.

Deux faux amis : DRIFT RX est une source à plusieurs hauteurs, alors que Dérive de Modular module des réglages ; FXR RX désigne un effet historique MS1, pas le conteneur FX Rack de Modular. Aucun de ces rapprochements n'autorise à supprimer un type automatiquement.

## 4. Recettes, fiches et génération

### La recherche existante

`Recipe.h`, `Generator.h` et `Source/Core/Gen/` structurent une véritable méthode : socle, variantes, ouverture contrôlée, surprises, cartes et fragments par rôle, poids de tirage et retour négatif sur les mauvais résultats. Ces éléments sont à préserver, pas à remplacer par une randomisation uniforme des potards.

`GenRecette.h` fournit notamment `drawRecipe`, `keepSocle`, `setOpenness`, `forModel` et `recipeFor`. `GenParties.h` cherche des fragments adaptés aux rôles. Les fonctions de construction savent quels types et paramètres employer et testent `findModule/has` avant certains choix ou replis. Il faut extraire ces constructions derrière un catalogue de capacités ; une fiche abstraite ne peut pas être appliquée à n'importe quel moteur sans traduction.

La graine utilise `std::mt19937` et une conversion aléatoire définie dans le projet. Mais **la graine seule ne suffit pas** : contenu des cartes, catalogue disponible, version du code et feedback modifient le résultat. `fragmentStore()` et `badStore()` sont des conteneurs statiques mutables à l'échelle du processus. PROTEON devra posséder ces états par projet/service et enregistrer leur version ou leur instantané.

### Le résultat concret existe déjà

`RackModel.h::Model` décrit les modules, paramètres, données de patterns, câbles, rôles, liens et plages de randomisation. Il comprend jusqu'à 16 parties, huit variantes A–H par partie, des modulations et profondeurs variables, verrouillages, notes fixes, tempo, tonalité, gamme, mixage et arrangement.

La sérialisation `Model::toJson/fromJson`, format 1, permet de conserver cette construction effectivement produite. La recette probabiliste et le modèle résolu sont deux objets différents et utiles. Dans PROTEON il faut garder les deux, puis ajouter le contexte de rendu et les médias. Les index de tableaux actuels devront être reliés à des identifiants d'instances stables pour éviter de casser les cibles après réorganisation.

## 5. Runtime et charge réelle

`Source/Core/Engine.h::Runtime` construit tous les modules du modèle. Chaque module a ses états et ses allocations de préparation. Le noyau traite par sous-blocs de 32 échantillons ; le processeur du plugin utilise un découpage supplémentaire.

Dans `Runtime::process`, les modules sont parcourus dans l'ordre du vecteur. Mute/solo et gains d'arrangement agissent généralement sur le mixage, **sans suspendre automatiquement tous les calculs des parties silencieuses**. Une piste inaudible peut donc continuer à consommer.

`ProcRack.cpp::canConnect` vérifie les bornes, ports, doublons et l'absence de connexion directe à soi-même. Cette fonction ne démontre ni compatibilité de types de signaux ni absence de cycles indirects. Le runtime observé ne compile pas explicitement un ordre topologique indépendant du rangement des modules ; une connexion en retour peut lire un buffer précédemment disponible. Le nouveau graphe devra déclarer l'ordre et les retards de feedback au lieu d'hériter implicitement de ce comportement.

Autre point : `Runtime::makeModule` remplace un identifiant introuvable par un VCA silencieux. Pour un laboratoire de fiches, il faut un diagnostic explicite de module manquant, jamais une réussite silencieuse avec un autre traitement.

Une seule voix musicale n'implique pas un seul oscillateur : SUPER utilise sept scies, DRIFT plusieurs hauteurs, TONE des partiels et plusieurs entrées pitch, MS1 de l'unison, RESO un ancien moteur Modular, certains modes Plaits des accords. Le budget doit inclure ces multiplicateurs internes. La monophonie demandée concerne le jeu musical ; ces architectures internes doivent être visibles et mesurées.

### Calculs cachés hors du callback principal

| Chemin | Ce qu'il lance | Risque pour PROTEON |
|---|---|---|
| `ProcMixer.cpp::LevelJob` | Nouveau Runtime à 32 kHz, rendu de quatre mesures, auto-niveau activé par défaut dans le modèle | Deuxième rack calculé pendant le jeu |
| `ProcArrange.cpp::SongExportJob` | Nouveau Runtime du modèle complet dans un worker | Export lourd concurrent |
| `ProcExport.cpp::exportLoops` | Runtime complet à 48 kHz, préchauffage puis capture ; buffers des 16 parties, mix et bus | Solo de sortie ne réduit pas nécessairement le graphe ; mémoire et CPU cumulés |
| Reconstruction du Runtime | Ancienne et nouvelle versions peuvent coexister pendant la préparation/échange | Pics mémoire et travail d'initialisation |
| Remplacement à chaud | Vecteurs/buffers et retrait des anciens modules à examiner | Ne pas reprendre une promesse temps réel sans mesure des allocations |

Le futur ordonnanceur doit donc contrôler **jeu, rendu, auto-niveau, export et préparation**, pas seulement le nombre de notes.

## 6. Arrangeur : ce qui peut être repris

`RackModel.h::SongBlock` décrit début, longueur, variante, transition et note. Ce n'est pas un clip WAV avec fichier et position de lecture. `SongGen` construit des sections selon les rôles/styles ; `SongPlan` prépare les tables de variante, gain et transition qui commandent les racks joués en direct. L'interface `EditorArrange.cpp` et `ProcArrange.cpp` apportent le workflow, les sections, la structure par parties et le mouvement global.

À reprendre : ces principes, les données musicales et les commandes d'arrangement. À adapter : la résolution de chaque bloc vers un rendu audio référencé, avec sa fiche et son contexte. À ne pas reprendre tel quel : un Runtime de toutes les parties en permanence.

Difficultés à traiter explicitement :

- Un fondu entre deux WAV ne reproduit pas forcément le trajet de paramètres entre A et B, notamment à travers une distorsion. Une transition exacte exige un segment rendu avec sa durée, ses états et ses automations.
- MOUVEMENT change les profondeurs de modulation ; LIBERTÉ peut faire évoluer motifs et surprises. Un WAV fixe fige ce comportement. Conserver les événements résolus, leur graine et le contexte temporel, puis invalider les rendus lorsqu'ils changent.
- Ducking et autres liens entre parties dépendent du signal d'autres parties. Prévoir des enveloppes de référence/caches et des passes ordonnées ; une dépendance circulaire ne se résout pas par magie en rendus séparés.
- Les retours de bus ne doivent pas être gravés dans chaque piste puis rejoués une deuxième fois. Définir les points de capture et la propriété des effets partagés.

## 7. Séquençage, MIDI et dépendances

Les types CLOCK/TRIGSEQ/STEPSEQ/EUCLID/HARMONY/RANDOM/TURING/ARP peuvent fournir des techniques ou des données de motifs. Le séquenceur de Modular doit rester l'autorité de lecture musicale de PROTEON. Il faudra traduire les patterns, micro-événements et automations ; pas faire tourner deux séquenceurs qui envoient simultanément les mêmes notes.

Le processeur RX reçoit des notes MIDI et peut les diriger vers des parties par canal. Ce n'est pas une implémentation vérifiée des quatre surfaces prévues. Le MIDI learn de Modular ne suffit pas non plus : il faut identifier les ports physiques en standalone, prévoir banques/pages, rattrapage des potards absolus, conflits et reconnexion. Les numéros CC, retours LED et générations APC mini/LPD8 restent à vérifier sur documentation et matériel.

RX utilise C++20 et référence JUCE `8.0.17-security` par défaut, Modular JUCE 8.0.6. Choisir et tester une seule base de framework pour PROTEON. Les copies tierces gardent leurs versions et licences ; `External/SOURCES.md` et les notices sont à conserver. Une nouvelle interface ne change pas la provenance des briques.

## 8. Vérifications réellement effectuées

- Lecture d'une copie de sources épinglée, catalogue statique complet des 84 types, comparaison des fichiers communs cités.
- Compilation GCC du noyau sans JUCE ; exécution d'un extracteur des 39 descripteurs natifs.
- Génération d'un exemple TECHNO_CARREE à graine 1234 : répétition à graine identique et aller-retour JSON vérifiés. **Seulement le catalogue natif de 39 types était enregistré** : cet exemple n'est pas un rendu de référence du plugin complet.
- Compilation de `Tests/CoreTests.cpp` ; passage de `--extensions` avec les 17 JSON de styles et 49 JSON de fragments présents dans la copie. Le test charge ces fichiers selon son propre filtre ; il valide les extensions, les recettes concernées et les kicks droits. Résultat : `EXTENSIONS X VALIDEES`, journal joint.

Non effectués : compilation complète JUCE/Windows de RX, banc audio des 84 types importés, écoute comparative, mesures CPU/mémoire/latence sur les deux ordinateurs. La suite historique complète multi-graines n'a pas été exécutée dans cet audit. Aucun pourcentage CPU estimé n'est présenté comme une mesure.

## 9. Références de code épinglées

Tous les chemins ci-dessus sont relatifs à la révision indiquée. Points d'entrée vérifiables :

- [Recettes et RNG](https://github.com/olivershadd-star/RANDOMIZER-X/blob/c6799d450abbd2eebb32a3429a93b632db3cc255/Source/Core/Recipe.h)
- [Générateur](https://github.com/olivershadd-star/RANDOMIZER-X/blob/c6799d450abbd2eebb32a3429a93b632db3cc255/Source/Core/Generator.h)
- [Modèle, variantes et sauvegarde](https://github.com/olivershadd-star/RANDOMIZER-X/blob/c6799d450abbd2eebb32a3429a93b632db3cc255/Source/Core/RackModel.h)
- [Runtime](https://github.com/olivershadd-star/RANDOMIZER-X/blob/c6799d450abbd2eebb32a3429a93b632db3cc255/Source/Core/Engine.h)
- [Arrangement](https://github.com/olivershadd-star/RANDOMIZER-X/blob/c6799d450abbd2eebb32a3429a93b632db3cc255/Source/Core/Song.h)
- [Adaptateurs Modular](https://github.com/olivershadd-star/RANDOMIZER-X/blob/c6799d450abbd2eebb32a3429a93b632db3cc255/Source/Engines/ModularModules.cpp)
- [Provenance des copies](https://github.com/olivershadd-star/RANDOMIZER-X/blob/c6799d450abbd2eebb32a3429a93b632db3cc255/External/SOURCES.md)
