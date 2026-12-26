# PROTEON 0.3.1 (prototype)

Laboratoire generatif modulaire d'ANKS Labs : les recettes, le tirage et l'arrangement de RANDOMIZER X,
les sources et les modules de MODULAR, le sequenceur de KINETAKT, dans un seul programme.

## [⬇ TÉLÉCHARGER PROTEON 0.3.1 (Windows)](../../releases/download/v0.3.1/PROTEON-Windows-x64-0.3.1.zip)

Prends le zip, extrais-le, lance `PROTEON.exe`.
Le mode d'emploi est dans le zip (`MODE_EMPLOI.txt`).

![La page SEQUENCE](docs/apercu-sequence.png)

## Nouveau dans la 0.3.1
- **Plantage corrigé** : le programme pouvait se fermer d'un coup en déplaçant ou en retirant un module depuis son menu.

## Dans la 0.3.0
- **TABLE DE MIXAGE** en plein écran : longs volumes précis au dixième de dB, chiffre à taper, crête, gain, coupe-bas et trois bandes par piste, retours de réverbe et de delay réglables.
- **Son plus propre** : le niveau automatique tient compte des coups, et un nouveau limiteur baisse en douceur au lieu de raboter.
- **SALETÉ** : à zéro au départ, le tirage n'ajoute aucun module qui salit ; tu montes pour en avoir.

![La table de mixage](docs/apercu-table.png)

## Avant
- **NEI** corrigé (0.2.1) : la condition qui écoute la piste voisine reste juste même quand sa boucle est très longue.
- **VARIER** : fabrique les autres variantes a partir de celle que tu aimes, pour une piste ou tout le morceau.
- **KINETAKT** : locks par pas sur tous les modules, conditions, FILL, probabilites vivantes, LFO de piste, arpegiateur, GENERER, LIVE REC.

## Regle centrale
Une seule construction sonore est calculee a la fois. Les autres pistes jouent leur son deja calcule,
et chaque son garde sa fiche et sa construction, toujours modifiables.

## Documents
- `docs/plan/` : cadrage, etudes et plan d'origine
- `AGENTS.md` : carte du code et regles pour tout assistant
- `SOURCES.md` : provenance et licences
