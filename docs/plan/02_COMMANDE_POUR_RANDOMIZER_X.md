> **Archive de la demande initiale — audit désormais effectué.**
> Ne pas exécuter ce prompt comme une étape manquante. Les résultats se trouvent dans `04_ETUDE_RANDOMIZER_X.md` et `05_PLAN_COMPLET_PROTEON.md`.
> Ce texte est conservé seulement pour un éventuel second avis demandé par le propriétaire.

# Consigne à copier dans le fil Randomizer X

Copier le texte ci-dessous. Le fichier `00_CADRAGE_COMMUN.md` peut être joint en complément.

---

Je prépare **PROTEON**, un nouveau programme autonome qui sera d'abord un
laboratoire privé. Il réunira les méthodes de Randomizer X et les capacités sonores de
Modular. **Étude et plan uniquement : ne code rien, ne modifie aucun programme et ne
crée aucun dépôt.** Je donnerai un « vas-y » distinct dans un nouveau fil pour le codage.

Ce n'est pas l'ajout d'une page Randomizer dans Modular, ni l'inverse, ni un assemblage
des deux interfaces existantes. Les deux programmes doivent rester indépendants et
pouvoir bénéficier ensuite des découvertes du laboratoire.

Randomizer X doit apporter ses recherches, ses recettes/fiches techniques applicables
et son système d'arrangement. Modular apporte la synthèse, le rack de traitements riches
et le séquençage. L'objectif est fiche → construction sonore → résultat audible rapide,
avec une écoute éventuellement aléatoire des résultats et la possibilité de retrouver
exactement une construction intéressante pour la retravailler. **Ne sélectionne pas les
sons ni les presets à ma place ; aucun classement artistique automatique n'est demandé.**

### Cadre déjà défini

- Nouveau programme et interface repensée pour les surfaces physiques.
- Garder identifiables les modules Randomizer X et Modular ; permettre des modules
  individuels et des sous-racks ouvrables de deux ou trois petits modules Randomizer X.
- J'annonce 89 modules Randomizer X : vérifie ce chiffre dans le code. Nous ne sommes
  pas obligés de tous les porter ; établir les doublons réels avant toute décision.
- Modular 1.16.8, révision `30403857808e9a978c060d974ca2b410a57184c4`, a dix slots et
  29 types hors Vide, dont des contrôles et un conteneur FX Rack. Sources alternatives :
  WAV, deux oscillateurs A/B, ou ZCR avec les 200 presets de sa banque RMC7, sans MFX RMC7.
- Garder le système de séquençage de Modular, actuellement adapté de Kinétakt : quinze
  pistes audio et une piste synthé. Reprendre le système d'arrangement de Randomizer X,
  avec une seule autorité temporelle à définir entre les deux.
- **Monophonie globale : une seule voix de synthèse musicale active dans tout le
  programme**, pas une voix par piste. Une recette ne doit pas instancier huit lignes
  avec trois ou quatre gros modules Modular chacune en direct.
- Hypothèse à étudier : fabrication successive des sons, conservation de leurs fiches,
  puis arrangement de leurs rendus audio. Les constructions conservées comme données
  ne doivent pas devenir autant de moteurs actifs. Un rendu en arrière-plan consomme
  aussi du CPU et ne doit pas constituer une deuxième chaîne lourde cachée.
- L'unison, les partiels, les grains, les effets, les lecteurs audio et le time-stretch
  peuvent coûter cher même en mono : prévoir un budget global mesuré.
- Surfaces : Akai MIDI Mix, APC mini à 64 boutons, Akai LPD8 et WORLDE EasyControl.9.
  Prévoir son, mixage, séquenceur et arrangement ; ne pas inventer les CC ni les capacités
  matérielles. Les générations exactes de certains appareils restent à vérifier.

### Étude demandée sur le code réel de Randomizer X

1. Identifie le dépôt et la révision examinée. Cartographie le moteur audio, la génération,
   les recettes, leurs paramètres, les recherches utilisées, le stockage, l'interface,
   l'arrangement, le MIDI et les tests. Cite fichiers et fonctions.
2. Explique ce qu'est réellement une fiche aujourd'hui : intention, paramètres déjà
   résolus, graphe, texte, données structurées ? Comment est-elle créée, appliquée,
   sauvegardée, rejouée et liée à un résultat audio ? Qu'est-ce qui est figé ?
3. Vérifie l'inventaire des modules. Distingue sources, traitements, modulateurs,
   utilitaires, conteneurs et variantes. Pour chaque famille, indique paramètres,
   unités, entrées/sorties, mono/stéréo, mémoire, état, hasard, latence, tempo,
   comportement sur silence, réinitialisations et contraintes temps réel.
4. Analyse le moteur : nombre réel d'instances, polyphonie, duplication par piste,
   traitements par voix ou sur un bus, rendu temps réel/hors ligne et concurrence.
   Mesures existantes et hypothèses non mesurées doivent rester distinctes.
5. Analyse précisément l'arrangeur : données, clips/patterns, audio ou commandes de
   génération, horloge, automation, montage et export. Comment peut-il piloter des
   rendus fabriqués par Modular sans importer un deuxième séquenceur concurrent ?
6. Détermine comment extraire les méthodes de Randomizer X pour produire des fiches
   indépendantes de son moteur actuel, sans perdre les règles et connaissances utiles.
7. Propose un contrat d'adaptation pour ses petits modules et sous-racks. Repère les
   doublons internes et les candidats à comparer avec Modular, sans les supprimer ni
   prétendre à une équivalence sonore sur la seule base du nom.
8. Recense dépendances, couplages bloquants, règles de versionnement, graines et données
   nécessaires à la reproductibilité, risques CPU et limites du système de contrôle.

### Livrables à transférer dans le nouveau fil

- Un rapport autonome `ETUDE_RANDOMIZER_X.md`, avec constats, propositions et inconnues
  séparés, carte des fichiers et plan d'extraction par étapes.
- Un inventaire `INVENTAIRE_RANDOMIZER_X.csv` : ID, nom, famille, rôle, fichier/fonction,
  paramètres/unités, domaine de traitement, mono/stéréo, état/mémoire, latence, tempo,
  hasard, coût mesuré ou « non mesuré », dépendances et candidats au doublon.
- Deux ou trois exemples de fiches réelles représentatives, anonymisés si nécessaire,
  avec leur chemin d'application dans le code ; pas de nouvelle composition musicale.
- Une proposition d'interface de données entre générateur, fiches, moteur sonore,
  séquenceur, arrangeur et contrôleurs ; aucun choix irréversible imposé.
- Un résumé de passation indiquant ce qui peut être repris, ce qui doit être adapté,
  les tests nécessaires et les décisions qui me reviennent.

L'autre fil réalise l'audit Modular. **Ne prétends pas avoir audité Modular à partir
de ce résumé.** Les deux rapports seront confrontés dans un troisième fil vide avant
de définir et coder le nouveau laboratoire.
