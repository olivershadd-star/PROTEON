# PROTEON 0.4.0 (prototype)

Le rack de MODULAR, avec les recettes et les modules de RANDOMIZER X et le séquenceur de KINETAKT.
Un bouton tire un morceau entier ; chaque piste a son rack complet, comme dans MODULAR.

## [⬇ TÉLÉCHARGER PROTEON 0.4.0 (Windows)](../../releases/download/v0.4.0/PROTEON-Windows-x64-0.4.0.zip)

1. Prends le zip, clic droit, **Extraire tout**.
2. Lance `PROTEON.exe`. Rien à installer.
3. Choisis un style dans le bouton rouge, puis **TIRER**.

Le mode d'emploi est dans le zip (`MODE_EMPLOI.txt`). Les morceaux faits avec une version d'avant s'ouvrent.

![Le rack](docs/apercu-rack.png)

## Nouveau dans la 0.4.0
- **Une nouvelle interface**, sur le plan de MODULAR : pistes à gauche, rack au centre, écrans ambre en haut, 16 pas en bas, macros à droite. Rouge = MODULAR, ambre = RANDOMIZER X.
- **Le rack** : six modules visibles à la fois, tous leurs potards devant toi. On déplace un module en le glissant.
- **Le menu des modules** : 81 choix classés par famille, avec une recherche. « Écouter en place » essaie un module sans fermer le menu.
- **8 macros par piste** : à la main, LFO, dessin à la souris, geste enregistré, ou potard de ton contrôleur MIDI.
- **Vie** : les réglages d'un son flottent un peu, chacun à sa façon.
- **Figer** : un son devient un WAV, rangé dans la bibliothèque ou remis sur une piste avec un rack neuf.
- **Bibliothèque** : tes sons, tes sons figés et tes dossiers de WAV, avec pré-écoute.
- **Mixage** : le spectre de chaque piste, l'égaliseur du master, la colle.

![Les modules](docs/apercu-modules.png)
![Kinetakt](docs/apercu-kinetakt.png)
![Dessin](docs/apercu-dessin.png)
![Morceau](docs/apercu-morceau.png)
![Mixage](docs/apercu-mixage.png)

## Avant
- **0.3.1** : plantage corrigé en déplaçant un module depuis son menu.
- **0.3.0** : table de mixage en grand, son plus propre, potard Saleté (à zéro au départ).
- **0.2.1** : la condition NEI, qui écoute la piste voisine, reste juste avec les longues boucles.
- **0.2.0** : KINETAKT au complet (locks, conditions, FILL, LFO, arpège), VARIER, GÉNÉRER.

## La règle centrale
Une seule construction sonore est calculée à la fois. Les autres pistes jouent leur son déjà calculé,
et chaque son garde sa fiche et son rack, toujours modifiables.

## Documents
- `docs/plan/` : cadrage, études et plan d'origine
- `AGENTS.md` : carte du code et règles pour tout assistant
- `SOURCES.md` : provenance et licences
