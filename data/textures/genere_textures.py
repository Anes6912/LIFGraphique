# Genere les textures ajoutees pour la partie 7 (monde virtuel) : eau.png et bois.png.
# Textures "procedurales" : calculees avec des sommes de sinus, sans image de depart.
# Toutes les frequences sont des nombres entiers de periodes sur l'image : la texture se raccorde
# sans couture quand on la repete (bord droit = bord gauche, bord haut = bord bas).
#
# usage : python3 genere_textures.py   (necessite numpy et Pillow)

import os
import numpy as np
from PIL import Image

N = 256
rng = np.random.default_rng(7)
y, x = np.mgrid[0:N, 0:N] / N  # coordonnees entre 0 et 1
dossier = os.path.dirname(os.path.abspath(__file__))


def vagues(nb, fmin, fmax):
    """somme de nb ondes planes aleatoires, raccordables (frequences entieres)"""
    v = np.zeros((N, N))
    for _ in range(nb):
        fx, fy = rng.integers(-fmax, fmax + 1, size=2)
        if abs(fx) + abs(fy) < fmin:
            continue
        phase = rng.uniform(0, 2 * np.pi)
        v += np.sin(2 * np.pi * (fx * x + fy * y) + phase) / np.hypot(fx, fy)
    return v / np.abs(v).max()


def melange(c0, c1, t):
    t = np.clip(t, 0, 1)[..., None]
    return np.array(c0) * (1 - t) + np.array(c1) * t


# --- eau : reflets clairs fins ("caustiques") sur un bleu-vert profond
a = vagues(40, 2, 9)
b = vagues(40, 2, 9)
reflets = (1 - np.abs(a + 0.6 * b) / 1.6) ** 6  # lignes claires la ou la somme passe par 0
fond = 0.5 + 0.5 * vagues(20, 1, 4)
eau = melange((20, 70, 95), (35, 110, 130), fond)
eau = melange(eau, (190, 230, 235), 0.8 * reflets)
Image.fromarray(eau.astype(np.uint8)).save(os.path.join(dossier, "eau.png"))

# --- bois : 4 planches horizontales avec des veines
planche = np.floor(y * 4)  # numero de la planche
decalage = rng.uniform(0, 1, size=4)[planche.astype(int)]
veines = np.sin(2 * np.pi * (40 * y + 1.5 * vagues(12, 1, 3) + 3 * decalage)) * 0.5 + 0.5
veines = veines ** 3
teinte = 0.85 + 0.15 * rng.uniform(0, 1, size=4)[planche.astype(int)]
bois = melange((150, 95, 50), (95, 55, 25), 0.7 * veines) * teinte[..., None]
joint = np.abs(y * 4 - np.round(y * 4)) * N / 4 < 1.2  # trait sombre entre 2 planches
bois[joint] = (55, 32, 15)
Image.fromarray(bois.astype(np.uint8)).save(os.path.join(dossier, "bois.png"))

print("eau.png et bois.png ecrites dans", dossier)
