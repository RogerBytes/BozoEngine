# Banc d'essai : le PCSX2 du banc

Documentation du banc de comparaison avec PCSX2 (`tools/bench`), reprise de la doc « 14 - À faire » du fork du portage SC3 (le 26/12/2026). Les exemples viennent de SC3 (R-AE 0.3 PAL), premier jeu passé au banc ; le journal propre à SC3 reste dans le fork du portage (« 18 - Banc, journal SC3 »).

Aujourd'hui (1er janv. 2027) : le PCSX2 du banc est dans son propre dépôt, `RogerBytes/pcsx2-bench` (branche
`bench-pine`), qui publie une AppImage ; le banc télécharge la dernière publiée (`fetch_pcsx2.py`). Prévu (feuille de
route, M2) : nos ajouts rangés dans leurs propres fichiers, avec des prises d'une ligne à notre nom dans le code de
PCSX2 (pour limiter les conflits) ; un workflow qui les réapplique sur chaque nouvelle version de PCSX2 et publie une
release tout seul ; le banc sur une release fixée, changée seulement par décision, avec une non-régression. Les
sections qui suivent sont l'historique.

### PCSX2 du banc (fork RogerBytes/pcsx2, branche `bench-pine`) — à faire

Fait (20/12) : PINE 0x20-0x2D (0x28-0x2B : avancer jusqu'à ce qu'un mot vaille X, plusieurs plages lues et écrites par un fichier ; 0x2C-0x2D : écritures surveillées dans PCSX2, journalisées dans un fichier sans pause, par les points d'arrêt mémoire de son recompilateur ; états non compressés et son coupé par réglages) ; avant : 0x20-0x27 (mémoire entière vers un fichier et retour, avance d'exactement N frames, compteur de
frames, sauvegarde et chargement d'état synchrones, pression de manette directe, image d'une frame dans un fichier).
Ordre : valider la première AppImage (elle compile, le banc s'en sert, résultats identiques à la 2.8.2 d'origine sur
une plage de partie4), puis :
1. Le banc branché sur les nouvelles commandes : avance par PINE au lieu des touches de la manette de contrôle,
   pressions de jeu par PINE au lieu de la manette virtuelle, images par PINE, points de reprise par fichiers.
2. Surveillance des écritures côté PCSX2 (points d'arrêt mémoire de son débogueur, exposés par PINE) : la fonction qui
   écrit un mot dans PCSX2, comparée à celle du port ; la remontée des deux côtés.
3. PCSX2 sans affichage entre deux captures (seulement si la vitesse reste un problème).
4. Lecture et écriture de plusieurs plages en un appel (les blocs comparés et les dons de chaque frame : aujourd'hui
   des milliers de petits messages).
5. « Avancer jusqu'à ce qu'un mot vaille X » (une phase, un écran, l'horloge du combat) : PCSX2 s'arrête de lui-même au
   bon moment au lieu d'être interrogé sans cesse.
6. Points de reprise sans compression (sauvegarde et chargement plus rapides, place disque surveillée).
7. Le son coupé côté sortie pendant les tests (sans toucher à l'émulation du son) : moins de travail pour la machine.
- 990 (passes du port côte à côte, tout refait) : sync test identique sur 7798 frames, partie4 1582-2100 sans écart des
  combattants, caméra identique partout.
- F1 / C6 : PCSX2 2.8.2 n'a pas de multiplication « exacte comme la console » (pas de PS2Float dans ses sources) ; son
  EE calcule en simple précision arrondie vers zéro (réglage « Chop »). Le moteur a déjà les réglages pour faire de
  même (`PS2X_FPU_MATH=chop`, `PS2X_FPU_MUL=chop`), essayés le 17/12 avant les corrections de caméra et de phase.
  994 / 995 : C6 (partie4 1700-2100, mode rapide) avec chacun d'eux : si l'IA ne s'écarte plus à 1824, le banc
  compare le port réglé comme PCSX2, et F1 reste la question de la console elle-même (PR #370).
- Fait (20/12, nuit) : la dernière AppImage de `bench-pine` est téléchargée d'elle-même par le banc à chaque test
  `--bench-pcsx2` quand elle est nouvelle (`fetch_pcsx2.update`) ; avance d'une frame par PINE (0x22, jamais deux) ;
  surveillance des écritures et des lectures dans PCSX2 (0x2C, 0x2F), chaque accès avec son adresse exacte, sa taille
  et sa valeur, filtrable par les adresses d'instruction d'une fonction (0x2E) ; défaut corrigé : plusieurs
  surveillances à la fois recevaient une adresse faussée.
- Remontée (`--cause`) avec le PCSX2 du banc : les écrivains du mot dans PCSX2 à côté de ceux du port ; un mot du tas
  rangé ailleurs dans PCSX2 cherché par les écritures de la même fonction (`--pcsx2-watch`, posé de lui-même sur la
  fenêtre suivante) ; les lectures de la fonction qui écrit le mot, côté PCSX2 (`--pcsx2-watch-read`, une passe mise
  en file d'elle-même une fois) mises en regard de celles du port dans le même ordre : la première valeur lue
  différemment apparaît, avec l'adresse de chaque côté. Tests : 996 (contrôle partie4), 997 (partie3-b050 3800-3940
  avec l'avance par PINE), 998 (remontée 0x4ba354), 999 (objet du tas 0x89ab2f).
- 20/12 matin : 9965 (partie4 1700-2100, tout par le fork) en 3 min 44 au lieu de 15 min 11 (990), mêmes résultats.
  Passes du portage reprises d'un état vérifié avant `--resume-at` (10 à 15 s chacune au lieu de 2 à 3 min) ; les
  écrans d'avant l'état leur sont rendus (sans eux, 99962 ne voyait pas l'écran du combat et ne comparait rien).
  Défauts trouvés et corrigés : capture par PINE appelée hors du fil GS (PCSX2 fermé, corrigé dans le fork, capture par
  la touche en attendant), PCSX2 resté ouvert après un test arrêté (Vulkan refusé aux suivants : le banc le ferme
  avant chaque test), relâche de la manette après la fermeture de PCSX2. Reste du temps PCSX2 : ~100 ms par frame,
  surtout la mise en pause et la reprise à chaque frame : verrou par vsync (« lockstep », PINE 0x30-0x32), la machine
  tourne et s'arrête à chaque vsync jusqu'au feu vert du banc, sans pause ni reprise ; vitesse illimitée pendant ce
  temps.
- 999982 (partie4 1700-2100, verrou par vsync, passes du portage en cache) : 1 min 29 au lieu de 15 min 11 (990) ;
  ~10 ms par frame côté PCSX2 au lieu de ~110 ; mêmes résultats (aucun écart, sync identique sur 700 frames, caméra
  identique). Avec le verrou, la touche de capture n'écrit plus d'image : captures par la commande PINE (corrigée).
  Cause des échecs Vulkan de la nuit : des weston et PCSX2 du banc restés ouverts après des tests arrêtés ; le banc
  ferme les siens (socket `bozo-bench-*`, AppImage du banc) avant chaque test et à la fin.
- Plus tard (idée validée) : le banc dans un conteneur (comparaison, remontée, cache, rapports, file), PCSX2 et le
  portage sous Proton restant sur la machine ; un petit orchestrateur sur la machine lance PCSX2 et le portage à la
  demande du conteneur, regroupe tous les processus d'un test pour tout fermer d'un coup, et sert de point d'entrée à
  l'interface graphique. Le banc marche sous X11 comme sous Wayland (son weston sans écran est indépendant du bureau).
- C6, trace instruction par instruction (999997, partie4 vers 1823, fonction 0x1eb000-0x1ec000) : 7057 instructions,
  1087 calculs à virgule. Additions et soustractions : PCSX2 suit la règle de la PS2 (un bit de garde, puis coupe vers
  zéro), 513 sur 513 ; le moteur fait déjà de même (ops_fpu.h, Q1). Multiplications (567) : PCSX2 coupe vers zéro
  (200 résultats où l'arrondi au plus près donnerait autre chose), le moteur arrondit au plus près (Q3) : c'est
  l'écart de cette fonction. `PS2X_FPU_MATH=chop` (994) remplaçait aussi la bonne addition par une coupe simple
  (faux) ; `PS2X_FPU_MUL=chop` (995) corrige cette fonction mais un autre écart reste à 1821 (tirage au hasard déjà
  différent à 1668) : à remonter avec `PS2X_FPU_MUL=chop`. F1 : la console elle-même (test PR #370 à lancer sur une
  PS2) ; ps2autotests (1.0 × 0x3fffffff = 0x3ffffffe) et PCSX2 vont dans le sens de la coupe.
- Remontée (20/12, matin), ce qu'elle couvre désormais : écritures et lectures du jeu des deux côtés (PCSX2 par son
  fork, filtrées sur la frame en cause), mises en regard dans l'ordre (sans le noyau ni la pile ; deux pointeurs qui
  diffèrent ne comptent pas comme un écart quand la mémoire est rangée autrement, mais comptent quand PCSX2 a l'objet
  du portage à la même adresse : il pointe alors vers un autre) ; l'adresse de chaque côté passée d'une étape à la
  suivante (`--cause-twin`) ; l'étape suivante lancée seule sur la première valeur lue autrement ; les copies
  matérielles dans la surveillance (DMA depuis l'IOP — fichiers du disque virtuel, carte mémoire, manette, son — et
  depuis le scratchpad) ; les registres du matériel lus (compteurs de temps : la valeur dite « un moment, pas un
  calcul », pas suivie) ; `--events` : les lectures du disque virtuel des deux côtés par frame, la première arrivée à
  une autre frame signalée (moteur : `PS2X_EVENT_LOG=1`).
- Ce qu'elle ne couvre pas encore : les programmes propres des unités vectorielles (VU0 en micro-mode, VU1 : surtout
  l'image ; les instructions VU0 « macro » du processeur principal sont dans la trace, sans les registres de la VU0 —
  à ajouter si un écart y mène) ; la comparaison du contenu du scratchpad entre les deux côtés ; la cause d'un écart de
  timing au-delà du premier événement décalé ; l'image et le son (E13).
- PCSX2 sans affichage (point 3) : pas utile pour l'instant (10 ms par frame avec le verrou) ; décidé sur les mesures (part du dessin dans chaque avance). Si on le
  fait : dessiner quand même les quelques frames avant chaque capture (flou de mouvement, traînées, reflets
  réutilisent l'image d'avant), puis comparer ces captures à celles du mode normal.
- Partie3-b050, round 2 : à 3924 PCSX2 arrive dans la nouvelle phase 34 frames après le port ; l'écart de 0x4ba354
  vient 5 frames plus tard : probablement encore une question de cadence, 997 le dira.
- F1 : la PR #370 (arrondi de mul.s) est déjà fusionnée dans BozoEngine. Reste seulement, sans rien bloquer, la
  confirmation sur une vraie PS2. C6 : selon 994/995 (le port réglé comme PCSX2).



### Piste gardée en réserve : MTVU déterministe dans le PCSX2 du banc (21/12)

Les passes de remontée voient parfois des écarts que les passes normales n'ont pas (1530 avec l'arrondi corrigé, 1424
avant) : le résultat de PCSX2 dépend de sa vitesse. Suspect : MTVU (le VU1 dans un fil séparé), testé en A093.
Ordre décidé : confirmer la cause, puis mesurer le coût de MTVU coupé ; s'il est petit, MTVU coupé pour toutes les
passes du banc (gardé pour les passes rapides de survol). Seulement si le banc devient nettement plus lent : rendre
MTVU déterministe dans le PCSX2 du banc (synchronisation du VU1 à des moments fixes), en vérifiant que la fidélité
n'en souffre pas.

Résultat (A101, A102, A103, A104) : MTVU n'est pas en cause, l'écart de 1898 restait invisible avec ou sans lui. La
vraie cause était deux défauts du banc lui-même :

- la mémoire est copiée au début de chaque frame : un écart relevé « après la frame F » n'apparaît que dans la copie
  de F+1, or la fenêtre de remontée s'arrêtait à F (corrigé : la remontée part de F+1, la fenêtre va une frame plus
  loin) ;
- la valeur du portage est écrite dans PCSX2 avant la copie suivante : la remontée comparait deux valeurs
  identiques (corrigé : la valeur propre de PCSX2 est gardée et remise dans sa copie pour la remontée).

Avec les deux corrections (A104), la remontée de 1898 trouve la fonction 0x1b2160 et continue seule. Les anciens
verdicts « dépend du minutage de PCSX2 » (1424, 1530) sont douteux et seront refaits par la remontée automatique.
