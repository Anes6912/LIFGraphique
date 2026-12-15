#include "vec.h"
#include "mat.h"
#include "mesh.h"
#include "texture.h"

#include "window.h"
#include "app_camera.h"
#include "wavefront.h"
#include "draw.h"

#include "SceneEtudiant.h"

#include "AnimationCurve.h"

// UTILITAIRES : variable et methodes

/// creation d'une grille + axes du repere
Mesh init_grid(const int n = 10)
{
    Mesh grid = Mesh(GL_LINES);

    // grille
    grid.color(White());

    float w = float(n - 1) / 2;
    for (int x = 0; x < n; x++)
    {
        grid.vertex(x - w, 0, -w);
        grid.vertex(x - w, 0, w);
    }
    for (int z = 0; z < n; z++)
    {
        grid.vertex(-w, 0, z - w);
        grid.vertex(w, 0, z - w);
    }

    // axes XYZ
    grid.color(Red());
    grid.vertex(0, .1, 0);
    grid.vertex(1, .1, 0);

    grid.color(Green());
    grid.vertex(0, .1, 0);
    grid.vertex(0, 1, 0);

    grid.color(Blue());
    grid.vertex(0, .1, 0);
    grid.vertex(0, .1, 1);

    glLineWidth(2);

    return grid;
}

/// methode utilitaire qui deplace un objet avec les touches du clavier + ctrl / alt / etc, en utilisant le point de vue de la camera...
/// ie gauche / droite + haut / bas correctement oriente dans l'image.
void update_position(Transform &m, const Orbiter &camera, SDL_Keymod kmod)
{
    if ((kmod != KMOD_NONE) && (SDL_GetModState() & kmod) == 0)
        return;                                                      // pas la bonne combinaison de touches...
    if ((kmod == KMOD_NONE) && (SDL_GetModState() & ~KMOD_NUM) != 0) // ignore numlock
        return;                                                      // pas la bonne combinaison de touches...

    float step = float(3) / float(60); // vitesse de deplacement, 3 blocs par seconde (si 60 images par seconde)

    // construit un repere oriente en fonction de la camera pour les deplacements.
    Transform view_inv = Inverse(camera.view());

    Vector X = step * view_inv(Vector(1, 0, 0));
    Vector Y = step * Vector(0, 1, 0);
    Vector Z = step * normalize(cross(X, Y));

    Transform local;
    if (key_state(SDLK_LEFT))
        local = local * Translation(-X);
    if (key_state(SDLK_RIGHT))
        local = local * Translation(X);
    if (key_state(SDLK_UP))
        local = local * Translation(-Z);
    if (key_state(SDLK_DOWN))
        local = local * Translation(Z);
    if (key_state(SDLK_PAGEUP))
        local = local * Translation(Y);
    if (key_state(SDLK_PAGEDOWN))
        local = local * Translation(-Y);

    m = m * local;
}

class Viewer
{
public:
    /// initialisation
    bool init()
    {
        // camera
        camera.lookat(Point(0, 2, 0), 500); // 500 : regle aussi le plan "far", assez loin pour le ciel (cube de 400)
        camera.move(91);                    // puis on rapproche la camera a 45 (500 * 0.09) : vue d'ensemble du terrain
        camera.projection(window_width(), window_height(), 45);

        // creation des objets du viewer
        grille = init_grid();
        cube = read_mesh("data/cube.obj");

        // init du temps pour les animations
        last_time = global_time();

        // ---- creation des objets de la scene etudiant
        if (scene_etu.init() == false)
            return false;

        return true;
    }

    /// nettoyage
    void quit() {}

    /// active ou pas les options d'affichage
    void update_draw_params(DrawParam &params)
    {
        if (key_state('h')) // visalusation de l aide
        {
            clear_key_state('h');
            printf("\n");
            printf("[f] cullFaces on/off\n");
            printf("[w] Wireframe on/off\n");
            printf("[n] debug Normals on/off\n    [p][+] longer normals\n    [m][-] shorter normals\n");
            printf("[a] show XYZ Axes and light on/off\n");
            printf("[c] copy / store viewpoint\n");
            printf("[v] paste / load viewpoint\n");
        }

        // faces cachees
        static bool cullface = false;
        if (key_state('f'))
        {
            clear_key_state('f');
            cullface = !cullface;
        }

        if (cullface)
            glEnable(GL_CULL_FACE);
        else
            glDisable(GL_CULL_FACE);

        // wireframe
        static int wireframe = 0;
        if (key_state('w'))
        {
            clear_key_state('w');
            wireframe = (wireframe + 1) % 3;
            params.wireframe(wireframe == 1); // 0 : normal, 1 : aretes par dessus, 2 : fil de fer seul
        }
        if (wireframe == 2)
            glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
        else
            glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);

        // debug des normales
        static bool debug = false;
        if (key_state('n'))
        {
            clear_key_state('n');
            debug = !debug;
            params.debug_normals(debug);
        }

        // grille/axes
        static bool axes = true;
        if (key_state('a'))
        {
            clear_key_state('a');
            axes = !axes;
        }

        // recompile les shaders
        if (key_state('r'))
        {
            clear_key_state('r');
            PipelineCache::manager().reload();
        }

        // affiche la trajectoire pour l animation
        static bool draw_animation = false;
        if (key_state('z'))
        {
            clear_key_state('z');
            draw_animation = !draw_animation;
        }

        // camera avec les proportions de la fenetre
        params.camera(camera, window_width(), window_height(), 45);

        // lumiere
        params.light(lumiere(Origin()), Color(1));
        params.light(true);
        params.sun(true); // par defaut
        params.sky(true); // par defaut

        // affichage des axes et de la grille
        if (axes)
        {
            params.model(Identity());
            params.draw(grille);

            params.shading(false);
            params.texture(0);
            params.draw(cube, lumiere * Scale(0.5));
            params.shading(true);
        }

        // affiche la trajectoire pour l animation
        if (draw_animation)
            scene_etu.m_anim.draw(camera);

        // etat par defaut
        params.model(Identity());
        params.texture(0);
        params.shading(true);
    }

    /// on dessine
    void render()
    {
        /// deplace la lumiere
        update_position(lumiere, camera, KMOD_CAPS);

        /// dessine la grille et les axes, etc...
        update_draw_params(gl);

        /// --- ANIMATION
        float time = global_time();

        /// --- scene etudiant
        scene_etu.update(time, time - last_time);

        // time..
        last_time = time;

        /// --- RENDU
        gl.model(Identity());

        /// --- scene etudiant
        scene_etu.render(gl, camera);

        /// deplace la camera + copier / coller camera + screenshots...
        update_camera(camera);
    }

protected:
    // affichage
    Orbiter camera;
    Transform lumiere;
    DrawParam gl;

    /// objets de type Mesh
    Mesh grille;
    Mesh cube;

    // temps pour les animations
    float last_time;

    // -- pour la scene etudiant
    SceneEtudiant scene_etu;
};

/// programme principal
int main(int argc, char *argv[])
{
    // Etape 1 : creation de la fenetre
    window_srgb(true); // attention aux couleurs
    window_msaa(4);    // et aux bordures crenelees...
    Window window = create_window(1024, 640);

    // Etape 2 : creation du contexte opengl pour pouvoir dessiner
    Context context = create_context(window);

    // Definition des etats / config openGL par defaut
    glClearColor(0.1, 0.1, 0.1, 1); // couleur par defaut de la fenetre
    glClearDepth(1);                // profondeur par defaut
    glDepthFunc(GL_LEQUAL);         // ztest, conserver l'intersection la plus proche de la camera
    glEnable(GL_DEPTH_TEST);        // activer le ztest

    glFrontFace(GL_CCW);    // face avant dans le sens trigo
    glCullFace(GL_BACK);    // ne pas dessiner les faces arrieres / pas dans le sens trigo
    glEnable(GL_CULL_FACE); // activer le test

    // Etape 3 : le viewer
    Viewer viewer;

    // initialisation - appel 1 seule fois
    if (viewer.init() == false)
    {
        printf("[error] init failed.\n");
        return 1;
    }

    // boucle de l affichage 
    while (events(window))
    {
        // prepare la nouvelle image : couleur et profondeur par defaut...
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        // dessin des objets
        viewer.render();

        // montrer ce que l'on vient de dessiner...
        SDL_GL_SwapWindow(window);
    }

    // fin..
    viewer.quit();

    release_context(context);
    release_window(window);

    return 0;
}
