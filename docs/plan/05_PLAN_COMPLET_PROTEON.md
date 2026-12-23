# PROTEON — plan commun complet

Plan de conception du 23 décembre 2026, fondé sur les deux audits de code. Il ne modifie aucun programme et n'autorise pas son implémentation. Les propositions d'architecture ci-dessous devront devenir le contrat du nouveau chantier après accord du propriétaire.

## 1. Identité et résultat attendu

**PROTEON est un nouveau laboratoire génératif modulaire privé.** Il utilise les méthodes de recherche et d'arrangement de Randomizer X pour construire, écouter et comparer des sons avec les outils de Modular et les compléments utiles de RX. Les deux programmes d'origine restent indépendants. Aucun choix de « meilleurs sons » n'est délégué au logiciel ou à l'agent.

Le cycle de travail central :

1. Choisir une recherche, une recette, un rôle et une source, ou partir d'une construction manuelle.
2. Générer une construction explicite, en conservant socle, ouverture, surprises, cartes et graines.
3. Écouter et retoucher **une seule construction de synthèse musicale monophonique**.
4. Rendre sa séquence, ses modulations et ses variations en audio ; conserver la fiche complète.
5. Organiser ces résultats dans l'arrangeur, les mixer et revenir à leur construction lorsque nécessaire.

Une collection de fiches ne signifie pas une collection de moteurs actifs. L'écoute aléatoire de nombreux résultats reste possible à partir de rendus. La qualité musicale est jugée par le propriétaire.

## 2. Bases techniques établies

| Projet audité | Révision | Matière réutilisable |
|---|---|---|
| Modular 1.16.8 | `30403857808e9a978c060d974ca2b410a57184c4` | Sources WAV, oscillateurs A/B, ZCR et ses 200 presets ; 29 types ; dix emplacements ; macros/dessin/LFO ; séquenceur Kinétakt adapté ; console/master |
| Randomizer X 0.2.1 | `c6799d450abbd2eebb32a3429a93b632db3cc255` | Recettes, cartes/fragments, génération de structures et motifs, variantes A–H, modèles résolus, rôles/liens, arrangement et génération de sections ; 84 types déclarés à cette révision |

Le total 29 + 84 n'est pas le nombre de nouveaux modules à développer. RX inclut des copies anciennes de Modular, des séquenceurs, contrôleurs et conteneurs. Les noyaux GranularV2 et CreativeDsp comparés sont identiques à format/commentaires près ; plusieurs adaptateurs et fichiers de rack diffèrent. Voir la matrice : parenté technique, équivalence fonctionnelle à tester et absence de correspondance y sont séparées.

## 3. Architecture d'ensemble

```mermaid
flowchart TD
    R[Recherche : recettes, cartes, contraintes, feedback] --> P[Plan résolu et versionné]
    H[Construction manuelle et sous-racks] --> P
    P --> V[Validation du graphe et estimation fondée sur mesures]
    V --> G[Construction audio unique : source et DSP]
    S[Séquenceur Modular et horloge commune] --> G
    A[Macros, dessin, LFO, mouvements] --> G
    G --> C[Rendu audio et contexte conservé]
    C --> O[Arrangeur RX adapté aux résultats audio]
    O --> M[Console et master uniques]
    G --> M
    O --> P
    B[Arbitre jeu, rendu, export, analyse] -. autorise .-> G
```

Un hôte audio commun possède le transport, le graphe actif, les lecteurs audio, les modulations et la console. Les moteurs sont des **briques DSP adaptées**, pas deux plugins complets chargés l'un dans l'autre. Le programme peut être autonome en premier lieu ; le format/plugin cible du premier prototype sera confirmé avant développement.

### Contrats à définir

| Objet | Contenu minimal | Pourquoi |
|---|---|---|
| `ModuleDescriptor` | ID stable avec espace de noms, origine/révision, ports audio/pitch/gate/contrôle, paramètres, unités, courbes, capacité source/traitement, latence, queues, coût mesuré par scénario | Éviter les équivalences par nom et les erreurs d'unités |
| `ResolvedPatch` | Instances identifiées, valeurs effectives, câblage, sous-racks, source choisie, macros et variantes | Rejouer ce qui a réellement été construit |
| `ResearchSheet` | Recette, cartes, rôle, socle, ouverture, surprises, contraintes, graines, feedback/version de bibliothèque | Conserver la méthode, pas seulement le résultat |
| `SequenceData` | Notes, vélocités, durées et événements fins issus du séquenceur retenu ; origine générative éventuelle | Un seul lecteur de séquence |
| `RenderContext` | Tempo, mesures, position/durée, résolution des événements aléatoires, automatisations, état initial/préchauffage, liens, taux audio, versions et médias | Rendre correctement les variantes et transitions |
| `AudioAsset` | Fichier, durée, point de capture, fiche/plan/contexte associés, version, statut valide/périmé | Retrouver la construction depuis un clip |
| `Arrangement` | Parties, sections, blocs A–H, transitions, références d'assets et dépendances | Garder les méthodes RX avec lecture audio économique |

Les noms ci-dessus sont des contrats proposés, pas des classes déjà présentes dans le code. Les plages internes restent dans leurs unités natives ; la normalisation 0–1 des contrôleurs passe par des conversions explicites. Une courbe dessinée du bas au haut couvre effectivement la plage assignée, sans compression implicite.

### Graphe et sous-racks

- Conserver les familles **Modular** et **Randomizer X** dans le navigateur, avec origine et version visibles dans les détails. Un noyau partagé peut avoir deux présentations compatibles sans doubler son implémentation.
- Autoriser modules individuels et sous-racks RX de deux ou trois petites briques, ouvrables, réordonnables et éditables. Huit commandes principales pour le matériel ; tous les paramètres restent accessibles en détail.
- Le sous-rack est un graphe décrit et sauvegardé, pas un moteur complet opaque. Déclarer ses entrées/sorties, mappings et états.
- Déduire le mode générateur/traitement de la **connexion et du rôle de source**, jamais d'un seuil de silence audio. Le silence d'une WAV ne doit pas soudain déclencher un oscillateur.
- Compiler l'ordre de traitement ; typage et conversion des signaux ; refus clair des modules manquants. Les retours exigent un retard explicite et une politique de stabilité.
- Le nombre d'emplacements de PROTEON n'est pas déduit de l'ancienne interface huit/dix slots. Il dépendra du prototype et du budget, sans charger du DSP pour les fiches inactives.

## 4. Monophonie globale et rendu

### Règle centrale

Une seule voix musicale de création sur tout le projet. Un note-on applique la politique mono choisie ; il ne crée ni une autre voix lourde ni un rack par piste. La lecture de plusieurs clips audio demeure possible et mesurée séparément. Les partiels, grains, unison et résonateurs internes comptent dans le budget de la construction active.

Le comportement musical mono reste à confirmer : priorité de note, retrigger/légato, durée des releases, vol de note. Modular réinitialise actuellement sa voix/rack lors du remplacement avec un court fondu de contribution ; cela ne garantit pas la conservation intégrale des queues de tous les effets. Le nouveau plan doit distinguer état par note, effets persistants et queues rendues.

### Arbitre de ressources

États proposés :

| État | Autorisé | Charge contrôlée |
|---|---|---|
| Écoute/édition | Un graphe de création + clips d'accompagnement | Aucun second graphe lourd d'analyse ou de rendu |
| Rendu | Une construction calculée ; monitoring et lecture des clips selon budget | Prévisualisation de cette même construction suspendue ou assurée par le rendu, pas doublée |
| Arrangement audio | Clips prêts, mixage/master et opérations légères mesurées | Fiches non calculées ; modification d'une fiche déclenche une demande de nouveau rendu |
| Analyse/export | Travaux ordonnés et bornés | Pas de Runtime complet caché pour chaque auto-niveau/export |

Le choix sûr initial proposé est **l'exclusion du jeu DSP lourd et du rendu DSP lourd**, avec queue d'attente et action visible. Une concurrence future ne sera ajoutée qu'après mesure. Compter aussi mémoire, nombre de buffers, préparation des nouveaux graphes, lecture disque et time-stretch éventuel.

Précalculer/préparer hors callback ; l'échange audio ne doit ni allouer, ni attendre un verrou, ni charger un fichier. Le retrait des objets et le nettoyage du cache s'effectuent hors callback. Les commandes UI/MIDI doivent arriver par files adaptées, avec horodatage et lissage des valeurs continues.

### Budget sans pourcentages fictifs

Mesurer chaque module puis les constructions représentatives sur la machine faible et celle du studio : taux d'échantillonnage et buffer fixés, temps moyen et percentiles élevés du callback, maximum, dépassements, mémoire, préparation, latence et queues. Inclure extrêmes de réglages et automation, pas seulement une valeur centrale.

Un module peut être léger seul et coûteux dans un contexte précis ; la somme de pourcentages isolés ne garantit pas une chaîne. Les coûts affichés seront relatifs à un profil machine/audio documenté. Avant ces mesures, afficher « non mesuré », pas « 8 % » ou « 25 % ».

## 5. Recettes et bibliothèques : préserver la richesse

Extraire la recherche RX du code qui construit directement ses modules. Préserver socle/variantes/ouverture/surprises, cartes son/jeu/rythme, familles, pondérations, verrouillages et notes fixes. Les techniques de génération restent reconnaissables et les tirages résolus sont inspectables.

Le compilateur de fiche traduit ensuite les intentions vers les capacités réelles : module précis, ports, paramètres et limites. Si une capacité manque, l'indiquer ; une substitution proposée doit être expliquée et conservée dans la fiche. Ne pas injecter silencieusement quatre traitements puissants dans chacune des seize parties.

Ne pas porter les 113 déclarations aveuglément. L'inventaire et la matrice guident trois groupes : noyaux communs/versionnés ; variantes conservées pour leur comportement propre ; compléments spécifiques. La réduction des doublons d'implémentation ne supprime pas automatiquement les variantes sonores ou leurs recettes.

La bibliothèque conserve les sources Modular — WAV, double oscillateur, ZCR complet — et peut proposer les sources RX comme alternatives lorsqu'elles sont adaptées et mesurées. Aucun preset n'est choisi ou retiré au goût de l'agent. Les premiers cas de test servent à vérifier les contrats techniques ; le propriétaire choisira les familles et recettes musicales du pilote.

## 6. Séquenceur, arrangement et transitions

### Une horloge, un séquenceur de référence

Conserver le système de séquençage de Modular. Les générateurs de patterns RX produisent des données pour ce lecteur. Ne pas faire tourner ses modules de séquençage en concurrence avec Kinétakt pour jouer la même partie. Définir les conversions de durée, probabilités, micro-timing et événements ; signaler toute fonction sans équivalent plutôt que la perdre.

Le transport possède tempo, mesures, départ/arrêt, position et boucle. Une page détaillée peut compléter une réglette de résumé. Les contrôleurs et l'arrangeur se branchent sur ce même transport.

### L'arrangeur RX devient l'organisateur des constructions

Garder parties, sections, blocs, variantes A–H, transitions et contrôle de mouvement. Chaque bloc référence une construction et un rendu dans un contexte, pas un nouveau moteur live. Double-clic/édition depuis un bloc retrouve la fiche et ses outils.

| Fonction RX | Adaptation proposée | Condition de fidélité |
|---|---|---|
| Variante A–H | Asset rendu pour la variante et son motif | Conserver valeurs/données effectivement résolues |
| Transition de paramètres | Segment spécifique rendu entre états | Un fondu entre deux clips est une approximation à identifier comme telle |
| MOUVEMENT | Automation de profondeur incluse au contexte | Modification invalide les segments concernés |
| LIBERTÉ et surprises | Événements générés pour un intervalle déterminé | Sauver graines, tirages et contexte ; nouveau tirage explicite |
| Liens duck/gate/réponse | Références aux enveloppes et événements d'autres parties | Ordonner les passes ; diagnostiquer les cycles |
| Bus et master | Domaine unique de traitement partagé | Ne pas graver un retour puis l'appliquer à nouveau |

Pour le prototype : pré-rendre une durée bornée de variations et les transitions demandées. Ce choix proposé permet de tester fidèlement la méthode sans promettre une liberté infinie précalculée. La génération de variantes supplémentaires reste une action visible et reproductible.

### Pistes

Base existante Modular : **15 pistes audio + une piste de synthèse**. La demande « seize pistes » ne décide pas à elle seule si PROTEON doit avoir seize tranches au total ou seize pistes audio plus la création. Garder cette question ouverte ; ne pas créer dix-sept tranches silencieusement. La fiche de mixage peut rester indépendante du nombre final de lignes.

## 7. Console, médias et niveaux

Une console et un master uniques. Lecteurs audio, graphe live et retours rejoignent des points de mixage explicites ; compression/limiteur ne sont pas dupliqués entre deux moteurs. Gain, pan, mute/solo et transitions sont lissés.

Définir les captures : sortie de construction post-modulations, avant master ; insert de piste et bus selon contexte documenté. Conserver assez de réserve de niveau. Les comparaisons A/B peuvent utiliser une compensation d'écoute non destructive, annoncée et désactivable ; pas une normalisation artistique cachée.

Les assets rendent explicites tempo, longueur musicale, début/fin et queue. Le moteur de boucle ne suppose pas qu'un fichier a le bon BPM. La synchro des clips et le stretching éventuel seront repris et mesurés dans le même transport. En cas de média absent, fournir un diagnostic et une relocalisation ; pas de silence présenté comme un résultat valide.

## 8. Interface et surfaces de contrôle

Une interface nouvelle structurée autour des tâches : **Recherche → Source/Construction → Séquence → Arrangement → Mixage**. La fiche et le résultat restent liés entre pages ; les détails avancés sont ouvrables sans limiter les modules à huit paramètres.

Les 24 potards du MIDI Mix suggèrent trois rangées de huit commandes principales, chacune liée à un module ou sous-rack sélectionné. Cela ne fixe pas trois moteurs DSP simultanés. La banque affichée, les cibles et les valeurs doivent être lisibles ; l'affichage suit la surface et réciproquement.

| Matériel prévu | Rôle proposé | Vérification encore nécessaire |
|---|---|---|
| Akai MIDI Mix | Trois rangées × huit commandes ; huit faders de pistes et master | Messages, banques, boutons et retours réellement disponibles |
| APC mini, grille 64 touches | Séquence/arrangement ; faders complémentaires si disponibles | Génération exacte, protocole, couleurs et commandes |
| Akai LPD8 | Pads de notes et huit paramètres supplémentaires | Génération et mode de messages |
| WORLDE EasyControl.9 | Navigation, montage, transport/édition selon capacités | Documentation exacte et essai matériel |

Ces rôles sont des propositions fonctionnelles ; aucun numéro CC n'est validé. Prévoir un routeur par port physique en standalone, canal, message et contexte. Les événements d'un hôte VST ne portent pas toujours l'identité de la surface : exposer cette limite et prévoir des profils par canaux/CC distincts. Rattrapage des potards absolus, priorité d'écriture sur automation, verrouillage des cibles et reconnexion font partie du comportement, pas seulement du dessin d'écran.

Dessiner d'abord le workflow et les états, puis la grille géométrique : marges, tailles cohérentes, fenêtres redimensionnables, aucun chevauchement ni contrôle coupé. Les formats d'écran de test et le prototype MIDI réel devront valider la disposition.

## 9. Sauvegarde et reproductibilité

Sauver ensemble ou par références stables : projet, recette originale, instantané des cartes et du feedback pertinent, construction résolue, séquence, automations, graines, versions des modules, médias et rendus. Ne pas dépendre de l'état global mutable de l'autre programme ou d'un preset disparu.

Une réorganisation des modules utilise des IDs d'instances ; elle ne déplace pas accidentellement les cibles des macros. Changer source, modèle DSP, tempo, motif, durée, modulation ou dépendance marque les assets concernés périmés. Conserver l'ancien rendu jusqu'au remplacement réussi ; annulation/rétablissement et historique ne doivent pas effacer l'écoute de référence.

Les tests doivent vérifier la répétabilité des événements et paramètres ; l'identité bit à bit de l'audio entre plateformes n'est pas promise sans qualification des bibliothèques et calculs flottants. Le format PROTEON est versionné. Importer toutes les anciennes sessions RX/Modular n'est pas une exigence acquise : prévoir des adaptateurs explicitement limités si demandé.

## 10. Chantier par étapes et critères d'acceptation

| Étape | Travail à réaliser après autorisation de coder | Validation nécessaire |
|---|---|---|
| 0 — Contrat | Confirmer cible/format, pistes, mono/queues, périmètre pilote et profils matériels | Exigences écrites ; deux révisions et provenance fixées |
| 1 — Socle | Nouvel hôte commun, transport, console, source et une voix | Nombreux note-on sans duplication de graphe ; callback sans attente/allocation de préparation |
| 2 — Catalogue | Descripteurs, graphes typés, IDs, paramètres et noyaux communs | Réorganisation sans casser câbles/macros ; inconnus et cycles diagnostiqués |
| 3 — Tranche verticale | Une technique RX → construction hybride → séquence Modular → rendu → bloc d'arrangement → retour à la fiche | Résultat et provenance retrouvés, sauvegarde/rechargement, aucun deuxième rack lourd |
| 4 — Sous-racks | Deux/trois briques RX ouvrables, macros principales, détails et variantes | Rendu équivalent à la construction développée, choix des mappings visible |
| 5 — Recherche | Socle/ouverture/surprises, cartes/poids/feedback isolés par projet | Même contexte et graine reproduisent le plan ; aucun feedback global caché |
| 6 — Arrangement | A–H, sections, mouvements, transitions et liens adaptés | Comparaison au rendu direct de référence ; caches invalidés correctement |
| 7 — Surfaces/UI | Pages, affectations, rattrapage, profils et grille | Quatre ports sans collision ; reconnexion ; écrans de test sans rognage |
| 8 — Mesures | Profils par module puis chaînes et rendu/export | Temps moyen/pics, mémoire, latence, silence, automation et valeurs extrêmes documentés |
| 9 — Pilote privé | Packaging et mode d'emploi, exemples reproductibles choisis avec le propriétaire | Portable autonome sur machine cible ; médias retrouvés ; originaux inchangés |

La tranche verticale précède l'extension du catalogue : elle doit démontrer la collaboration réelle des deux architectures. Ce n'est pas une sélection artistique du catalogue final. Chaque étape reçoit des vérifications ciblées ; aucune date de livraison ni performance chiffrée n'est garantie avant le prototype.

### Cas de validation à prévoir

- Recette native RX et construction Modular de référence, puis combinaison ; comparaison des événements, niveaux et états, pas seulement « ça produit du son ».
- Remplacement de note, release, queue de delay/freeze ; cycles refusés ou retardés explicitement.
- Automation dessinée 0–100 %, LFO/enregistrement, macro réaffectée et changement d'ordre.
- Deux variantes à travers non-linéarité : transition rendue contre lecture directe ; fondu approché identifié.
- Dépendance interparties et bus : pas de double effet ; invalidation lors du changement de la source dépendante.
- Rendu/auto-niveau/export demandés pendant le jeu : arbitre actif, arrêt/annulation propre, RAM bornée.
- Arrangement de nombreux clips avec une seule construction en édition ; fiches non sélectionnées sans DSP actif.
- Session relancée, bibliothèque modifiée, média manquant et module indisponible : diagnostic et restauration des données.

## 11. Décisions restant au propriétaire

Le nom, le nouveau programme privé, les familles conservées et la monophonie globale sont acquis. Restent à confirmer avant l'implémentation :

1. Plateforme et formats du premier pilote ; nombre exact de pistes audio.
2. Politique de note mono/légato et queues persistantes ; accepter le rendu exclusif du jeu lourd comme base initiale.
3. Techniques/familles musicales du pilote et éventuels sous-racks de départ, à choisir à l'écoute par le propriétaire.
4. Générations APC mini/LPD8 et essais de mapping réel ; ergonomie retenue après prototype.

Ces points n'empêchent pas d'avoir un plan complet : les contrats, dépendances et validations sont définis. Ils ne doivent pas être transformés en choix artistiques ou fonctionnels silencieux lors du codage.

## 12. Passation

L'audit des deux dépôts est fourni. Aucun autre fil n'est nécessaire pour compléter l'étude RX. `03_DEMARRAGE_DU_NOUVEAU_FIL.md` contient une consigne autonome pour reprendre dans un fil neuf. Le fichier `02` conserve l'ancienne demande d'audit uniquement pour un éventuel second avis. Le prochain changement de périmètre est l'autorisation explicite du propriétaire de commencer l'implémentation de PROTEON.

## 13. Référence visuelle approuvée

La première maquette présentée dans le fil a été validée par le propriétaire. Voir `06_MAQUETTE_INTERFACE_VALIDEE.md` pour sa disposition : MIDI Mix/C9 à gauche, huit pistes verticales au centre, grille/BeatStep à droite et éditeur en bas. Cette référence précise la direction de l’interface ; les mappings restent à vérifier et le fichier image lui-même attend sa mise à disposition pour être joint.
