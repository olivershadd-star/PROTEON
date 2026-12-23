# PROTEON — consigne pour un nouveau fil Codex

Copier le texte ci-dessous et joindre le ZIP complet ou les documents nommés. Le dossier contient désormais les audits des **deux** projets ; il n'est plus nécessaire de solliciter un autre fil Randomizer X.

---

Nous préparons **PROTEON**, troisième programme privé, laboratoire génératif modulaire. Ce fil sert à reprendre un chantier étudié, sans mélanger les fils des deux programmes d'origine. Lis le dossier joint : `00_CADRAGE_COMMUN.md`, `01_ETUDE_MODULAR_ET_PLAN.md`, `04_ETUDE_RANDOMIZER_X.md`, surtout `05_PLAN_COMPLET_PROTEON.md`, puis les inventaires et la matrice. `02_COMMANDE_POUR_RANDOMIZER_X.md` est une archive déjà satisfaite, pas une tâche à relancer.

**Ne code rien et ne crée aucun dépôt sans mon « vas-y » explicite pour l'implémentation.** La demande précédente de terminer l'étude autorisait l'audit et la documentation seulement. Ne modifie pas Modular ou Randomizer X. Ne sélectionne pas des sons ou presets à ma place.

## Projet et bases vérifiées

- Modular : `olivershadd-star/MODULAR`, 1.16.8, révision `30403857808e9a978c060d974ca2b410a57184c4`.
- RX : `olivershadd-star/RANDOMIZER-X`, version déclarée 0.2.1, révision `c6799d450abbd2eebb32a3429a93b632db3cc255`. Ne pas confondre avec l'autre dépôt RANDOMIZER.
- Modular possède 29 types hors Vide, dix emplacements, WAV, oscillateurs A/B, ZCR avec les 200 presets de sa banque RMC7 sans MFX RMC7, macros/dessin/LFO, séquenceur Kinétakt adapté, mixage et master.
- RX déclare 84 identifiants distincts dans cette révision (39 natifs et 45 via adaptateurs), pas 89 constatés. Certains sont des séquenceurs/contrôles et quatre des compatibilités. Ce n'est pas une décision de retirer des modules.
- RX inclut déjà d'anciens modules Modular. Les noyaux GranularV2 et CreativeDsp comparés sont identiques à format/commentaires près ; plusieurs fichiers de rack/générateurs et les adaptateurs diffèrent.

## Intention acquise

Une interface nouvelle et cohérente ; pas deux plugins complets chargés l'un dans l'autre. Garder les familles de modules identifiables, pouvoir combiner modules Modular et RX, avec petits sous-racks RX de deux ou trois modules ouvrables et éditables. Huit commandes principales physiques ne limitent pas les paramètres avancés.

Reprendre les recettes/fiches, socle, ouverture, surprises, cartes, pondérations et méthodes de recherche RX, conserver le séquençage de Modular et adapter l'arrangement RX. La recherche doit donner rapidement des résultats auditifs dont je puisse modifier et retrouver la construction. Le programme ne choisit pas les « meilleurs » résultats à ma place.

**Une seule voix musicale de synthèse sur tout le programme**, jamais une voix par piste avec plusieurs racks lourds. Les fiches inactives sont des données. Proposition consolidée : construire/rendre successivement les sons et arranger leurs audios ; garder recette, plan résolu, variantes, contexte, médias et versions. Le rendu lourd, le jeu lourd, l'auto-niveau et l'export passent par un arbitre commun. Les partiels, unison, grains, queues, clips et master restent dans le budget.

## Pièges déjà établis à ne pas redécouvrir par une mauvaise implémentation

- L'arrangeur RX pilote des variantes de racks live ; ses blocs ne sont pas déjà des clips WAV. Adapter les données musicales à des assets référencés, pas copier seize Runtime.
- Le runtime RX parcourt tous les modules ; mute/solo de sortie ne suspend pas automatiquement leurs calculs.
- L'auto-niveau et l'export peuvent créer un autre Runtime. Pas de calcul lourd caché en arrière-plan.
- Fondu de deux WAV ≠ trajet de paramètres à travers une non-linéarité. Rendre les transitions exactes et identifier les approximations.
- MOUVEMENT, LIBERTÉ, surprises, liens entre parties et bus doivent faire partie du contexte et de l'invalidation du cache. Ne pas les perdre en figeant un WAV.
- Une graine seule ne suffit pas : conserver versions, cartes, feedback pertinent et résultat résolu. Isoler les magasins globaux RX par projet.
- IDs d'instances, types des ports, conversions et ordre de graphe explicites. Module manquant : erreur visible, pas VCA silencieux. Retour audio : retard et stabilité définis.
- Même nom ne signifie pas doublon : DRIFT RX est une source, Dérive Modular un contrôle ; FXR RX n'est pas le FX Rack Modular.

## Surfaces et décisions restantes

Akai MIDI Mix (24 potards, huit faders + master), APC mini grille 64 touches, LPD8 et **WORLDE EasyControl.9**. Documentation/générations APC mini et LPD8, CC, ports et retours à vérifier. Pas de mapping inventé ; rattrapage des potards et banque visible.

Modular est actuellement à **15 pistes audio + une piste synthé**. Ne pas transformer « seize pistes » en seize pistes audio plus synthé sans me le faire confirmer. À confirmer aussi : cible du pilote, mono/légato et queues, fonctionnement rendu exclusif du jeu lourd, techniques musicales du premier pilote et ergonomie matérielle.

L'étude a compilé le noyau RX sans JUCE et passé ses tests ciblés d'extensions avec 17 styles et 49 fragments. Elle n'a pas compilé le plugin complet ni mesuré les 84 types externes sous Windows. Les 39 tests Windows Modular appartiennent à sa livraison 1.16.8. Aucun pourcentage CPU n'a été inventé.

Commence par une courte synthèse de ce que tu as compris et de la prochaine étape concrète du plan. Si je demande l'implémentation, pars d'une tranche verticale : recherche RX → construction hybride mono → séquence Modular → rendu → arrangement → retour à la fiche, puis élargis. Pas de portage massif des deux catalogues avant validation de cette chaîne.

## Référence visuelle validée depuis cette passation

Lire également `06_MAQUETTE_INTERFACE_VALIDEE.md` : le propriétaire a approuvé la maquette à huit pistes verticales centrales, MIDI Mix puis C9 à gauche, grille puis BeatStep à droite, éditeur en bas. Le fichier original de l’image reste à joindre ; ne pas inventer sa présence dans le ZIP. Cette validation graphique n’autorise pas à coder.
