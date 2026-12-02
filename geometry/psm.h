#ifndef PSM_H
#define PSM_H

#include "../gpu/gpu.h"
#include <stdint.h>
#include <stddef.h>

#define PSM_MAGIC_0 'P'
#define PSM_MAGIC_1 'S'
#define PSM_MAGIC_2 'M'
#define PSM_MAGIC_3 '1'
#define PSM_VERSION 1

#define PSM_LOAD_VERTICES_ONLY 0
#define PSM_LOAD_WITH_NORMALS  1

#define PSM_INVALID_ID ((uint16_t)-1)

/* Naglowek binarny na dysku (staly rozmiar = 16 bajtow, zero paddingu) */
struct psm_header {
	uint8_t magic0;
	uint8_t magic1;
	uint8_t magic2;
	uint8_t magic3;
	uint16_t version;
	uint16_t flags;
	uint32_t vertex_count;
	uint32_t index_count;
};

/* Reprezentacja mesha w pamieci RAM silnika */
struct psm_mesh {
	struct gpu_vertex *vertices; /* tablica [vertex_count] */
	int16_t *normals;            /* tablica [vertex_count * 3] lub NULL */
	uint16_t *indices;           /* tablica [index_count] */
	uint32_t vertex_count;
	uint32_t index_count;
};

/* Zwraca 1 przy sukcesie, 0 przy bledzie odczytu/formatu */
int psm_load(struct psm_mesh *out_mesh, const char *filepath, int load_normals);
void psm_destroy(struct psm_mesh *mesh);


void psm_set_render_mode(
		struct psm_mesh *mesh,
		enum gpu_render_modes render_mode);

void psm_set_palette_and_image(
		struct psm_mesh *mesh,
		uint16_t palette_id,
		uint16_t texture_layer);

size_t psm_get_memory_bytes(const struct psm_mesh *mesh);

#endif

