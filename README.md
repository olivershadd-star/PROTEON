# PROTEON 0.2.1 (prototype)

Laboratoire generatif modulaire d'ANKS Labs : les recettes, le tirage et l'arrangement de RANDOMIZER X,
les sources et les modules de MODULAR, le sequenceur de KINETAKT, dans un seul programme.

## [⬇ TÉLÉCHARGER PROTEON 0.2.1 (Windows)](../../releases/download/v0.2.1/PROTEON-Windows-x64-0.2.1.zip)

Prends le zip, extrais-le, lance `PROTEON.exe`.
Le mode d'emploi est dans le zip (`MODE_EMPLOI.txt`).

![La page SEQUENCE](docs/apercu-sequence.png)

## Nouveau dans la 0.2.1
- **NEI** corrigé : la condition qui écoute la piste voisine reste juste même quand la boucle de la voisine est très longue.
- Code rangé en profondeur ; le son et l'écran ne changent pas.

## Dans la 0.2.0
- **VARIER** : fabrique les autres variantes a partir de celle que tu aimes, pour une piste ou tout le morceau.
- **KINETAKT** : locks par pas sur tous les modules, conditions, FILL, probabilites vivantes, LFO de piste, arpegiateur, GENERER, LIVE REC.

## Regle centrale
Une seule construction sonore est calculee a la fois. Les autres pistes jouent leur son deja calcule,
et chaque son garde sa fiche et sa construction, toujours modifiables.

## Documents
- `docs/plan/` : cadrage, etudes et plan d'origine
- `AGENTS.md` : carte du code et regles pour tout assistant
- `SOURCES.md` : provenance et licences
