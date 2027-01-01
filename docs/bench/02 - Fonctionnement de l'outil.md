# Banc d'essai : fonctionnement de l'outil

Documentation du banc de comparaison avec PCSX2 (`tools/bench`), reprise de la doc « 14 - À faire » du fork du portage SC3 (le 26/12/2026). Les exemples viennent de SC3 (R-AE 0.3 PAL), premier jeu passé au banc ; le journal propre à SC3 reste dans le fork du portage (« 18 - Banc, journal SC3 »).

## Installation et fonctionnement actuels (mis à jour le 1er janv. 2027)

Cette section décrit le banc tel qu'il est aujourd'hui. Les sections datées qui suivent sont l'historique de sa
construction : la compilation dans une VM Windows (WinBoat, SSH, MSYS2), le portage lancé par Lutris et PCSX2 pris
dans `~/AppImages` ou `~/.config/PCSX2` y sont décrits, mais ne sont plus utilisés.

**Ce que le système doit fournir** (vérifié à chaque lancement par `deps.py`, seulement signalé, jamais installé) :
Python 3.11 ou plus, Docker (son service joignable par l'utilisateur), Git, `pactl` (PipeWire ou PulseAudio),
`/dev/uinput` accessible (la manette virtuelle). Le banc signale aussi un pilote NVIDIA mis à jour sans redémarrage
(le module chargé n'est pas celui installé : OpenGL refusé jusqu'au redémarrage). X11 ou Wayland.

**Ce que l'utilisateur fournit** : l'image du disque du jeu, un BIOS à lui (dossier `bios/` du banc), la sauvegarde
de réglages du jeu (`[bench] card`, dans `cards/`).

**Ce que le banc télécharge, fixe et vérifie lui-même** (rien d'installé sur le système, tout dans son dossier) :
- **La compilation** : l'outil du moteur `docker-windows-build` (`tools/docker-windows-build` de l'arbre du moteur) et
  son image Docker, aux versions que fixe le moteur (compilateur GCC pour Windows, FFmpeg, SDL3, Dear ImGui, wyrmyon,
  PyPy), téléchargée toute faite. Rien n'est écrit pour un jeu : l'outil lit le disque et les fichiers CMake du
  portage. Le banc y ajoute seulement ses points de mesure (`-DBOZO_BENCH=ON`). Dossier de compilation :
  `cross/work` ; première compilation depuis rien environ 6 min, ensuite seulement ce qui a changé.
- **Le lancement du portage** (`runtime.py`) : GE-Proton et umu-launcher à des versions fixées, et le runtime Steam
  d'umu (steamrt4) à une version fixée, vérifiés par leur SHA-256, dans `runtime/`. Le préfixe Wine est celui du banc
  (`runtime/prefix`), chaque jeu dans `drive_c/Games/<clé du jeu>`. Les réglages de chaque passe sont globaux, les
  mêmes pour tous les portages (`GLOBAL_ENV` : `GAMEID=umu-5`, `WINEDEBUG=-all`, `LC_ALL=` vide,
  `UMU_RUNTIME_UPDATE=0`) : rien de Proton dans le fichier d'un jeu. Plus de Lutris.
- **PCSX2** : celui du banc seulement (`pcsx2/pcsx2-bench.AppImage`, publié par le dépôt `RogerBytes/pcsx2-bench`),
  ses réglages dans `pcsx2/config` (écrits depuis `pcsx2_default.ini`, les mêmes pour tous ; dossier du BIOS =
  `bios/` du banc). Aujourd'hui le banc prend la dernière version publiée ; prévu (feuille de route, M2) : une version
  fixée, changée seulement par décision, avec une non-régression.
- **La langue de la console** (`language.py`) : anglais par défaut, `--language fr` pour un nouvel enregistrement ;
  chaque enregistrement garde la sienne (`records/NOM/language.txt`). Le banc écrit la langue dans le NVM du BIOS,
  lu par PCSX2 et par l'IOP du portage, et la passe au portage par `{language}` dans `[port.env]`.

**La file de tests** : les demandes sont des fichiers `queue/*.cmd` (une commande du banc par fichier, noms
A001…A999 puis B001…), exécutées l'une après l'autre ; le résultat dans `.out`, la fin dans `.done`. Un fichier
`queue/stop` arrête le test en cours.

**La non-régression partie20** (commande complète, à reprendre telle quelle, sans `--until`) : voir la doc 18 du fork
du portage, journal du 1er janv. 2027.

## Banc d'essai contre PCSX2 : étape 1, la sonde (11/12)

- Sur le PC (Linux) : `~/sc3-bench` (`pine.py`, `probe.py`), PCSX2 2.8.2 en AppImage (`~/AppImages/pcsx2.appimage`,
  réglages à part dans `~/.config/PCSX2`, BIOS SCPH-70004 PAL copié depuis la Flatpak, sauvegarde des réglages dans
  `PCSX2.ini.bench-backup`). La sonde active PINE et le démarrage rapide, coupe patchs 16:9 et triches, démarre le jeu
  sans appui et note chaque écran (mot de scène 0x4F3808) avec le compteur d'images du jeu (0x473E08).
- Ce qui a été appris en route : PINE ne sait pas appuyer sur les boutons, et la relecture d'un `.p2m2` ne se lance pas
  en ligne de commande : les appuis passeront par une manette virtuelle (uinput, X11 et Wayland). PINE refuse de lire
  la mémoire tant que le jeu n'a pas démarré. L'ancienne branche `archive/pcsx2-oracle` (adresses USA, clavier simulé
  sous Hyprland) sert de base pour PINE et la comparaison d'images.
- Résultat, sans appui (portage : Modern start-up, sauvegardes rapides et améliorations coupés, Measures) :

  | Écran | PCSX2 | Portage |
  |---|---|---|
  | 0x1 | 288 | 94 |
  | 0x22 | 343 | 112 |
  | 0x23 | 346 | 115 |
  | 0x2 | 414 | 356 |
  | 0x1d | 565 | 480 |
  | 0x1e (film d'intro) | 814 | 730 |

  Les chargements du portage sont bien plus courts, et le compteur d'images tourne pendant les chargements : la
  comparaison se cale sur les écrans, pas sur le compteur. L'écran 0x23 dure 241 images dans le portage contre 68 dans
  PCSX2 : la carte mémoire du portage a une sauvegarde (vérification puis chargement), celle de PCSX2 est vide. L'écran
  des logos (0x1d), minuté par le jeu, dure 250 images dans le portage et 249 dans PCSX2 : le même.
- Ensuite : une carte mémoire identique dans les deux, prévenir les mainteneurs (message prêt à rédiger), puis l'étape 2
  (menus, manette virtuelle).


## Banc d'essai : la commande tout-en-un, le chien de garde, le rapport (11/12)

- Où en est la V1 (11/12) : fait et vérifié sur la machine de Harry : PCSX2 piloté, le portage lancé par le banc, la
  même carte, le fichier de réglages par jeu, la manette virtuelle, les trajets (avec « press … until change ») suivis
  des deux côtés, la comparaison des écrans et des captures, la compilation dans la VM depuis le host, les appuis du
  portage gardés d'une fois sur l'autre. Ajouté ce jour, à essayer : `bench.py` (ci-dessous). Après la V1 : la
  recherche du portage plus rapide (sauvegardes d'état ou lecture en direct).
- `tools/bench/bench.py` : pour chaque trajet du jeu (`games/<jeu>/*.route`, ou `--routes a,b`), la partie PCSX2, la
  partie du portage, la comparaison des écrans et des captures, puis un rapport HTML à ouvrir dans le navigateur
  (`results/<jeu>/report/<date>/index.html`, avec pour chaque trajet ses fichiers et ses images à côté). `--build`
  compile et installe d'abord (`build.py`, arrêt si la compilation échoue) ; `--card` la même carte pour les deux.
- Les problèmes, du plus grave au moins grave : 1 un plantage, un blocage, un délai dépassé ou un trajet non suivi
  (d'un côté ou de l'autre) ; 2 des écrans qui diffèrent (un écran que l'une des parties n'a jamais montré) ; 3 une
  capture qui diffère nettement (plus de la moitié de l'image) ; 4 un peu (plus d'un cinquième). Les écarts de durée
  des écrans (les chargements) ne sont pas des problèmes.
- Le chien de garde : `probe.py` arrête la partie si le compteur d'images du jeu ne bouge plus pendant `--stall`
  secondes (30) (« STALLED ») et note si PCSX2 se ferme (« CLOSED ») ; le portage est arrêté après `--port-timeout`
  secondes par partie (300) et un code de sortie autre que 0 est noté comme un plantage. Dans tous les cas le banc
  note le problème et passe au trajet suivant.
- Les écarts déjà expliqués : `games/<jeu>/known.txt`, une ligne par écart (« trajet: morceau de la ligne du
  problème  # pourquoi ») ; ils sont montrés à part, en gris, et ne comptent plus parmi les problèmes.
- Les trajets d'enquête (`title_fade`, `title_input`, `solo_cross`) sont rangés dans `games/sc3_pal/diag/` : lancés à
  la main, pas par `bench.py` (qui ne prend que `title` et `solo_menu`). Sur le host, les anciennes copies à la racine
  de `games/sc3_pal/` sont à retirer (les nouvelles sont déjà dans `diag/`).
- Vérifié ici sur des parties simulées (le rapport, les captures côte à côte, un blocage noté, un écart connu) ; pas
  encore sur la machine de Harry.
- Premier essai chez Harry (11/12, `bench.py --build --routes solo_menu`) : tout s'enchaîne, le rapport s'ouvre ;
  le chemin est maintenant affiché comme un lien `file://` (clic dans le terminal) et le rapport s'ouvre tout seul
  dans le navigateur à la fin (`xdg-open`, `--no-open` pour ne pas). Mais le rapport n'est pas encore utile : il
  signale des « images différentes » qui ne sont pas des bugs. Deux causes, à corriger avant tout le reste :
  1. pas le même cadrage : R-AE démarre en 16:9 sur une carte vide, et dans le portage le 16:9 active le patch
     d'écran large (El_Patas, toujours actif en 16:9) qui change le champ de la 3D (les livres du menu ne sont pas au
     même endroit), alors que le PCSX2 du banc n'a pas de patch. Il faut les deux en 4:3 : une carte du banc avec une
     sauvegarde réglée en 4:3, donnée aux deux (`--card`) ;
  2. pas le même moment : une capture prise pendant un fondu ou une animation tombe à un instant différent de chaque
     côté (les chargements diffèrent). Il faut capturer quand l'image ne bouge plus (`shot ... when still` : attendre
     que deux images de suite soient presque identiques), des deux côtés.
- La carte du banc (11/12) : Harry a fait une sauvegarde dans le PCSX2 du banc (l'AppImage, dont la carte pointait sur
  celle de la dernière partie, `runs/sc3_pal/20261211-215207-pcsx2/memcards/Mcd001.ps2` : la sauvegarde
  `BESCES-53312SC3`). Copiée en `~/sc3-bench/cards/sc3_pal_4x3.ps2`, et `games/sc3_pal.toml` la donne aux deux parties
  quand `--card` n'est pas donné (`[bench] card`). Les cartes du banc restent hors du dépôt (`cards/` ignoré : ce sont
  les sauvegardes de chacun). À vérifier : que l'écran y est bien réglé en 4:3.
- Corrigé : la recherche du portage avait tout refait après `bench.py --build` (6 parties) : l'empreinte des appuis
  gardés prenait la date de `sc3.exe`, changée par la réinstallation même sans changement. Elle prend maintenant le
  contenu de l'exe.
- Vérifié par Harry : la carte du banc est bien réglée en 4:3 (seul réglage changé avant la sauvegarde).
- `shot NOM still` (11/12) : une capture prise une fois l'image au repos (fin d'un fondu, d'un chargement, d'une
  animation) : des captures l'une après l'autre jusqu'à ce que deux de suite soient presque identiques (moins de 2 %
  de l'image nettement différente et un écart moyen sous 3, `shots.nearly_same`), la dernière gardée ; 600 images au
  plus, sinon la dernière prise et une note. PCSX2 : une capture après l'autre (environ 1,5 s chacune). Portage : une
  capture toutes les 20 images sur 600 dans la même partie, la première au repos gardée, la série rangée dans
  `shots/still/`. Les deux côtés montrent ainsi le même moment du jeu malgré des chargements différents. `title` et
  `solo_menu` s'en servent (et plus d'attente fixe avant Croix : la capture « still » du menu attend qu'il soit prêt).
  Vérifié ici sur une série d'images simulée (fondu puis image fixe : la première image fixe est gardée).
- Premier essai de `shot … still` chez Harry (11/12, `bench.py --routes solo_menu`, 7 min) : le rapport disait
  « picture differs clearly » sans aucune image. Trois défauts du banc, corrigés :
  1. `probe.py` a planté sur la première capture « still » : il lisait le PNG de PCSX2 avant qu'il soit écrit en
     entier (la taille ne bougeait plus pendant 50 ms, mais le fichier n'était pas fini). Une capture ne compte
     maintenant qu'une fois son PNG complet (son dernier bloc, IEND, présent). Le banc n'avait pas vu le plantage :
     un script du banc qui se termine en erreur est maintenant un problème de niveau 1 dans le rapport ;
  2. le portage n'a fait que 65 captures sur 93 demandées : les séries de plusieurs captures « still » tombaient sur
     les mêmes images (le portage n'en fait qu'une par image), et l'association dans l'ordre se décalait. Les
     captures sont maintenant associées par image (une seule par image, copiée pour chaque nom qui la demande) ;
  3. la série d'une capture « still » du portage était prise pendant que le trajet continuait (les appuis suivants
     changeaient l'image) : d'où « never came to rest » pour le menu et le livre. Maintenant, comme PCSX2 qui attend,
     la recherche du portage prend chaque série dans une partie à part qui s'arrête là (seulement les appuis d'avant),
     trouve l'image où elle se pose, et le trajet repart de cette image ; la partie finale prend une seule capture
     à cette image. Une partie de plus par capture « still » la première fois ; les images de repos sont gardées avec
     les appuis (`route_cache`).
- Deuxième essai (11/12), relu par Harry : captures fausses et rapport peu clair. Ce qui s'est passé (journaux) :
  - deux images noires de suite (le début d'un fondu, le passage de l'écran titre au menu) comptaient pour « l'image
    au repos » : la capture `title` est noire des deux côtés, `mode_menu` noire dans PCSX2 et l'écran titre en train de
    disparaître dans le portage ; et dans le portage, Croix est parti trop tôt (pendant la transition) et n'a pas
    ouvert le livre « Solo », alors que PCSX2 l'a ouvert. Corrigé : un écran noir (luminosité moyenne sous 12) n'est
    jamais « au repos » (`shots.nearly_same`) ; les images de repos déjà trouvées sont oubliées (l'empreinte des appuis
    gardés porte maintenant un numéro de version du banc) ;
  - la page montrait une seule image « PCSX2 | portage | différence » sans dire laquelle était laquelle. Maintenant
    trois images côte à côte sous leur nom (« PCSX2 (the reference) », « The port », « Difference (white: differs) »),
    chacune à la taille d'image du jeu, avec une phrase pour les chiffres (part de l'image nettement différente, écart
    moyen, luminosité de chaque côté) ;
  - le son n'était pas coupé : les fichiers envoyés sur le host juste après leur modification étaient partis dans
    leur version précédente. Renvoyés et vérifiés sur le host ; chaque envoi est désormais relu sur le host.
- Plus rapide (11/12, question de Harry) : où passe le temps. PCSX2 tournait bridé à la vitesse de la console (une
  minute jusqu'à l'écran titre) : il tourne maintenant sans limite ni synchro verticale (`[Framerate] NominalScalar =
  0`, `[EmuCore/GS] VsyncEnable = false` ; `probe.py --normal-speed` pour la vitesse normale) ; le jeu fait la même
  chose, PCSX2 comptant son propre temps. Les captures « au repos » de PCSX2 se comptent alors en nombre (8 au plus)
  et non plus en images. Le portage, lui, est déjà à fond (environ 500 images/s en déterministe) ; son temps part
  dans le démarrage de Proton à chaque partie de la recherche (une dizaine de secondes chacune) et dans ses captures
  (1280×960) : sa fenêtre est maintenant à la taille du jeu (`PS2X_WINDOW_SIZE=640x480`), captures plus petites et
  plus vite écrites. Le vrai remède à la recherche (ne plus relancer le portage à chaque appui) demande de piloter le
  portage en direct (`LiveScriptInput` exposé par le portage, ou le serveur PINE du moteur) : à faire après.
- Les deux parties sont maintenant muettes par défaut (demande de Harry) : PCSX2 sortie coupée (`OutputMuted`), le
  portage avec la sortie son muette de SDL (`SDL_AUDIO_DRIVER=dummy`). Le son du jeu est toujours calculé : rien ne
  change dans ce que fait le jeu. `--sound` (aussi sur `bench.py`) le garde, PCSX2 à 15 %.
  Le portage n'était pas muet pour autant : la variable arrivait bien (`run.txt`) mais SDL, sous Proton, ouvrait quand
  même la sortie normale (« Speakers (PulseAudio Output) » dans le journal). Remplacé : `port.py` crée pour la partie
  une sortie muette sur le serveur de son (`pactl load-module module-null-sink sink_name=bozo_bench_silent`, comme
  PipeWire et PulseAudio le permettent, sans rien installer), y envoie le portage (`PULSE_SINK`), et la retire à la
  fin. Sans `pactl`, une note dit que le portage n'est pas muet.
- À faire ensuite (demande de Harry) : un onglet « Audio » dans F2 du moteur (volume général 0-100 %, `PS2X_VOLUME`,
  une case pour couper le son quand la fenêtre n'est pas au premier plan, et un point d'accroche pour les réglages de
  son des portages, comme celui de l'onglet Video), puis, côté jeu, le volume des cinématiques de SC3 déplacé dans
  cet onglet. Deux PR (moteur, puis jeu), un patch dans le fork en attendant.


## Banc d'essai : la comparaison des captures, le fondu de l'écran titre (11/12)

- Plus aucune commande à taper dans la VM : la compilation passe par `build.py` (SSH) ; un changement dans Windows
  (installer un outil) passera par une commande lancée sur le host. Le banc se lance toujours depuis le host (une
  ligne), les résultats sont lus dans `~/sc3-bench`.
- `tools/bench/shots.py` et `png.py` : les captures de même nom des deux parties comparées (`compare.py --shots`).
  Les bandes noires retirées (le portage montre une image 16:9 avec des bandes, PCSX2 du 4:3 : sur le premier
  trajet, 1280×960 recadré en 1280×720 côté portage), les deux ramenées à 640×448 (la taille d'image du jeu), puis :
  la luminosité moyenne de chacune, l'écart moyen (0-255) et la part de l'image qui diffère nettement (plus de 40 sur
  sa couleur la plus différente), et une image des trois côte à côte (PCSX2, portage, différence éclaircie) dans
  `results/<jeu>/shots/`, le tableau dans `results/<jeu>/shots.txt`. Pillow s'il est installé, sinon la bibliothèque
  standard (`png.py` lit et écrit les PNG avec zlib). Sur le premier trajet : écran titre 21 contre 82 de luminosité,
  88 % de l'image différente (le fondu) ; après l'écran titre, 89 % (l'écran titre contre le menu des modes).
- `games/sc3_pal/title_fade.route` : une capture toutes les 10 images depuis l'arrivée de l'écran titre jusqu'à
  120 images, puis Start, puis une capture 120 images plus tard. Pour comparer la courbe du fondu des deux côtés et
  savoir si l'appui à 60 images tombait trop tôt dans PCSX2.
- Premier essai bloqué : PCSX2 n'a écrit que 2 captures sur 14 (ses fichiers sont nommés à la seconde près, une
  capture demandée avant que la précédente soit écrite se perd), et `probe.py` attendait sans fin les captures
  manquantes. Corrigé : chaque capture est attendue avant la suivante (3 s au plus, sinon notée « never written »,
  la partie continue) ; les étapes d'un trajet partent de la fin de l'étape précédente, comme dans la recherche du
  portage, pour qu'une capture un peu longue ne décale pas les attentes suivantes ; le trajet prend une capture toutes
  les 20 images (t000 à t120) au lieu de 10.
- Deuxième essai (11/12) : les captures arrivent toutes dans PCSX2 (la plus longue à écrire : 1,5 s). Résultats :
  - le fondu : dans PCSX2, l'écran titre est encore noir 40 images après son arrivée (luminosité 1,9) quand celui du
    portage apparaît déjà (29,7) ; 80 images après, PCSX2 montre le logo sans le texte « Appuyez sur la touche Start »,
    le portage le montre déjà. Le fondu de PCSX2 a environ 40 images de retard : le mot d'écran passe à 0x6 avant la
    fin du chargement de l'écran titre, plus long dans PCSX2 (comme les autres chargements). Pas un bug du portage ;
  - mais Start ne fait toujours rien dans PCSX2 sur l'écran titre, même 192 images après son arrivée (texte affiché,
    appui tenu 20 images), alors que le même Start passe bien le film d'intro, et que dans le portage il ouvre le menu
    des modes. Le journal de PCSX2 (`~/.config/PCSX2/logs/emulog.txt`, lu en lecture seule) montre la manette virtuelle
    ouverte comme SDL-0 (« XInput Controller », 6 axes et 11 boutons : le nom que SDL lui donne) et le jeu qui passe
    la manette en mode analogique pendant l'écran titre (« DS2 Config Finished … AL: On - AB: Locked »). Piste : la
    manette virtuelle ne passe plus après ce changement de mode, ou l'écran titre attend autre chose. Test suivant :
    `games/sc3_pal/title_input.route` (Start tenu 30 images 240 images après l'écran titre, puis Croix).
  - corrigé au passage : le portage nomme une capture d'après la première image qu'il affiche après l'image demandée
    (`frame_003048.png` pour 3039 au début de l'écran titre), les captures sont donc renommées dans l'ordre.
- Troisième essai (`title_input.route`, 11/12), réglé : la manette virtuelle marche. Start tenu 30 images, 240 images
  après l'arrivée de l'écran titre : PCSX2 ouvre le menu des modes (0x7) 28 images plus tard (vu à l'écran par Harry).
  Dans PCSX2 l'écran titre n'écoute Start qu'au bout de 3 à 4 secondes (à 192 images, rien) : le jeu finit de charger
  derrière ; le portage l'écoute dès une seconde environ et change d'écran à l'image même de l'appui. De même, Croix
  tenu 30 images, 122 images après l'arrivée du menu des modes, ne fait rien dans PCSX2 (le menu finit d'apparaître)
  alors que le portage ouvre le livre « Solo ». Ce sont les chargements, plus courts dans le portage : pas des bugs.
- Leçons pour les trajets :
  - une attente fixe calée sur le portage tombe trop tôt dans PCSX2 : il faut une commande qui appuie et recommence
    tant que l'écran ne change pas (« press START until change », avec une limite), dans les deux parties ;
  - la recherche du portage relance le jeu depuis le démarrage à chaque appui (6 parties de 20 s environ pour ce
    trajet, plus le démarrage de Proton) : c'est long. À faire : garder le script d'appuis trouvé et le réutiliser
    tant que le trajet et l'exe du portage n'ont pas changé (une seule partie la fois suivante), puis les points de
    reprise (sauvegardes d'état) pour ne plus repartir du démarrage.
- Fait (11/12) :
  - `press START until change` (options `every N`, 30 par défaut, et `within N`, 3000) : appuie, puis recommence
    toutes les N images tant que le mot d'écran ne change pas. PCSX2 le suit en direct ; pour le portage, chaque
    nouvel appui demande une partie de plus (le portage, plus rapide, n'en demande en général qu'un). Le jeu prend un
    appui dans l'image où il le lit : le journal du portage peut montrer le changement d'écran à l'image même de
    l'appui, la recherche en tient compte. Vérifié sur un jeu simulé (changement immédiat ou 5 images plus tard).
  - Les appuis trouvés pour le portage sont gardés dans `results/<jeu>/route_cache/<trajet>.json` avec une empreinte
    de ce dont ils dépendent (le trajet, la carte, l'exe du portage, `built_from.ini`, les réglages) : tant qu'elle
    est la même, `port.py --route` fait une seule partie qui les vérifie ; sinon il cherche à nouveau.
  - `games/sc3_pal/solo_menu.route` : du démarrage au livre « Solo ». Ouvrir le livre ne change pas le mot d'écran
    (toujours 0x7) : cet appui-là est un appui simple, après 240 images pour que le menu ait fini de charger dans
    PCSX2 aussi. Il faudra un repère de plus que le mot d'écran pour les sous-menus (V2 : d'autres valeurs de la
    mémoire du jeu).
- Essai de `solo_menu.route` (11/12) :
  - `press START until change` marche des deux côtés : PCSX2 a pris le quatrième appui sur l'écran titre (environ
    90 images après son arrivée), le portage le troisième (60 images). Le film est passé au premier appui des deux
    côtés.
  - Les appuis gardés n'ont pas resservi : la vérification comparait la liste des appuis telle quelle, et un même appui
    y figurait deux fois (celui qui passe le film est aussi le premier essai sur l'écran titre). Le portage a donc tout
    recherché une deuxième fois (6 parties de plus) : l'ensemble a pris une douzaine de minutes. Corrigé (comparaison
    sans doublons).
  - La recherche du portage reste lente : chaque partie redémarre le jeu sous Proton (une vingtaine de secondes,
    démarrage de Proton compris). Pistes pour plus tard : repartir d'une sauvegarde d'état prise juste avant le
    dernier appui connu (le portage sait sauver et charger un état à une image donnée, `--save-state-at`,
    `--load-state`) ; ou une lecture en direct du portage (le moteur a déjà `LiveScriptInput`, un script d'appuis relu
    à chaque changement, que le portage SC3 n'expose pas encore ; ou le serveur PINE du moteur, BozoEngine#318).
  - Croix sur le menu des modes, 240 images après son arrivée : le portage ouvre le livre « Solo », PCSX2 non (sa
    capture montre le menu, les livres encore en mouvement). Test suivant, PCSX2 seul : `solo_cross.route` (10 s sur
    le menu, puis Croix trois fois, une capture après chacun).
  - Résultat de `solo_cross.route` : le journal de PCSX2 montre la cause, un bug du banc et non du jeu. Après une
    capture (1,5 à 2 s pour PCSX2 pendant lesquelles le jeu avance de 80 images), l'appui suivant était calculé sur
    l'image d'avant la capture : appuyé puis relâché aussitôt (« down CROSS frame 4040 », « up CROSS frame 4120 » à la
    même seconde), trop court pour que le jeu le voie. C'est aussi ce qui avait fait « ignorer » Start sur l'écran
    titre plus tôt (Start juste après une capture). Corrigé dans `route.py` : après une capture, la suite est calculée
    à la lecture suivante, sur l'image atteinte ; l'appui est tenu le temps demandé. Les conclusions d'avant sur
    « l'écran titre qui n'écoute Start qu'au bout de 3 à 4 s dans PCSX2 » sont donc à revoir : il a pris le 4ᵉ appui
    de `press START until change` (vers 90 images), appuis qui ne suivaient pas une capture.
    Vérifié après la correction (11/12, PCSX2 seul) : Croix ouvre le livre « Solo » au premier appui (vu à l'écran
    par Harry). La manette virtuelle et Croix sont donc bons ; l'écart « Croix ignoré dans PCSX2 » n'existait pas.
  - À regarder : sur le menu des modes, « Solo » est écrit en jaune dans PCSX2 et en blanc dans le portage (et les
    livres ne sont pas à la même place). Peut-être une animation prise à un autre moment (le choix qui clignote, les
    livres qui glissent), peut-être un vrai écart : à vérifier sur plusieurs images de suite.
- À regarder : l'écran titre du portage paraît plus clair et délavé que celui de PCSX2 sur la capture (luminosité 225
  contre 158, au même moment du jeu à quelques images près). Peut-être l'éclat animé du logo pris à un autre moment,
  peut-être un vrai écart de rendu (mélange, luminosité) : à vérifier sur plusieurs images de suite.


## Banc d'essai : le setup de référence, la VM pilotée en SSH, les points faibles (11/12)

**Le setup de référence (décision du 11/12).** Le banc ne prend en charge qu'un seul setup, celui sur lequel il est
développé et vérifié ; qui veut toutes ses fonctions utilise le même. Deux niveaux :
- le banc (comparer PCSX2 et le portage, trajets, captures) : Linux (X11 ou Wayland), Python 3.11 ou plus, le portage
  dans Lutris avec un runner Proton (GE-Proton par umu), PCSX2 en AppImage (`~/AppImages/pcsx2.appimage`) avec son
  propre BIOS ;
- la boucle automatique (compiler puis tester sans personne au clavier) : en plus, la compilation Windows du portage
  dans une VM WinBoat (Windows 11 dans Docker, image `dockur/windows` ; la façon la plus rapide de monter une VM
  Windows) avec MSYS2, pilotée depuis le host par SSH. On teste l'exe Windows que les joueurs lancent, compilé par le
  même compilateur que d'habitude (pas de version Linux du portage : Harry préfère compiler sous Windows).
Le guide d'installation pas à pas est dans le README du banc (`tools/bench/README.md`, section « The reference
setup »), en anglais.

**La VM pilotée en SSH (en cours de mise en place, 11/12).** Les termes : « host » = le Linux Mint de Harry, « VM » =
Windows dans WinBoat.
- Ce qui a été lu de WinBoat (`~/.winboat/docker-compose.yml`, en lecture seule) : `dockur/windows:6.05`, 6 cœurs,
  16 Go, Windows 11 en français, utilisateur `harry`. Les ports de la VM joignables depuis le host sont déclarés dans
  ce fichier (8006 web, 7148 le serveur de WinBoat, 7149 QMP, 3389 bureau à distance), tous sur 127.0.0.1 ; aucun ne
  permet de lancer une commande (le serveur de WinBoat n'a que des routes pour les applications, l'état, les icônes et
  sa mise à jour). Le dossier personnel du host est partagé avec la VM (`${HOME}:/shared`, vu dans Windows comme
  `\\host.lan\Data`).
- Les étapes données à Harry :
  1. host : une clé pour le banc, `ssh-keygen -t ed25519 -f ~/.ssh/winboat_bench -N "" -C "sc3-bench"`, sa partie
     publique copiée dans `~/sc3-bench/winboat_bench.pub` (fait) ;
  2. VM : Paramètres → Système → Fonctionnalités facultatives → **Afficher les fonctionnalités** (la liste en dessous
     ne montre que celles déjà installées : le client OpenSSH y est déjà) → **Serveur OpenSSH** → Ajouter (en cours
     d'installation) ; puis `services.msc` → OpenSSH SSH Server → démarrage automatique, Démarrer ; puis, dans
     l'invite de commandes en administrateur (pas MSYS2), la clé copiée depuis `\\host.lan\Data\sc3-bench\` vers
     `C:\ProgramData\ssh\administrators_authorized_keys` (droits limités aux administrateurs et à SYSTEM par
     `icacls ... /inheritance:r /grant *S-1-5-32-544:F /grant *S-1-5-18:F`, les SID marchant dans un Windows en
     français) et vers `C:\Users\harry\.ssh\authorized_keys` ;
  3. host : `~/.winboat/docker-compose.yml` sauvegardé (`docker-compose.yml.bak`) puis réécrit avec deux changements,
     `USER_PORTS: "7148,22"` (les ports que dockur fait passer à Windows) et `- 127.0.0.1:2222:22`, puis
     `sudo docker compose up -d` ;
  4. host : un `Host winboat` dans `~/.ssh/config` (127.0.0.1, port 2222, utilisateur harry, la clé du banc,
     `StrictHostKeyChecking accept-new`), puis `ssh winboat ver`, qui doit afficher la version de Windows sans mot de
     passe.
- Fait et vérifié le 11/12 : le serveur OpenSSH installé dans la VM (long à installer, par Windows Update), la clé
  copiée (« 1 fichier(s) copié(s) », icacls « 1 fichiers correctement traités »), le `docker-compose.yml` réécrit
  (`docker ps` : `127.0.0.1:2222->22/tcp` à côté des ports habituels de WinBoat, qui marche comme avant ; l'interface
  de WinBoat ne montre pas le redémarrage du conteneur), `ssh winboat ver` répond « Microsoft Windows [version
  10.0.26200.9711] » sans mot de passe.
- Sécurité : le port n'écoute que sur 127.0.0.1 (le host seul, jamais le réseau), la connexion est par clé. Une mise
  à jour de WinBoat peut réécrire son `docker-compose.yml` et retirer le port : le banc dira alors que la VM est
  injoignable, et il suffira de remettre les deux lignes.
- `tools/bench/build.py` (11/12) : la compilation lancée dans la VM par SSH puis installée dans le dossier du jeu.
  - Lu dans la VM par SSH : MSYS2 dans `C:\msys64` ; la compilation produit le dossier du jeu dans
    `C:\sc3\build-rae03\SC3` (`built_from.ini`, `disc.iso`, `packs`, `Play SC3.cmd`, `sc3.exe`, `sc3_build.json`,
    `sc3_symbols.txt`, `SCES_533.12`).
  - La section `[build]` de `games/sc3_pal.toml` : l'hôte SSH (`winboat`), le dossier de MSYS2, la commande (la même
    qu'à la main : la branche `rae-support` remise à jour puis `bash scripts/fork_build.sh`), le dossier produit, et
    les fichiers jamais copiés (`disc.iso`, `SCES_533.12`, `Play SC3.cmd`). Ces chemins sont ceux de Harry : chacun met
    les siens.
  - La commande passe par l'invite de commandes de la VM (pas de guillemets doubles dedans), avec `MSYSTEM` réglé sur
    l'environnement où se trouve g++ (UCRT64, sinon MINGW64) ; le journal de la compilation va dans
    `runs/sc3_pal/<date>-build/build.log`, une ligne affichée de temps en temps pour montrer qu'elle avance.
  - L'installation est tirée par le host (scp par le même SSH, pas par le partage `\\host.lan\Data` : une session
    SSH ouverte par clé n'a pas forcément accès aux partages réseau) : la liste des fichiers produits (taille, date)
    lue dans la VM par le `find` de MSYS2, seuls ceux qui diffèrent du dossier du jeu sont copiés (dates gardées),
    rien n'est supprimé. Le dossier du jeu est celui du jeu dans Lutris (`SC3 RAE 03`, celui où Harry joue).
  - `python3 build.py --check` (VM et MSYS2 seulement), `--no-install`, `--install`.
  - Premier essai (11/12) : tout marche. `--check` : « Microsoft Windows [version 10.0.26200.9711], MSYS2 UCRT64 ».
    La compilation : branche remise à jour, les six premières étapes de `sc3_build.py` sautées (rien à refaire), la
    compilation proprement dite en 19,2 s, 19,6 s en tout : seuls les fichiers changés sont recompilés, les
    20 minutes ne valent que pour une compilation complète (code du jeu retraduit, `recompile`). L'installation a
    copié 11 fichiers la première fois (les packs aussi : leurs dates différaient de la copie faite à la main), les
    suivantes ne copieront que ce qui change. Les lignes de la compilation s'affichent maintenant en direct
    (`--quiet` pour une ligne de temps en temps).

**Les points faibles du setup, à corriger (ordre : le SSH, puis les cœurs, puis ccache).**

| Point faible | Concerne | Correction |
|---|---|---|
| Une compilation complète (code du jeu retraduit) prend environ 20 minutes, la VM n'a que 6 fils sur les 16 du Ryzen 7 3800X (8 cœurs) ; une compilation ordinaire, elle, ne prend que quelques dizaines de secondes | le setup (config WinBoat) | fait le 11/12 : `CPU_CORES: "12"` dans `~/.winboat/docker-compose.yml` (fichier réécrit en entier, l'ancien gardé en `docker-compose.yml.bak`, puis `sudo docker compose up -d`). Sans risque pour la machine (le processeur gère sa température) ; le host garde 4 fils : ne pas compiler en jouant. Ne compte que pour les compilations complètes |
| Pas de cache de compilation : tout le code traduit du jeu (d'énormes fichiers C++) est recompilé | le setup (ccache dans MSYS2) et le portage (le script de compilation doit s'en servir) | à réévaluer : la compilation ne refait déjà que ce qui a changé (19 s au premier essai de `build.py`) ; ccache ne servirait qu'après un nettoyage ou une retraduction. Si le moteur doit changer sa façon de générer ce code, PR à part |
| Trois endroits à garder en phase : le dépôt dans la VM, le dossier du jeu sur le host, les scripts du banc | le banc | la commande de compilation du banc par SSH (ci-dessus) |

**Résultats du premier trajet (`games/sc3_pal/title.route`, 11/12).** Les deux l'ont suivi jusqu'au bout.
- Portage : Start à son image 3033 passe le film (écran titre 0x6 à 3039), Start à 3099 ouvre le menu des modes (0x7,
  « Choix du mode » : Solo, Combat VS, Magasin, Options) ; son script d'appuis : `3033:START/6,3099:START/6`.
  Quatre parties de recherche puis la partie finale, quelques secondes chacune.
- PCSX2 : Start à 3337 passe le film (0x6 à 3348), mais Start à 3408, 60 images après l'arrivée de l'écran titre,
  le laisse sur l'écran titre ; la capture à ce moment montre l'écran titre encore en train d'apparaître (luminosité
  moyenne 18 contre 60 dans le portage). Premier écart à étudier : le fondu d'apparition de l'écran titre et le moment
  où il accepte Start (fondu plus lent dans PCSX2, ou appui qui tombe trop tôt). Prochaine étape pour trancher : des
  captures toutes les 10 images pendant l'écran titre des deux côtés.
- Les captures n'ont pas la même forme : le réglage 16:9 du jeu est actif par défaut dans R-AE (le portage l'a noté
  dans `cards/screen_wide.txt` : 1), le portage montre donc une image 16:9 avec des bandes noires dans sa fenêtre
  1280×960 ; PCSX2 montre l'image du jeu en 4:3 (903×677). La comparaison d'images devra retirer les bandes et
  ramener les deux à la taille d'image du jeu.


## Banc d'essai : les trajets calés sur les écrans (11/12)

- L'outil reste entièrement en anglais (code, messages, README, fichiers de trajets) : il doit servir à tous, pas
  seulement aux francophones. Seule cette doc du fork est en français.
- `tools/bench/route.py` : un trajet est un fichier texte écrit une seule fois pour les deux parties, calé sur les
  écrans du jeu et non sur les numéros d'image (les chargements diffèrent) :
  `screen 0x6` (attendre cet écran, tout de suite s'il y est déjà ; `within N` : abandon après N images, 3000 par
  défaut), `wait 30` (laisser passer N images), `press START` (tenu 6 images ; `press CROSS 10`), `shot title` (une
  capture nommée, des deux côtés). Les trajets sont rangés à côté des réglages du jeu : `games/<jeu>/*.route`.
- PCSX2 suit un trajet en direct (`probe.py --route`) : PINE lit l'écran à chaque lecture, la manette virtuelle
  appuie, les captures prennent le nom donné. La partie s'arrête à la fin du trajet.
- Le portage ne se lit pas encore en direct (pas de serveur PINE dans le moteur) : `port.py --route` trouve l'image de
  chaque appui dans son propre journal, et relance le portage après chaque nouvel appui (en mode déterministe, les
  images avant un appui sont les mêmes à chaque fois ; une partie de menus prend quelques secondes). Une dernière
  partie prend les captures. Le script d'appuis du portage pour ce trajet est gardé
  (`results/<jeu>/port_route_pad_script.txt`) : il rejoue le trajet à l'identique.
- Limite connue : le script d'appuis du portage compte ses images finies, ses écrans le compteur du jeu ; quelques
  images d'écart au plus (premier écran à l'image 3 du portage, 0 dans PCSX2). Les attentes d'un trajet gardent de la
  marge.
- Premier trajet : `games/sc3_pal/title.route` (le film d'intro passé avec Start, l'écran titre, Start, puis une
  capture) : les numéros des écrans après l'écran titre ne sont pas encore connus, ce trajet sert à les découvrir.


## Banc d'essai : la manette virtuelle pour PCSX2 (11/12)

- `tools/bench/vpad.py` : une manette faite avec uinput du noyau (`/dev/uinput`) : un périphérique d'entrée, pas un
  événement de fenêtre, donc pareil sous X11 et Wayland. Bibliothèque standard seulement (les ioctl de uinput écrits
  d'après `uinput.h`, vérifiés contre l'en-tête du noyau). Ses propres identifiants USB (1209:5343, le vendeur de test
  de pid.codes) : PCSX2 est lancé avec `SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT=0x1209/0x5343`, il ne voit qu'elle
  (la vraie manette de Harry n'interfère pas) ; `SDL_JOYSTICK_ALLOW_BACKGROUND_EVENTS=1` (pas besoin que la fenêtre
  ait le focus). Codes de manette Linux (disposition Xbox) que SDL associe seul : Croix au sud, Rond à l'est, Carré à
  l'ouest, Triangle au nord ; gâchettes L2/R2 en axes, croix directionnelle en chapeau.
- Mise en place une seule fois sur le PC (si `python3 vpad.py check` le demande) : charger le module `uinput` au
  démarrage (`/etc/modules-load.d/uinput.conf`) et une règle udev qui donne `/dev/uinput` à l'utilisateur devant
  l'écran (`/etc/udev/rules.d/60-bozo-bench-uinput.rules`, `TAG+="uaccess"`). Les commandes sont affichées par
  `vpad.py check`. `python3 vpad.py test` appuie sur chaque bouton pendant 20 s.
- `probe.py --press FRAME:BOUTON[/IMAGES]` : un appui à une image du jeu (tenu 6 images par défaut).
  `--shots N,N` : des captures à ces images. Le port 1 de PCSX2 est lié à la manette virtuelle (`SDL-0`), le port 2
  vide, et sa capture d'écran est liée au bouton guide de la manette : ni clavier ni fenêtre au premier plan. Les
  captures vont dans `runs/<jeu>/<date>-pcsx2/shots/`, renommées `frame_N.png`.
- `port.py --shots N,N` : les captures du portage (`--capture-dir`, `--capture-frames` du portage), dans le `shots/`
  de sa partie (`frame_00000N.png` : ses images finies, quelques-unes de plus que le compteur du jeu au départ).
- Premier essai (11/12, `probe.py --frames 4000 --shots 3300,3600 --press 3400:START`) : tout marche. `/dev/uinput`
  était déjà accessible sur le PC (rien à installer). Start appuyé à l'image 3400 pendant le film d'intro (0xc) : le jeu
  passe à l'écran titre (0x6) à l'image 3402. Les deux captures sont prises par le bouton guide (903×677, la taille de
  la fenêtre) : 3300 noire (le début du film), 3600 l'écran titre. Reste à vérifier : Croix, Rond, Carré, Triangle au
  bon endroit (dans les menus, étape des trajets).
- Trouvé grâce à la capture : la console du PCSX2 du banc est en français (BIOS réglé ainsi), le portage en anglais
  par défaut. `games/sc3_pal.toml` met `SC3_LANGUAGE=fr` (la langue de la console du banc), sinon les captures ne
  se compareraient pas.


## Banc d'essai : l'outil rendu générique, branche `tools/bench` du moteur (11/12)

- La vérification du film de l'éditeur : avec `SC3_LOGO_FILM=1`, 0x1e dure 2222 images dans PCSX2 et 2174 dans le
  portage (-48 : le chargement du film, plus court) ; « Produced by NAMCO » 241 des deux côtés. La base est validée.
- Le banc est dans le fork du moteur : `tools/bench/` (branche `tools/bench`, faite sur `tools/ps2-memcard` car elle
  utilise `tools/memcard/ps2_memcard.py` ; à refaire sur `master` du moteur quand la PR des cartes sera fusionnée).
  En anglais, comme le reste du moteur ; `README.md` décrit chaque fichier et le premier résultat. Python 3.11 ou plus
  (lecture des `.toml`), bibliothèque standard seulement.
- Ce qui est propre au jeu est sorti des scripts dans un fichier de réglages par jeu, `games/<jeu>.toml`
  (`games/sc3_pal.toml` pour SC3, l'exemple ; un portage gardera le sien dans son propre dépôt) :
  - `[game]` : le nom, la clé (le nom des dossiers `runs/<jeu>/` et `results/<jeu>/`), le numéro du disque
    (`SCES-53312`, vérifié par PINE : une partie sur un autre disque s'arrête) ;
  - `[pcsx2]` : l'ISO ;
  - `[anchors]` : les adresses du compteur d'images et du mot d'écran ;
  - `[port]` : le programme, l'ELF et le disque à côté, le slug Lutris (vide : trouvé tout seul), la ligne du journal
    qui donne un nouvel écran (une expression régulière, en attendant le serveur PINE du moteur) ;
  - `[port.env]` : les variables du portage pour les réglages d'origine (les `SC3_...`).
  Les réglages du moteur (`PS2X_...`) et de PCSX2 restent dans les scripts : les mêmes pour tous les jeux.
- Chaque script prend `--game <nom ou fichier>` (par défaut le seul fichier de `games/`). Les résultats sont
  maintenant dans `results/sc3_pal/` et les parties dans `runs/sc3_pal/` (les anciens à la racine de `results/` et
  `runs/` restent tels quels).
- Les copies des scripts qui étaient dans `docs/fork/tools/bench/` sont retirées : la source est la branche du moteur.
- Vérifié après le remaniement (11/12) : le disque reconnu (`SCES-53312`), les dossiers `runs/sc3_pal/` et
  `results/sc3_pal/`, les mêmes écrans qu'avant. `compare.py` sépare maintenant les écrans du portage venus après la
  fin de la partie PCSX2 (le portage va plus loin dans le même nombre d'images, ses chargements étant plus courts :
  pas un écart) des écrans que PCSX2 aurait sautés (un vrai écart).


## Banc d'essai : les mainteneurs prévenus (BozoEngine#318, 11/12)

L'issue BozoEngine#318 (« Proposal: a PCSX2 comparison bench ») présente le banc aux mainteneurs : le but, la sonde
sur SC3, la manette virtuelle, le calage sur les écrans, la même carte mémoire (SoulCaliburIII_Recomp#111), la
comparaison d'images avec tolérance ; la partie générique viendrait dans BozoEngine (Python sous `tools/`, comme les
outils de capture). Un commentaire ajoute : Linux seulement, PCSX2 puis le portage l'un après l'autre, et la question
du petit serveur PINE dans le moteur (option de débogage, TCP local, PR à part, coupé par défaut). En attente de leur
réponse avant d'écrire ce serveur.

Ordre de travail retenu (11/12) : la vérification du film de l'éditeur ; le banc dans une branche `tools/bench` du
fork du moteur ; le fichier de réglages par jeu (tout ce qui est propre à SC3 sorti des scripts) ; la manette
virtuelle (appuis et captures de PCSX2) ; les trajets calés sur les écrans (jusqu'au menu principal d'abord) ; les
captures au même moment et un premier rapport ; les points de reprise ; le chien de garde.


## Banc d'essai contre PCSX2 : le portage lancé par le banc (11/12)

Les scripts du banc sont dans `~/sc3-bench` sur le PC. Depuis le 11/12 leur source est `tools/bench/` du fork du moteur
(branche `tools/bench`, partie de `tools/ps2-memcard`, voir plus bas) ; `~/sc3-bench` en est une copie, avec
`ps2_memcard.py` (`tools/memcard/`) à côté. Une comparaison d'un démarrage sans appui :

    cd ~/sc3-bench && python3 probe.py && python3 port.py && python3 compare.py

- `port.py` lance le portage comme Lutris le lance, sans rien installer et sans toucher au jeu de tous les jours :
  - il lit la configuration du jeu dans Lutris (le `.yml` du dossier `games` de Lutris : le programme, le préfixe, le
    runner, ses variables comme `GAMEID=umu-5`) ; le jeu est trouvé tout seul (celui dont le dossier contient
    `sc3.exe`), ou par `--lutris-game <slug>` ;
  - il lance `sc3.exe` (pas `Launch.bat`) avec umu, le lanceur que Lutris utilise pour les runners Proton
    (`runtime/umu/umu-run` de Lutris, avec `PROTONPATH` = le runner GE-Proton, `WINEPREFIX` = le préfixe), dans le bac à
    sable de la Flatpak de Lutris (`flatpak run --command=umu-run --env=... net.lutris.Lutris`). Un Lutris installé sans
    Flatpak est pris en charge aussi (umu lancé directement). La commande de suivi de Lutris (`prefix_command`, le
    script `lpm-winetrace` de Ludis) n'est pas utilisée ;
  - chaque partie a son dossier `runs/<date>-port/` : le dossier utilisateur du portage (`PS2X_USER_DIR`, vide : pas de
    `video.ini`, donc pas de pack HD), sa carte mémoire (`--card-dir`), son journal (`PS2X_LOG_FILE`), `run.txt` (la
    fiche de la partie : runner, carte, variables, `built_from.ini` du portage), `runner.txt` (les messages de Proton).
    Les chemins sont passés au portage en chemins Windows (`C:` dans le préfixe, `Z:` pour le reste) ;
  - les réglages d'origine par variables : `PS2X_DETERMINISTIC=1`, `PS2X_RENDER_SCALE=1`, `PS2X_TEXTURE_UPSCALE=off`,
    `SC3_MODERN_START=0`, `SC3_LOGO_FILM=1` (le film de l'éditeur, que le portage saute par défaut), `SC3_QUICK_SAVES=0`, `SC3_MOVIE_PACK=0`, `SC3_TTF_FONTS=0`, `SC3_WIDE_2D=0`,
    `SC3_WIDE_ZOOM=0`, plus `SC3_TRACE_SCENE=1` (les écrans dans le journal), `PS2X_NO_DIALOGS=1`,
    `PS2X_PAUSE_IN_BACKGROUND=0`, `UMU_RUNTIME_UPDATE=0`. Le 4:3 vient de la carte (vide : 4:3). Les packs du jeu
    (`packs/` : 2D, textures et modèles d'origine, ce avec quoi le portage dessine) restent : ce ne sont pas des packs HD ;
  - le portage se ferme seul à l'image demandée (`--quit-after`, 3000 par défaut). Au-delà de `--timeout` (900 s), seul
    le groupe de processus de la partie est arrêté (jamais `wineserver -k` : les autres jeux du préfixe continuent) ;
  - le résultat : `results/port_probe.txt`, les écrans avec le compteur d'images du jeu, au même format que
    `results/pcsx2_probe.txt`.
- `probe.py` (PCSX2) donne maintenant à PCSX2 une carte neuve à chaque partie (`runs/<date>-pcsx2/memcards/Mcd001.ps2`,
  le dossier des cartes de l'AppImage pointé dessus, le port 2 coupé) : vide par défaut, ou avec les sauvegardes de
  `--card`. Les deux scripts prennent la même `--card` (une carte `.ps2` ou un dossier de carte du portage) : les deux
  partent de la même carte. Les réglages de l'AppImage sont ceux du banc (sauvegarde d'origine :
  `PCSX2.ini.bench-backup`).
- `compare.py` : les deux côte à côte, écran par écran (calés sur l'ordre des écrans, pas sur le compteur), la durée de
  chaque écran dans chacun et l'écart ; dans `results/compare.txt`.
- Premier essai (11/12, carte vide des deux côtés) : tout marche du premier coup. umu se lance depuis la Flatpak
  (`steamrt4`, GE-Proton11-12, protonfixes de `umu-5`) ; les messages « Not sharing /usr/lib/lpm » et « unable to use
  parent for game drive » de `runner.txt` sont sans effet. En mode déterministe le portage ne suit plus l'horloge :
  environ 550 images du jeu par seconde, les 3000 images en 14 s (PCSX2 : 55 s).

  | Écran | PCSX2 (début, durée) | Portage (début, durée) | Écart |
  |---|---|---|---|
  | 0x0 | 0, 288 | 3, 92 | -196 (chargement) |
  | 0x1 | 288, 55 | 95, 18 | -37 (chargement) |
  | 0x22 | 343, 3 | 113, 3 | 0 |
  | 0x23 (carte) | 346, 68 | 116, 68 | 0 : la même carte vide, la même vérification |
  | 0x2 | 414, 151 | 184, 124 | -27 (chargement) |
  | 0x1d (logos) | 565, 249 | 308, 250 | +1 |
  | 0x1e (film de l'éditeur) | 814, au moins 2186 | 558, 72 | le portage saute ce film (réglage, voir plus bas) |
  | 0x31 (« Produced by NAMCO ») | absent | 630, 241 | |
  | 0xc (film d'intro) | absent (pas encore atteint) | 871 | |

  Premier écart trouvé par le banc : dans PCSX2 le mot d'écran reste à 0x1e jusqu'à la fin (image 3000), alors que le
  portage passe par 0x31 puis 0xc et joue le film. À regarder à l'écran des deux côtés (ce que PCSX2 affiche pendant
  0x1e) avant de conclure : bug du portage, ou même affichage avec un autre mot d'écran.
  Vu à l'écran (second passage de PCSX2) : pendant 0x1e, PCSX2 joue le film d'intro, et l'arrêt à l'image 3000 tombe à
  la fin du film. Le journal du portage n'a aucune ligne `[sc3:movies]` pendant son 0x1e (72 images) : le film n'y est
  pas joué ; il ne l'est qu'en 0xc, après « Produced by NAMCO » (0x31). Piste : le portage saute le film d'intro en
  0x1e (peut-être seulement en mode déterministe), puis le joue plus tard. Suite : les deux jusqu'à l'image 6000, et le
  portage une fois en temps réel (`port.py --real-time`, ajouté pour séparer un écart du mode déterministe d'un écart
  du portage).
- Jusqu'à l'image 6000 (11/12) : réglé. PCSX2 : 0x1e dure 2222 images (le film de l'éditeur, THX), puis 0x31
  « Produced by NAMCO » (241 images) et 0xc (le film d'intro). Le portage, en déterministe comme en temps réel (le même
  déroulement à une image près, 60 images/s en temps réel, 511 en déterministe) : 0x1e 72 images, puis 0x31 241 images
  (le même que PCSX2) et 0xc. L'écart vient du réglage **Publisher's logo** du portage (`SC3_LOGO_FILM`), coupé par
  défaut : le portage saute le film de l'éditeur. Ce n'est pas un bug ; le banc le met désormais (`SC3_LOGO_FILM=1`
  dans les réglages d'origine de `port.py`). À la prochaine comparaison, 0x1e doit durer pareil des deux côtés.
  L'écran 0x1e est donc le film de l'éditeur, 0xc le film d'intro (pas l'inverse, comme supposé au premier essai).


## Banc d'essai contre PCSX2 : la conception revue (11/12)

Trois tours de réflexion, puis chaque point repris. V1 : la première version ; V2 : ensuite ; V3 : plus tard.

**Les fondations (V1)**
- PCSX2 piloté par PINE : fait (la sonde).
- Les appuis : une manette virtuelle (uinput) pour PCSX2 (PINE n'appuie pas), autorisée une fois ; elle sert aussi de
  clavier virtuel pour les touches de PCSX2 (capture d'écran, dump du GS). Pour le portage : ses scripts d'appuis,
  à rendre relatifs aux écrans (un appui « 30 images après l'entrée dans l'écran 0x6 ») au lieu du numéro d'image.
- Le portage lancé par le banc : sous Proton (le runner GE-Proton de Lutris, préfixe `~/Games/soul-calibur-3`) avec ses
  réglages d'origine en variables (4:3, Standard, sans pack ni upscale, déterministe). Fait le 11/12 : `port.py`
  (section « le portage lancé par le banc » ci-dessus).
- Le calage sur les écrans et les compteurs du jeu : validé par la sonde.
- Une carte mémoire identique : l'outil d'import/export des cartes `.ps2` (SoulCaliburIII_Recomp#111), pour le moteur.
  Fait le 11/12, branche `tools/ps2-memcard` du fork du moteur :
  - `tools/memcard/ps2_memcard.py` (le banc ; copie dans `~/sc3-bench`) : `list`, `check`, `import`, `export`,
    `selftest`. Validé sur les cartes de Harry : ECC identique à celui de PCSX2 sur toutes les pages, aller-retour
    portage → carte → portage identique ; une carte faite par l'outil est lue par PCSX2 (les deux sauvegardes R-AE
    vues et chargées en jeu) ; la sauvegarde à 100 % de PCSX2 importée dans le portage se charge (tout débloqué, les
    touches de la sauvegarde avec : le jeu les garde dans la sauvegarde). La sauvegarde du portage d'avant ce test est
    dans `resurrected-arcade-edition/mc0.backup-20261211-184959`.
  - Pour les joueurs : l'onglet **Memory cards** de F2 (`runtime/libs/mc_image.cpp` pour le format, le même octet pour
    octet que le script ; `runtime/app/memcard_tab.cpp` pour l'onglet ; test `mc_image`, 85 tests passent). Côté jeu :
    `game.memoryCards = opt.cardDir` (`sc3_window.cpp`), à proposer après la PR du moteur. Dans le fork par
    `bozoengine-memory-cards.patch` (doc 02). Essayé en jeu le 11/12 : import et export fonctionnent ; les fenêtres
    s'ouvrent dans le dossier des cartes de PCSX2 (la fenêtre de Wine ne montre pas les dossiers cachés), les
    sauvegardes déjà sur la carte du portage sont cochées. Reste : ouvrir la PR du moteur, puis la ligne côté jeu.
- La vitesse : le portage aussi vite que le PC le permet (mode déterministe, il ne suit plus l'horloge) ; PCSX2 en
  vitesse illimitée, limité par son rendu (logiciel, le plus fidèle, pour les images ; matériel, rapide, pour le
  déroulement).
- La sûreté : chaque partie dans un dossier jetable (copie de la carte et des réglages) ; un chien de garde qui note
  un blocage ou un plantage (derniers appuis, état), relance et continue ; la fiche de chaque partie (versions du
  portage, du moteur, de PCSX2, BIOS, réglages).
- Le contrat moteur / jeu dès le départ : le moteur fournit le mécanisme, chaque portage déclare où lire son écran et
  son compteur, ses trajets, ses points de synchronisation.

- Les points de reprise (passés en V1 le 11/12, idée de Harry : aller droit à la section à revoir) : une sauvegarde
  d'état prise dans les deux au même moment du jeu (entrée du menu principal, début d'un combat), les parties
  suivantes repartent de là. PCSX2 sauve et charge par PINE ; le portage charge un état au lancement (le moteur sait
  le faire). Les deux formats ne se mélangent pas : un état par côté. Un état du portage devient illisible quand une
  nouvelle version change ce qu'il contient : le banc le refait seul en rejouant le trajet jusque-là.

**Les rapports (V1)**
- Les captures prises au même moment du jeu, la meilleure des quelques images voisines (PINE ne sait pas mettre en
  pause : pas de gel exact).
- Une carte des différences avec des cadres sur les zones ; les problèmes semblables regroupés (une texture absente
  sur 300 images = un rapport) ; un classement simple par gravité (écran noir, blocage, grande zone, le reste).
- Chaque problème reproductible : le script d'appuis jusque-là et une sauvegarde d'état du portage juste avant.
- Les détecteurs du portage relevés dans le même rapport (textures sans HD, surveillance des bugs, tas, erreurs).
- Le portage contre lui-même (deux passages identiques, comme DeterminismFight.bat) : une perte de déterminisme est un
  bug à part (le netplay en dépend).
- Une liste des différences connues (un fichier texte) ; une page HTML simple (côte à côte, carte des différences,
  comment reproduire).

**Ensuite (V2)**
- La première différence : les variables clés lues à chaque image dans les deux pendant la partie, la première image
  où elles s'écartent notée directement (plutôt qu'une recherche par dichotomie qui relance la partie).
- Les dessins comparés : le dump du GS de PCSX2 (`archive/pcsx2-oracle`'s `gsdump.py`) contre la liste de dessin du
  portage, par texture (le portage ne refait pas le GS primitive par primitive : on compare les textures utilisées).
- Les sons déclenchés lus en mémoire dans les deux (la file des demandes du pilote son), pas l'onde.
- Toute la mémoire comparée à un point de synchronisation, nommée par la table des symboles (le tas est le même des
  deux côtés depuis #317).
- Le hasard calé au début d'un combat (trouver où SC3 garde l'état de son générateur), pour les combats CPU contre CPU.
- Les balayages générés (chaque arène, personnage, costume, menu) et la carte de couverture.
- Les références gardées : PCSX2 ne rejoue que quand un trajet change ; les nuits suivantes, le portage seul.
- Le suivi d'une nuit à l'autre (nouveaux, corrigés).
- Sans PCSX2 : les tests d'endurance (des heures, des dizaines d'arènes : musique qui s'arrête, arène qui ne charge
  pas), le portage de base contre le portage en HD (pack de textures), les performances écran par écran.

**Plus tard (V3)**
- Les deux rendus de PCSX2 comparés entre eux, seulement sur un écran contesté (PCSX2 douteux là).
- L'avis enregistré depuis le rapport (vrai bug / normal) vers la liste des différences connues.
- Retrouver le commit fautif : demande de compiler chaque version (20 min dans la VM) ; seulement avec une compilation
  Linux rapide sur le PC.

**Écarté après réflexion**
- « Apprendre le bruit en faisant tourner PCSX2 deux fois » : PCSX2 est déterministe, deux passages donnent la même
  chose. Le vrai bruit vient du hasard du jeu qui n'est pas au même point dans les deux : à caler (V2), pas à masquer.

**Pour tous les jeux, pas seulement SC3 (deux passes de plus, 11/12)**
- Règle : n'importe quel portage, sans rien déclarer au départ ; chaque information ajoutée rend le banc plus précis.
- Générique : PINE et la manette virtuelle, les cartes mémoire PS2, le lancement du portage dans le mode de base du
  moteur (ses variables `PS2X_` communes), la comparaison des images et de toute la mémoire, les dossiers jetables,
  le chien de garde, les rapports, le suivi.
- Par jeu, dans un petit fichier de réglages : ses repères (écran en cours, compteur), ses trajets dans un langage
  commun du moteur (« quand l'écran vaut 0x6, attendre 30 images, START »), sa table des symboles (facultative).
- En option par jeu : le calage du hasard, les sons déclenchés (chaque jeu a son pilote son ; sinon le volume au fil du
  temps, à vitesse normale), les balayages.
- Les repères en trois niveaux : aucun (alignement sur la ressemblance des images), découverts (un outil cherche dans la
  mémoire, pendant un démarrage dans PCSX2, les valeurs qui changent pile aux changements d'écran, un humain confirme),
  déclarés par le portage.
- Les appuis ne sont pas exacts à l'image près dans PCSX2 (la manette virtuelle peut tomber une image avant ou après) :
  les comparaisons au coup près se font sans appui en cours de jeu (combats CPU contre CPU, démos d'attente que le jeu
  joue seul, départ d'un point de reprise de PCSX2 juste avant).
- Vérifications avant de comparer : le même disque et le même exécutable des deux côtés (pas USA contre PAL, pas SC3
  contre R-AE), le même mode vidéo (PAL 50, PAL60, NTSC). Chaque référence garde sa version de PCSX2 (à refaire après
  une mise à jour de PCSX2).
- Rien n'est partagé par le banc : BIOS, ISO et captures restent sur la machine de chacun.
- Une commande d'accueil pour un nouveau jeu : vérifie PCSX2, le BIOS, le disque, la manette virtuelle, puis lance la
  découverte des repères.
- La partie émulateur interchangeable (BozoEngine fait aussi du PS1, que PCSX2 ne fait pas).
- **Linux seulement** (décision du 11/12) : rien n'est fait pour Windows. La manette virtuelle reste une pièce à part
  (le seul endroit lié au système) : si les mainteneurs veulent Windows, ils l'écriront eux-mêmes (ViGEm).

**Cible : Linux, Lutris et l'AppImage de PCSX2 (dernière passe de vérification, 11/12)**

Les outils de départ : Linux, Lutris (le portage sous Proton, son runner GE-Proton) et PCSX2 en AppImage, tous libres,
gratuits et faciles à installer ; le banc sert d'abord au fork. Chaque point de la conception revu avec cette cible :
- Lancer le portage : avec le runner que Lutris a installé et le préfixe du jeu, lus dans la configuration du jeu dans
  Lutris (ou donnés une fois dans un fichier de réglages du banc). Lutris étant en Flatpak ici, le portage se lance
  dans le bac à sable de Lutris (`flatpak run --command=...`), où son runner marche sans rien installer d'autre. Les
  variables du moteur (`PS2X_...`) passent telles quelles à travers Wine. La version Linux native du portage n'est pas
  utilisée : on teste ce que les joueurs jouent.
- Ne rien toucher au jeu de tous les jours : chaque partie du portage a son propre dossier utilisateur jetable
  (`PS2X_USER_DIR`, que le moteur connaît déjà) avec une copie de la carte mémoire ; le préfixe et `SC3 RAE 03` ne sont
  que lus. Arrêter le portage : seulement son propre processus (pas un `wineserver -k` qui couperait d'autres jeux).
- Les appuis du portage : ses scripts d'appuis (`ScriptInput`, ou `LiveScriptInput`, un fichier relu à chaque
  changement) ; une manette branchée n'est pas lue quand un script est donné. La manette virtuelle (uinput) ne sert
  qu'à PCSX2, dont les réglages du banc la lient à son seul Pad 1 (ta vraie manette n'interfère pas).
- Les deux l'un après l'autre, pas en même temps : la comparaison se cale sur les écrans du jeu, pas sur l'heure. PCSX2
  d'abord (ses relevés deviennent des références), puis le portage. Plus de manette virtuelle vue par les deux, plus de
  partage du processeur et de la carte graphique.
- Lire l'état du portage pendant sa partie : il n'a pas de PINE. Amélioration retenue : un petit serveur PINE dans le
  moteur (option de débogage), en TCP sur la machine (comme le PINE de PCSX2 sous Windows ; Wine fait passer le TCP
  vers Linux). Le même code du banc lit alors les deux (écran en cours, compteur, mémoire, sauvegarde d'état), et les
  appuis du portage peuvent se caler sur les écrans en direct. Générique : utile à tous les portages.
- PCSX2 : AppImage, réglages à part dans `~/.config/PCSX2` (ceux de la Flatpak intacts), version figée (pas de mise à
  jour automatique), BIOS du joueur. Sous X11 comme sous Wayland : aucune commande propre à un bureau.
- Les cartes mémoire : celles du portage sont des dossiers dans le préfixe (`.../AppData/Roaming/SoulCaliburIII_Recomp/`
  `resurrected-arcade-edition`), celles de l'AppImage des `.ps2` dans `~/.config/PCSX2/memcards` : l'outil d'import /
  export passe de l'une à l'autre.
- Le reste de la conception reste valable tel quel (repères, rapports, V2, V3).

**Règle de licence (11/12, à respecter pour tout le banc et l'outil des cartes)**
- BozoEngine est sous licence MIT et sa doc exige qu'aucun fichier ne vienne d'un émulateur (PCSX2, DuckStation…).
  Donc : **ne jamais copier de code de PCSX2 ni d'un autre outil sous GPL** (mymcplus, …) dans le moteur, le portage
  ou les outils.
- Permis : piloter PCSX2 de l'extérieur par son protocole PINE (notre client est écrit par nous) ; écrire nous-mêmes un
  serveur PINE dans le moteur d'après la description du protocole ; écrire l'outil des cartes mémoire d'après la
  description publique du format des cartes PS2.
- Les boutons HD (Input Prompts de Kenney, CC0) et les polices modernes (EB Garamond, BIZ UDPMincho, Della Respira, SIL
  Open Font License, licences jointes) restent compatibles : ce ne sont pas du code d'émulateur, et leurs licences
  permettent de les distribuer avec le projet.



## Banc d'essai : l'arrêt au premier écart, les frames sautées, les étiquettes des captures (14/12)

- Les enregistrements faits avant le 14/12 (`partie1`, `partie2`) l'ont été sans la ligne `skip` : le rejeu tirait un
  autre adversaire (Xianghua au lieu de Sophitia). `port.py --record` applique maintenant les lignes `skip` du
  `state.txt` (« record: skipped as in the replays »). `partie3` (Kilik) est le premier enregistrement valable.
- Curseurs des menus : les mots trouvés dans la mémoire allouée sont relus à travers un pointeur statique (début de
  `.data` à la fin de l'ELF), sous la forme (pointeur, décalage) ; 8 essais au plus (`CURSOR_TRIES`).
- Alertes en direct : chaque ligne du rapport est affichée dès qu'elle est écrite (avant : seulement à la fin, une
  demi-heure plus tard).
- Captures de PCSX2 prises une frame trop tôt (relevé : toujours -1 par l'horloge des combattants) : prises
  maintenant quand PCSX2 joue la frame du portage elle-même.
- L'horloge des combattants revient à 0 à chaque nouvelle action : un retour à 0 une frame plus tôt d'un côté faisait
  croire à un écart de 50 à 100 frames, et le banc avançait PCSX2 d'autant (combat cassé, run 344 à la frame 3026).
  Seuls les écarts de 4 frames au plus sont rattrapés (`CLOCK_MOVE`).
- L'horloge ne suffit pas : run 344, image 10 (frame 2984), même horloge des deux côtés mais poses différentes. Le
  combat avait déjà divergé.
- Nouveau (14/12) : lignes `check ADRESSE OCTETS` dans `state.txt` (pour SC3 : 0x4b9f80 et 0x4d7700, 0x1000 octets
  chacune : le début des deux combattants, l'horloge, la file d'actions de l'ordinateur à 0x4d8050). La troisième
  passe du portage relève ces blocs à chaque frame du combat ; avec `--stop-on-divergence`, PCSX2 est comparé à
  chaque frame suivie et le rejeu s'arrête à la première différence (hors derniers bits des flottants et signes de
  zéro), avec les adresses en cause et la mémoire de PCSX2 dans `ram/pcsx2_diverged_F.bin`.
- Frames sautées : si la mémoire de PCSX2 est celle du portage une ou deux frames avant, PCSX2 n'a pas joué une frame
  de logique ; elle est rattrapée tout de suite, chaque frame avec son état aléatoire (avant : au moment suivant
  seulement, ce qui cassait le round 2 vers la frame 2930).
- Captures étiquetées par la mémoire des combattants (« the SAME as the port's », « the port's of frame N »,
  « DIFFERENT ») au lieu de l'horloge.
- À FAIRE : repartir d'une sauvegarde d'état PCSX2 prise avant le point de rupture, pour ne pas rejouer depuis le
  début à chaque essai (méthode : arrêt au premier écart, correction, relance, le point de rupture repoussé à chaque
  fois).


## Banc d'essai : protocole pour trouver le `state.txt` d'un autre jeu (idée du 14/12, après SC3)

L'outil est générique ; ce qui est propre à chaque jeu, c'est son `state.txt`. Pour SC3, le trouver a pris le plus de
temps. Presque tout a été trouvé par la même méthode (deux passes du portage avec une seule chose changée, mémoires
comparées) : elle peut devenir un outil (par exemple `discover.py --state`) qui propose un `state.txt` à vérifier.

1. Frames et écrans : `discover.py` le fait déjà.
2. Manette (`pad`) : le mot qui change exactement aux appuis d'un enregistrement.
3. Aléatoire (`random`) : deux passes avec une graine différente ; les zones qui diffèrent juste après sont l'état
   aléatoire.
4. Brassage pendant les attentes (`skip`) : le nombre d'appels de chaque fonction par frame sur deux passes ; celle
   dont le compte change d'une passe à l'autre brasse au rythme de la machine.
5. Horloge d'un combat ou d'une phase de jeu (`clock`) : un mot qui augmente de 1 à chaque frame de logique et revient
   à 0 au début d'une phase.
6. Blocs comparés (`check`) : les zones écrites à chaque frame pendant le jeu et qui changent avec les entrées du
   joueur.
7. Validation : deux rejeux du portage identiques, puis un rejeu PCSX2 sans écart.

Restent des cas particuliers à regarder à la main (pour SC3 : les numéros de l'adversaire tiré, à 0x4d77e0 et
ailleurs). À faire une fois SC3 fini, avant un deuxième jeu.


### Relevé des registres flottants aux écritures (21/12, soir)

- A134 (partie3, attente de 900 frames à 4096) : PCSX2 n'est déjà plus dans la même manche ; l'attente est une suite
  des écarts de flottants donnés avant (1878 écarts hors changements de phase), pas un défaut du banc.
- A135 (partie4 entière, sans tolérance) : 1623 écarts donnés (derniers bits des flottants de la caméra 0x4d98c0 à
  partir de 1405), puis divergence à 3704. Les lectures de manette sont toutes justes (2208 sur 2208) ; les espacements
  différents d'un appui à l'autre suivent le décalage des frames, ils ne sont pas la cause.
- Moteur (branche bench) : `PS2X_WRITE_WATCH_REGS=1` écrit, à chaque écriture surveillée, l'accumulateur et les 32
  registres flottants du portage.
- Banc : `replay.py --store-regs ADDR@FRAME:FN-FIN` relève les registres flottants à chaque écriture du mot, côté
  PCSX2 (trace d'instructions) et côté portage, aligne les écritures par leurs valeurs et nomme, à la première écriture
  qui diffère, les registres qui diffèrent. La remontée l'ajoute d'elle-même à son étape de trace quand la fonction
  tracée est celle qui écrit le mot.
- Le banc compile lui-même le portage du banc (`build.py`, par SSH dans la VM) : pas de compilation à la main.
- Premier essai : 0x4bb844 de partie4 à 2002 (écrit par 0x1e2480, `swc1` en 0x1e2484 : bbfad140 chez PCSX2,
  bbfad100 chez le portage).


### Remontée automatique, 20/12 (matin)

- Les problèmes trouvés en partant du démarrage, tous corrigés dans le banc : relâchement des boutons par PINE (directions), mauvais points d'arrêt (enregistrés après une longue attente de phase ; supprimés près d'un décrochage ; un point d'où la partie décroche tout de suite est écarté et le test refait), un ordre d'arrêt resté en attente dans la file, l'écart plus ancien remonté en premier (ordre : écart recopié, décrochage, puis mot noté), plus aucune recopie depuis le portage pendant une remontée (sauf à un changement de phase), la frame d'après prise quand la remontée s'arrête sur le mot lui-même.
- Les états du portage sont complets : vérifiés contre la passe entière 30 puis 500 frames après (0x4bc124 n'était pas un défaut d'état : l'intro démarre 2 frames plus tôt dans PCSX2, le portage écrit la même valeur 20,0 à 1293).
- Première remontée de bout en bout (lancée seule par celle de 0x4ba0d8 à 1424) : 0x4d9910 / 0x4d9920 (PCSX2 1f800000, portage 0) écrit à 1365 par la fonction 0x1e4ef0 (appelée de 0x1dbd28), qui lit 0x473e10 et ses copies 0x4f7e0c… : le compteur de vblanks depuis le démarrage (PCSX2 2278, portage 1353). L'écart vient du temps que chaque côté a mis pour arriver là (chargements plus longs dans PCSX2), pas d'un calcul. La remontée s'arrête désormais d'elle-même sur un compteur de temps (state.txt).
- À décider : faire terminer les chargements du portage aux mêmes frames qu'une PS2 (A2, disque), ou donner ce compteur depuis le portage (essayé le 16/12 : le banc perdait sa place).

- 20/12 après-midi : l'écart de 1424 (indicateur d'entrée du combattant 1, 0x4ba0d8, octet 0x4ba0da) remonté jusqu'à la fonction 0x1b2160 (appelée de 0x1d6028), qui écrit 1 dans le portage et 0 dans PCSX2 à partir des mêmes 267 mots lus ; mots calculés du compteur de vblanks (0x4d9910, 0x4d9920) donnés comme compteurs de temps ; écritures d'un octet prises en compte par la remontée.

## Attente d'affichage (PS2X_LOCKSTEP_HOLD) et films

Avec `PS2X_LOCKSTEP=1` et `PS2X_LOCKSTEP_HOLD=1` (réglages par défaut de `port.py`, enregistrements compris), la première image publiée par une image du jeu attend que la fenêtre ait affiché la précédente : chaque capture est l'image de sa propre trame. Les images d'un film (`setBackdrop`) et une seconde publication dans la même image du jeu n'attendent pas, et la fenêtre n'attend pas la fin d'une image pendant que le jeu attend l'affichage. Sans ces règles, les films tournaient à une image par seconde, noirs et muets (26/12, A517 à A525).
