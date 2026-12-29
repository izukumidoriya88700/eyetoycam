# eyetoycam

Application homebrew pour PlayStation 2 et EyeToy, inspirée de `recorDS` et de Snap! Point & Shoot Video.

## Fonctionnalités

- Menu principal : Enregistrer, Enregistrements, Paramètres, Quitter.
- Aperçu de la caméra EyeToy.
- Compte à rebours de 3 secondes avant l’enregistrement.
- Enregistrement AVI/MJPEG jusqu’à l’appui sur Triangle, sans durée prédéfinie.
- Galerie avec miniature JPEG, nom et lecture plein écran.
- Réglages persistants : qualité, langue, nommage et thème.
- Interface anglaise par défaut si aucun fichier de réglages n’est trouvé, avec français disponible.
- Sept thèmes reprenant les couleurs RGB15 de `recorDS`.
- Clavier à l’écran QWERTY/AZERTY pour nommer un enregistrement.

## Commandes

| Bouton | Action |
| --- | --- |
| Croix | Valider, démarrer l’enregistrement ou lire une vidéo |
| Triangle | Arrêter l’enregistrement, annuler le compte à rebours ou quitter l’écran en cours |
| Cercle | Retour au menu précédent |
| Pavé directionnel | Naviguer dans les menus, la galerie, les réglages et le clavier |

En mode « demander à chaque fois », le nom est saisi après l’arrêt. OK conserve la vidéo ; Annuler ou Triangle supprime l’enregistrement temporaire.

## Stockage et format

Les fichiers sont créés sur le périphérique USB `mass0:` :

```text
mass0:/eyetoycam/
├── settings.cfg
└── recordings/
    ├── Video #1.avi
    ├── Video #1.jpg
    └── ...
```

Les vidéos sont des fichiers AVI contenant des trames JPEG (MJPEG), avec en-têtes et index. La miniature est la première trame JPEG. L’enregistrement s’arrête en cas de stockage plein ou d’erreur d’écriture. La durée est donc limitée par l’espace disponible et par la taille maximale d’un fichier RIFF/AVI (environ 4 Go).

La caméra EyeToy et le périphérique de stockage USB doivent être branchés sur des ports USB différents. L’application enregistre la vidéo sans piste audio.

Qualités disponibles :

| Qualité | Résolution | Images/s |
| --- | --- | --- |
| Basse | 160 × 120 | 15 |
| Moyenne | 320 × 240 | 15 |
| Haute | 640 × 480 | 10 |

## Compilation PS2

Prérequis :

- PS2DEV avec le compilateur EE MIPS.
- PS2SDK avec `ps2cam.irx`, `usbd.irx`, `usbhdfsd.irx` et `padman.irx`.
- ps2sdk-ports avec SDL2, SDL2_ttf, libjpeg, FreeType, libpng et zlib.
- gsKit/dmaKit dans `$(PS2DEV)/gsKit`.

Définir `PS2DEV` et `PS2SDK`, puis :

```sh
make
```

Le binaire produit est `eyetoycam.elf`. Les modules IRX et la police DejaVuSans sont embarqués dans l’ELF ; aucun fichier additionnel n’est nécessaire sur la console pour lancer l’application. La licence de la police est fournie dans `assets/DejaVu-LICENSE.txt`.

## Tests host

Les modules de réglages, de langue, de clavier et d’AVI peuvent être testés sans PS2 :

```sh
make test
```

Les tests vérifient notamment la persistance des réglages, les valeurs par défaut, les dispositions de clavier, les en-têtes AVI, les trames de taille impaire, l’index et la lecture.
