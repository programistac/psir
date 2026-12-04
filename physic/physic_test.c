#include "physic.h"
#include "../math/math3d.h"

#include <assert.h>
#include <stdio.h>

static void test_sphere_sphere(void)
{
	struct physic_sphere a;
	struct physic_sphere b;
	struct physic_hit hit;
	int res;

	a.center[0] = 0;
	a.center[1] = 0;
	a.center[2] = 0;
	a.radius = FIX_ONE;

	/* --- NO HIT: sfery rozdzielone na osi X --- */
	b.center[0] = 3 * FIX_ONE;
	b.center[1] = 0;
	b.center[2] = 0;
	b.radius = FIX_ONE;

	hit.hit = 99; /* upewniamy sie, ze funkcja wyzeruje hit.hit */
	res = physic_intersect_sphere_sphere(&a, &b, &hit);
	assert(res == 0);
	assert(hit.hit == 0);

	/* --- NO HIT: brak kolizji po przekatnej (dx=1.5, dy=1.5 -> dist=2.12 > 2.0) --- */
	b.center[0] = 6144;
	b.center[1] = 6144;
	b.center[2] = 0;
	res = physic_intersect_sphere_sphere(&a, &b, &hit);
	assert(res == 0);
	assert(hit.hit == 0);

	/* --- NO HIT: out_hit == NULL --- */
	res = physic_intersect_sphere_sphere(&a, &b, NULL);
	assert(res == 0);

	/* --- HIT: nachodzenie na osi X (dist = 1.5, suma r = 2.0 -> pen = 0.5) --- */
	b.center[0] = 6144;
	b.center[1] = 0;
	b.center[2] = 0;
	res = physic_intersect_sphere_sphere(&a, &b, &hit);
	assert(res == 1);
	assert(hit.hit == 1);
	assert(hit.distance == 2048);
	assert(hit.normal[0] == -FIX_ONE);
	assert(hit.normal[1] == 0);
	assert(hit.normal[2] == 0);

	/* --- HIT: idealne pokrycie srodkow (dist == 0) --- */
	b.center[0] = 0;
	res = physic_intersect_sphere_sphere(&a, &b, &hit);
	assert(res == 1);
	assert(hit.distance == 2 * FIX_ONE);
	assert(hit.normal[1] == FIX_ONE);

	printf("[PASS] test_sphere_sphere (hits & misses)\n");
}

static void test_sphere_aabb(void)
{
	struct physic_sphere s;
	struct physic_aabb box;
	struct physic_hit hit;
	int res;

	box.min[0] = -FIX_ONE;
	box.min[1] = -FIX_ONE;
	box.min[2] = -FIX_ONE;
	box.max[0] = FIX_ONE;
	box.max[1] = FIX_ONE;
	box.max[2] = FIX_ONE;

	s.radius = FIX_ONE;

	/* --- NO HIT: sfera obok sciany (X = 2.5) --- */
	s.center[0] = 10240;
	s.center[1] = 0;
	s.center[2] = 0;
	hit.hit = 99;
	res = physic_intersect_sphere_aabb(&s, &box, &hit);
	assert(res == 0);
	assert(hit.hit == 0);

	/* --- NO HIT: sfera po przekatnej poza naroznikiem (1.8, 1.8, 1.8) --- */
	s.center[0] = 7372;
	s.center[1] = 7372;
	s.center[2] = 7372;
	res = physic_intersect_sphere_aabb(&s, &box, &hit);
	assert(res == 0);
	assert(hit.hit == 0);

	/* --- NO HIT: out_hit == NULL --- */
	res = physic_intersect_sphere_aabb(&s, &box, NULL);
	assert(res == 0);

	/* --- HIT: styk z prawa sciana (X = 1.75 -> pen = 0.25) --- */
	s.center[0] = 7168;
	s.center[1] = 0;
	s.center[2] = 0;
	res = physic_intersect_sphere_aabb(&s, &box, &hit);
	assert(res == 1);
	assert(hit.distance == 1024);
	assert(hit.point[0] == FIX_ONE);
	assert(hit.normal[0] == FIX_ONE);

	/* --- HIT: srodek sfery wewnatrz AABB --- */
	s.center[0] = 3276;
	res = physic_intersect_sphere_aabb(&s, &box, &hit);
	assert(res == 1);
	assert(hit.normal[0] == FIX_ONE);

	printf("[PASS] test_sphere_aabb (hits & misses)\n");
}

static void test_ray_sphere(void)
{
	struct physic_ray ray;
	struct physic_sphere s;
	struct physic_hit hit;
	int res;

	ray.origin[0] = 0;
	ray.origin[1] = 0;
	ray.origin[2] = 0;
	ray.dir[0] = 0;
	ray.dir[1] = 0;
	ray.dir[2] = FIX_ONE;

	s.radius = FIX_ONE;

	/* --- NO HIT: sfera za plecami promienia (Z = -5.0) --- */
	s.center[0] = 0;
	s.center[1] = 0;
	s.center[2] = -5 * FIX_ONE;
	hit.hit = 99;
	res = physic_intersect_ray_sphere(&ray, &s, 7 * FIX_ONE, &hit);
	assert(res == 0);
	assert(hit.hit == 0);

	/* --- NO HIT: sfera przed kamera, ale za daleko (Z = 6.0, max_dist = 4.0) --- */
	s.center[2] = 6 * FIX_ONE;
	res = physic_intersect_ray_sphere(&ray, &s, 4 * FIX_ONE, &hit);
	assert(res == 0);
	assert(hit.hit == 0);

	/* --- NO HIT: sfera z boku poza promieniem (X = 1.5, r = 1.0) --- */
	s.center[0] = 6144;
	s.center[2] = 5 * FIX_ONE;
	res = physic_intersect_ray_sphere(&ray, &s, 7 * FIX_ONE, &hit);
	assert(res == 0);
	assert(hit.hit == 0);

	/* --- NO HIT: out_hit == NULL --- */
	res = physic_intersect_ray_sphere(&ray, &s, 7 * FIX_ONE, NULL);
	assert(res == 0);

	/* --- HIT: trafienie na wprost (Z = 5.0, r = 1.0 -> dist = 4.0) --- */
	s.center[0] = 0;
	res = physic_intersect_ray_sphere(&ray, &s, 7 * FIX_ONE, &hit);
	assert(res == 1);
	assert(hit.distance == 4 * FIX_ONE);
	assert(hit.point[2] == 4 * FIX_ONE);
	assert(hit.normal[2] == -FIX_ONE);

	printf("[PASS] test_ray_sphere (hits & misses)\n");
}

static void test_ray_aabb(void)
{
	struct physic_ray ray;
	struct physic_aabb box;
	struct physic_hit hit;
	int res;

	ray.origin[0] = 0;
	ray.origin[1] = 0;
	ray.origin[2] = 0;
	ray.dir[0] = 0;
	ray.dir[1] = 0;
	ray.dir[2] = FIX_ONE;

	/* --- NO HIT: pudlo za plecami (Z = -6 .. -4) --- */
	box.min[0] = -FIX_ONE;
	box.min[1] = -FIX_ONE;
	box.min[2] = -6 * FIX_ONE;
	box.max[0] = FIX_ONE;
	box.max[1] = FIX_ONE;
	box.max[2] = -4 * FIX_ONE;
	hit.hit = 99;
	res = physic_intersect_ray_aabb(&ray, &box, 7 * FIX_ONE, &hit);
	assert(res == 0);
	assert(hit.hit == 0);

	/* --- NO HIT: promien rownolegly obok pudla (X = 2 .. 4) --- */
	box.min[0] = 2 * FIX_ONE;
	box.max[0] = 4 * FIX_ONE;
	box.min[2] = 4 * FIX_ONE;
	box.max[2] = 6 * FIX_ONE;
	res = physic_intersect_ray_aabb(&ray, &box, 7 * FIX_ONE, &hit);
	assert(res == 0);
	assert(hit.hit == 0);

	/* --- NO HIT: pudlo na wprost, ale poza zasiegiem max_dist (Z = 5..7, max_dist = 4) --- */
	box.min[0] = -FIX_ONE;
	box.max[0] = FIX_ONE;
	box.min[2] = 5 * FIX_ONE;
	box.max[2] = 7 * FIX_ONE;
	res = physic_intersect_ray_aabb(&ray, &box, 4 * FIX_ONE, &hit);
	assert(res == 0);
	assert(hit.hit == 0);

	/* --- NO HIT: out_hit == NULL --- */
	res = physic_intersect_ray_aabb(&ray, &box, 4 * FIX_ONE, NULL);
	assert(res == 0);

	/* --- HIT: trafienie w przednia sciane pudla (Z = 4..6 -> dist = 4) --- */
	box.min[2] = 4 * FIX_ONE;
	box.max[2] = 6 * FIX_ONE;
	res = physic_intersect_ray_aabb(&ray, &box, 7 * FIX_ONE, &hit);
	assert(res == 1);
	assert(hit.distance == 4 * FIX_ONE);
	assert(hit.point[2] == 4 * FIX_ONE);
	assert(hit.normal[2] == -FIX_ONE);

	printf("[PASS] test_ray_aabb (hits & misses)\n");
}

int main(void)
{
	printf("=== Running PSIR Physic Module Unit Tests ===\n");
	test_sphere_sphere();
	test_sphere_aabb();
	test_ray_sphere();
	test_ray_aabb();
	printf("=== All Physic Tests PASSED! ===\n");
	return 0;
}

