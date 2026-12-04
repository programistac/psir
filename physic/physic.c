#include "physic.h"
#include "../math/math3d.h"

#include <assert.h>
#include <stddef.h>

/* -------------------------------------------------------------------------- */
/* Sphere vs Sphere                                                           */
/* -------------------------------------------------------------------------- */
int physic_intersect_sphere_sphere(
		const struct physic_sphere *a,
		const struct physic_sphere *b,
		struct physic_hit *out_hit)
{
	int32_t dx, dy, dz;
	int32_t r_sum;
	int64_t dist_sq;
	int64_t r_sum_sq;

	assert(a != NULL);
	assert(b != NULL);

	dx = (int32_t)a->center[0] - (int32_t)b->center[0];
	dy = (int32_t)a->center[1] - (int32_t)b->center[1];
	dz = (int32_t)a->center[2] - (int32_t)b->center[2];

	r_sum = (int32_t)a->radius + (int32_t)b->radius;
	if (r_sum <= 0) {
		if (out_hit != NULL) {
			out_hit->hit = 0;
		}
		return 0;
	}

	dist_sq  = (int64_t)dx * dx + (int64_t)dy * dy + (int64_t)dz * dz;
	r_sum_sq = (int64_t)r_sum * r_sum;

	if (dist_sq > r_sum_sq) {
		if (out_hit != NULL) {
			out_hit->hit = 0;
		}
		return 0;
	}

	if (out_hit != NULL) {
		uint32_t dist_q12 = isqrt32((uint32_t)dist_sq);
		int32_t pen = r_sum - (int32_t)dist_q12;

		out_hit->hit = 1;
		out_hit->distance = FIX_CLAMP(pen);

		if (dist_q12 > 0) {
			out_hit->normal[0] = FIX_CLAMP((dx << FIX_SHIFT) / (int32_t)dist_q12);
			out_hit->normal[1] = FIX_CLAMP((dy << FIX_SHIFT) / (int32_t)dist_q12);
			out_hit->normal[2] = FIX_CLAMP((dz << FIX_SHIFT) / (int32_t)dist_q12);
		} else {
			out_hit->normal[0] = 0;
			out_hit->normal[1] = FIX_ONE;
			out_hit->normal[2] = 0;
		}

		out_hit->point[0] = FIX_CLAMP((int32_t)b->center[0] + (((int32_t)out_hit->normal[0] * b->radius) >> FIX_SHIFT));
		out_hit->point[1] = FIX_CLAMP((int32_t)b->center[1] + (((int32_t)out_hit->normal[1] * b->radius) >> FIX_SHIFT));
		out_hit->point[2] = FIX_CLAMP((int32_t)b->center[2] + (((int32_t)out_hit->normal[2] * b->radius) >> FIX_SHIFT));
	}

	return 1;
}

/* -------------------------------------------------------------------------- */
/* Sphere vs AABB                                                             */
/* -------------------------------------------------------------------------- */
int physic_intersect_sphere_aabb(
		const struct physic_sphere *sphere,
		const struct physic_aabb *box,
		struct physic_hit *out_hit)
{
	int32_t closest[3];
	int32_t dx, dy, dz;
	int64_t dist_sq;
	int64_t r_sq;
	int i;

	assert(sphere != NULL);
	assert(box != NULL);

	for (i = 0; i < 3; ++i) {
		int32_t c = sphere->center[i];
		if (c < box->min[i]) {
			c = box->min[i];
		} else if (c > box->max[i]) {
			c = box->max[i];
		}
		closest[i] = c;
	}

	dx = (int32_t)sphere->center[0] - closest[0];
	dy = (int32_t)sphere->center[1] - closest[1];
	dz = (int32_t)sphere->center[2] - closest[2];

	dist_sq = (int64_t)dx * dx + (int64_t)dy * dy + (int64_t)dz * dz;
	r_sq    = (int64_t)sphere->radius * sphere->radius;

	if (dist_sq > r_sq) {
		if (out_hit != NULL) {
			out_hit->hit = 0;
		}
		return 0;
	}

	if (out_hit != NULL) {
		out_hit->hit = 1;
		out_hit->point[0] = FIX_CLAMP(closest[0]);
		out_hit->point[1] = FIX_CLAMP(closest[1]);
		out_hit->point[2] = FIX_CLAMP(closest[2]);

		if (dist_sq > 0) {
			uint32_t dist_q12 = isqrt32((uint32_t)dist_sq);
			int32_t pen = (int32_t)sphere->radius - (int32_t)dist_q12;

			out_hit->distance = FIX_CLAMP(pen);
			out_hit->normal[0] = FIX_CLAMP((dx << FIX_SHIFT) / (int32_t)dist_q12);
			out_hit->normal[1] = FIX_CLAMP((dy << FIX_SHIFT) / (int32_t)dist_q12);
			out_hit->normal[2] = FIX_CLAMP((dz << FIX_SHIFT) / (int32_t)dist_q12);
		} else {
			int32_t min_pen = 0x7FFFFFFF;
			int best_axis = 0;
			int32_t best_sign = 1;

			for (i = 0; i < 3; ++i) {
				int32_t d_min = (int32_t)sphere->center[i] - (int32_t)box->min[i];
				int32_t d_max = (int32_t)box->max[i] - (int32_t)sphere->center[i];

				if (d_min < min_pen) {
					min_pen = d_min;
					best_axis = i;
					best_sign = -1;
				}
				if (d_max < min_pen) {
					min_pen = d_max;
					best_axis = i;
					best_sign = 1;
				}
			}

			out_hit->distance = FIX_CLAMP(min_pen + sphere->radius);
			out_hit->normal[0] = 0;
			out_hit->normal[1] = 0;
			out_hit->normal[2] = 0;
			out_hit->normal[best_axis] = (int16_t)(best_sign * FIX_ONE);
		}
	}

	return 1;
}

/* -------------------------------------------------------------------------- */
/* Ray vs Sphere                                                              */
/* -------------------------------------------------------------------------- */
int physic_intersect_ray_sphere(
		const struct physic_ray *ray,
		const struct physic_sphere *sphere,
		int16_t max_dist,
		struct physic_hit *out_hit)
{
	int32_t oc_x, oc_y, oc_z;
	int64_t b_q12;
	int64_t c_q24;
	int64_t disc_q24;
	uint32_t sqrt_disc_q12;
	int32_t t_q12;

	assert(ray != NULL);
	assert(sphere != NULL);

	oc_x = (int32_t)ray->origin[0] - (int32_t)sphere->center[0];
	oc_y = (int32_t)ray->origin[1] - (int32_t)sphere->center[1];
	oc_z = (int32_t)ray->origin[2] - (int32_t)sphere->center[2];

	b_q12 = ((int64_t)oc_x * ray->dir[0] +
	         (int64_t)oc_y * ray->dir[1] +
	         (int64_t)oc_z * ray->dir[2]) >> FIX_SHIFT;

	c_q24 = ((int64_t)oc_x * oc_x +
	         (int64_t)oc_y * oc_y +
	         (int64_t)oc_z * oc_z) - ((int64_t)sphere->radius * sphere->radius);

	if (c_q24 > 0 && b_q12 > 0) {
		if (out_hit != NULL) {
			out_hit->hit = 0;
		}
		return 0;
	}

	disc_q24 = (b_q12 * b_q12) - c_q24;
	if (disc_q24 < 0) {
		if (out_hit != NULL) {
			out_hit->hit = 0;
		}
		return 0;
	}

	sqrt_disc_q12 = isqrt32((uint32_t)disc_q24);
	t_q12 = (int32_t)(-b_q12) - (int32_t)sqrt_disc_q12;

	if (t_q12 < 0) {
		t_q12 = (int32_t)(-b_q12) + (int32_t)sqrt_disc_q12;
		if (t_q12 < 0) {
			if (out_hit != NULL) {
				out_hit->hit = 0;
			}
			return 0;
		}
	}

	if (t_q12 > (int32_t)max_dist) {
		if (out_hit != NULL) {
			out_hit->hit = 0;
		}
		return 0;
	}

	if (out_hit != NULL) {
		int32_t hx = (int32_t)ray->origin[0] + (((int32_t)ray->dir[0] * t_q12) >> FIX_SHIFT);
		int32_t hy = (int32_t)ray->origin[1] + (((int32_t)ray->dir[1] * t_q12) >> FIX_SHIFT);
		int32_t hz = (int32_t)ray->origin[2] + (((int32_t)ray->dir[2] * t_q12) >> FIX_SHIFT);

		out_hit->hit = 1;
		out_hit->distance = FIX_CLAMP(t_q12);
		out_hit->point[0] = FIX_CLAMP(hx);
		out_hit->point[1] = FIX_CLAMP(hy);
		out_hit->point[2] = FIX_CLAMP(hz);

		if (sphere->radius > 0) {
			out_hit->normal[0] = FIX_CLAMP(((hx - sphere->center[0]) << FIX_SHIFT) / sphere->radius);
			out_hit->normal[1] = FIX_CLAMP(((hy - sphere->center[1]) << FIX_SHIFT) / sphere->radius);
			out_hit->normal[2] = FIX_CLAMP(((hz - sphere->center[2]) << FIX_SHIFT) / sphere->radius);
		} else {
			out_hit->normal[0] = 0;
			out_hit->normal[1] = FIX_ONE;
			out_hit->normal[2] = 0;
		}
	}

	return 1;
}

/* -------------------------------------------------------------------------- */
/* Ray vs AABB (Slab Test w Q3.12)                                            */
/* -------------------------------------------------------------------------- */
int physic_intersect_ray_aabb(
		const struct physic_ray *ray,
		const struct physic_aabb *box,
		int16_t max_dist,
		struct physic_hit *out_hit)
{
	int32_t t_min = 0;
	int32_t t_max = (int32_t)max_dist;
	int hit_axis = 0;
	int32_t hit_sign = 1;
	int i;

	assert(ray != NULL);
	assert(box != NULL);

	for (i = 0; i < 3; ++i) {
		int32_t orig = ray->origin[i];
		int32_t dir  = ray->dir[i];

		if (dir == 0) {
			if (orig < box->min[i] || orig > box->max[i]) {
				if (out_hit != NULL) {
					out_hit->hit = 0;
				}
				return 0;
			}
		} else {
			int32_t t1 = (((int32_t)box->min[i] - orig) << FIX_SHIFT) / dir;
			int32_t t2 = (((int32_t)box->max[i] - orig) << FIX_SHIFT) / dir;
			int32_t sign = -1;

			if (t1 > t2) {
				int32_t tmp = t1;
				t1 = t2;
				t2 = tmp;
				sign = 1;
			}

			if (t1 > t_min) {
				t_min = t1;
				hit_axis = i;
				hit_sign = sign;
			}
			if (t2 < t_max) {
				t_max = t2;
			}

			if (t_min > t_max) {
				if (out_hit != NULL) {
					out_hit->hit = 0;
				}
				return 0;
			}
		}
	}

	if (out_hit != NULL) {
		out_hit->hit = 1;
		out_hit->distance = FIX_CLAMP(t_min);
		out_hit->point[0] = FIX_CLAMP((int32_t)ray->origin[0] + (((int32_t)ray->dir[0] * t_min) >> FIX_SHIFT));
		out_hit->point[1] = FIX_CLAMP((int32_t)ray->origin[1] + (((int32_t)ray->dir[1] * t_min) >> FIX_SHIFT));
		out_hit->point[2] = FIX_CLAMP((int32_t)ray->origin[2] + (((int32_t)ray->dir[2] * t_min) >> FIX_SHIFT));

		out_hit->normal[0] = 0;
		out_hit->normal[1] = 0;
		out_hit->normal[2] = 0;
		out_hit->normal[hit_axis] = (int16_t)(hit_sign * FIX_ONE);
	}

	return 1;
}

