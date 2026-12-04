#include "geometry.h"

/* =========================================
   Wierzcholki lokalne kwadratu (tlo)
   ========================================= */

const struct gpu_vertex geom_bg_quad[4] = {
	/* x y z r g b a u v pid idi mode */
	{ -32768, -32768, 30000, 255,   0,   0, 255,   0,   0, 1, 1, GPU_RENDER_FLAT },
	{  32767, -32768, 30000,   0, 255,   0, 255, 255,   0, 1, 1, GPU_RENDER_FLAT },
	{  32767,  32767, 30000,   0,   0, 255, 255, 255, 255, 1, 1, GPU_RENDER_FLAT },
	{ -32768,  32767, 30000,   0,   0, 100, 255,   0, 255, 1, 1, GPU_RENDER_FLAT }
};

/* =========================================
   Wierzcholki lokalne szescianu
   ========================================= */

const struct gpu_vertex geom_cube_verts[8] = {
	/* Przednia sciana: Z = -1 (v0..v3) */
	{ -4096, -4096, -4096, 128, 128, 128, 255,   0,   0, 1, 2, GPU_RENDER_TEXTURED_GOURAUD },
	{  4096, -4096, -4096, 128, 128, 128, 255, 255,   0, 1, 2, GPU_RENDER_TEXTURED_GOURAUD },
	{  4096,  4096, -4096, 128, 128, 128, 255, 255, 255, 1, 2, GPU_RENDER_TEXTURED_GOURAUD },
	{ -4096,  4096, -4096, 128, 128, 128, 255,   0, 255, 1, 2, GPU_RENDER_TEXTURED_GOURAUD },

	/* Tylna sciana: Z = +1 (v4..v7) */
	{ -4096, -4096,  4096, 128, 128, 128, 255, 255,   0, 0, 0, GPU_RENDER_TEXTURED_GOURAUD },
	{  4096, -4096,  4096, 128, 128, 128, 255,   0,   0, 0, 0, GPU_RENDER_TEXTURED_GOURAUD },
	{  4096,  4096,  4096, 128, 128, 128, 255,   0, 255, 0, 0, GPU_RENDER_TEXTURED_GOURAUD },
	{ -4096,  4096,  4096, 128, 128, 128, 255, 255, 255, 0, 0, GPU_RENDER_TEXTURED_GOURAUD }
};


/* =========================================
   Normalne usrednione dla 8 rogow szescianu
   ========================================= */

const int16_t geom_cube_normals[24] = {
	/* Przednia sciana: Z = -4096 (n0..n3) */
	-2365, -2365, -2365, /* n0 (index 0) */
	 2365, -2365, -2365, /* n1 (index 3) */
	 2365,  2365, -2365, /* n2 (index 6) */
	-2365,  2365, -2365, /* n3 (index 9) */

	/* Tylna sciana: Z = +4096 (n4..n7) */
	-2365, -2365,  2365, /* n4 (index 12) */
	 2365, -2365,  2365, /* n5 (index 15) */
	 2365,  2365,  2365, /* n6 (index 18) */
	-2365,  2365,  2365  /* n7 (index 21) */
};

/* =========================================
   Indeksy 12 trojkatow szescianu (CCW)
   ========================================= */

const uint8_t geom_cube_indices[36] = {
	0, 1, 2,   0, 2, 3, /* Przednia sciana (trojkat 1 i 2) */
	5, 4, 7,   5, 7, 6, /* Tylna sciana    (trojkat 3 i 4) */
	4, 0, 3,   4, 3, 7, /* Lewa sciana     (trojkat 5 i 6) */
	1, 5, 6,   1, 6, 2, /* Prawa sciana    (trojkat 7 i 8) */
	3, 2, 6,   3, 6, 7, /* Gorna sciana    (trojkat 9 i 10) */
	4, 5, 1,   4, 1, 0  /* Dolna sciana    (trojkat 11 i 12) */
};

/* =========================================
   Wspolrzedne UV dla kazdego z 12 trojkatow
   (Identyczny uklad quada dla wszystkich 6 scian)
   ========================================= */

const uint8_t geom_cube_uvs[72] = {
	/* Przednia sciana */
	0, 0,  255, 0,  255, 255,   0, 0,  255, 255,  0, 255,
	/* Tylna sciana */
	0, 0,  255, 0,  255, 255,   0, 0,  255, 255,  0, 255,
	/* Lewa sciana */
	0, 0,  255, 0,  255, 255,   0, 0,  255, 255,  0, 255,
	/* Prawa sciana */
	0, 0,  255, 0,  255, 255,   0, 0,  255, 255,  0, 255,
	/* Gorna sciana */
	0, 0,  255, 0,  255, 255,   0, 0,  255, 255,  0, 255,
	/* Dolna sciana */
	0, 0,  255, 0,  255, 255,   0, 0,  255, 255,  0, 255
};

const uint8_t geom_cube_light_mode[12] = {
	0, 0, /* Przednia sciana: 0 = BAKED */
	1, 1, /* Tylna sciana:    1 = DYNAMIC LAMBERT */
	0, 0, /* Lewa sciana:     0 = BAKED */
	0, 0, /* Prawa sciana:    0 = BAKED */
	0, 0, /* Gorna sciana:    0 = BAKED */
	0, 0  /* Dolna sciana:    0 = BAKED */
};

const uint8_t geom_cube_baked_light[36] = {
	  0,   0, 200,    0, 200,   0, /* Przednia sciana */
	  0,   0,   0,    0,   0,   0, /* Tylna sciana */
	128, 128, 128,  128, 128, 128, /* Lewa sciana */
	128, 128, 128,  128, 128, 128, /* Prawa sciana */
	128, 128, 128,  128, 128, 128, /* Gorna sciana */
	128, 128, 128,  128, 128, 128  /* Dolna sciana */
};

void geom_apply_material(
    struct gpu_vertex *a,
    struct gpu_vertex *b,
    struct gpu_vertex *c,
    const struct geom_material *mat)
{
    a->palette_id = b->palette_id = c->palette_id = mat->palette_id;
    a->texture_layer = b->texture_layer = c->texture_layer = mat->texture_layer;
    a->render_mode = b->render_mode = c->render_mode = mat->render_mode;
}


/* =========================================
   Quad 512x512 (-256..256) z 2 trojkatow
   ========================================= */

const struct gpu_vertex geom_sprite_512_verts[4] = {
	/* x, y, z, r, g, b, a, u, v, palette_id, texture_layer, render_mode */
	{ -256, -256, 0, 128, 128, 128, 255,   0,   0, 1, 1, GPU_RENDER_TEXTURED_GOURAUD }, /* 0: lewy-dolny */
	{  256, -256, 0, 128, 128, 128, 255, 255,   0, 1, 1, GPU_RENDER_TEXTURED_GOURAUD }, /* 1: prawy-dolny */
	{  256,  256, 0, 128, 128, 128, 255, 255, 255, 1, 1, GPU_RENDER_TEXTURED_GOURAUD }, /* 2: prawy-gorny */
	{ -256,  256, 0, 128, 128, 128, 255,   0, 255, 1, 1, GPU_RENDER_TEXTURED_GOURAUD }  /* 3: lewy-gorny */
};

const uint8_t geom_sprite_512_indices[6] = {
	0, 1, 2, /* Trojkat 1 */
	0, 2, 3  /* Trojkat 2 */
};

/* Normalna quada skierowana w -Z (1.0 == FIX_ONE == 4096) */
const int16_t geom_sprite_512_normal[3] = { 0, 0, -4096 };


