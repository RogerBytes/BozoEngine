# Banc d'essai : idées d'outils

Documentation du banc de comparaison avec PCSX2 (`tools/bench`), reprise de la doc « 14 - À faire » du fork du portage SC3 (le 26/12/2026). Les exemples viennent de SC3 (R-AE 0.3 PAL), premier jeu passé au banc ; le journal propre à SC3 reste dans le fork du portage (« 18 - Banc, journal SC3 »).

## Outils envisageables après le banc (idées du 15/12, rien d'urgent)

But : rendre un portage BozoEngine plus rapide et plus complet, le travail humain devenant surtout de la relecture.
Le banc reste le socle : la plupart de ces outils s'appuient sur lui.

- [ ] E1. **Diagnostic avant portage** (léger) : à partir de l'ISO d'un nouveau jeu, la liste des bibliothèques de
  Sony et des moteurs tiers (RenderWare…) qu'il utilise, ce que BozoEngine couvre déjà et ce qui manque. S'appuie sur
  `symbolmap` et `discovery` du moteur.
- [ ] E2. **Catalogue des programmes VU** (léger pour le catalogue) : chaque programme VU identifié par une empreinte,
  rangé avec sa version native ; un autre jeu du même studio ou du même moteur le récupère tout seul. Les versions
  natives se font de toute façon en portant les jeux (TMB en a huit pour VU0).
- [ ] E3. **Explorateur automatique** (lourd) : un robot qui parcourt seul menus et modes. Avec lui, une mesure de
  couverture (facile) : les fonctions du jeu exécutées pendant les tests, et celles jamais atteintes.
- [ ] E4. **Comparer ce qui est dessiné et joué** (le plus lourd) : les listes de dessin envoyées à l'affichage et le
  son, des deux côtés, en plus de la mémoire. C'est ce qui attraperait les erreurs VU1 (résultats envoyés à
  l'affichage, peu visibles en mémoire). Sans reprendre de code de PCSX2 (licence).
- [ ] E5. **Non-régression de tous les jeux portés** (léger une fois le banc fini) : à chaque version du moteur, le
  banc rejoue chaque jeu déjà porté ; une correction pour un jeu ne doit pas en casser un autre.
- [ ] E6. **Boucle de correction assistée** (moyen) : le banc trouve un écart, une correction est proposée, le banc la
  valide seul, un humain relit à la fin. Garde-fou : refuser toute correction qui masque un écart au lieu de le
  corriger.
- [ ] E7. **Jeu automatique** (idée du 16/12) : des appuis inventés plutôt qu'enregistrés, rejouables à l'identique
  (graine fixe) : un robot qui joue au hasard en combat, un robot qui parcourt menus et options, des scénarios écrits
  (personnage, arène, mode) lancés en série. Plus besoin de jouer pour créer des tests (voisin de E3).
- [ ] E8. **Un troisième avis** (16/12) : quand le portage et PCSX2 ne sont pas d'accord et qu'on ne sait pas qui a
  raison (l'arrondi de VU0), trancher avec un autre émulateur (Play!) ou une vraie PS2.
- [ ] E9. **Commit fautif retrouvé seul** (16/12, `git bisect` des intégrations continues) : quand une version du
  moteur casse un enregistrement, le banc essaie les versions intermédiaires et désigne le commit responsable.
- [ ] E10. **Réduction de cas** (16/12, « delta debugging ») : à partir d'un long enregistrement qui diverge, retirer
  des appuis tant que l'écart reste, jusqu'au plus petit enregistrement qui le reproduit (un cas simple à donner aux
  mainteneurs).
- [ ] E11. **Comparaison d'images tolérante** (16/12, tests de rendu) : pour B, signaler une vraie différence
  visuelle sans s'arrêter sur un pixel près.
- [ ] E12. **Comparer la suite des fonctions appelées** (16/12, co-simulation des processeurs) : la première fonction
  qui diffère plutôt qu'un mot de mémoire. Bloqué : PCSX2 ne trace pas les fonctions du jeu par son interface. Côté
  portage, le banc donne déjà la fonction qui a écrit le mot (voir le 16/12 plus bas).
  Décision (16/12, validée) : les versions des outils restent fixées (PCSX2, Proton). Le jour où un vrai bug du
  portage résiste à « qui a écrit ce mot », on fera notre propre version de PCSX2, elle aussi figée, avec un petit
  ajout qui trace les fonctions du jeu. Pas avant.

**Ce que prévoit déjà le plan du moteur** (`docs/PLAN.md` de BozoEngine, lu le 15/12) : sa section 5 compare frame par
frame contre un enregistrement de référence d'un build qui marche (empreinte de la RAM, appels au noyau et aux
bibliothèques, liste de dessin du rendu natif, sortie du mixeur) ; chaque port de la phase 5 a « sa propre
recording de référence ». C'est la comparaison portage contre portage, pas contre PCSX2 : E4 en serait le pendant
côté PCSX2. Le plan ne parle ni de diagnostic avant portage, ni de catalogue VU, ni de non-régression entre jeux, ni
d'explorateur, ni de boucle assistée.

**Ordre de proposition au moteur** : rien avant la fusion du banc. Ensuite des issues, une à la fois : E5 d'abord
(prolongement direct du banc), puis E1. E2 quand il y aura de vrais programmes VU à ranger. E3, E4 et E6 :
prototypes de notre côté d'abord. Avant chaque issue, relire `docs/PLAN.md` (il change).
