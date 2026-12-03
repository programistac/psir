#include "gte.h"

#include <assert.h>
#include <stddef.h> /* NULL */

static int g_gte_backface_culling = 1;
static struct gte_fog_settings g_gte_fog = { 0, 4 * FIX_ONE, 7 * FIX_ONE, FIX_ONE, 13, 13, 26 };

void gte_set_backface_culling(int enabled)
{
	g_gte_backface_culling = enabled;
}

void gte_set_fog(const struct gte_fog_settings *fog)
{
	assert(fog != NULL);
	g_gte_fog = *fog;
}

static void gte_apply_fog_vertex(struct gpu_vertex *v, int16_t view_z)
{
	int32_t range;
	int32_t dist;
	int32_t t_q12;

	if (!g_gte_fog.enabled) {
		return;
	}

	if (view_z <= g_gte_fog.start_z) {
		return;
	}

	range = (int32_t)g_gte_fog.end_z - (int32_t)g_gte_fog.start_z;
	if (range <= 0) {
		return;
	}

	dist = (int32_t)view_z - (int32_t)g_gte_fog.start_z;
	if (dist > range) {
		dist = range;
	}

	/* Bazowy wspolczynnik 0..4096 przeskalowany przez density_q12 */
	t_q12 = (dist << FIX_SHIFT) / range;
	t_q12 = (int32_t)(((int64_t)t_q12 * g_gte_fog.density_q12) >> FIX_SHIFT);

	if (t_q12 < 0) t_q12 = 0;
	if (t_q12 > FIX_ONE) t_q12 = FIX_ONE;

	v->r = (uint8_t)lerp_q12(v->r, g_gte_fog.r, t_q12);
	v->g = (uint8_t)lerp_q12(v->g, g_gte_fog.g, t_q12);
	v->b = (uint8_t)lerp_q12(v->b, g_gte_fog.b, t_q12);
	v->a = (uint8_t)lerp_q12(255, 0, t_q12);
}

int16_t gte_project_fullscreen(
        int16_t *out_x,
        int16_t *out_y,
        const int16_t *local_v,
        const struct gte_transform *t)
{
	int16_t screen_v[3];

	assert(out_x != NULL);
	assert(out_y != NULL);
	assert(local_v != NULL);
	assert(t != NULL);

	translate_v3(screen_v, local_v, t->v);

	*out_x = FIX_CLAMP(screen_v[0]) >> 3; /* podziel przez 8*/
	*out_y = FIX_CLAMP(screen_v[1]) >> 3; 

	return 1;
}

int16_t gte_project_vertex_2d(
        int16_t *out_x,
        int16_t *out_y,
        const int16_t *local_v,
        const struct gte_transform *t, 
	int16_t internal_w, int16_t internal_h)
{
	int16_t screen_v[3];
	int32_t x_proj, y_proj;

	assert(out_x != NULL);
	assert(out_y != NULL);
	assert(local_v != NULL);
	assert(t != NULL);
	assert(internal_w > 0);

	translate_v3(screen_v, local_v, t->v);

	/* Skalowanie do przestrzeni Guard-Band (+/-4096 = krawedz ekranu) z zachowaniem aspect ratio */
	x_proj = (((int32_t)screen_v[0] * internal_h) / internal_w) >> 3;
	y_proj = (int32_t)screen_v[1] >> 3;

	*out_x = FIX_CLAMP(x_proj);
	*out_y = FIX_CLAMP(y_proj);

	return 1;
}

void gte_transform_to_view(
		int16_t *out_view,
		const int16_t *local_v,
		const struct gte_transform *t)
{
	assert(out_view != NULL);
	assert(local_v != NULL);
	assert(t != NULL);

	if (t->is_identity) {
		translate_v3(out_view, local_v, t->v);
	} else {
		multiply_vxm(out_view, local_v, t->m);
		translate_v3(out_view, out_view, t->v);
	}
}

void gte_project_view(
		int16_t *out_x, int16_t *out_y, int16_t *out_z,
		const int16_t *view_v,
		int16_t internal_w, int16_t internal_h)
{
	int64_t x_proj, y_proj;

	assert(out_x != NULL);
	assert(out_y != NULL);
	assert(out_z != NULL);
	assert(view_v != NULL);
	assert(view_v[2] > 0);
	assert(internal_w > 0);
	assert(internal_h > 0);

	/* Guard-Band 8x (4096 = krawędź ekranu, shader mnoży position.xy * 8.0) */
	x_proj = ((int64_t)view_v[0] * GTE_SCREEN_H * GTE_GUARD_BAND_SCALE) / ((int64_t)view_v[2] * (internal_w / 2));
	y_proj = ((int64_t)view_v[1] * GTE_SCREEN_H * GTE_GUARD_BAND_SCALE) / ((int64_t)view_v[2] * (internal_h / 2));

	x_proj = FIX_CLAMP(x_proj);
	y_proj = FIX_CLAMP(y_proj);

	*out_x = (int16_t)x_proj;
	*out_y = (int16_t)y_proj;
	*out_z = view_v[2];
}

int gte_clip_triangle_near(
		const int16_t *in_pos, const struct gpu_vertex *in_v,
		int16_t *out_pos, struct gpu_vertex *out_v,
		int16_t near_plane)
{
	int out_count = 0;
	int prev_idx = 2;
	int prev_in;
	int i;

	assert(in_pos != NULL);
	assert(in_v != NULL);
	assert(out_pos != NULL);
	assert(out_v != NULL);

	prev_in = (in_pos[prev_idx * 3 + 2] >= near_plane);

	for (i = 0; i < 3; ++i) {
		int curr_base = i * 3;
		int prev_base = prev_idx * 3;
		int out_base = out_count * 3;
		int curr_in = (in_pos[curr_base + 2] >= near_plane);

		if (curr_in != prev_in) {
			int32_t dz = (int32_t)in_pos[prev_base + 2] - in_pos[curr_base + 2];
			int32_t t_q12 = (int32_t)(((int64_t)(in_pos[prev_base + 2] - near_plane) << 12) / dz);

			out_pos[out_base + 0] = (int16_t)lerp_q12(in_pos[prev_base + 0], in_pos[curr_base + 0], t_q12);
			out_pos[out_base + 1] = (int16_t)lerp_q12(in_pos[prev_base + 1], in_pos[curr_base + 1], t_q12);
			out_pos[out_base + 2] = near_plane;

			out_v[out_count] = in_v[prev_idx];
			out_v[out_count].u = (uint8_t)lerp_q12(in_v[prev_idx].u, in_v[i].u, t_q12);
			out_v[out_count].v = (uint8_t)lerp_q12(in_v[prev_idx].v, in_v[i].v, t_q12);
			out_v[out_count].r = (uint8_t)lerp_q12(in_v[prev_idx].r, in_v[i].r, t_q12);
			out_v[out_count].g = (uint8_t)lerp_q12(in_v[prev_idx].g, in_v[i].g, t_q12);
			out_v[out_count].b = (uint8_t)lerp_q12(in_v[prev_idx].b, in_v[i].b, t_q12);
			out_v[out_count].a = (uint8_t)lerp_q12(in_v[prev_idx].a, in_v[i].a, t_q12);

			out_count++;
			out_base += 3;
		}

		if (curr_in) {
			out_pos[out_base + 0] = in_pos[curr_base + 0];
			out_pos[out_base + 1] = in_pos[curr_base + 1];
			out_pos[out_base + 2] = in_pos[curr_base + 2];
			out_v[out_count] = in_v[i];
			out_count++;
		}

		prev_idx = i;
		prev_in = curr_in;
	}

	return out_count;
}

void gte_submit_triangle_3d(
		struct gpu_data *gpu,
		const struct gpu_vertex *v0,
		const struct gpu_vertex *v1,
		const struct gpu_vertex *v2,
		const struct gte_transform *t,
		int16_t internal_w, int16_t internal_h)
{
	int16_t cam_v[9];
	struct gpu_vertex verts[3];
	int16_t clipped_pos[12];
	struct gpu_vertex clipped_v[4];
	int count;
	int i;

	assert(gpu != NULL);
	assert(v0 != NULL);
	assert(v1 != NULL);
	assert(v2 != NULL);
	assert(t != NULL);

	gte_transform_to_view(&cam_v[0], &v0->x, t);
	gte_transform_to_view(&cam_v[3], &v1->x, t);
	gte_transform_to_view(&cam_v[6], &v2->x, t);

	/* CPU Back-face culling w przestrzeni kamery (przed clippingiem i projekcja) */
	if (g_gte_backface_culling) {
		int32_t e1x = (int32_t)cam_v[3] - cam_v[0];
		int32_t e1y = (int32_t)cam_v[4] - cam_v[1];
		int32_t e1z = (int32_t)cam_v[5] - cam_v[2];

		int32_t e2x = (int32_t)cam_v[6] - cam_v[0];
		int32_t e2y = (int32_t)cam_v[7] - cam_v[1];
		int32_t e2z = (int32_t)cam_v[8] - cam_v[2];

		/* Normalna N = e1 x e2 (przesunieta o 12 bitow, zeby nie przepelnic int64_t) */
		int64_t nx = ((int64_t)e1y * e2z - (int64_t)e1z * e2y);
		int64_t ny = ((int64_t)e1z * e2x - (int64_t)e1x * e2z);
		int64_t nz = ((int64_t)e1x * e2y - (int64_t)e1y * e2x);

		/* Iloczyn skalarny dot(N, A): dla scian CCW przodem do kamery wynik < 0 */
		int64_t facing = nx * cam_v[0] + ny * cam_v[1] + nz * cam_v[2];
		if (facing <= 0) {
			return;
		}
	}

	/* Szybkie odrzucenie: wszystkie wierzchołki za near_plane */
	if (cam_v[2] < GTE_NEAR_PLANE &&
	    cam_v[5] < GTE_NEAR_PLANE &&
	    cam_v[8] < GTE_NEAR_PLANE) {
		return;
	}

	verts[0] = *v0;
	verts[1] = *v1;
	verts[2] = *v2;

	/* Szybka ścieżka: wszystkie wierzchołki przed near_plane */
	if (cam_v[2] >= GTE_NEAR_PLANE &&
	    cam_v[5] >= GTE_NEAR_PLANE &&
	    cam_v[8] >= GTE_NEAR_PLANE) {
		gte_apply_fog_vertex(&verts[0], cam_v[2]);
		gte_apply_fog_vertex(&verts[1], cam_v[5]);
		gte_apply_fog_vertex(&verts[2], cam_v[8]);

		gte_project_view(&verts[0].x, &verts[0].y, &verts[0].z, &cam_v[0], internal_w, internal_h);
		gte_project_view(&verts[1].x, &verts[1].y, &verts[1].z, &cam_v[3], internal_w, internal_h);
		gte_project_view(&verts[2].x, &verts[2].y, &verts[2].z, &cam_v[6], internal_w, internal_h);

		gpu_submit_triangle(gpu, &verts[0], &verts[1], &verts[2]);
		return;
	}

	/* Ścieżka z cięciem: trójkąt przecina near_plane */
	count = gte_clip_triangle_near(cam_v, verts, clipped_pos, clipped_v, GTE_NEAR_PLANE);

	for (i = 0; i < count; ++i) {
		gte_apply_fog_vertex(&clipped_v[i], clipped_pos[i * 3 + 2]);
		gte_project_view(&clipped_v[i].x, &clipped_v[i].y, &clipped_v[i].z,
		                 &clipped_pos[i * 3], internal_w, internal_h);
	}

	if (count >= 3) {
		gpu_submit_triangle(gpu, &clipped_v[0], &clipped_v[1], &clipped_v[2]);
	}
	if (count == 4) {
		gpu_submit_triangle(gpu, &clipped_v[0], &clipped_v[2], &clipped_v[3]);
	}
}

/* Zachowany wrapper dla pojedynczych punktów */
int16_t gte_project_vertex_3d(
		int16_t *out_x, int16_t *out_y, int16_t *out_z,
		const int16_t *local_v, const struct gte_transform *t,
		int16_t internal_w, int16_t internal_h)
{
	int16_t cam_v[3];

	gte_transform_to_view(cam_v, local_v, t);

	if (cam_v[2] < GTE_NEAR_PLANE) {
		return 0;
	}

	gte_project_view(out_x, out_y, out_z, cam_v, internal_w, internal_h);
	return 1;
}

void gte_apply_vertex_light(struct gpu_vertex *v, uint8_t light)
{
	uint16_t r = (v->r * light) >> 7;
	uint16_t g = (v->g * light) >> 7;
	uint16_t b = (v->b * light) >> 7;

	v->r = (r > 255) ? 255 : (uint8_t)r;
	v->g = (g > 255) ? 255 : (uint8_t)g;
	v->b = (b > 255) ? 255 : (uint8_t)b;
}

/* -------------------------------------------------------------------------- */
/* Oblicza jasność Lamberta w skali PSX (128 = 1.0, <128 = cień, >128 = overbright) */
/* normal: znormalizowany wektor wierzchołka (Q3.12)                          */
/* light_dir: wektor DO źródła światła w przestrzeni obiektu (Q3.12)          */
/* ambient: bazowe oświetlenie otoczenia (np. 32 = 25% jasności)              */
/* intensity: moc światła kierunkowego (np. 128 = 100%, 192 = 150% overbright)*/
/* -------------------------------------------------------------------------- */
uint8_t gte_calc_lambert(const int16_t *normal, const int16_t *light_dir,
                         uint8_t ambient, uint8_t intensity)
{
	int16_t dot;
	int32_t light;

	assert(normal != NULL);
	assert(light_dir != NULL);

	/* 1. Iloczyn skalarny w Q3.12 (4096 = 1.0) */
	dot = dot_product(normal, light_dir);

	/* 2. Jeśli światło pada od tyłu, zostaje tylko ambient */
	if (dot <= 0) {
		return ambient;
	}

	/* 3. Skalujemy moc światła przez cosinus kąta (Q12 -> skala 0..255) */
	light = ambient + (((int32_t)dot * intensity) >> FIX_SHIFT);

	/* 4. Przycinamy do uint8_t (255 = prawie 2x overbright przy >> 7) */
	return (light > 255) ? 255 : (uint8_t)light;
}

