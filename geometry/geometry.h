#ifndef GEOMETRY_H
#define GEOMETRY_H

#include "../gpu/gpu.h"
#include <stdint.h>

#define GEOM_CUBE_TRI_COUNT 12

#define GEOM_SPRITE_512_TRI_COUNT 2

struct geom_material {
    uint16_t palette_id;
    uint16_t texture_layer;
    enum gpu_render_modes render_mode;
};


/* Wierzcholki kwadratu (tlo / fullscreen) */
extern const struct gpu_vertex geom_bg_quad[4];

/* Wierzcholki szescianu (przod v0..v3, tyl v4..v7) */
extern const struct gpu_vertex geom_cube_verts[8];

/* Normalne usrednione dla 8 rogow szescianu (n0..n7) */
extern const int16_t geom_cube_normals[24];

/* Indeksy 12 trojkatow szescianu (12 * 3 = 36 indeksow wskazujacych na v0..v7 oraz n0..n7) */
extern const uint8_t geom_cube_indices[36];

/* Wspolrzedne UV dla kazdego rogu z 12 trojkatow (36 * 2 = 72 bajty: u0,v0, u1,v1, u2,v2) */
extern const uint8_t geom_cube_uvs[72];
extern const uint8_t geom_cube_light_mode[12];
extern const uint8_t geom_cube_baked_light[36];

void geom_apply_material(
    struct gpu_vertex *a,
    struct gpu_vertex *b,
    struct gpu_vertex *c,
    const struct geom_material *mat);

/* Billboard quad */

/* Wierzcholki lokalne quada 512x512 (-256..256) */
extern const struct gpu_vertex geom_sprite_512_verts[4];
/* Indeksy 2 trojkatow quada (CCW) */
extern const uint8_t geom_sprite_512_indices[6];
extern const int16_t geom_sprite_512_normal[3];

#endif

