#include "psm.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>


size_t psm_get_memory_bytes(const struct psm_mesh *mesh)
{
    size_t bytes = 0;
    if (mesh == NULL) return 0;
    if (mesh->vertices != NULL) bytes += (size_t)mesh->vertex_count * sizeof(struct gpu_vertex);
    if (mesh->indices  != NULL) bytes += (size_t)mesh->index_count * sizeof(uint16_t);
    if (mesh->normals  != NULL) bytes += (size_t)mesh->vertex_count * 3 * sizeof(int16_t);
    return bytes;
}

int psm_load(struct psm_mesh *out_mesh, const char *filepath, int load_normals)
{
	FILE *file;
	struct psm_header header;
	size_t vert_bytes;
	size_t idx_bytes;
	size_t norm_bytes;

	assert(out_mesh != NULL);
	assert(filepath != NULL);

	memset(out_mesh, 0, sizeof(*out_mesh));

	file = fopen(filepath, "rb");
	if (file == NULL) {
		fprintf(stderr, "PSM Error: cannot open file '%s'\n", filepath);
		return 0;
	}

	if (fread(&header, sizeof(header), 1, file) != 1) {
		fprintf(stderr, "PSM Error: failed to read header from '%s'\n", filepath);
		fclose(file);
		return 0;
	}

	if (header.magic0 != PSM_MAGIC_0 ||
	    header.magic1 != PSM_MAGIC_1 ||
	    header.magic2 != PSM_MAGIC_2 ||
	    header.magic3 != PSM_MAGIC_3) {
		fprintf(stderr, "PSM Error: invalid magic bytes in '%s'\n", filepath);
		fclose(file);
		return 0;
	}

	if (header.version != PSM_VERSION) {
		fprintf(stderr, "PSM Error: unsupported version %u in '%s' (expected %u)\n",
		        (unsigned int)header.version, filepath, (unsigned int)PSM_VERSION);
		fclose(file);
		return 0;
	}

	if (header.vertex_count == 0 || header.index_count == 0) {
		fprintf(stderr, "PSM Error: empty mesh in '%s'\n", filepath);
		fclose(file);
		return 0;
	}

	vert_bytes = (size_t)header.vertex_count * sizeof(struct gpu_vertex);
	idx_bytes  = (size_t)header.index_count * sizeof(uint16_t);

	out_mesh->vertices = (struct gpu_vertex *)malloc(vert_bytes);
	out_mesh->indices  = (uint16_t *)malloc(idx_bytes);

	if (out_mesh->vertices == NULL || out_mesh->indices == NULL) {
		fprintf(stderr, "PSM Error: out of memory loading '%s'\n", filepath);
		psm_destroy(out_mesh);
		fclose(file);
		return 0;
	}

	if (fread(out_mesh->vertices, vert_bytes, 1, file) != 1) {
		fprintf(stderr, "PSM Error: failed to read vertices from '%s'\n", filepath);
		psm_destroy(out_mesh);
		fclose(file);
		return 0;
	}

	if (fread(out_mesh->indices, idx_bytes, 1, file) != 1) {
		fprintf(stderr, "PSM Error: failed to read indices from '%s'\n", filepath);
		psm_destroy(out_mesh);
		fclose(file);
		return 0;
	}

	if (load_normals == PSM_LOAD_WITH_NORMALS) {
		norm_bytes = (size_t)header.vertex_count * 3 * sizeof(int16_t);
		out_mesh->normals = (int16_t *)malloc(norm_bytes);

		if (out_mesh->normals == NULL) {
			fprintf(stderr, "PSM Error: out of memory loading normals from '%s'\n", filepath);
			psm_destroy(out_mesh);
			fclose(file);
			return 0;
		}

		if (fread(out_mesh->normals, norm_bytes, 1, file) != 1) {
			fprintf(stderr, "PSM Error: failed to read normals from '%s'\n", filepath);
			psm_destroy(out_mesh);
			fclose(file);
			return 0;
		}
	}

	out_mesh->vertex_count = header.vertex_count;
	out_mesh->index_count  = header.index_count;

	fclose(file);
	return 1;
}

void psm_destroy(struct psm_mesh *mesh)
{
	if (mesh == NULL) {
		return;
	}

	free(mesh->vertices);
	free(mesh->indices);
	free(mesh->normals);

	memset(mesh, 0, sizeof(*mesh));
}

void psm_set_render_mode(
		struct psm_mesh *mesh,
		enum gpu_render_modes render_mode)
{
	uint32_t i;

	assert(mesh != NULL);
	assert(mesh->vertices != NULL);

	for (i = 0; i < mesh->vertex_count; ++i) {
		mesh->vertices[i].render_mode = render_mode;
	}
}

void psm_set_palette_and_image(
		struct psm_mesh *mesh,
		uint16_t palette_id,
		uint16_t texture_layer)
{
	uint32_t i;

	assert(mesh != NULL);
	assert(mesh->vertices != NULL);

	for (i = 0; i < mesh->vertex_count; ++i) {
		mesh->vertices[i].palette_id    = palette_id;
		mesh->vertices[i].texture_layer = texture_layer;
	}
}

