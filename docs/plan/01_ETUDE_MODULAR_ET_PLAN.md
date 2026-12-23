# PROTEON — étude Modular et plan du laboratoire hybride

Étude de code, sans modification des sources, sans nouveau benchmark ni test d'écoute.
Base examinée : **MODULAR 1.16.8**, révision
`30403857808e9a978c060d974ca2b410a57184c4`.

[Dépôt à cette révision](https://github.com/olivershadd-star/MODULAR/tree/30403857808e9a978c060d974ca2b410a57184c4)
— [version publiée](https://github.com/olivershadd-star/MODULAR/releases/tag/v1.16.8).
Les 39 tests Windows avaient réussi lors de cette livraison ; ils n'ont pas été relancés
pour cette étude documentaire. L’audit de Randomizer X a depuis été réalisé : voir `04_ETUDE_RANDOMIZER_X.md`.
Le plan commun consolidé `05_PLAN_COMPLET_PROTEON.md` précise et complète les propositions de ce rapport.

## 1. Ce qui existe réellement

| Élément | Constat vérifié | Conséquence pour le nouveau programme |
|---|---|---|
| Technologie | C++20, JUCE 8.0.6 ; VST3 et standalone Windows | Le DSP est réutilisable sans reprendre les anciennes pages d'interface |
| Sources | WAV, oscillateurs A/B, ZCR | Garder les sources alternatives et leurs réglages propres |
| ZCR | 200 recettes RMC7, quatre partiels possibles, sans MFX RMC7 | Préserver la banque ; inclure partiels et unison dans le coût |
| Rack | Dix emplacements ; 29 types hors Vide | Le nombre de types n'est ni le nombre d'emplacements ni le nombre de moteurs |
| Nature des types | Traitements, générateurs, contrôles et conteneur FX Rack | Classer les types avant toute comparaison avec les 89 annoncés côté Randomizer X |
| Traitement | Le rack appartient actuellement à chaque voix | La monophonie réduit la duplication ; les effets partagés demandent une conception explicite |
| Séquençage | Adaptation Kinétakt ; 15 pistes audio et piste 16 synthé | Réutiliser l'outil de séquençage et son modèle, pas le moteur audio de Kinétakt |
| Modulation | Huit macros, dessin, enregistrement de mouvements, LFO | Les capacités peuvent survivre dans une nouvelle interface et un nouveau routage |
| Mixage | Audio + synthé, gains/pans lissés, mute/solo, mesures | Bonne base de sortie commune ; pas de deuxième console audio concurrente |
| Master | Compression et limiteur stéréo, sans latence ajoutée | Traiter le mix une fois ; conserver une réserve de niveau |
| Bounce | Synthé après rack/macros, avant console et master ; sans accompagnement | Point d'appui pour fabriquer les éléments audio de l'arrangement |
| Presets | État du projet et presets d'instrument ; banque Atelier statique | Ce n'est pas encore un système général de fiches Randomizer X exécutables |

### Carte des fichiers à réutiliser ou découpler

- `src/Engine.h` : voix, sélection de source, rack et allocation des notes.
- `src/VoiceSource.h`, `plugin/ToneSource.h`, `third_party/rmc/` : interface de source et ZCR.
- `src/OscillatorSlot.h`, `src/osc/` : oscillateurs A/B.
- `src/RackTypes.h`, `RackSchema.h`, `LightSchema.h`, `LifeSchema.h` : types et paramètres.
- `src/RackDsp.h`, `GranularV2.h`, `CreativeDsp.h`, `LightDsp.h` : traitements.
- `src/FxSchema.h`, `FxRackDsp.h` : conteneur de deux effets, précédent utile pour les sous-racks.
- `src/PerformanceCore.h`, `DrawingCurve.h`, `plugin/PerformanceIO.h` : macros et automations.
- `src/KinetaktSequence.h`, `KinetaktCodec.h`, `plugin/KinetaktIO.h`, `KinetaktPanel.h` : séquençage.
- `src/LoopSync.h`, `plugin/MixerIO.h`, `src/MasterDynamics.h` : lecture, mixage et master.
- `src/BounceCapture.h`, `plugin/BounceIO.h` : capture et publication des rendus.
- `src/FactoryBank.h`, `plugin/FactoryIO.h` : recettes Atelier résolues en états de paramètres.
- `plugin/PluginProcessor.cpp` : intégration hôte, routage et état ; trop couplé pour être simplement
  copié comme moteur universel dans le nouveau programme.

## 2. Inventaire de départ côté Modular

Le fichier `INVENTAIRE_MODULAR.csv` contient les 29 types, leur index actuel, leur rôle,
les fichiers concernés et les schémas où relever leurs paramètres. Les coûts y restent
explicitement « non mesuré dans cet audit ». Ce premier inventaire n’est pas encore
un relevé exhaustif de toutes les plages de paramètres et de tous les modes.


Les 29 types se nomment : Double corps, Filtre/EQ, Saturation, Granulaire, Delay, Chorus,
Décalage de fréquence, Freeze spectral, Semi-modulaire, Ring mod, Bitcrusher, Phaser,
Comb, FM, Wavetable, Surge Waveshaper, Surge Treemonster, Surge Rotary, Surge Combulator,
LPG, Texture slew, Saturation à mémoire, Suiveur assignable, FX Rack, Dérive, Bande,
Kick, Contrôle 1 et Contrôle 2. « Vide » n'est pas compté.

Cette liste contient des utilitaires et un conteneur ; elle ne doit pas être additionnée
sans examen aux 89 modules annoncés de Randomizer X. Le FX Rack possède lui-même deux
emplacements et plusieurs effets internes. Sources A/B et ZCR ne sont pas des slots de rack.

Pour chaque candidat, l'audit commun devra relever : identifiant, provenance, rôle
générateur/traitement/contrôle/conteneur, paramètres et unités, courbes utiles, mémoire,
état conservé, latence, dépendances au tempo et au gate, hasard, coût et comportement
sur silence. Un rapprochement par nom n'établit pas l'équivalence sonore.

## 3. Points d'architecture à résoudre

### Une voix globale n'est pas une seule opération DSP

`Engine::voiceLimit()` permet déjà une limite à 1. Mais les structures de stockage restent
dimensionnées pour seize voix. Limiter les notes actives ne supprime pas automatiquement
la mémoire des autres voix ni les oscillateurs internes d'un preset.

Un preset ZCR peut demander de l'unison, un oscillateur Super peut en contenir plusieurs,
et un granulaire plusieurs grains. La complexité intrinsèque doit rester visible sans
réduire arbitrairement la richesse des sons. Le générateur devra vérifier un coût global
et ne pas multiplier les constructions simultanées.

Le rack est dans `Voice::rackModules`. Lors d'un remplacement de note, le moteur réutilise
la voix et prépare ses modules ; un fondu de contribution d'environ 3 ms atténue la rupture.
Ce n'est pas une garantie de conservation intégrale des queues de tous les effets en mono.
Il faut distinguer effets liés à la note et effets partagés continus, puis tester le
comportement souhaité. Ne pas promettre que le simple réglage « polyphonie 1 » règle tout.

### Séquenceur et arrangeur : une horloge et des responsabilités distinctes

Kinétakt fournit déjà les patterns, événements, micro-timing et commandes dans Modular.
Il possède aussi un mode Song. Randomizer X doit apporter l'arrangement souhaité : il
faudra décider comment cet arrangeur commande les patterns et les audios, sans faire
avancer deux timelines concurrentes. L'horloge commune doit être l'autorité de lecture.

Les accords ou notes simultanées que le séquenceur sait produire doivent avoir un
comportement mono défini. Priorité des notes et légato sont des décisions visibles,
pas une modification musicale implicite par le compilateur de fiches.

Le modèle actuel possède 15 pistes audio + 1 synthé. « 16 audio + synthé » serait un
autre dimensionnement. Les buffers historiques de boucle 16 ne constituent pas une
seizième piste audio active à réactiver sans étude.

### Latence

Le mode DSP récent déclare notamment 63 échantillons pour le décalage de fréquence
et 1024 pour le freeze spectral dans `nativeLatency()`. Les versions/modes comptent.
Le nouveau plan doit propager les latences, vérifier le bypass et aligner les mélanges
sec/traité ; la monophonie ne résout pas ces questions.

### Les petits racks : précédent existant, interface encore à créer

Le FX Rack prouve qu'un conteneur de deux traitements est possible. Il n'est pas un
hébergeur générique de modules Randomizer X. Il faut un contrat d'adaptation et un plan
d'exécution : état, préparation, rendu, reset, bypass, tempo, latence et automatisation.
Les contrôles/modulateurs ne sont pas de simples effets audio et doivent être représentés
comme tels. La présence d'une entrée dépend du graphe, pas du fait que son niveau soit
momentanément zéro.

### MIDI : ne pas recopier uniquement le MIDI learn actuel

Les macros actuelles apprennent CC et canal. Le `MidiBuffer` du plug-in ne conserve pas
l'identité physique du contrôleur. Cela ne suffit pas à garantir l'indépendance de quatre
surfaces qui enverraient le même couple canal/CC.

Dans le standalone, un routeur pourra conserver le port d'origine. En VST3, il faudra
tenir compte des informations réellement transmises par l'hôte et prévoir des canaux/CC
distincts ou un autre routage explicite. Une affectation ne doit pas déclencher deux
fonctions par collision. Prévoir rattrapage des valeurs absolues, hotplug et retour des
états là où le matériel le permet. Aucune documentation des quatre contrôleurs n'a été
auditée ici : ne pas présenter cette répartition comme une implémentation MIDI acquise.

### Temps réel et génération

Le séquenceur utilise déjà des files bornées et un échange de snapshots. En revanche,
le processeur, les sauvegardes, l'interface et certaines macros restent couplés ; les
macros utilisent notamment un essai de verrou et réappliquent leur cache s'il échoue.
Le nouveau moteur ne doit pas recevoir le générateur, le parsing des fiches ou les accès
fichiers dans son callback. Préparer les plans et ressources hors du rendu audio et les
publier de façon bornée. Une extraction du DSP n'est pas la copie de tout PluginProcessor.

## 4. Architecture proposée pour confronter l'audit Randomizer X

1. **Modèle de recherche** : techniques et contraintes de Randomizer X, non encore résolues.
2. **Fiche technique versionnée** : intention, choix autorisés, paramètres et provenance.
3. **Résolution/validation** : vérifier les capacités, les liaisons et le coût ; signaler
   les incompatibilités plutôt que remplacer silencieusement une technique.
4. **Snapshot sonore exécutable** : source choisie, instances et ordre exacts, sous-racks,
   réglages, automations et graines ; indépendant de la disposition à l'écran.
5. **Moteur de laboratoire** : une construction active en mono ; choix de source exclusif.
6. **Rendus audio et catalogue** : données et audio liés, classement utilisateur et écoute
   aléatoire reproductible ; jamais mille moteurs actifs pour mille propositions.
7. **Séquenceur et arrangeur** : patterns d'une part, montage des patterns/rendus d'autre part.
8. **Mixage/master et routeur de contrôleurs** : partagés par les différents espaces de travail.

Les modules gardent des identifiants avec provenance, par exemple `modular.*` et `rx.*`.
Les noms précis et le format ne sont pas arrêtés. Un sous-rack possède sa propre identité
et expose certaines commandes sans faire disparaître les paramètres de ses enfants.

## 5. Données minimales d'une fiche applicable

Version du schéma et de la recette ; provenance ; version des moteurs/modules ; source
et média identifié ; modules et sous-racks avec instances stables ; ordre/routage ; valeurs
résolues dans leurs unités ; plages et liens de variation ; verrouillages utilisateur ;
tempo/position/durée ; séquence associée ; automations ; graines de génération et de DSP ;
budget estimé et mesures ; références des rendus et décisions utilisateur.

La graine seule ne suffit pas à reproduire un son après changement de moteur. Conserver
aussi le snapshot résolu et les médias. La tolérance de reproductibilité audio doit être
définie et mesurée ; ne pas promettre une identité binaire entre toutes les plateformes.

## 6. Plan par étapes et critères de passage

| Étape | Travail | Résultat vérifiable avant de passer à la suite |
|---|---|---|
| 0 — Deux audits | Ce rapport + rapport Randomizer X | Révisions épinglées, inventaires et inconnues documentés |
| 1 — Confrontation | Matrice des rôles et doublons ; contrats entre briques | Différences réelles expliquées ; décisions du propriétaire séparées des constats |
| 2 — Spécification | Format des fiches, états, temps, mono, rendus et écrans | Exemples de fiches et parcours contrôleurs sur papier ; pas encore un portage massif |
| 3 — Banc minimal | Une source, une construction Modular et un adaptateur Randomizer X représentatif | Rendu audible, mono global, coût mesuré, aucune régression de la brique reprise |
| 4 — Sous-rack | Deux puis trois petits traitements ; ouverture et réordonnancement | Résultat identique au câblage explicite ; cibles d'automation conservées |
| 5 — Boucle de recherche | Fiche → rendu → écoute → retour à la construction | Un son retrouvé et régénéré ; source et données associées intactes |
| 6 — Temps musical | Séquençage Modular + arrangement Randomizer X | Une seule horloge, transport et boucles cohérents, aucun moteur lourd cloné par piste |
| 7 — Surfaces | MIDI Mix/APC mini, puis LPD8/EasyControl.9 | Mapping réel testé, modes visibles, pas de collisions ni sauts de valeurs |
| 8 — Bibliothèque | Extension guidée par la matrice et les essais | Choix du propriétaire ; coût et utilité documentés pour chaque ajout |
| 9 — Pilote privé | Paquet autonome et sessions de test | Rechargement, sécurité audio, stabilité et méthode de retour des découvertes vers les deux projets |

L'étape 3 exige un choix de cas techniques, pas une sélection artistique de banque.
Les modules retenus pour ce banc doivent être annoncés et justifiés par ce qu'ils testent.

## 7. Mesures et essais à prévoir

- CPU en durée par bloc : moyenne, P95/P99, maximum et dépassements, avec machine,
  fréquence d'échantillonnage et taille de buffer enregistrées ; pas de pourcentages inventés.
- Budget de toute l'application : source, rack, sous-racks, modulation, lecteurs audio,
  time-stretch, master, changements d'état et concurrence du rendu.
- Une seule construction lourde : vérifier jeu direct, génération en série, comparaison
  de résultats, lecture d'arrangement et éventuel travail de fond.
- Répétitions de notes, notes simultanées du séquenceur, changement rapide de preset,
  grand feedback, silence prolongé, queues d'effets et réordonnancement des traitements.
- Audio fini, contrôle des crêtes, absence de craquements liés aux changements d'état.
  Les diagnostics ne doivent pas déclarer un son artistiquement mauvais ni le remplacer.
- Fiche rejouée avec les mêmes médias/versions/graines ; rechargement après fermeture ;
  reprise d'un rendu interrompu ; cache et stockage bornés pour les grandes séries.
- Contrôleurs simultanés : erreurs de canal/CC, changement de page, valeurs absolues,
  déconnexion/reconnexion et retours visuels réellement supportés.
- Machine faible de référence évoquée par le propriétaire : ancien i5, 2 cœurs/4 threads,
  16 Go DDR3. Les paramètres audio et la référence exacte du CPU restent à relever.

## 8. Ce que cette étude ne décide pas

Nom retenu : PROTEON. Pas de suppression de modules, pas de sélection de sons,
pas de mapping CC deviné, pas de réécriture des deux programmes, pas de création de dépôt
et pas d’implémentation. La confrontation avec RX figure maintenant dans les documents `04` et `05`.
Les choix restants sont exposés dans `05`, avant un « vas-y » de codage.
