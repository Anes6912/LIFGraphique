#include <cmath>
#include <cstdlib>
#include <algorithm>

#include "SceneEtudiant.h"

/*  Conventions pour les formes de base
    ------------------------------------
    - centrees a l'origine, de taille unitaire : elles tiennent dans le cube [-0.5, 0.5]^3,
      comme le cube fourni (data/cube.obj). Axe vertical = Y.
    - Mesh de type GL_TRIANGLES. Chaque triangle est donne dans le sens trigo (CCW) vu de
      l'exterieur : c'est la face avant (glFrontFace(GL_CCW) dans main.cpp). Les faces mal
      orientees seraient hachurees en orange par le shader.
    - Pour chaque sommet, on donne normal() et texcoord() AVANT vertex() : vertex() cree le
      sommet avec la normale et les coordonnees de texture courantes.
    - Pour faire le tour d'un axe on utilise x = cos(a), z = -sin(a) : vu de dessus (+Y),
      l'angle a tourne dans le sens trigo, donc la coordonnee de texture u = a / 2pi augmente
      vers la droite quand on regarde la forme de face (la texture n'est pas inversee).
*/

static const float PI = 3.14159265358979f;
static const int NB_DIV = 32;   // nombre de subdivisions autour de l'axe Y
static const int NB_LAT = 16;   // nombre de subdivisions du pole sud au pole nord (sphere)


/*  Faces arriere
    -------------
    La camera du viewer a un plan "near" tres proche (0.001) : la precision du z-buffer est faible
    et, sur une piece tres fine (aile, derive), la face arriere peut "traverser" la face avant ;
    le shader la hachure alors en orange. Pour les objets dont toutes les faces sont bien orientees,
    on ne dessine donc que les faces avant (GL_CULL_FACE), puis on remet l'etat d'avant
    (la touche f du viewer continue de fonctionner pour le reste de la scene).
*/
static GLboolean debut_faces_avant()
{
    const GLboolean etat = glIsEnabled(GL_CULL_FACE);
    glEnable(GL_CULL_FACE);
    return etat;
}

static void fin_faces_avant(const GLboolean etat)
{
    if (!etat)
        glDisable(GL_CULL_FACE);
}


/*  Placement des objets de la partie 7 (x, z dans la scene ; y = hauteur du terrain)
    Endroits choisis plats et au sec, pres des formes de la partie 1.
*/
static const float ROBOT_X = 1.0f, ROBOT_Z = 0.5f;
static const float BIGGUY_X = 7.0f, BIGGUY_Z = -5.5f;
static const float BATEAU_X = 11.4f, BATEAU_Z = -3.25f; // centre du cercle que suit le bateau, dans le lac
static const float NIVEAU_EAU = 1.0f;                   // hauteur de la surface du lac dans la scene


/// Ajoute a un mesh un disque horizontal de rayon 0.5, centre sur l'axe Y, a la hauteur y.
/// vers_le_haut = true  : face visible depuis le dessus (normale +Y), ex. le couvercle du cylindre
/// vers_le_haut = false : face visible depuis le dessous (normale -Y), ex. le fond du cylindre et du cone
static void ajoute_disque(Mesh &m, const float y, const bool vers_le_haut)
{
    const float r = 0.5f;
    const Vector n = vers_le_haut ? Vector(0, 1, 0) : Vector(0, -1, 0);

    // centre du disque
    m.normal(n);
    m.texcoord(0.5f, 0.5f);
    const unsigned int centre = m.vertex(0, y, 0);

    // bord du disque : NB_DIV + 1 sommets (le dernier est a la meme position que le premier)
    for (int i = 0; i <= NB_DIV; i++)
    {
        const float a = 2 * PI * float(i) / NB_DIV;
        const float x = std::cos(a);
        const float z = -std::sin(a);

        m.normal(n);
        // on "pose" l'image sur le disque : u selon x, v selon z (oriente pour ne pas inverser l'image)
        if (vers_le_haut)
            m.texcoord(0.5f + 0.5f * x, 0.5f - 0.5f * z);
        else
            m.texcoord(0.5f + 0.5f * x, 0.5f + 0.5f * z);
        m.vertex(r * x, y, r * z);
    }

    // un triangle (centre, bord i, bord i+1) par subdivision
    for (int i = 0; i < NB_DIV; i++)
    {
        const unsigned int p0 = centre + 1 + i;
        const unsigned int p1 = centre + 2 + i;
        if (vers_le_haut)
            m.triangle(centre, p0, p1); // sens trigo vu du dessus
        else
            m.triangle(centre, p1, p0); // sens trigo vu du dessous
    }
}


/// ===================================================================================
/// ROBOT (exemple fourni)
/// ===================================================================================
bool SceneEtudiant::init_robot()
{
    robot = read_mesh("data/robot.obj");
    if (robot.vertex_count() == 0) // pour verifier que les sommets sont crees
        return false; // pas de geometrie, pas d'affichage

    // partie 7 : le robot a 3 matieres (data/robot.mtl). On regroupe ses triangles par matiere
    // pour dessiner chaque groupe avec sa couleur.
    robot_groupes = robot.groups();

    return true;
}

void SceneEtudiant::draw_robot(const Transform &T, unsigned int tex, DrawParam &gl)
{
    gl.model(T);
    gl.texture(tex);

    // chaque groupe de triangles avec sa matiere (couleur diffuse, reflets) lue dans robot.mtl
    const Materials &matieres = robot.materials();
    for (const TriangleGroup &groupe : robot_groupes)
    {
        if (groupe.index >= 0 && groupe.index < matieres.count())
            gl.material(matieres.material(groupe.index));
        else
            gl.material(false);
        gl.draw(groupe, robot);
    }
    gl.material(false);
}


/// ===================================================================================
/// CYLINDRE : rayon 0.5, de y = -0.5 a y = 0.5
/// ===================================================================================
bool SceneEtudiant::init_cylinder()
{
    cylinder = Mesh(GL_TRIANGLES);

    const float r = 0.5f; // rayon
    const float h = 0.5f; // demi-hauteur

    // --- 1. la paroi
    // NB_DIV + 1 colonnes de 2 sommets (bas, haut). La derniere colonne est a la meme position
    // que la premiere mais avec u = 1 au lieu de u = 0 : il faut ce doublon pour la texture.
    for (int i = 0; i <= NB_DIV; i++)
    {
        const float u = float(i) / NB_DIV;
        const float a = 2 * PI * u;
        const float x = std::cos(a);
        const float z = -std::sin(a);

        // normale : horizontale, dirigee de l'axe vers le sommet
        cylinder.normal(x, 0, z);
        cylinder.texcoord(u, 0);
        cylinder.vertex(r * x, -h, r * z); // indice 2i   : bas

        cylinder.normal(x, 0, z);
        cylinder.texcoord(u, 1);
        cylinder.vertex(r * x, h, r * z); // indice 2i+1 : haut
    }

    // 2 triangles par colonne (rectangle bas0, bas1, haut1, haut0)
    for (int i = 0; i < NB_DIV; i++)
    {
        const unsigned int bas0 = 2 * i;
        const unsigned int haut0 = 2 * i + 1;
        const unsigned int bas1 = 2 * i + 2;
        const unsigned int haut1 = 2 * i + 3;

        cylinder.triangle(bas0, bas1, haut1);
        cylinder.triangle(bas0, haut1, haut0);
    }

    // --- 2. le couvercle et le fond
    // sommets separes de ceux de la paroi : meme position mais normale differente (arete vive)
    ajoute_disque(cylinder, h, true);
    ajoute_disque(cylinder, -h, false);

    return cylinder.vertex_count() > 0;
}

void SceneEtudiant::draw_cylinder(const Transform &T, unsigned int tex, DrawParam &gl)
{
    gl.model(T);
    gl.texture(tex);
    gl.draw(cylinder);
}


/// ===================================================================================
/// CONE : base de rayon 0.5 en y = -0.5, pointe en y = 0.5
/// ===================================================================================
bool SceneEtudiant::init_cone()
{
    cone = Mesh(GL_TRIANGLES);

    const float r = 0.5f; // rayon de la base
    const float h = 0.5f; // demi-hauteur
    const float H = 2 * h; // hauteur totale

    // --- 1. la paroi : un triangle (bord i, bord i+1, pointe) par subdivision
    // La normale est perpendiculaire a la generatrice (bord -> pointe) et a la tangente au cercle :
    //     n = normalize( H cos(a), r, -H sin(a) )
    // La pointe est dupliquee pour chaque triangle : elle prend la normale du milieu du triangle,
    // sinon toutes les normales de la pointe seraient differentes au meme endroit.
    for (int i = 0; i < NB_DIV; i++)
    {
        const float u0 = float(i) / NB_DIV;
        const float u1 = float(i + 1) / NB_DIV;
        const float um = (u0 + u1) / 2;

        const float a0 = 2 * PI * u0;
        const float a1 = 2 * PI * u1;
        const float am = 2 * PI * um;

        cone.normal(normalize(Vector(H * std::cos(a0), r, -H * std::sin(a0))));
        cone.texcoord(u0, 0);
        const unsigned int bord0 = cone.vertex(r * std::cos(a0), -h, -r * std::sin(a0));

        cone.normal(normalize(Vector(H * std::cos(a1), r, -H * std::sin(a1))));
        cone.texcoord(u1, 0);
        const unsigned int bord1 = cone.vertex(r * std::cos(a1), -h, -r * std::sin(a1));

        cone.normal(normalize(Vector(H * std::cos(am), r, -H * std::sin(am))));
        cone.texcoord(um, 1);
        const unsigned int pointe = cone.vertex(0, h, 0);

        cone.triangle(bord0, bord1, pointe);
    }

    // --- 2. le fond
    ajoute_disque(cone, -h, false);

    return cone.vertex_count() > 0;
}

void SceneEtudiant::draw_cone(const Transform &T, unsigned int tex, DrawParam &gl)
{
    gl.model(T);
    gl.texture(tex);
    gl.draw(cone);
}


/// ===================================================================================
/// SPHERE : rayon 0.5
/// ===================================================================================
bool SceneEtudiant::init_sphere()
{
    sphere = Mesh(GL_TRIANGLES);

    const float r = 0.5f;

    // grille de (NB_LAT + 1) x (NB_DIV + 1) sommets
    //   i : latitude,  theta de -pi/2 (pole sud) a pi/2 (pole nord)  -> v = i / NB_LAT
    //   j : longitude, phi de 0 a 2pi                                 -> u = j / NB_DIV
    // (la derniere colonne j = NB_DIV est un doublon de j = 0, avec u = 1, pour la texture)
    for (int i = 0; i <= NB_LAT; i++)
    {
        const float v = float(i) / NB_LAT;
        const float theta = PI * v - PI / 2;

        for (int j = 0; j <= NB_DIV; j++)
        {
            const float u = float(j) / NB_DIV;
            const float phi = 2 * PI * u;

            // point de la sphere de rayon 1 = direction du sommet = normale (la sphere est centree en O)
            const Vector n(std::cos(theta) * std::cos(phi),
                           std::sin(theta),
                           -std::cos(theta) * std::sin(phi));

            sphere.normal(n);
            sphere.texcoord(u, v);
            sphere.vertex(r * n.x, r * n.y, r * n.z);
        }
    }

    // 2 triangles par case de la grille
    const int L = NB_DIV + 1; // nombre de sommets par ligne
    for (int i = 0; i < NB_LAT; i++)
        for (int j = 0; j < NB_DIV; j++)
        {
            const unsigned int bas0 = i * L + j;
            const unsigned int bas1 = i * L + j + 1;
            const unsigned int haut1 = (i + 1) * L + j + 1;
            const unsigned int haut0 = (i + 1) * L + j;

            // aux poles, une des 2 moities de la case est un triangle plat : on ne la cree pas
            if (i > 0)
                sphere.triangle(bas0, bas1, haut1);
            if (i < NB_LAT - 1)
                sphere.triangle(bas0, haut1, haut0);
        }

    return sphere.vertex_count() > 0;
}

void SceneEtudiant::draw_sphere(const Transform &T, unsigned int tex, DrawParam &gl)
{
    gl.model(T);
    gl.texture(tex);
    gl.draw(sphere);
}


/// ===================================================================================
/// CUBE (fourni : data/cube.obj, de -0.5 a 0.5, avec normales et coordonnees de texture)
/// ===================================================================================
void SceneEtudiant::draw_cube(const Transform &T, unsigned int tex, DrawParam &gl)
{
    gl.model(T);
    gl.texture(tex);
    gl.draw(cube);
}


/// ===================================================================================
/// PARTIE 2 : AVION construit avec les formes de base et des transformations
///
/// Repere de l'avion : nez vers +X, ailes selon Z, haut = +Y.
/// (le schema du sujet utilise Z vers le haut ; ici Y est la verticale de la scene)
///
/// Chaque piece : T * Translation(position) * Rotation(orientation) * Scale(dimensions)
///   - Scale     : donne ses dimensions a la forme unitaire
///   - Rotation  : l'oriente (ex. axe Y du cylindre -> axe X de l'avion)
///   - Translation : la place dans le repere de l'avion
///   - T         : place l'avion entier dans la scene
/// ===================================================================================
void SceneEtudiant::draw_avion(const Transform &T, DrawParam &gl)
{
    // pieces tres fines (ailes, derive) : uniquement les faces avant, cf. debut_faces_avant()
    const GLboolean cull = debut_faces_avant();

    // --- couleurs des pieces (matieres)
    Material blanc(Color(0.9f, 0.9f, 0.92f));
    blanc.specular = Color(0.3f);
    blanc.ns = 40;
    Material bleu(Color(0.1f, 0.25f, 0.7f));
    bleu.specular = Color(0.2f);
    bleu.ns = 20;
    Material gris(Color(0.45f));
    gris.specular = Color(0.5f);
    gris.ns = 60;
    Material noir(Color(0.03f));
    Material vitre(Color(0.15f, 0.35f, 0.6f));
    vitre.specular = Color(0.9f);
    vitre.ns = 100;

    // --- dimensions (cf. schema du sujet)
    const float d = 1.2f;  // largeur (corde) de l'aile
    const float c = 0.15f; // l'aile est decalee de c sous l'axe du fuselage
    const float b = 1.8f;  // distance entre l'axe du fuselage et un reacteur

    // --- fuselage : sphere etiree selon X (l'ellipse noire du schema)
    gl.material(blanc);
    draw_sphere(T * Scale(6, 0.9f, 0.9f), 0, gl);

    // --- cockpit : petite sphere aplatie sur le dessus, a l'avant
    gl.material(vitre);
    draw_sphere(T * Translation(2.1f, 0.22f, 0) * Scale(1.2f, 0.5f, 0.55f), 0, gl);

    // --- ailes : un pave tres fin, d'envergure 7
    gl.material(bleu);
    draw_cube(T * Translation(0.3f, -c, 0) * Scale(d, 0.08f, 7), 0, gl);

    // --- empennage : derive verticale inclinee vers l'arriere + stabilisateur horizontal
    draw_cube(T * Translation(-2.5f, 0.6f, 0) * RotationZ(20) * Scale(1.0f, 1.1f, 0.08f), 0, gl);
    draw_cube(T * Translation(-2.6f, 0.1f, 0) * Scale(0.7f, 0.05f, 2.6f), 0, gl);

    // --- reacteurs : un sous chaque aile, a la distance b de l'axe
    for (int cote = -1; cote <= 1; cote += 2) // -1 : aile gauche, +1 : aile droite
    {
        // repere du reacteur : centre de la nacelle, sous l'aile
        const Transform R = T * Translation(0.8f, -c - 0.32f, cote * b);

        // mat qui relie le reacteur a l'aile
        gl.material(gris);
        draw_cube(R * Translation(-0.1f, 0.18f, 0) * Scale(0.6f, 0.25f, 0.06f), 0, gl);

        // nacelle : cylindre couche selon X (RotationZ(90) envoie l'axe Y du cylindre sur l'axe X)
        draw_cylinder(R * RotationZ(90) * Scale(0.44f, 1.2f, 0.44f), 0, gl);

        // tuyere : cone a l'arriere, pointe vers -X (RotationZ(90) envoie +Y sur -X)
        gl.material(noir);
        draw_cone(R * Translation(-0.6f - 0.15f, 0, 0) * RotationZ(90) * Scale(0.36f, 0.3f, 0.36f), 0, gl);

        // entree d'air : disque noir qui depasse un peu a l'avant de la nacelle
        draw_cylinder(R * Translation(0.62f, 0, 0) * RotationZ(90) * Scale(0.38f, 0.06f, 0.38f), 0, gl);
    }

    // on desactive les matieres pour ne pas changer la couleur des objets dessines ensuite
    gl.material(false);
    fin_faces_avant(cull);
}


/// ===================================================================================
/// PARTIE 3.1 : TERRAIN
///
/// Le maillage est construit dans le repere de la carte de hauteur (unite = 1 pixel) :
///   - le pixel (i, j) devient le sommet (i, hauteur, (H-1) - j)
///     (z = (H-1) - j : vu de dessus avec -Z vers le haut de l'ecran, l'image est a l'endroit)
///   - hauteur = niveau de gris (0 = noir, 1 = blanc) * TERRAIN_RELIEF
/// La transformation terrain_T (calculee dans init()) le met a la bonne taille et a la bonne
/// place dans la scene.
/// ===================================================================================
static const float TERRAIN_TAILLE = 40; // cote du terrain dans la scene
static const float TERRAIN_RELIEF = 28; // hauteur d'un pixel blanc, en pixels de la carte

/// hauteur du pixel (i, j) de la carte, en pixels. Hors de l'image, on prend le bord le plus proche.
static float hauteur_pixel(const Image &carte, int i, int j)
{
    i = std::max(0, std::min(i, int(carte.width()) - 1));
    j = std::max(0, std::min(j, int(carte.height()) - 1));
    const Color c = carte(i, j);
    return (c.r + c.g + c.b) / 3 * TERRAIN_RELIEF;
}

bool SceneEtudiant::init_terrain()
{
    terrain_hauteurs = read_image("data/terrain/terrain.png");
    const int W = terrain_hauteurs.width();
    const int H = terrain_hauteurs.height();
    if (W < 2 || H < 2)
        return false;

    terrain = Mesh(GL_TRIANGLES);

    // --- 1. un sommet par pixel, d'indice j * W + i
    for (int j = 0; j < H; j++)
        for (int i = 0; i < W; i++)
        {
            // normale : perpendiculaire a la pente, estimee avec les pixels voisins
            // (differences centrees ; au bord de l'image on prend le pixel lui-meme)
            const int ig = std::max(i - 1, 0), id = std::min(i + 1, W - 1); // voisins gauche / droite
            const int jb = std::max(j - 1, 0), jh = std::min(j + 1, H - 1); // voisins bas / haut
            const float dhdx = (hauteur_pixel(terrain_hauteurs, id, j) - hauteur_pixel(terrain_hauteurs, ig, j)) / (id - ig);
            const float dhdj = (hauteur_pixel(terrain_hauteurs, i, jh) - hauteur_pixel(terrain_hauteurs, i, jb)) / (jh - jb);

            // la surface est y = h(x, z) et sa normale est (-dh/dx, 1, -dh/dz).
            // ici z = (H-1) - j, donc dh/dz = -dh/dj
            terrain.normal(normalize(Vector(-dhdx, 1, dhdj)));

            // coordonnees de texture : l'image de texture recouvre tout le terrain
            terrain.texcoord(float(i) / (W - 1), float(j) / (H - 1));

            terrain.vertex(i, hauteur_pixel(terrain_hauteurs, i, j), (H - 1) - j);
        }

    // --- 2. deux triangles par case de 4 pixels voisins (sens trigo vu du dessus)
    for (int j = 0; j < H - 1; j++)
        for (int i = 0; i < W - 1; i++)
        {
            const unsigned int a = j * W + i;     // pixel (i, j)
            const unsigned int b = a + 1;         // pixel (i+1, j)
            const unsigned int c = a + W + 1;     // pixel (i+1, j+1)
            const unsigned int d = a + W;         // pixel (i, j+1)
            terrain.triangle(a, b, c);
            terrain.triangle(a, c, d);
        }

    return terrain.vertex_count() > 0;
}

void SceneEtudiant::draw_terrain(const Transform &T, unsigned int tex, DrawParam &gl)
{
    // le terrain est une surface sans epaisseur : au bord, on verrait son dessous (hachure)
    const GLboolean cull = debut_faces_avant();
    gl.model(T);
    gl.texture(tex);
    gl.draw(terrain);
    fin_faces_avant(cull);
}

/// hauteur du terrain dans la scene au point (x, z) de la scene.
/// On calcule la hauteur exactement comme le maillage : sur le triangle qui contient le point.
float SceneEtudiant::hauteur_terrain(const float x, const float z) const
{
    const int W = terrain_hauteurs.width();
    const int H = terrain_hauteurs.height();

    // point de la scene -> repere du terrain (en pixels de la carte)
    const Point p = Inverse(terrain_T)(Point(x, 0, z));
    const float fi = std::max(0.f, std::min(p.x, float(W - 1)));
    const float fj = std::max(0.f, std::min(float(H - 1) - p.z, float(H - 1)));

    // case (i0, j0) qui contient le point, et position (u, v) du point dans la case (entre 0 et 1)
    const int i0 = std::min(int(fi), W - 2);
    const int j0 = std::min(int(fj), H - 2);
    const float u = fi - i0;
    const float v = fj - j0;

    // hauteur des 4 coins de la case (memes noms que dans init_terrain)
    const float ha = hauteur_pixel(terrain_hauteurs, i0, j0);
    const float hb = hauteur_pixel(terrain_hauteurs, i0 + 1, j0);
    const float hc = hauteur_pixel(terrain_hauteurs, i0 + 1, j0 + 1);
    const float hd = hauteur_pixel(terrain_hauteurs, i0, j0 + 1);

    // interpolation sur le triangle (a, b, c) ou (a, c, d)
    float h;
    if (u >= v)
        h = ha + u * (hb - ha) + v * (hc - hb);
    else
        h = ha + v * (hd - ha) + u * (hc - hd);

    // repere du terrain -> scene
    return terrain_T(Point(p.x, h, p.z)).y;
}


/// ===================================================================================
/// PARTIE 3.2 : ARBRES (billboards)
///
/// Un arbre = des rectangles verticaux textures avec une image d'arbre dont le fond est
/// transparent. On croise 3 rectangles (a 0, 60 et 120 degres) pour que l'arbre ait du volume
/// quel que soit le point de vue.
/// Chaque rectangle : largeur 1 (de -0.5 a 0.5), hauteur 1 (y de 0 a 1). Le pied de l'arbre est
/// a l'origine : il suffit d'une translation vers un point du terrain pour l'y poser.
/// ===================================================================================
static const int NB_ARBRES = 150;

bool SceneEtudiant::init_tree()
{
    tree = Mesh(GL_TRIANGLES);

    for (int k = 0; k < 3; k++)
    {
        const float a = k * PI / 3; // 0, 60, 120 degres
        const float dx = 0.5f * std::cos(a);
        const float dz = -0.5f * std::sin(a);

        // normale vers le haut : le feuillage est eclaire comme le sol sous l'arbre,
        // quel que soit le cote d'ou on le regarde
        tree.normal(0, 1, 0);

        tree.texcoord(0, 0);
        const unsigned int p0 = tree.vertex(-dx, 0, -dz); // bas gauche
        tree.texcoord(1, 0);
        const unsigned int p1 = tree.vertex(dx, 0, dz);   // bas droite
        tree.texcoord(1, 1);
        const unsigned int p2 = tree.vertex(dx, 1, dz);   // haut droite
        tree.texcoord(0, 1);
        const unsigned int p3 = tree.vertex(-dx, 1, -dz); // haut gauche

        // face avant (sens trigo) et face arriere (sens inverse) : l'arbre se voit des deux cotes
        tree.triangle(p0, p1, p2);
        tree.triangle(p0, p2, p3);
        tree.triangle(p0, p2, p1);
        tree.triangle(p0, p3, p2);
    }

    return tree.vertex_count() > 0;
}

void SceneEtudiant::draw_tree(const Transform &T, unsigned int tex, DrawParam &gl)
{
    // chaque cote d'un rectangle a ses propres triangles : on ne dessine que ceux vus de face
    // (sinon la face arriere, dessinee par dessus, serait hachuree par le shader)
    const GLboolean cull = debut_faces_avant();

    gl.model(T);
    gl.alpha_texture(tex, 0.5f); // les pixels transparents de l'image (alpha < 0.5) ne sont pas dessines
    gl.draw(tree);
    gl.alpha_texture(0, 0);      // retour a une texture normale pour les objets suivants

    fin_faces_avant(cull);
}

/// nombre aleatoire entre min et max
static float aleatoire(const float min, const float max)
{
    return min + (max - min) * float(rand()) / float(RAND_MAX);
}

/// choisit la position, l'orientation, la taille et l'image de chaque arbre.
/// La hauteur du terrain (carte de hauteur) donne le y du pied de l'arbre.
void SceneEtudiant::init_forest()
{
    arbres.clear();
    arbres_texture.clear();
    srand(2024); // toujours la meme foret

    // hauteur dans la scene d'un pixel noir et d'un pixel blanc de la carte
    const float h_min = terrain_T(Point(0, 0, 0)).y;
    const float h_max = terrain_T(Point(0, TERRAIN_RELIEF, 0)).y;

    const float L = TERRAIN_TAILLE / 2 - 1; // pas d'arbre tout au bord du terrain
    int essais = 0;
    while (int(arbres.size()) < NB_ARBRES && essais < 100000)
    {
        essais++;
        const float x = aleatoire(-L, L);
        const float z = aleatoire(-L, L);

        // pas d'arbre sur les formes de base de la partie 1, ni sur le robot et bigguy (partie 7)
        if (std::fabs(x) < 4.5f && std::fabs(z + 3) < 1.5f)
            continue;
        if (std::hypot(x - ROBOT_X, z - ROBOT_Z) < 1.5f || std::hypot(x - BIGGUY_X, z - BIGGUY_Z) < 1.5f)
            continue;

        // la foret pousse a mi-hauteur : ni au fond des ravins, ni sur les sommets
        const float y = hauteur_terrain(x, z);
        const float altitude = (y - h_min) / (h_max - h_min);
        if (altitude < 0.3f || altitude > 0.75f)
            continue;

        const float taille = aleatoire(1.2f, 2.2f);
        // le pied est un peu enfonce dans le sol pour ne pas flotter dans les pentes
        arbres.push_back(Translation(x, y - 0.05f * taille, z) * RotationY(aleatoire(0, 360)) * Scale(taille, taille, taille));
        arbres_texture.push_back(rand() % 2 == 0 ? texture_arbre1 : texture_arbre2);
    }
}

void SceneEtudiant::draw_forest(DrawParam &gl)
{
    for (int k = 0; k < int(arbres.size()); k++)
        draw_tree(arbres[k], arbres_texture[k], gl);
}


/// ===================================================================================
/// PARTIE 3.3 : CUBEMAP
///
/// Un cube de cote 1 centre en O, vu de l'INTERIEUR :
///   - triangles dans le sens trigo vus de l'interieur, normales vers l'interieur
///   - texture : une image en croix de 4 colonnes x 3 lignes de cases carrees
///                    [ HAUT ]
///         [GAUCHE ][ AVANT ][DROITE ][ARRIERE]
///                    [ BAS  ]
///     AVANT = -Z (la direction de la camera au demarrage), DROITE = +X, HAUT = +Y.
/// ===================================================================================

/// ajoute une face carree au cubemap.
///   centre       : centre de la face
///   droite, haut : directions de la face telles qu'on les voit depuis l'interieur du cube
///   colonne, ligne : case de l'image en croix (ligne 0 = en bas de l'image)
///   eu, ev       : marge a l'interieur de la case, en u et en v (voir init_cubemap)
static void ajoute_face_cubemap(Mesh &m, const Point &centre, const Vector &droite, const Vector &haut,
                                const int colonne, const int ligne, const float eu, const float ev)
{
    // coins de la case dans l'image
    const float u0 = colonne / 4.0f + eu;
    const float u1 = (colonne + 1) / 4.0f - eu;
    const float v0 = ligne / 3.0f + ev;
    const float v1 = (ligne + 1) / 3.0f - ev;

    const Point coins[4] = {
        centre - 0.5f * droite - 0.5f * haut, // bas gauche
        centre + 0.5f * droite - 0.5f * haut, // bas droite
        centre + 0.5f * droite + 0.5f * haut, // haut droite
        centre - 0.5f * droite + 0.5f * haut, // haut gauche
    };
    const float u[4] = {u0, u1, u1, u0};
    const float v[4] = {v0, v0, v1, v1};

    unsigned int id[4];
    for (int k = 0; k < 4; k++)
    {
        // normale vers l'interieur : direction du coin vers le centre du cube.
        // Au centre de la face, cela donne exactement la normale de la face, et la luminosite
        // varie sans saut d'une face a l'autre : on ne voit pas les aretes du cube.
        m.normal(normalize(Point(0, 0, 0) - coins[k]));
        m.texcoord(u[k], v[k]);
        id[k] = m.vertex(coins[k]);
    }

    // sens trigo vu de l'interieur
    m.triangle(id[0], id[1], id[2]);
    m.triangle(id[0], id[2], id[3]);
}

bool SceneEtudiant::init_cubemap()
{
    cubemap = Mesh(GL_TRIANGLES);

    // Marge e : au bord d'une face, le filtrage de la texture melange les pixels des 2 cotes du bord.
    // Si la case voisine dans l'image est du vide (blanc), on verrait une ligne claire sur l'arete :
    // on rentre alors d'environ un demi-pixel dans la case.
    // Les 4 faces du milieu (gauche, avant, droite, arriere) sont cote a cote dans l'image :
    // entre elles, pas de marge en u, sinon l'image "saute" de quelques pixels a chaque arete.
    const float e = 0.0015f;

    //                           centre de la face   droite             haut              case  marges
    ajoute_face_cubemap(cubemap, Point(0, 0, -0.5f), Vector(1, 0, 0),  Vector(0, 1, 0),  1, 1, 0, e); // avant   (-Z)
    ajoute_face_cubemap(cubemap, Point(0.5f, 0, 0),  Vector(0, 0, 1),  Vector(0, 1, 0),  2, 1, 0, e); // droite  (+X)
    ajoute_face_cubemap(cubemap, Point(0, 0, 0.5f),  Vector(-1, 0, 0), Vector(0, 1, 0),  3, 1, 0, e); // arriere (+Z)
    ajoute_face_cubemap(cubemap, Point(-0.5f, 0, 0), Vector(0, 0, -1), Vector(0, 1, 0),  0, 1, 0, e); // gauche  (-X)
    ajoute_face_cubemap(cubemap, Point(0, 0.5f, 0),  Vector(1, 0, 0),  Vector(0, 0, 1),  1, 2, e, e); // haut    (+Y)
    ajoute_face_cubemap(cubemap, Point(0, -0.5f, 0), Vector(1, 0, 0),  Vector(0, 0, -1), 1, 0, e, e); // bas     (-Y)

    return cubemap.vertex_count() > 0;
}

void SceneEtudiant::draw_cubemap(const Transform &T, unsigned int tex, DrawParam &gl)
{
    gl.model(T);
    gl.texture(tex);
    // le ciel n'est pas eclaire par le soleil. Sans shading, gKit multiplie juste la couleur par la
    // composante z de la normale (repere camera) : avec les normales vers le centre et la camera au
    // centre du cube, cela vaut ~1 au milieu de l'ecran (un peu moins dans les coins).
    gl.shading(false);
    // le ciel est dessine sans ecrire dans le z-buffer : il reste toujours derriere la scene,
    // meme quand le terrain est plus loin que les faces du cube (camera tres eloignee).
    glDepthMask(GL_FALSE);
    gl.draw(cubemap);
    glDepthMask(GL_TRUE);
    gl.shading(true);
}


/// ===================================================================================
/// PARTIE 6 : ANIMATION
///
/// La trajectoire m_anim est une suite de N points V[0..N-1] (courbe de Bezier fermee,
/// dans un plan horizontal y = 12, au-dessus du terrain). L'avion la parcourt en boucle.
///
/// Les touches 1 a 4 montrent les etapes du sujet :
///   1 : l'objet saute d'un point a l'autre
///   2 : deplacement continu (interpolation lineaire entre 2 points), sans orientation
///   3 : + orientation vers le point vise (la direction "saute" a chaque point)
///   4 : + direction interpolee = tangente a la courbe (virages doux)   <- par defaut
/// ===================================================================================
static const float VITESSE_COURBE = 2; // nombre de points de la trajectoire parcourus par seconde
static const float DUREE_TOUR_GLOBE = 10; // duree d'un tour du globe sur lui-meme, en secondes

Transform SceneEtudiant::transformation_sur_courbe(const float t)
{
    const int N = m_anim.nb_points();
    if (N < 3)
        return Identity();

    // --- 1. segment courant [V[i], V[i+1]] et position f dans ce segment (entre 0 et 1)
    // ex. t = 3.6 : i = 3, f = 0.6
    // la courbe est fermee : apres le dernier point, on revient au premier (modulo N)
    const float tt = std::fmod(t, float(N)); // t >= 0
    const int i = int(tt);
    const float f = tt - i;
    const int precedent = (i - 1 + N) % N;
    const int suivant = (i + 1) % N;
    const int apres_suivant = (i + 2) % N;

    const Vector A(m_anim[i]);       // V[i]
    const Vector B(m_anim[suivant]); // V[i+1]

    // --- 2. position
    Point position;
    if (m_mode_animation == 1)
        position = Point(A); // etape 1 : on reste sur V[i], puis on saute au point suivant
    else
        position = Point((1 - f) * A + f * B); // etape 2 : interpolation lineaire, 40% de V[3] + 60% de V[4] pour t = 3.6

    if (m_mode_animation <= 2)
        return Translation(Vector(position)); // pas d'orientation

    // --- 3. direction de deplacement
    Vector dir;
    if (m_mode_animation == 3)
    {
        // etape 3 : vers le point vise. dir = V[i+1] - position a la meme direction que V[i+1] - V[i]
        // (on prend V[i+1] - V[i], qui ne s'annule pas quand l'objet arrive sur V[i+1])
        dir = B - A;
    }
    else
    {
        // etape 4 : on interpole la direction. En chaque point V[k], la tangente a la courbe est
        // estimee par V[k+1] - V[k-1] (differences centrees). Entre V[i] et V[i+1], on passe
        // progressivement de la tangente en V[i] a la tangente en V[i+1] : plus de saut.
        const Vector tangente_A = normalize(B - Vector(m_anim[precedent]));     // tangente en V[i]
        const Vector tangente_B = normalize(Vector(m_anim[apres_suivant]) - A); // tangente en V[i+1]
        dir = (1 - f) * tangente_A + f * tangente_B;
    }

    // --- 4. orientation : au repos l'objet est aligne avec X = (1, 0, 0).
    // Matrice de passage : X -> dir, Y reste vertical, Z = dir ^ Y.
    // (Y = Z ^ X donne (0, 1, 0) car la courbe est horizontale ; ecrit ainsi, le repere reste
    //  orthonorme meme si la courbe montait ou descendait un peu)
    const Vector X = normalize(dir);
    const Vector Z = normalize(cross(X, Vector(0, 1, 0)));
    const Vector Y = cross(Z, X);

    // colonnes de la matrice : les nouveaux axes X, Y, Z et la position (translation)
    return Transform(X, Y, Z, Vector(position));
}


/// ===================================================================================
/// PARTIE 7 : MONDE VIRTUEL
///   - un lac : surface d'eau transparente, avec une texture creee pour le TP qui defile
///   - un bateau en bois (texture creee pour le TP) qui tourne en rond sur le lac et tangue
///   - des objets importes : le robot (avec ses matieres) et bigguy (fichiers .obj)
///   - des oiseaux animes avec une texture animee (planche de 14 images)
/// ===================================================================================
static const float LAC_REPETITIONS = 8;   // la texture d'eau est repetee 8 fois sur la largeur du terrain
static const float DUREE_TOUR_BATEAU = 40; // secondes pour un tour du bateau sur le lac

/// texture qui se repete quand les coordonnees de texture depassent 1
/// (read_srgb_texture() de gKit "etire" le bord de l'image a la place)
static void texture_repetee(const GLuint texture)
{
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glBindTexture(GL_TEXTURE_2D, 0);
}

/// --- LAC
/// Un grand rectangle horizontal qui couvre tout le terrain, a la hauteur NIVEAU_EAU :
/// l'eau n'apparait que la ou le terrain est plus bas (ravins, cuvettes), le reste est cache
/// sous le terrain par le z-buffer.
bool SceneEtudiant::init_lac()
{
    lac = Mesh(GL_TRIANGLES);
    const float L = TERRAIN_TAILLE / 2;
    const float R = LAC_REPETITIONS;

    lac.normal(0, 1, 0);
    lac.texcoord(0, 0);
    const unsigned int a = lac.vertex(-L, 0, L);
    lac.texcoord(R, 0);
    const unsigned int b = lac.vertex(L, 0, L);
    lac.texcoord(R, R);
    const unsigned int c = lac.vertex(L, 0, -L);
    lac.texcoord(0, R);
    const unsigned int d = lac.vertex(-L, 0, -L);
    lac.triangle(a, b, c); // sens trigo vu du dessus
    lac.triangle(a, c, d);

    // on garde les coordonnees de texture de depart : update() les decale pour faire couler l'eau
    lac_texcoords = lac.texcoords();
    return true;
}

void SceneEtudiant::draw_lac(const Transform &T, DrawParam &gl)
{
    const GLboolean cull = debut_faces_avant();

    // Eau semi-transparente. Le shader de gKit ecrit toujours alpha = 1 : on fixe donc la
    // transparence avec une constante de melange :
    //     couleur affichee = 0.65 * couleur de l'eau + 0.35 * couleur deja dessinee (le fond du lac)
    // Le lac est dessine en dernier, apres tout ce qui peut se trouver dessous.
    glEnable(GL_BLEND);
    glBlendColor(0, 0, 0, 0.65f);
    glBlendFunc(GL_CONSTANT_ALPHA, GL_ONE_MINUS_CONSTANT_ALPHA);

    // matiere avec des reflets du soleil (speculaire) ; la texture d'eau donne la couleur
    Material eau(Color(1));
    eau.diffuse_texture = texture_eau;
    eau.specular = Color(0.8f);
    eau.ns = 60;

    gl.model(T);
    gl.material(eau);
    gl.draw(lac);
    gl.material(false);

    glDisable(GL_BLEND);
    fin_faces_avant(cull);
}

/// --- BATEAU : construit avec les formes de base, comme l'avion. Nez vers +X.
void SceneEtudiant::draw_bateau(const Transform &T, DrawParam &gl)
{
    const GLboolean cull = debut_faces_avant(); // voile tres fine, cf. debut_faces_avant()

    // coque en bois : un pave + une pointe a l'avant (cone couche : RotationZ(-90) envoie son axe Y sur +X)
    draw_cube(T * Translation(0, 0.1f, 0) * Scale(2.2f, 0.45f, 0.9f), texture_bois, gl);
    draw_cone(T * Translation(1.4f, 0.1f, 0) * RotationZ(-90) * Scale(0.45f, 0.6f, 0.9f), texture_bois, gl);

    // mat
    gl.material(Material(Color(0.25f, 0.15f, 0.08f)));
    draw_cylinder(T * Translation(0.2f, 1.3f, 0) * Scale(0.08f, 2.4f, 0.08f), 0, gl);

    // voile
    Material toile(Color(0.95f, 0.93f, 0.85f));
    toile.specular = Color(0.1f);
    toile.ns = 10;
    gl.material(toile);
    draw_cube(T * Translation(-0.35f, 1.5f, 0) * Scale(1.0f, 1.6f, 0.03f), 0, gl);

    gl.material(false);
    fin_faces_avant(cull);
}

/// --- OBJET IMPORTE : bigguy (data/bigguy.obj, de -9.4 a 11.6 en hauteur)
bool SceneEtudiant::init_bigguy()
{
    bigguy = read_mesh("data/bigguy.obj");
    return bigguy.vertex_count() > 0;
}

void SceneEtudiant::draw_bigguy(const Transform &T, DrawParam &gl)
{
    Material peau(Color(0.45f, 0.7f, 0.3f));
    peau.specular = Color(0.3f);
    peau.ns = 30;

    // mis a l'echelle (hauteur 21 -> 1.9) et pose sur ses pieds (y = -9.44 dans le fichier)
    const float s = 0.09f;
    gl.model(T * Scale(s, s, s) * Translation(0, 9.44f, 0));
    gl.material(peau);
    gl.draw(bigguy);
    gl.material(false);
}

/// --- OISEAUX : billboards avec une texture animee
/// lifgraphique/data/textures_animes/oiseau.png contient 14 images d'un battement d'ailes,
/// rangees dans une grille de 5 colonnes x 3 lignes. Pour animer l'oiseau, on affiche une image
/// differente de la grille a chaque instant.
static const int OISEAU_IMAGES = 14;
static const int OISEAU_COLONNES = 5;
static const int OISEAU_LIGNES = 3;
static const float OISEAU_IMAGES_PAR_SECONDE = 14; // un battement d'ailes par seconde
static const int NB_OISEAUX = 6;

/// Le maillage contient un rectangle par image de la grille, et une deuxieme version en miroir
/// (oiseau qui vole vers la gauche). Le rectangle numero q = 2 * image + miroir occupe les
/// indices 6q a 6q+5 : draw_oiseau() ne dessine que celui-la.
bool SceneEtudiant::init_oiseau()
{
    oiseau = Mesh(GL_TRIANGLES);

    // proportions d'une case de l'image (551 x 304 pixels, 5 x 3 cases)
    const float largeur = 1;
    const float hauteur = (304.f / OISEAU_LIGNES) / (551.f / OISEAU_COLONNES);

    for (int image = 0; image < OISEAU_IMAGES; image++)
        for (int miroir = 0; miroir < 2; miroir++)
        {
            // case de l'image dans la grille. Ligne 0 = en haut de l'image, donc v le plus grand.
            const int colonne = image % OISEAU_COLONNES;
            const int ligne = image / OISEAU_COLONNES;
            float u0 = float(colonne) / OISEAU_COLONNES;
            float u1 = float(colonne + 1) / OISEAU_COLONNES;
            const float v0 = 1 - float(ligne + 1) / OISEAU_LIGNES;
            const float v1 = 1 - float(ligne) / OISEAU_LIGNES;
            if (miroir)
                std::swap(u0, u1);

            // rectangle vertical centre en O, face vers +Z
            oiseau.normal(0, 0, 1);
            oiseau.texcoord(u0, v0);
            const unsigned int a = oiseau.vertex(-largeur / 2, -hauteur / 2, 0);
            oiseau.texcoord(u1, v0);
            const unsigned int b = oiseau.vertex(largeur / 2, -hauteur / 2, 0);
            oiseau.texcoord(u1, v1);
            const unsigned int c = oiseau.vertex(largeur / 2, hauteur / 2, 0);
            oiseau.texcoord(u0, v1);
            const unsigned int d = oiseau.vertex(-largeur / 2, hauteur / 2, 0);
            oiseau.triangle(a, b, c);
            oiseau.triangle(a, c, d);
        }

    return oiseau.vertex_count() > 0;
}

void SceneEtudiant::draw_oiseau(const Transform &T, const int image, const bool miroir, DrawParam &gl)
{
    // le rectangle de cette image : 6 indices (2 triangles) a partir de l'indice 6q
    const int q = 2 * image + (miroir ? 1 : 0);
    const TriangleGroup rectangle = {0, 6 * q, 6};

    gl.model(T);
    gl.alpha_texture(texture_oiseau, 0.5f); // fond transparent
    gl.shading(false);                      // dessin "cartoon" : on garde les couleurs de l'image
    gl.draw(rectangle, oiseau);
    gl.shading(true);
    gl.alpha_texture(0, 0);
}

void SceneEtudiant::draw_oiseaux(const Point &position_camera, DrawParam &gl)
{
    for (int k = 0; k < NB_OISEAUX; k++)
    {
        // chaque oiseau tourne en rond au-dessus du terrain, avec son rayon, sa hauteur et sa vitesse
        // (un sur deux tourne dans l'autre sens)
        const float rayon = 5 + 1.2f * k;
        const float vitesse = (k % 2 == 0 ? 1 : -1) * (25 - 2 * k); // degres par seconde
        const float a = radians(vitesse * m_temps + 60 * k);
        const Point p(rayon * std::cos(a), 6.5f + 0.4f * k + 0.3f * std::sin(2 * m_temps + k), -rayon * std::sin(a));

        // direction de vol : tangente au cercle, dans le sens de rotation
        const Vector vol = (vitesse > 0 ? 1.f : -1.f) * Vector(-std::sin(a), 0, -std::cos(a));

        // billboard : le rectangle (face vers +Z) est tourne pour faire face a la camera
        //   lacet   : rotation autour de Y vers la camera
        //   tangage : on le penche vers la camera si elle est au-dessus ou en dessous
        const Vector d = position_camera - p;
        const float lacet = degrees(std::atan2(d.x, d.z));
        const float tangage = degrees(std::atan2(d.y, std::sqrt(d.x * d.x + d.z * d.z)));
        const Transform T = Translation(Vector(p)) * RotationY(lacet) * RotationX(-tangage) * Scale(1.2f, 1.2f, 1.2f);

        // sur l'image, l'oiseau regarde vers la droite (+X du rectangle) :
        // s'il vole vers la gauche de l'ecran, on prend l'image en miroir
        const bool miroir = dot(vol, T(Vector(1, 0, 0))) < 0;

        // texture animee : l'image change OISEAU_IMAGES_PAR_SECONDE fois par seconde,
        // decalee pour chaque oiseau pour qu'ils ne battent pas des ailes en meme temps
        const int image = int(m_temps * OISEAU_IMAGES_PAR_SECONDE + 5 * k) % OISEAU_IMAGES;
        draw_oiseau(T, image, miroir, gl);
    }
}


/// ===================================================================================
/// ---- CREATION des objets de la scene etudiant
/// ===================================================================================
bool SceneEtudiant::init()
{
    // --- CREATION des objets
    // exemple : creation mesh d un robot avec la fonction init_robot()
    if (init_robot() == false)
    {
        printf("init robot failed.\n");
        return false;
    }

    // exemple : creation directe du mesh d un cube
    cube = read_mesh("data/cube.obj");
    if (cube.vertex_count() == 0)
        return false;

    // formes de base
    if (init_cylinder() == false)
    {
        printf("init cylinder failed.\n");
        return false;
    }
    if (init_cone() == false)
    {
        printf("init cone failed.\n");
        return false;
    }
    if (init_sphere() == false)
    {
        printf("init sphere failed.\n");
        return false;
    }

    // --- LOAD des textures
    texture_papillon = read_srgb_texture(0, "data/papillon.png");
    if (texture_papillon == 0)
        return false; // pas de texture, pas de texture...

    texture_monde = read_srgb_texture(0, "data/monde.jpg"); // carte du monde, parfaite pour la sphere
    if (texture_monde == 0)
        return false;

    texture_grille = read_srgb_texture(0, "data/grid.png"); // damier : pratique pour verifier les coordonnees de texture
    if (texture_grille == 0)
        return false;

    // --- partie 3.1 : terrain
    if (init_terrain() == false)
    {
        printf("init terrain failed.\n");
        return false;
    }
    // taille et position du terrain dans la scene : cote TERRAIN_TAILLE, centre en (0, 0)
    // (le maillage est en pixels de la carte : on le met a l'echelle puis on le centre)
    {
        const float s = TERRAIN_TAILLE / (terrain_hauteurs.width() - 1);
        const float profondeur = s * (terrain_hauteurs.height() - 1);
        terrain_T = Translation(-TERRAIN_TAILLE / 2, 0, -profondeur / 2) * Scale(s, s, s);
    }
    texture_terrain = read_srgb_texture(0, "data/terrain/terrain_texture.png");
    if (texture_terrain == 0)
        return false;

    // --- partie 3.2 : arbres
    if (init_tree() == false)
    {
        printf("init tree failed.\n");
        return false;
    }
    texture_arbre1 = read_srgb_texture(0, "data/billboard/arbre.png");
    texture_arbre2 = read_srgb_texture(0, "data/billboard/tree1.png");
    if (texture_arbre1 == 0 || texture_arbre2 == 0)
        return false;
    init_forest(); // apres le terrain et les textures des arbres

    // --- partie 3.3 : cubemap
    if (init_cubemap() == false)
    {
        printf("init cubemap failed.\n");
        return false;
    }
    texture_cubemap = read_srgb_texture(0, "data/cubemap/skybox.png");
    if (texture_cubemap == 0)
        return false;

    /// Creation des donnees de la courbe de Bezier pour l animation
    m_anim.init("lifgraphique/data/animation/anim1.ani");

    // --- partie 7 : monde virtuel
    if (init_lac() == false || init_oiseau() == false)
    {
        printf("init lac / oiseau failed.\n");
        return false;
    }
    if (init_bigguy() == false)
    {
        printf("init bigguy failed.\n");
        return false;
    }
    // textures creees pour le TP (lifgraphique/data/textures/genere_textures.py)
    texture_eau = read_srgb_texture(0, "lifgraphique/data/textures/eau.png");
    texture_bois = read_srgb_texture(0, "lifgraphique/data/textures/bois.png");
    // texture animee : planche de 14 images
    texture_oiseau = read_srgb_texture(0, "lifgraphique/data/textures_animes/oiseau.png");
    if (texture_eau == 0 || texture_bois == 0 || texture_oiseau == 0)
        return false;
    texture_repetee(texture_eau); // repetee LAC_REPETITIONS fois sur le lac

    // --- partie 6 : animation
    m_temps = 0;
    m_mode_animation = 4;
    printf("[1] [2] [3] [4] etapes de l'animation (partie 6), [z] affiche la trajectoire\n");

    return true;
}


/// ===================================================================================
/// --- DESSIN des objets de la scene etudiant
/// ===================================================================================
void SceneEtudiant::render(DrawParam &gl, const Orbiter &camera)
{
    // --- partie 3.3 : cubemap
    // Il est centre sur la camera : la camera est toujours au centre du cube, le ciel parait
    // infiniment loin et on ne sort jamais du cube, meme en dezoomant beaucoup.
    // Cote 400 : il entoure largement le terrain (40) et reste avant le plan "far" de la camera.
    const Point position_camera = Inverse(camera.view())(Point(0, 0, 0));
    draw_cubemap(Translation(position_camera.x, position_camera.y, position_camera.z) * Scale(400, 400, 400),
                 texture_cubemap, gl);

    // --- partie 3.1 : terrain
    draw_terrain(terrain_T, texture_terrain, gl);

    // --- partie 3.2 : arbres poses sur le terrain
    draw_forest(gl);

    // --- partie 1 : les formes de base texturees, posees sur le terrain
    draw_cube(Translation(-3, hauteur_terrain(-3, -3) + 0.5f, -3), texture_papillon, gl);
    draw_cylinder(Translation(-1, hauteur_terrain(-1, -3) + 0.5f, -3), texture_grille, gl);
    draw_cone(Translation(1, hauteur_terrain(1, -3) + 0.5f, -3), texture_grille, gl);

    // --- partie 6.1 : le globe tourne sur lui-meme (un tour en DUREE_TOUR_GLOBE secondes).
    // Translation * Rotation : la rotation se fait d'abord, autour du centre du globe, puis on le
    // deplace. (Rotation * Translation le ferait tourner autour de l'axe Y de la scene.)
    const float angle_globe = 360 * m_temps / DUREE_TOUR_GLOBE;
    draw_sphere(Translation(3, hauteur_terrain(3, -3) + 0.5f, -3) * RotationY(angle_globe), texture_monde, gl);

    // --- parties 2 et 6 : l'avion suit la trajectoire
    draw_avion(transformation_sur_courbe(m_temps * VITESSE_COURBE) * Scale(0.5f), gl);

    // --- partie 7 : objets importes, poses sur le terrain
    draw_robot(Translation(ROBOT_X, hauteur_terrain(ROBOT_X, ROBOT_Z), ROBOT_Z) * Scale(0.4f, 0.4f, 0.4f), 0, gl);
    draw_bigguy(Translation(BIGGUY_X, hauteur_terrain(BIGGUY_X, BIGGUY_Z), BIGGUY_Z) * RotationY(-30), gl);

    // --- partie 7 : le bateau fait le tour du lac et tangue
    // position sur un cercle de rayon 1 ; il avance dans la direction (-sin a, 0, -cos a),
    // donc son nez (+X) doit etre tourne de a + 90 degres autour de Y
    {
        const float a = 360 * m_temps / DUREE_TOUR_BATEAU;
        const float x = BATEAU_X + std::cos(radians(a));
        const float z = BATEAU_Z - std::sin(radians(a));
        const float y = NIVEAU_EAU + 0.04f * std::sin(2 * m_temps); // monte et descend avec les vagues
        draw_bateau(Translation(x, y, z) * RotationY(a + 90)
                        * RotationX(4 * std::sin(1.3f * m_temps))   // roulis
                        * RotationZ(2 * std::sin(0.9f * m_temps))   // tangage
                        * Scale(0.8f, 0.8f, 0.8f),
                    gl);
    }

    // --- partie 7 : les oiseaux (texture animee), face a la camera
    draw_oiseaux(position_camera, gl);

    // --- partie 7 : le lac, en dernier car il est transparent
    draw_lac(Translation(0, NIVEAU_EAU, 0), gl);
}


/// ===================================================================================
/// --- ANIMATION des objets de la scene etudiant
/// ===================================================================================
void SceneEtudiant::update(const float time, const float delta)
{
    // global_time() est en millisecondes
    m_temps = time / 1000;

    // partie 7 : l'eau coule. On decale les coordonnees de texture du lac (texture animee).
    // fmod : on reste entre 0 et 1, la texture se repete de toute facon tous les 1.
    const float du = std::fmod(0.03f * m_temps, 1.f);
    const float dv = std::fmod(0.015f * m_temps, 1.f);
    for (int k = 0; k < int(lac_texcoords.size()); k++)
        lac.texcoord(k, lac_texcoords[k].x + du, lac_texcoords[k].y + dv);

    // touches 1 a 4 : etape de l'animation a afficher
    for (int k = 1; k <= 4; k++)
        if (key_state('0' + k))
        {
            clear_key_state('0' + k);
            m_mode_animation = k;
            printf("animation : etape %d\n", k);
        }
}
