#ifndef _SCENE_ETUDIANT_H
#define _SCENE_ETUDIANT_H

#include <vector>

#include "vec.h"
#include "mat.h"
#include "mesh.h"
#include "texture.h"
#include "image.h"
#include "image_io.h"

#include "window.h"
#include "app_camera.h"
#include "wavefront.h"
#include "draw.h"

#include "AnimationCurve.h"

class SceneEtudiant
{
public:
    /// ---- CREATION des objets de la scene etudiant
    bool init();

    /// ---- DESSIN des objets de la scene etudiant
    void render(DrawParam &gl, const Orbiter& camera);

    /// ---- ANIMATION des objets de la scene etudiant
    void update(const float time, const float delta);

    /// Trajectoire pour l animation
    AnimationCurve m_anim;

protected:

    /// ---  Declaration des fonction de creation de Mesh -- init_votreObjet()
    // exemple : un robot
    bool init_robot();

    /// Formes de base : centrees a l'origine, de taille unitaire.
    /// Comme le cube fourni (data/cube.obj), elles tiennent dans le cube [-0.5, 0.5]^3 :
    /// diametre 1, hauteur 1, axe vertical = Y.
    /// Ainsi Scale(sx, sy, sz) donne directement les dimensions de la forme dans la scene.
    bool init_cylinder();
    bool init_cone();
    bool init_sphere();

    /// --- Declaration des fonctions de dessin de Mesh -- draw_votreObjet(const Transform& T, unsigned int tex, DrawParam &gl)
    // exemple : un robot
    void draw_robot(const Transform& T, unsigned int tex, DrawParam &gl);

    /// formes de base
    void draw_cube(const Transform& T, unsigned int tex, DrawParam &gl);
    void draw_cylinder(const Transform& T, unsigned int tex, DrawParam &gl);
    void draw_cone(const Transform& T, unsigned int tex, DrawParam &gl);
    void draw_sphere(const Transform& T, unsigned int tex, DrawParam &gl);

    /// objet complexe (partie 2) : un avion construit avec les formes de base.
    /// Au repos, le nez de l'avion pointe vers +X, les ailes sont selon Z, le haut est +Y.
    void draw_avion(const Transform& T, DrawParam &gl);

    /// --- Partie 3 : terrain, arbres (billboards), cubemap
    bool init_terrain();    // maillage construit a partir de la carte de hauteur
    bool init_tree();       // support du billboard : 3 rectangles croises
    bool init_cubemap();    // cube vu de l'interieur, texture en croix
    void init_forest();     // position des arbres sur le terrain

    void draw_terrain(const Transform& T, unsigned int tex, DrawParam &gl);
    void draw_tree(const Transform& T, unsigned int tex, DrawParam &gl);
    void draw_forest(DrawParam &gl);
    void draw_cubemap(const Transform& T, unsigned int tex, DrawParam &gl);

    /// hauteur du terrain dans la scene, au point (x, z) de la scene
    float hauteur_terrain(const float x, const float z) const;

    /// --- Partie 6 : animation
    /// place et oriente un objet sur la trajectoire m_anim, au parametre t
    /// (t = 3.6 : entre les points 3 et 4 de la trajectoire, a 60% du point 4)
    Transform transformation_sur_courbe(const float t);

    float m_temps;          // temps ecoule depuis le lancement, en secondes
    int m_mode_animation;   // etape de la partie 6 affichee (touches 1 a 4), cf. transformation_sur_courbe()

    /// --- Partie 7 : monde virtuel
    bool init_lac();        // surface de l'eau
    bool init_oiseau();     // rectangles du billboard de l'oiseau, un par image de l'animation
    bool init_bigguy();     // objet importe (fichier .obj)

    void draw_lac(const Transform& T, DrawParam &gl);
    void draw_bateau(const Transform& T, DrawParam &gl);
    void draw_bigguy(const Transform& T, DrawParam &gl);
    void draw_oiseau(const Transform& T, const int image, const bool miroir, DrawParam &gl);
    void draw_oiseaux(const Point& position_camera, DrawParam &gl);

    Mesh lac;
    Mesh oiseau;
    Mesh bigguy;
    std::vector<vec2> lac_texcoords;            // coordonnees de texture du lac avant defilement
    std::vector<TriangleGroup> robot_groupes;   // triangles du robot regroupes par matiere

    GLuint texture_eau;
    GLuint texture_bois;
    GLuint texture_oiseau;

    /// --- Declaration des Mesh de la scene etudiant
    Mesh robot;
    Mesh cube;
    Mesh cylinder;
    Mesh cone;
    Mesh sphere;
    Mesh terrain;
    Mesh tree;
    Mesh cubemap;
    Transform model;

    /// terrain
    Image terrain_hauteurs;     // carte de hauteur (niveaux de gris)
    Transform terrain_T;        // place le terrain (en pixels de la carte) dans la scene

    /// arbres : une transformation et une texture par arbre
    std::vector<Transform> arbres;
    std::vector<GLuint> arbres_texture;

    /// --- dDclaration des textures de la scene etudiant
    GLuint texture_papillon;
    GLuint texture_monde;
    GLuint texture_grille;
    GLuint texture_terrain;
    GLuint texture_arbre1;
    GLuint texture_arbre2;
    GLuint texture_cubemap;

};


// On declare aussi une fonction utilitaire...
void update_position( Transform &, const Orbiter&, SDL_Keymod kmod = KMOD_NONE );

#endif
