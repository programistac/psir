#ifndef PHYSIC_H
#define PHYSIC_H

#include <stdint.h>

/* ============================================================================
 * MODUL FIZYKI (PSIR) - Stalo-przecinkowy Q3.12 (1.0 == 4096)
 * ============================================================================ */

struct physic_sphere {
	int16_t center[3]; /* Pozycja srodka w Q3.12 */
	int16_t radius;    /* Promien w Q3.12 */
};

struct physic_aabb {
	int16_t min[3];    /* Minimalny naroznik pudla (min_x, min_y, min_z) w Q3.12 */
	int16_t max[3];    /* Maksymalny naroznik pudla (max_x, max_y, max_z) w Q3.12 */
};

struct physic_ray {
	int16_t origin[3]; /* Punkt startowy promienia w Q3.12 */
	int16_t dir[3];    /* Znormalizowany kierunek promienia w Q3.12 (dlugosc == 4096) */
};

struct physic_hit {
	int hit;              /* 1 = trafienie, 0 = brak kolizji */
	int16_t distance;     /* Odleglosc od origin promienia (lub glebokosc penetracji) w Q3.12 */
	int16_t point[3];     /* Punkt trafienia w Q3.12 */
	int16_t normal[3];    /* Normalna powierzchni w punkcie trafienia (Q3.12, dlugosc 4096) */
};

/* Test przeciecia dwoch sfer */
int physic_intersect_sphere_sphere(
		const struct physic_sphere *a,
		const struct physic_sphere *b,
		struct physic_hit *out_hit);

/* Test przeciecia sfery z pudlem AABB */
int physic_intersect_sphere_aabb(
		const struct physic_sphere *sphere,
		const struct physic_aabb *box,
		struct physic_hit *out_hit);

/* Test przeciecia promienia ze sfera */
int physic_intersect_ray_sphere(
		const struct physic_ray *ray,
		const struct physic_sphere *sphere,
		int16_t max_dist,
		struct physic_hit *out_hit);

/* Test przeciecia promienia z pudlem AABB (Slab Test w Q3.12) */
int physic_intersect_ray_aabb(
		const struct physic_ray *ray,
		const struct physic_aabb *box,
		int16_t max_dist,
		struct physic_hit *out_hit);

#endif

