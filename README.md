# TP Informatique Graphique – Parties 1, 2, 3, 6 et 7

TP de l'UE « Introduction à l'Informatique Graphique » (Université Lyon 1), réalisé avec la bibliothèque
[gKit2light](https://forge.univ-lyon1.fr/Alexandre.Meyer/gkit2light).

![Le monde virtuel](captures/monde_vue_ensemble.png)

Le travail se trouve dans `SceneEtudiant.h` et `SceneEtudiant.cpp`, plus les textures de `data/textures/`.

## Compiler et lancer

Ce dépôt est le dossier `lifgraphique` du TP : il se place dans gKit2light, qui n'est pas inclus ici.

```bash
git clone https://forge.univ-lyon1.fr/Alexandre.Meyer/gkit2light
cd gkit2light
git clone https://github.com/SofianeGh/LIFGraphique.git lifgraphique
premake5 gmake          # une seule fois
make lifgraphique
./bin/lifgraphique
```

Sous Linux, il faut SDL2 (`sudo apt install libsdl2-dev`) et premake5 (cf. la documentation de gKit2light).
Le programme se lance depuis le dossier `gkit2light` : il y lit `data/` (textures, modèles) et `lifgraphique/data/`.

La caméra démarre en vue d'ensemble du terrain ; molette = zoom. Clic gauche = tourner, clic droit = déplacer.
Touches utiles : `n` normales, `w` fil de fer, `f` faces cachées, `a` cacher la grille, `z` afficher la trajectoire,
`1` `2` `3` `4` étapes de l'animation (partie 6).

Captures (`captures/`) : `formes*.png`, `avion*.png` et `vue_ensemble.png` montrent les parties 1 et 2 seules ;
`terrain_*.png` la scène complète ; `cubemap_debug_*.png` le cubemap avec l'image de test `cubemap_debug.png` ;
`anim_*.png` l'animation ; `monde_*.png` le monde virtuel (partie 7).

## Partie 1 : formes de base

Toutes les formes sont centrées à l'origine et de taille unitaire, comme le cube fourni (`data/cube.obj`) :
elles tiennent dans le cube [-0.5, 0.5]³, axe vertical Y. Donc `Scale(sx, sy, sz)` donne directement
les dimensions de la forme dans la scène.

| Forme | Construction | Normales | Texture (u, v) |
|---|---|---|---|
| Cylindre | paroi : 32 rectangles (2 triangles) + 2 disques | paroi : (cos a, 0, -sin a) ; disques : ±Y | paroi : (a/2π, y) ; disques : projection du cercle sur l'image |
| Cône | 32 triangles (bord, bord, pointe) + disque du fond | normalize(H cos a, r, -H sin a), perpendiculaire à la génératrice | (a/2π, 0 en bas, 1 à la pointe) |
| Sphère | grille latitude × longitude (16 × 32), 2 triangles par case | direction du sommet (sphère centrée en O) | (longitude/2π, latitude/π) |

Points importants :
- Triangles en `GL_TRIANGLES`, donnés dans le **sens trigo vu de l'extérieur** (sinon le shader de gKit hachure la face en orange).
- `normal()` et `texcoord()` sont appelés **avant** `vertex()`.
- Les disques ont leurs propres sommets (même position que la paroi, mais normale différente : arête vive).
- La dernière colonne de sommets est un doublon de la première (u = 1 au lieu de u = 0), sinon la texture « revient en arrière » sur la dernière bande.
- La pointe du cône est dupliquée pour chaque triangle, avec la normale du milieu du triangle.
- Aux pôles de la sphère, on ne crée pas les triangles plats.

Vérifications : test automatique (orientation de chaque triangle comparée à ses normales, normales de longueur 1,
texcoords dans [0, 1], volume signé positif et proche du volume théorique) + rendus dans `captures/`.

## Partie 2 : l'avion (`draw_avion`)

L'avion est construit uniquement avec les formes de base. Au repos, le nez pointe vers +X, les ailes sont selon Z
et le haut est +Y (pratique pour la partie animation, où l'objet doit être aligné avec X).

Chaque pièce est placée avec `T * Translation(position) * Rotation(orientation) * Scale(dimensions)` :

| Pièce | Forme | Transformation |
|---|---|---|
| Fuselage | sphère | `Scale(6, 0.9, 0.9)` |
| Cockpit | sphère | `Translation(2.1, 0.22, 0) * Scale(1.2, 0.5, 0.55)` |
| Ailes | cube | `Translation(0.3, -c, 0) * Scale(d, 0.08, 7)` |
| Dérive | cube | `Translation(-2.5, 0.6, 0) * RotationZ(20) * Scale(1, 1.1, 0.08)` |
| Stabilisateur | cube | `Translation(-2.6, 0.1, 0) * Scale(0.7, 0.05, 2.6)` |
| Réacteurs (×2, à ±b) | cylindre | `RotationZ(90)` pour coucher l'axe Y du cylindre selon X |
| Tuyères | cône | `RotationZ(90)` : la pointe vers l'arrière (-X) |
| Mâts, entrées d'air | cube, cylindre | petits pavés / disques |

Les couleurs viennent de matières (`gl.material(Material(Color(...)))`), désactivées à la fin avec `gl.material(false)`.

Les pièces fines (ailes, dérive) sont dessinées en ne gardant que les faces avant (`GL_CULL_FACE`) : la caméra du
viewer a un plan *near* à 0.001, donc un z-buffer peu précis, et sans cela la face arrière d'une aile « traverse » la
face avant (le shader la hachure en orange). Toutes les formes sont fermées et bien orientées, donc c'est sans risque.

## Partie 3 : terrain, arbres, cubemap

### Terrain (`init_terrain`, `draw_terrain`, `hauteur_terrain`)

Carte de hauteur `data/terrain/terrain.png` (192 × 192), texture `data/terrain/terrain_texture.png`.

- **Maillage** (en pixels de la carte) : le pixel (i, j) devient le sommet `(i, gris × 28, (H-1) - j)`, puis 2 triangles par
  case de 4 pixels. Avec `z = (H-1) - j`, vu de dessus (−Z en haut de l'écran), le terrain est dans le même sens que l'image.
- **Taille et position** (`terrain_T`, dans `init()`) : `Translation(-20, 0, -20) * Scale(s, s, s)` avec `s = 40 / 191`.
  Le terrain fait 40 × 40 et est centré en O ; hauteur de 0 à 5.8.
- **Normales** : la surface est y = h(x, z), sa normale est `(-dh/dx, 1, -dh/dz)`. Les dérivées sont estimées avec les
  pixels voisins (différences centrées). Comme z = (H-1) − j, `dh/dz = -dh/dj`.
- **Texture** : `(i / (W-1), j / (H-1))`, l'image recouvre tout le terrain. La carte et la texture sont chargées avec le
  même retournement vertical, donc les ravins de la texture tombent sur ceux du relief.
- **`hauteur_terrain(x, z)`** : passe le point dans le repère du terrain (`Inverse(terrain_T)`), trouve la case et
  interpole la hauteur **sur le même triangle que le maillage**, puis revient dans la scène. Les objets sont posés
  exactement sur la surface (écart mesuré < 0.00001).

### Arbres (`init_tree`, `draw_tree`, `init_forest`)

- **Billboard** : 3 rectangles verticaux croisés (0°, 60°, 120°), de 1 × 1, le pied de l'arbre à l'origine.
  Chaque rectangle a ses 2 faces (triangles dans les 2 sens) et on ne dessine que les faces avant :
  l'arbre se voit de tous les côtés sans hachures.
- **Transparence** : `gl.alpha_texture(tex, 0.5)` ne dessine pas les pixels dont l'alpha est < 0.5 ;
  remis à zéro après avec `gl.alpha_texture(0, 0)`.
- **Normales** vers le haut : le feuillage est éclairé comme le sol sous l'arbre, quel que soit le côté.
- **Forêt** : 150 arbres tirés au hasard (graine fixe : toujours la même forêt), uniquement à mi-altitude (30 % à 75 % de la
  hauteur max : pas dans les ravins ni sur les sommets), hors de la zone des formes.
  Chaque arbre : `Translation(x, hauteur_terrain(x, z), z) * RotationY(angle) * Scale(taille)`, avec 2 images d'arbres.

Les formes de la partie 1 sont aussi posées sur le terrain avec `hauteur_terrain`.

### Cubemap (`init_cubemap`, `draw_cubemap`)

Image en croix `data/cubemap/skybox.png` (4 colonnes × 3 lignes) :

```
          [ HAUT ]
[GAUCHE ][ AVANT ][DROITE ][ARRIERE]
          [ BAS  ]
```

- Cube de côté 1 **vu de l'intérieur** : triangles dans le sens trigo vus de l'intérieur, normales vers l'intérieur.
  Avant = −Z (direction de la caméra au démarrage), droite = +X, haut = +Y.
- Chaque face est donnée par son centre, ses directions « droite » et « haut » vues de l'intérieur, et sa case dans
  l'image. Vérifié avec `cubemap_debug.png` : les lettres sont lisibles (pas d'effet miroir) et les traits de couleur se
  continuent d'une face à l'autre.
- **Normales** : direction coin → centre du cube. Au centre d'une face, c'est la normale de la face ; d'une face à
  l'autre, la luminosité varie sans saut, donc on ne voit pas les arêtes.
- **Pas d'éclairage par le soleil** (`gl.shading(false)`) : gKit multiplie alors seulement la couleur par la composante
  z de la normale dans le repère caméra. Normales vers le centre + caméra au centre : ≈ 1 au milieu de l'écran, un peu
  moins dans les coins. Le ciel garde les couleurs de l'image.
- **Marges de texture** : au bord des faces haut et bas et en haut/bas des faces du milieu, on rentre d'un demi-pixel dans
  la case pour ne pas mélanger avec le fond blanc. Entre les 4 faces du milieu (côte à côte dans l'image), aucune marge :
  sinon l'image saute de quelques pixels à chaque arête.
- **Placement** : `Translation(position de la caméra) * Scale(400)`. Le cube suit la caméra, qui est donc toujours en son
  centre : le ciel paraît infiniment loin et on ne sort jamais du cube, même en dézoomant. Il est dessiné sans écrire dans le z-buffer (`glDepthMask(GL_FALSE)`) : il reste toujours derrière la scène, même quand le terrain est plus loin que ses faces.
  Le cube entoure largement le terrain (40) et reste avant le plan *far* de la caméra.

## Partie 6 : animation (`update`, `transformation_sur_courbe`)

`update(time, delta)` mémorise le temps en secondes (`global_time()` est en millisecondes).

### 6.1 Rotation sur soi-même

Le globe (sphère de la partie 1) fait un tour en 10 s :
`Translation(position) * RotationY(360 * temps / 10)`. La rotation est appliquée en premier, autour du centre du
globe ; `RotationY(...) * Translation(...)` le ferait tourner autour de l'axe Y de la scène. Il tourne dans le vrai sens
de la Terre (on voit l'Asie, puis l'Afrique un quart de tour plus tard).

### 6.2 à 6.4 L'avion sur la trajectoire

Trajectoire : `m_anim`, N = 40 points V[0..39] (courbe de Bézier fermée de `anim1.ani`, dans le plan horizontal y = 12,
au-dessus du terrain). Paramètre `t = temps × 2` (2 points par seconde, un tour en 20 s).

| Étape (touche) | Position | Orientation |
|---|---|---|
| 1 | `V[i]` avec `i = partie entière de t` : saute d'un point à l'autre | aucune |
| 2 | `(1 - f) V[i] + f V[i+1]` avec `f = t - i` : continue | aucune |
| 3 | idem | X → `V[i+1] - V[i]` : la direction saute à chaque point |
| 4 (par défaut) | idem | X → tangente interpolée : `(1 - f) T[i] + f T[i+1]`, avec `T[k] = normalize(V[k+1] - V[k-1])` |

- **Exemple du sujet :** à t = 3.6, i = 3 et f = 0.6, donc l'avion est à 40 % de V[3] et 60 % de V[4] (vérifié : écart 0.000001).
- **Courbe fermée :** les indices sont pris modulo N (après V[39], on revient à V[0]).
- **Matrice de passage :** au repos, l'avion est aligné avec X. On construit X' = normalize(dir), Z' = X' ∧ (0, 1, 0),
  Y' = Z' ∧ X' (= (0, 1, 0), car la courbe est horizontale), puis `Transform(X', Y', Z', position)` : les colonnes sont les
  nouveaux axes et la translation.
- **À l'étape 3**, on prend `V[i+1] - V[i]` plutôt que `V[i+1] - position` : c'est la même direction, mais elle ne
  s'annule pas quand l'avion arrive sur V[i+1].
- **À l'étape 4**, la tangente en chaque point est estimée par différences centrées. Entre V[i] et V[i+1], on passe
  progressivement de la tangente en V[i] à celle en V[i+1] : la direction est continue.

Mesures sur un tour complet (pas de temps 0.002) :

| Étape | Plus grand saut de position | Plus grand saut de direction |
|---|---|---|
| 1 | 2.42 (d'un point à l'autre) | — |
| 2 | 0.005 (continu) | — |
| 3 | 0.005 | 15.7° (au virage le plus serré) |
| 4 | 0.005 | 0.04° (continu) |

Le repère de l'avion reste orthonormé direct à chaque instant. `captures/anim_virage_etape3_vs_4.png` montre la
différence dans le virage le plus serré : à l'étape 3, les avions d'un même segment sont parallèles et l'orientation
change d'un coup ; à l'étape 4, elle tourne progressivement.

## Partie 7 : monde virtuel

Les 4 éléments du barème :

| Élément | Ce qui est fait |
|---|---|
| Textures autres que celles fournies | `eau.png` et `bois.png`, créées pour le TP (`data/textures/genere_textures.py`) |
| Objets importés (maillages chargés) | le robot (`data/robot.obj`, avec ses 3 matières) et `data/bigguy.obj` |
| Un lac | surface d'eau transparente, avec reflets du soleil et courant |
| Objets animés avec une texture animée | 6 oiseaux en billboard, animés avec une planche de 14 images ; l'eau qui coule ; plus un bateau qui navigue |

### Textures créées (`genere_textures.py`)

Calculées par programme (sommes de sinus), sans image de départ. Toutes les fréquences sont des nombres entiers de
périodes sur l'image, donc la texture se raccorde sans couture quand on la répète. `eau.png` : reflets clairs (« caustiques »)
sur un bleu-vert. `bois.png` : 4 planches avec veines et joints.

### Lac (`init_lac`, `draw_lac`)

- **Surface :** un grand rectangle horizontal couvrant tout le terrain, à la hauteur `NIVEAU_EAU = 1.0`. L'eau
  n'apparaît que là où le terrain est plus bas : environ 25 % du terrain (les ravins), sans toucher la forêt (à partir
  de 1.75) ni les formes.
- **Texture :** répétée 8 fois. `read_srgb_texture` étire le bord de l'image, donc on repasse la texture en
  `GL_REPEAT` (`texture_repetee`).
- **Transparence :** le shader de gKit écrit toujours alpha = 1, on utilise donc une constante de mélange :
  `glBlendColor(0, 0, 0, 0.65)` + `glBlendFunc(GL_CONSTANT_ALPHA, GL_ONE_MINUS_CONSTANT_ALPHA)`. On voit 65 % d'eau et 35 %
  du fond. Le lac est dessiné en dernier.
- **Reflets :** une matière avec spéculaire (`specular = 0.8`, `ns = 60`) et `diffuse_texture = texture d'eau`.
- **Courant (texture animée) :** à chaque image, `update()` décale les coordonnées de texture des sommets du lac
  (`lac.texcoord(k, ...)`), donc l'eau défile lentement.

### Objets importés

- **Robot** (déjà chargé par le code de départ, mais pas affiché) : `robot.groups()` regroupe ses triangles par matière,
  et `draw_robot` dessine chaque groupe avec sa matière de `robot.mtl` (orange, gris, noir). Il est mis à l'échelle 0.4
  et posé sur le terrain avec `hauteur_terrain`.
- **bigguy** : `read_mesh("data/bigguy.obj")`, mis à l'échelle (hauteur 21 → 1.9), remonté sur ses pieds (y = −9.44 dans
  le fichier) et posé au bord du lac. Le message « `data/simple.mtl` introuvable » vient du fichier fourni : il est sans
  conséquence, la couleur est donnée par une matière.
- Les arbres sont écartés de ces deux endroits.

### Oiseaux : texture animée (`init_oiseau`, `draw_oiseau`, `draw_oiseaux`)

- **Planche :** `textures_animes/oiseau.png` contient 14 images d'un battement d'ailes, sur une grille de 5 × 3.
- **Maillage :** un rectangle par image, avec les coordonnées de texture de sa case, plus une version en miroir.
  Le rectangle q = 2 × image + miroir occupe les indices 6q à 6q+5 ; `draw_oiseau` ne dessine que lui
  (`TriangleGroup{0, 6q, 6}`).
- **Animation :** l'image affichée change 14 fois par seconde (un battement par seconde), décalée pour chaque oiseau.
- **Billboard face à la caméra :** `RotationY(lacet) * RotationX(-tangage)` tourne le rectangle vers la position de la
  caméra. Sur l'image, l'oiseau regarde vers la droite : s'il vole vers la gauche de l'écran, on prend la version miroir.
- **Vol :** 6 oiseaux tournent en rond au-dessus du terrain, à des rayons, hauteurs et vitesses différents (un sur deux
  dans l'autre sens).
- **Rendu :** `alpha_texture` pour le fond transparent ; `shading(false)` pour garder les couleurs du dessin.

### Bateau (`draw_bateau`)

Construit avec les formes de base, comme l'avion :
- **Coque :** cube en bois, avec une proue en cône couché.
- **Mât et voile :** un cylindre pour le mât, un cube très fin pour la voile.
- **Mouvement :** il fait le tour du lac en 40 s. Sa position est sur un cercle de rayon 1 et son cap vaut
  `RotationY(a + 90)` (tangente au cercle). Il monte et descend avec les vagues et tangue, avec des sinus du temps.

## Licence et crédits

Mon travail est sous licence MIT (voir [LICENSE](LICENSE)) :
`SceneEtudiant.h` et `SceneEtudiant.cpp` (écrits à partir du squelette fourni), `data/textures/` (`eau.png`, `bois.png`,
`genere_textures.py`), ce README et les images de `captures/`.

Ne sont **pas** couverts par cette licence et restent à leurs auteurs :
- les fichiers de départ fournis par l'équipe pédagogique de l'UE (Université Lyon 1), présents ici pour pouvoir
  compiler : `main.cpp`, `AnimationCurve.h`, `AnimationCurve.cpp`, `premake5.lua`, `data/animation/anim1.ani`,
  `data/textures_animes/oiseau.png` ;
- [gKit2light](https://forge.univ-lyon1.fr/Alexandre.Meyer/gkit2light) (Jean-Claude Iehl, Université Lyon 1), non
  inclus dans ce dépôt, et ses données utilisées à l'exécution (textures, carte de hauteur, arbres, cubemap,
  modèles `robot.obj` et `bigguy.obj`).
