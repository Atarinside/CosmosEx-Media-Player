# CEMPLAY - CosmosEx Media Player 1.7

(c) 2026 - Atarinside.com, d'après `cemediap` de Thomas Bernard. Licence GNU GPL v2 ou ultérieure.

*English version: [README.md](README.md)*

Lecteur audio GEM pour Atari ST, STE, Mega STE et TT équipé d'un CosmosEx.
Le Raspberry Pi du CosmosEx décode le fichier avec ffmpeg (MP3, OGG, FLAC, WMA, WAV, M4A...).
L'Atari reçoit le son par le port ACSI et le joue.

Deux versions, construites à partir des mêmes sources :
- `CEMPLAY.PRG` : programme classique. Il occupe l'écran tant qu'il tourne.
- `CEMPLAY.ACC` : accessoire de bureau. Sa fenêtre flotte sur le bureau ou sur un autre programme GEM,
  et la musique continue quand on la ferme.

L'interface est en français par défaut. Le bouton **FR/EN** (ou la touche **L**) passe en anglais ; le choix est mémorisé.

Il remplace `cemediap.ttp` (prototype de Thomas Bernard, 2016) et utilise le même protocole côté CosmosEx.
Rien n'est à modifier sur le Raspberry, à part la présence de ffmpeg (voir plus bas).

## Installation

`CEMPLAY.PRG` et `CEMPLAY.ACC` sont dans le dossier `bin/` du dépôt, et en téléchargement dans la page *Releases*.
Le dossier `cosmosex/` contient ffmpeg pour le Raspberry du CosmosEx, si besoin (voir « Côté CosmosEx »).

Prérequis : ffmpeg doit être présent sur le CosmosEx, dans `/usr/local/bin/ffmpeg` (voir « Côté CosmosEx »).

`cemediap.ttp` n'est plus nécessaire : on peut le supprimer. Le service de lecture fait partie du logiciel
principal du CosmosEx (module « media streaming ») ; `cemediap.ttp` n'était que le lecteur côté Atari,
que CEMPLAY remplace.

**Programme**
1. Copier `CEMPLAY.PRG` sur un lecteur **inscriptible** (disque dur, ou lecteur CosmosEx).
   Le lecteur de configuration du CosmosEx est en lecture seule : le programme y fonctionne,
   mais il ne pourra pas sauvegarder ses réglages ni la liste.
2. Lancer `CEMPLAY.PRG`. Si la liste de lecture enregistrée n'est pas vide, le premier morceau démarre tout seul
   (désactivable avec le bouton **réglages**, **Démarrage**).
3. Facultatif : pour lancer la lecture d'un fichier par double-clic, utiliser *Options > Installer une application*
   sur `CEMPLAY.PRG`, avec le type de document `MP3` (puis `OGG`, `FLA`, `M3U`...).
   Un fichier M3U ouvert par double-clic est chargé comme liste de lecture, depuis n'importe quel lecteur
   (seuls les morceaux qu'il contient doivent être sur un lecteur CosmosEx). Ce que devient la liste habituelle
   se règle avec le bouton **réglages** (voir « La fenêtre »).

**Accessoire**
1. Copier `CEMPLAY.ACC` à la racine du disque de démarrage (par exemple `C:\`), puis redémarrer.
2. L'ouvrir par le menu *Bureau > CosmosEx Player*. À la première ouverture, si la liste n'est pas vide,
   le premier morceau démarre tout seul.
3. Fermer la fenêtre ne coupe pas la musique : utiliser Stop pour l'arrêter.

Les deux versions peuvent être installées en même temps, mais elles ne peuvent pas jouer ensemble
(même matériel : son DMA, bus ACSI, flux du CosmosEx). C'est vérifié au lancement :
- si l'accessoire est en service (fenêtre ouverte ou lecture en cours), `CEMPLAY.PRG` affiche un message
  et s'arrête aussitôt, sans toucher au CosmosEx : la musique de l'accessoire continue.
  Arrêter la lecture et fermer la fenêtre de l'accessoire, puis relancer le programme ;
- si le programme tourne, l'accessoire refuse de s'ouvrir (cas d'un système multitâche).

Sur une machine à 1 Mo, l'accessoire et le programme ne tiennent pas ensemble en mémoire
(constaté sous émulateur) : installer l'un ou l'autre.

## La fenêtre

- **Ligne 1** : titre du morceau (tag), sinon nom du fichier. S'il est trop long, il défile.
- **Ligne 2** : artiste / album, sinon chemin. Elle défile aussi si elle est trop longue.
- **Ligne 3** : état, temps écoulé, numéro de piste, fréquence de la piste en cours, stéréo/mono.
  Un nouveau réglage de qualité n'apparaît que sur son bouton jusqu'à la piste suivante.
- **Boutons** : précédent, lecture/pause (un seul bouton : il montre ▶ à l'arrêt ou en pause, ‖ pendant
  la lecture), stop, suivant, visualiseur, réglages, puis volume (`-` / barre / `+`).
  À l'arrêt, précédent et suivant ne font que déplacer la sélection ; lecture lance ensuite cette piste.
  Lecture avec une liste vide ouvre **+Fich**.
  Le volume a 20 crans de 2 dB : tout à gauche, le son est coupé ; tout à droite, volume maximal.
  Le pourcentage est affiché dans la barre. On peut cliquer directement dans la barre.
  Le volume enregistré est appliqué au lancement, à l'ouverture de l'accessoire et à chaque début de lecture
  (un autre programme, ou le panneau de contrôle, peut l'avoir changé entre-temps) :
  l'affichage correspond toujours au réglage réel.
- **Réglages** (trois curseurs) : deux réglages, mémorisés dans `CEMPLAY.INF`.

  **Démarrage** : **Lire** (par défaut) lance le premier morceau au démarrage quand une liste est chargée,
  **Attendre** laisse appuyer soi-même sur lecture (`AUTOPLAY=1` ou `0`).

  **Fichiers** : ce que devient la liste habituelle (`CEMPLAY.M3U`) quand le programme est
  lancé par double-clic sur un fichier (MP3, M3U...) :
  - **Ajouter** : le fichier, ou les morceaux de la liste, s'ajoutent à la fin de la liste habituelle ;
  - **Nouvelle** (par défaut) : le fichier ouvert forme une liste à part, et `CEMPLAY.M3U` n'est pas écrasé
    en quittant : la liste habituelle revient au lancement suivant ;
  - **Remplacer** : le fichier ouvert devient la nouvelle liste habituelle.

  Le choix est mémorisé sous la forme `ARGMODE=0`, `1` ou `2`. Dans l'accessoire, qui n'est jamais lancé
  par double-clic, le bouton ne propose que le réglage **Démarrage**.
- **Titre de la fenêtre** : nom et numéro de version.
- **Aléatoire**, **Rép.** (non / tout / 1 piste), **qualité** (50 ou 25 kHz en DMA, 15 ou 10 kHz sur YM),
  **FR/EN** (langue), **?** (informations).
  Avec **Rép. : non**, la lecture s'arrête après la dernière piste, et **suivant** ne fait rien sur la dernière
  piste : seul **Rép. : tout** revient au début. En mode **aléatoire**, chaque piste passe une fois par tour ;
  une piste lancée à la main est jouée tout de suite et les pistes pas encore jouées viennent après elle,
  et ajouter ou retirer des pistes ne fait pas revenir celles déjà jouées.
- **Liste** : clic = sélection, double-clic = lecture. Le morceau en cours est marqué par une flèche,
  et la sélection le suit d'une piste à l'autre.
  L'ascenseur de la fenêtre fait défiler la liste.
- **+Fich** ajoute un fichier ; un fichier déjà dans la liste est refusé avec un message.
  **+Dos.** ajoute tous les fichiers audio d'un dossier (choisir n'importe quel fichier du dossier) ; ceux déjà
  dans la liste sont ignorés. **Suppr** retire la ligne sélectionnée ; si c'est la piste en cours, la lecture
  passe à la suivante. **Vider** vide la liste. **Maj + flèches haut / bas** déplacent la piste sélectionnée.
  **Ouvr.** et **Sauv.** chargent et enregistrent une liste au format M3U. **Sauv.** refuse une liste vide,
  et demande confirmation avant d'écraser un fichier existant.

**Taille** : la poignée dans le coin en bas à droite (trois petites diagonales, à droite de **Sauv.**) règle
la hauteur (nombre de lignes de la liste, de 3 au maximum que permet l'écran) et la largeur (de la largeur
normale jusqu'à celle de l'écran, 120 caractères au plus). Les boutons ne bougent pas : la largeur en plus
profite aux textes et à la liste, et la rangée du bas suit le bas de la liste. La taille est mémorisée.

La fenêtre se déplace comme n'importe quelle fenêtre GEM. La fermer quitte le programme ;
dans l'accessoire, elle se ferme simplement et la musique continue.

## Visualiseur

Le bouton à petites barres (ou la touche **V**) ouvre une fenêtre séparée, déplaçable, qui suit la musique.
Un clic dans cette fenêtre (ou la touche **M**) passe au mode suivant :
- **VU-mètre** : niveau gauche et droit, avec un repère de crête qui retombe lentement ;
- **Oscilloscope** : la forme d'onde du son ;
- **Spectre** : barres par bande de fréquence (8 bandes sur STE, 12 sur Mega STE, 24 sur TT) ;
- **Cascade** : le spectre qui défile, TT uniquement.

**Taille** : tirer la poignée du coin bas-droit (trois petites diagonales) avec la souris. Un cadre suit
le pointeur ; la nouvelle taille s'applique au lâcher. Taille de 64 × 24 à 320 × 200 points, sans
dépasser l'écran. Elle est mémorisée dans `CEMPLAY.INF`.

**Aimant** : en déplaçant le visualiseur près d'un bord de la fenêtre principale (moins de 12 points),
il s'y colle (dessous, dessus, à droite ou à gauche, aligné sur un coin si on en est proche). Collé,
il suit la fenêtre principale quand on la déplace ou qu'on change sa taille. Pour le détacher, il suffit
de l'éloigner. L'état collé est mémorisé.

Pas de visualiseur sur ST sans son DMA : le bouton est grisé. En couleur, les barres passent du vert
au jaune puis au rouge, avec les couleurs du système : la palette du bureau n'est pas modifiée.
En monochrome, tout est en noir.

Le visualiseur ne prend du temps processeur que quand sa fenêtre est ouverte. Le son n'est jamais
affecté (il passe par le DMA). Mesures sous émulation, pour le temps processeur pris par le visualiseur :

| Machine | Images par seconde | Temps processeur |
|---|---|---|
| STE 8 MHz | 8 à 10 | environ un tiers |
| Mega STE 16 MHz | 12 à 15 | environ un quart à un tiers |
| TT 32 MHz | 20 à 25 | environ un quart à un tiers |

Ces valeurs sont pour la taille de départ. Si on agrandit la fenêtre, le visualiseur réduit lui-même
le nombre d'images par seconde pour ne jamais dépasser un tiers du processeur. Mesures :
STE à 288 × 120 : 5 à 6 images par seconde, son sans coupure ; TT à 320 × 200 : 17 à 25 images par seconde.

**Blitter** : présent sur STE et Mega STE, absent du TT. Il accélère l'affichage, pas les calculs.
CEMPLAY l'active pendant ses dessins s'il est coupé, puis remet le réglage. Gain mesuré sur STE :
affichage d'une image en 16 ms au lieu de 37 ms.

## Côté CosmosEx : ffmpeg

Le CosmosEx lance `/usr/local/bin/ffmpeg` pour décoder chaque morceau (chemin fixé dans son logiciel).
ffmpeg ne fait pas partie des mises à jour automatiques du CosmosEx : il s'installe à part, une seule fois.
Version de référence : ffmpeg 3.2.2, celle du script d'installation officiel du CosmosEx.

Il faut un accès SSH au Raspberry du CosmosEx (par exemple avec PuTTY sous Windows) et ses identifiants
(voir la documentation du CosmosEx). Dans les commandes ci-dessous, remplacer `UTILISATEUR` et `ADRESSE_IP`
par ceux du CosmosEx ; l'adresse IP s'affiche dans l'outil de configuration du CosmosEx ou dans la box.

**1. Vérifier s'il est déjà installé.** Dans la session SSH :

    /usr/local/bin/ffmpeg -version | head -n 1

- Réponse `ffmpeg version 3.2.2 Copyright (c) 2000-2016 the FFmpeg developers` (ou une autre version) :
  rien à faire, CEMPLAY peut l'utiliser.
- Réponse `not found` : l'installer (étape 2).

**2. L'installer.** Le script officiel (`ce_main_app/shellscripts/install_ffmpeg.sh` du dépôt ce-atari)
téléchargeait un ffmpeg précompilé sur `nanard.free.fr`, qui ne répond plus. Deux solutions :

*a) Copier un fichier `ffmpeg` tout prêt* : celui du dossier `cosmosex/` de ce dépôt (ffmpeg 3.2.2, le même que
le script officiel), celui d'un autre CosmosEx, ou une sauvegarde (étape 3). C'est un seul fichier de 14 Mo ; il n'utilise que les bibliothèques de base du système (libc, libm, libz), présentes sur
tout Raspbian. Depuis le PC, dans une invite de commandes, avec `pscp` (fourni avec PuTTY) :

    pscp ffmpeg UTILISATEUR@ADRESSE_IP:/usr/local/bin/ffmpeg

puis, dans la session SSH :

    chmod 755 /usr/local/bin/ffmpeg
    /usr/local/bin/ffmpeg -version | head -n 1

Empreinte MD5 de la version 3.2.2 du script officiel, pour vérifier une copie (`md5sum /usr/local/bin/ffmpeg`) :
`571159956d804f1c7178b9849d8e3ab5`.

*b) Le compiler sur le Raspberry*, avec les réglages du dépôt ce-atari (`ffmpeg_build/Makefile`) :
1. Sur le PC, télécharger `https://ffmpeg.org/releases/ffmpeg-3.2.2.tar.bz2` (toujours disponible),
   puis l'envoyer : `pscp ffmpeg-3.2.2.tar.bz2 UTILISATEUR@ADRESSE_IP:/root/`
2. Vérifier la place libre avec `df -h` : la compilation a besoin d'espace sur la carte SD (`/`),
   compter quelques Go. Ne pas compiler dans `/tmp`, qui peut être trop petit (erreur « No space left on device »).
3. Dans la session SSH, compiler sur la carte SD, en arrière-plan avec un journal
   (fermer PuTTY ne l'arrête pas) :

        mkdir -p /root/ffbuild/tmp && cd /root/ffbuild
        tar xjf /root/ffmpeg-3.2.2.tar.bz2
        mkdir build && cd build
        export TMPDIR=/root/ffbuild/tmp
        ../ffmpeg-3.2.2/configure --enable-gpl --disable-ffprobe --disable-ffserver --disable-debug --disable-doc --disable-libxcb --disable-xlib
        nohup make > build.log 2>&1 &

   `TMPDIR` fait écrire aussi les fichiers temporaires du compilateur sur la carte SD.
   Suivre l'avancement avec `tail -f build.log` (Ctrl+C pour sortir). La compilation dure bien plus
   d'une heure sur un CosmosEx. Il faut que le compilateur (`gcc`, `make`) soit présent sur le Raspberry.
4. Quand `make` est terminé sans ligne « Error » à la fin de `build.log`, installer et vérifier :

        cd /root/ffbuild/build
        make install-progs
        /usr/local/bin/ffmpeg -version | head -n 1

   Puis libérer la place : `rm -rf /root/ffbuild`.

**3. Le sauvegarder (conseillé).** Une fois ffmpeg en place, en garder une copie sur le PC :

    pscp UTILISATEUR@ADRESSE_IP:/usr/local/bin/ffmpeg ffmpeg

En cas de nouvelle carte SD, il suffit de le remettre avec la solution a).

## Titres dans la liste

Le CosmosEx ne montre que des noms courts (`MADONN~2.MP3`). CEMPLAY lit donc les tags directement
dans les fichiers, en tâche de fond, en commençant par les lignes visibles :
- MP3 : ID3v2 (versions 2.2, 2.3, 2.4) et ID3v1 ;
- FLAC, OGG Vorbis, Opus : commentaires Vorbis.

Les titres trouvés sont enregistrés dans la liste M3U : au chargement suivant, ils s'affichent tout de suite.

## Clavier

| Touche | Action |
|---|---|
| Espace | Lecture / pause |
| S | Stop |
| N ou flèche droite | Piste suivante (à l'arrêt : la sélectionner) |
| P ou flèche gauche | Piste précédente, ou début du morceau après 3 s (à l'arrêt : la sélectionner) |
| Flèches haut / bas | Déplacer la sélection |
| Maj + flèches haut / bas | Déplacer la piste sélectionnée |
| Return / Enter | Lire la piste sélectionnée |
| Delete | Retirer la piste sélectionnée |
| + / - | Volume |
| A | Aléatoire |
| R | Répétition |
| F / D | Ajouter un fichier / un dossier |
| O / E | Ouvrir / enregistrer une liste M3U |
| V | Fenêtre du visualiseur |
| M | Mode suivant du visualiseur |
| L | Français / anglais |
| K | Souris coupée / rétablie (voir « YM et souris ») |
| Help | Informations |
| Q | Quitter (accessoire : fermer la fenêtre) |

Les touches sont lues comme des caractères : elles suivent la disposition du clavier de l'Atari (AZERTY ou QWERTY).

## Fichiers créés

À côté du programme, ou à la racine du disque de démarrage pour l'accessoire :
- `CEMPLAY.INF` : volume, qualité, aléatoire, répétition, dernier dossier, numéro ACSI du CosmosEx, langue,
  visualiseur (ouvert ou non, mode, taille, collé ou non), position des fenêtres, hauteur et largeur de la fenêtre,
  réglage du double-clic.
- `CEMPLAY.M3U` : la liste de lecture avec les titres, rechargée au démarrage (pas créée si la liste est vide).

**En quittant** : la liste est enregistrée automatiquement dans `CEMPLAY.M3U`. Si la musique joue (ou est en pause),
le programme demande « Quitter quand même ? », pour qu'un Q pressé par erreur ne coupe pas la musique. Il demande
plutôt « L'enregistrer avant de quitter ? » (Sauver / Quitter / Annuler) quand une liste modifiée ne serait pas
gardée entièrement : une liste ouverte depuis un fichier M3U (Sauver réécrit ce fichier), ou une liste à part
ouverte par double-clic en mode **Nouvelle** (Sauver ouvre le sélecteur). À l'arrêt, sans rien à perdre, il quitte
tout de suite. L'accessoire ne demande jamais rien : fermer sa fenêtre ne le quitte pas.

**YM et souris** : sur un ST sans son DMA, la souris et la lecture par le YM passent par la même puce
d'interruptions. Pendant que le TOS traite un mouvement de souris, l'échantillon suivant attend, et le son baisse.
La touche **K** coupe la souris pendant l'écoute (tout se pilote au clavier), et **K** la rétablit. La souris
revient d'elle-même pour le sélecteur de fichiers, les alertes, et quand le programme quitte ou que la fenêtre
de l'accessoire se ferme.
- `CEMPLAY.LOG` : journal de diagnostic, seulement si un fichier `CEMPLAY.DBG` (vide) est présent au même endroit.

## Ce qui change par rapport à cemediap

- Interface GEM complète, liste de lecture avec les titres, visualiseur, version accessoire.
- Enchaînement automatique des pistes **sans coupure** : la piste suivante est ouverte pendant que la fin
  de la précédente est encore jouée.
- Le son continue pendant qu'on déplace la fenêtre ou qu'on choisit un fichier : le tampon est
  rechargé sous interruption (VBL), et seulement quand le bus disque est libre.
- Détection automatique du numéro ACSI du CosmosEx (plus besoin de CEMEDIA0..7).
- ST sans son DMA : lecture par la puce YM (15 kHz mono, environ la moitié du processeur) ; les boutons
  de volume sont grisés, le volume ne pouvant pas s'y régler.
- Les lettres accentuées absentes du jeu de caractères Atari (tchèque, polonais, hongrois...) s'affichent
  sans leur accent (ř → r) au lieu de « ? ».
- Refuse proprement un fichier qui n'est pas sur un lecteur du CosmosEx.

## TT

Causes probables du plantage de `cemediap` sur TT, toutes corrigées ici (CEMPLAY fonctionne sur un vrai TT) :

1. **Cache du 68030** : le CosmosEx écrit les infos du morceau en mémoire par DMA, mais le processeur relisait
   l'ancienne valeur dans son cache. CEMPLAY vide le cache après chaque lecture DMA.
2. **Délais d'attente comptés en tours de boucle** : ils sont beaucoup plus courts à 32 MHz.
   CEMPLAY les compte au timer 200 Hz, indépendant du processeur.
3. **Fermeture du flux** : `cemediap` relançait une ouverture de flux après l'arrêt (instruction de retour manquante).
4. **TT-RAM** : CEMPLAY est marqué « ST-RAM uniquement » et réserve ses tampons en ST-RAM,
   car le DMA (disque et son) ne voit pas la TT-RAM.

## Ce qui a été testé

Sur vrai matériel : Mega STE et TT, version 1.4 (programme et accessoire).

Sous émulateur Hatari 2.4.1 avec EmuTOS 1.3 :
- STE, Mega STE, TT avec 16 Mo de TT-RAM, ST ;
- résolutions basse, haute monochrome et TT moyenne ;
- lecture, enchaînements sans coupure, clavier, souris, sélecteur de fichiers, bascule de langue ;
- accessoire : chargement au démarrage, ouverture par le menu Bureau, musique fenêtre fermée ;
- titres lus dans les tags (MP3, FLAC, OGG, Opus) ;
- visualiseur : les 4 modes, couleur et monochrome, avec et sans blitter, titre défilant, redimensionnement ;
- volume : pourcentage, réglage appliqué au lancement et à chaque début de lecture ;
- bouton unique lecture/pause, lecture automatique du premier morceau au lancement ;
- hauteur de la fenêtre, aimant du visualiseur (collage, suivi, réglages mémorisés) ;
- refus de lancer le programme quand l'accessoire joue ;
- recherche du CosmosEx avec un vrai disque ACSI sur le bus ;
- version 1.6 : bouton réglages et ses 3 modes, MP3 et M3U passés au lancement, largeur de la fenêtre,
  Maj + flèches, précédent / suivant à l'arrêt, suppression de la piste en cours, liste vide, messages
  d'écrasement et de doublon, fréquence de la piste en cours, filtre `*.M3U` dès le premier usage ;
- version 1.6.1 : ordre aléatoire conservé quand la liste change, piste lancée à la main en aléatoire,
  suivant sur la dernière piste avec Rép. : non, sélection qui suit la piste en cours, « stéréo » en entier ;
- version 1.6.2 : question en quittant avec une liste modifiée (Sauver, Quitter, Annuler) ;
- version 1.7 : réglage Démarrage, question en quittant pendant la lecture, touche K (souris coupée / rétablie),
  « mono » en YM, boutons de volume grisés sur ST, lettres sans accent au lieu de « ? », texte de la liste qui
  ne laisse plus de traces à droite. Lecture YM essayée sur un vrai STE réglé en ST (par Pavel Puchala).

Hatari n'émule pas le CosmosEx : ces tests utilisent un son de synthèse à la place du flux.

## Limites

- Pas d'avance rapide ni de déplacement dans le morceau : le CosmosEx ne le permet pas sans modifier son logiciel.
- Pas de durée totale : le CosmosEx n'envoie que le flux, sans la longueur du morceau. Seul le temps écoulé est affiché.
- L'ouverture d'une piste prend environ 1 s, le temps que ffmpeg démarre sur le Raspberry.
  Elle est masquée lors des enchaînements automatiques.
- Si deux pistes consécutives diffèrent (mono / stéréo, ou qualité changée entre-temps), il y a une courte coupure.
- Accessoire : arrêter la musique avant de lancer un jeu ou un programme qui utilise le son, la disquette
  ou les interruptions, et avant de changer de résolution.
- Accessoire : sous TOS, le passage à la piste suivante a besoin que le programme au premier plan
  laisse la main à GEM (bureau, programmes GEM). Sous un programme TOS plein écran, la piste en cours va
  jusqu'au bout, puis le son s'arrête jusqu'au retour sous GEM.

## En cas de problème

- Créer un fichier vide `CEMPLAY.DBG` à côté du programme (ou à la racine pour l'accessoire),
  reproduire le problème, quitter (ou fermer la fenêtre), puis récupérer `CEMPLAY.LOG`.

## Compilation

Compilateur croisé m68k-atari-mint de Vincent Rivière (gcc 4.6.4) avec gemlib :

```
make
```

Les deux fichiers sont produits dans `build/`.

Le même `main.c` produit les deux versions : l'accessoire est compilé avec `-DCEMP_ACC`.

Sources :
- `src/main.c` : interface GEM (programme et accessoire) ;
- `src/engine.c` : moteur audio ;
- `src/ce.c` : protocole CosmosEx ;
- `src/hw.c` : ACSI, son DMA, microwire, cache ;
- `src/ymirq.S` : routine YM ;
- `src/playlist.c` : liste de lecture ;
- `src/tags.c` : lecture des tags ;
- `src/charset.c` : conversion des accents vers le jeu de caractères Atari ;
- `src/vis.c` : visualiseur (vumètre, oscilloscope, FFT, cascade) ;
- `src/lang.c` : textes français et anglais.

Les tables précalculées (`src/vistab.inc`, `src/ymtab.inc`) sont déjà dans le dépôt : inutile de les régénérer pour compiler.
Les scripts sont fournis pour les refaire (Python 3, sans module externe, sur n'importe quel système) :
- `python3 tools/genvistab.py` : tables du visualiseur (sinus, fenêtre de Hann, logarithmes) ;
- `python3 tools/genymtab.py ym2149_fixed_vol.h src/ymtab.inc` : table YM, à partir des niveaux mesurés sur un vrai ST
  (fichier `ym2149_fixed_vol.h` du dépôt miniupnp/AtariST, dossier `ym_digit`, données de Paulo Simoes).

## Licence

CEMPLAY : (c) 2026 - Atarinside.com. Distribué sous licence GNU GPL version 2 ou (au choix) toute version
ultérieure : voir le fichier `LICENSE`. La table YM est dérivée de mesures de Paulo Simoes reprises dans
l'émulateur Hatari, lui-même sous GPL v2 ou ultérieure.

`cosmosex/ffmpeg` n'est pas CEMPLAY : c'est FFmpeg 3.2.2 (https://ffmpeg.org), compilé pour Raspbian avec
`--enable-gpl`, donc sous licence GNU GPL. Ses sources (`ffmpeg-3.2.2.tar.bz2`) sont jointes à la release,
et les options de compilation sont indiquées plus haut.

Crédits : idée originale, protocole et prototype par Thomas Bernard (nanard) ; code ACSI d'après Jookie (ce-atari) ;
routine YM d'après tIn / newline.
