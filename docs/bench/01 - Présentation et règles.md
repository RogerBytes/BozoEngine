# Banc d'essai : présentation et règles

Documentation du banc de comparaison avec PCSX2 (`tools/bench`), reprise de la doc « 14 - À faire » du fork du portage SC3 (le 26/12/2026). Les exemples viennent de SC3 (R-AE 0.3 PAL), premier jeu passé au banc ; le journal propre à SC3 reste dans le fork du portage (« 18 - Banc, journal SC3 »).

## Banc d'essai automatique : le portage comparé à PCSX2 (idée du 11/12, après les PR)

But : faire jouer le même jeu sur PCSX2 et sur le portage, sans personne, toute la nuit, et lire le matin un rapport des
écarts (affichage, son, état du jeu), pour trouver les bugs et mesurer, sans avoir à jouer.

- **Les parties, fabriquées par le banc, pas enregistrées à la main** (pas des dizaines d'heures de jeu) :
  - des « briques » de navigation écrites une fois (aller en Versus, choisir le personnage N et le costume M, l'arène K,
    lancer le combat, visiter un écran des options, de la galerie, des Chroniques, de la boutique…), assemblées par le
    banc pour toutes les combinaisons (personnages × costumes × arènes) ;
  - des combats courts : l'ordinateur contre l'ordinateur, KO en un coup (les triches), l'arène, les effets et le KO
    montrés en quelques secondes ;
  - une carte mémoire à 100 % (tout débloqué) au départ ;
  - à faire à la main seulement : la sauvegarde complète et un contrôle rapide que chaque brique tombe sur le bon écran.
- **Les mêmes appuis des deux côtés** : les scripts de manette du portage (et `RecordInput`, #314), convertis au format
  « Input Recording » de PCSX2.
- **Calage sur le jeu, pas sur l'horloge** : le compteur d'images et la scène du jeu lus des deux côtés (PCSX2 : sa
  mémoire par le protocole PINE ; le portage : ses relevés), les comparaisons faites au même moment du jeu.
- **Ce qui est comparé** :
  - l'image : captures à la résolution d'origine, sans pack HD, côte à côte, avec un seuil (le rendu n'est jamais
    identique au pixel près) ;
  - le son : ce que chacun joue, enregistré (PCSX2 en WAV, le portage depuis son mélangeur), découpé autour des moments
    clés (Perfect, KO, menus) : un silence d'un côté et un son de l'autre est signalé (le bip du Perfect l'aurait été) ;
  - l'état du jeu : quelques valeurs de la mémoire (vie, scène, chrono) : un écart de logique se voit.
  - Limite : le calage n'est jamais parfait (une marge de temps, des fausses alertes à trier le matin).
- **Sous Linux (X11 ou Wayland)** : le banc en script natif ; PCSX2, l'AppImage du banc ; le portage, l'exécutable
  Windows lancé par le Proton et l'umu du banc dans le préfixe du banc, qui écrit captures, son et relevés dans son
  dossier utilisateur lus depuis Linux. Rien à installer sur le système hormis Docker, Git, Python et `pactl` (voir
  « 02 - Fonctionnement de l'outil », installation actuelle).
- **Pour tous les jeux** : le cœur générique, à proposer à BozoEngine (`tools/`) une fois qu'il a trouvé de vrais bugs
  sur SC3 ; chaque portage ne fournit qu'un petit fichier (où sont le compteur d'images, la scène, les valeurs à
  surveiller, ses briques). Utile ensuite à Way of the Samurai 1 et 2 sur BozoEngine.
- **Ordre** : après les PR, avant la chasse aux bugs (costumes, flou du Labyrinthe dans toutes ses versions, flammes
  d'Inferno, explosion de Nightmare, brouillard de la sélection, arène, musique).


### Méthode (25/12)

- Aucune valeur ajustée pour faire coller les résultats : chaque élément d'un modèle (lecteur, délais, coûts) repose sur un événement mesuré dans PCSX2, avec son cycle exact.
- Si un résultat ne colle pas, on cherche la cause ; on ne la compense pas par une constante (les délais de fin de lecture de 1,15 puis 1,40 trame ont été retirés pour cette raison).
- Pendant les chargements, situer chaque mesure par rapport aux vsyncs de PCSX2 (événement `vsync` du journal) et non par la trame du banc : le compteur du jeu n'aligne pas les deux côtés à la vsync près.
- Avant de conclure sur un test, vérifier qu'il a tourné avec le bon code : moteur poussé sur `github/bench` et rebâti, aucun `queue/stop` en attente, sc3.exe bien arrêté entre deux tests.
- Une explication non confirmée par une mesure est écrite « hypothèse » dans la doc, jusqu'à la mesure qui la confirme ou l'écarte (la piste sceCdSync(0) de la latence de fin de lecture, écrite comme probable, était fausse).
- (26/12) Pour un écart d'un domaine que PCSX2 imite (lecteur CD, manette, vsync, DMA, SIF), lire d'abord son code dans le fork (`pcsx2/CDVD/CDVD.cpp` pour le lecteur, etc.), reproduire ses règles dans le moteur (branche bench), puis vérifier par un seul test court. La mesure à l'aveugle (bissection d'un mot sur plusieurs tests) ne sert que là où le code ne répond pas, par exemple les modules de Sony qui tournent tels quels sur l'IOP (la nuit du 25 au 26 : une dizaine de tests de 20 minutes pour situer un seul écart).
- (26/12) Pour le code du jeu (programme compilé, sans noms) : partir des fonctions déjà nommées (liste des symboles du jeu), désassembler la fonction qui décide (`tools/elfdis.py` ou équivalent) et en tirer le mot de mémoire ou la condition en cause ; puis un seul test ciblé sur ce mot (`--cause-when ADRESSE@TRAME` : qui l'écrit et quand, de chaque côté). Exemple : l'attente avant une lecture CD de SC3 se réduisait à sceCdSync (0x4298e0), « occupé » tant que le mot 0x577ef4 n'est pas remis à 0 par la fin de lecture de l'IOP : un test au lieu d'une bissection.
- Ordre à suivre pour tout écart : 1) les causes déjà connues, par le test le moins cher ; 2) le code (PCSX2 s'il imite le domaine, sinon le code désassemblé du jeu ou du module IOP) ; 3) un seul test ciblé ; 4) la règle reproduite dans le moteur, derrière un réglage `PS2X_*` du banc ; 5) un test court de vérification.


## Banc d'essai : règles de l'outil (validées le 14/12)

1. **Référence.** PCSX2 fait foi par défaut. Exception : un écart connu de PCSX2 lui-même (ses propres frames lentes,
   par exemple), noté dans le `state.txt` du jeu avec sa justification.
2. **Aides données à PCSX2.** Le banc n'aide que pour ce qui dépend de l'environnement : l'aléatoire, et le minutage
   (chargements, compteurs de temps, tops d'écran). Jamais pour la logique du jeu. Chaque aide apparaît dans le
   rapport.
3. **Zone comparée.** À chaque frame : les blocs `check` (les combattants pour SC3). À l'arrêt : analyse automatique
   de toute la mémoire des deux côtés, l'état du jeu (valeurs de ses données) listé en premier.
4. **Méthode.** Comparaison mémoire frame par frame, arrêt au premier écart, recherche de la cause plutôt que masquage.
   Quand l'écart vient du portage, on corrige le portage (option de banc inactive sans variable d'environnement si
   c'est une question de banc, correction normale sinon). Les images servent à confirmer, pas à juger.


### Banc sans tolérance (21/12)

Par défaut, le banc ne laisse plus rien de côté : les nombres à virgule sont comparés exactement, aucun mot n'est
« noté » sans être un écart. Depuis le 26/12, l'état du hasard n'est plus donné en cours de partie (la copie au
premier appui est retirée) : la graine de l'enregistrement, fabriquée par le portage à son démarrage à partir de
compteurs de temps, est gardée à côté de l'enregistrement (seed.txt) et donnée à PCSX2 à l'instruction qui la
fabrique (lignes `seed` du state.txt) ; les deux côtés tirent ensuite le même hasard d'eux-mêmes. C'est la seule
chose que le portage donne à PCSX2. Restent donnés comme synchronisation, et écrits dans le
rapport : l'état de début de phase, les compteurs de temps (le temps des chargements diffère :
sans eux, les compteurs des combattants s'écartent dès 1382, après l'attente de phase de 1377). Les adresses de
deux tas différents ne sont pas comparées entre elles ; les mots de chargement (un pointeur d'un côté, 0 de
l'autre, ou les mots « loaded » de state.txt) sont listés mais pas remontés en premier, et une ligne CHECK sort
s'ils apparaissent loin de toute pression ou changement de phase. `--tolerant` redonne l'ancien comportement,
seulement pour comparer avec un ancien test.

Défauts du banc corrigés le 21/12 :

- remontée décalée d'une frame (mémoire copiée au début de la frame, écart relevé après elle) ;
- valeurs du portage écrites dans PCSX2 avant sa copie de mémoire (la remontée comparait deux valeurs égales) ;
- lectures de manette pendant les frames de rattrapage d'une phase comptées comme fausses ;
- points de reprise enregistrés après des valeurs données (passes de remontée) : reprises faussées à 1514 et
  1809 ; plus de point de reprise après un écart donné, et les passes qui donnent des valeurs ont les leurs ;
- un pointeur vers le même objet (même contenu) n'est plus suivi ;
- un écart de temps (valeurs du portage d'une frame voisine) n'arrête plus une passe de remontée ;
- une valeur copiée depuis le scratchpad est suivie jusqu'à sa case d'origine (PCSX2 du banc : source des copies
  fromSPR dans le journal) ;
- une valeur mise à jour au même rythme des deux côtés, avec un décalage constant, est reconnue comme un écart
  de temps ; les compteurs qui gardent ce décalage sont cherchés dans la mémoire et essayés.

Résultats : jusqu'à 1600 (partie3) et 2000 (partie4), le seul écart restant est un dernier chiffre de nombres à
virgule dans le bloc 0x4d98c0 (partie3 dès 1303, partie4 dès 1405). La fonction qui l'écrit (0x102fd0) calcule
comme PCSX2 (instructions tracées : multiplications, sommes et madd arrondies vers zéro, comme le moteur avec
l'arrondi console). L'écart vient d'une de ses entrées : 0x4c0b90, une valeur d'animation calculée chaque frame
dans le scratchpad (0x700021a0) et recopiée en mémoire toutes les 3 frames, une frame plus tôt dans PCSX2 ; le
compteur 0x46f1f0 garde ce décalage (trouvé et gardé par le banc dans auto_timers.txt). Avec lui, 0x4c0b90 est
identique ; l'écart de 1303 reste, la remontée continue sur l'entrée suivante.

Le PCSX2 du banc est maintenant dans son propre dépôt (RogerBytes/pcsx2-bench, branche bench-pine) : GitHub
coupait d'eux-mêmes les workflows du fork. Seule la compilation Linux du banc y reste, qui publie la release.


### Critères de réussite (21/12)

Une étape n'est déclarée finie que lorsque son critère est atteint et vérifié.

- **Remontée automatique finie** : partie d'un écart de combat, elle arrive seule au calcul en cause, sans aucun
  lancement à la main hormis le point de départ et sans que la file se vide ; vrai sur partie3 et sur partie4.
- **Correction du moteur (arrondis) réussie** : les écarts de 1424 et 1468 (partie3) disparaissent sans aucune
  tolérance ; les images restent identiques à PCSX2 ; aucun nouvel écart n'apparaît plus tôt ; pas de ralentissement
  visible du jeu.
- **Points de sauvegarde après une attente de phase corrigés** : une reprise à 1420 retrouve le même écart à 1424,
  sans place perdue (A087) ; les étapes d'une remontée repartent de moins de 30 frames avant leur cible.
- **Banc 1.0** : définition à fixer ensemble.


### Enregistrer une partie pour le banc (demandé le 21/12)

- **Option du moteur, pour n'importe quel jeu** : un mode qui enregistre les entrées du joueur image par image (base :
  l'enregistreur `RecordInput` du moteur, `bozo/libs/pad.h`) pour pouvoir reproduire un problème sur le banc. Nom à
  choisir (par exemple « mode banc » / `PS2X_BENCH_RECORD`). Ce mode coupe tout ce qui écarte le jeu de son
  fonctionnement d'origine, comme dans PCSX2 : améliorations propres au portage (upscale, 60 images/s, 16:9,
  interface moderne, triches, raccourcis de chargement), pour que l'enregistrement se rejoue à l'identique des deux
  côtés.
- **Interface du banc** (point C7) : une option « Enregistrer une partie » qui lance le jeu dans ce mode et sauve
  l'enregistrement là où le banc le reprend (aujourd'hui : `port.py --record <nom>` en ligne de commande).
- Une PR vers le moteur pour l'option, une fois la façon de couper les améliorations définie par jeu.
