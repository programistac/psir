#include "gpu.h"

#include <GL/glew.h>
#include <assert.h>
#include <stddef.h> /* NULL */
#include <stdio.h> /* fpintf(stderr, ...) */
#include <stdlib.h> /* qsort  */

void gpu_destroy(struct gpu_data *data)
{
	assert(data != NULL);
	glDeleteVertexArrays(VAO_NUM, data->vaos);
	glDeleteBuffers(BUFFER_NUM, data->buffers);
}

void gpu_create(struct gpu_data *data)
{
	unsigned int i; /* for loop counter */
	assert(data != NULL);

	data->gpu_vertex_count = 0;

/* ===========================================================
	VAO + VBO
   =========================================================== */

	glCreateVertexArrays(VAO_NUM, data->vaos);
	glCreateBuffers(BUFFER_NUM, data->buffers);

	for (i = 0; i < VAO_NUM; ++i)
		assert(data->vaos[i] != 0);

	for (i = 0; i < BUFFER_NUM; ++i)
		assert(data->buffers[i] != 0);

	glNamedBufferStorage(
		data->buffers[BUFFER_VERTEX],
		GPU_MAX_VERTICES * sizeof(struct gpu_vertex),
		NULL,
		GL_DYNAMIC_STORAGE_BIT
	);

/* ===========================================================
	Vertex Buffer Binding - DSA (Direct State Access)
   =========================================================== */
		/* DSA vs Bind to Edit */
		/* w ksiazce jest opisane Bind to Edit */
		/* DSA pozwala mi poinformowac opengl
		ktorym obiektem chce teraz manipulowac 
		bez zmiany jego globalnego stanu */


	glVertexArrayVertexBuffer(
		data->vaos[VAO_DATA],
		0,
		data->buffers[BUFFER_VERTEX],
		0,
		sizeof(struct gpu_vertex)
	); /* przypisz VERTEX_BUFFER do punktu wiazania 0 */

/* ===========================================================
	Position
   =========================================================== */

	glEnableVertexArrayAttrib(
		data->vaos[VAO_DATA],
		ATTRIB_POSITION
	); /* wlacz atrybut odpowiadajacy za pozycje */

	glVertexArrayAttribFormat(
		data->vaos[VAO_DATA],
		ATTRIB_POSITION,
		3,
		GL_SHORT,
		GL_TRUE,
		offsetof(struct gpu_vertex, x)
	); /* opisz format oraz przesuniecie danych w strukturze wierzcholkow */

	glVertexArrayAttribBinding(
		data->vaos[VAO_DATA],
		ATTRIB_POSITION,
		0
	); /* podlacz atrybut pozycji z punktem wiazania bufora 0 */

/* ===========================================================
	Color
   =========================================================== */

	glEnableVertexArrayAttrib(
		data->vaos[VAO_DATA],
		ATTRIB_COLOR
	);

	glVertexArrayAttribFormat(
		data->vaos[VAO_DATA],
		ATTRIB_COLOR,
		4,
		GL_UNSIGNED_BYTE,
		GL_TRUE,
		offsetof(struct gpu_vertex, r)
	);

	glVertexArrayAttribBinding(
		data->vaos[VAO_DATA],
		ATTRIB_COLOR,
		0
	);

/* ===========================================================
	TEXTURE
   =========================================================== */
	glEnableVertexArrayAttrib(
		data->vaos[VAO_DATA],
		ATTRIB_TEXTURE
	);

	glVertexArrayAttribFormat(
		data->vaos[VAO_DATA],
		ATTRIB_TEXTURE,
		2,
		GL_UNSIGNED_BYTE,
		GL_TRUE,
		offsetof(struct gpu_vertex, u)
	);

	glVertexArrayAttribBinding(
		data->vaos[VAO_DATA],
		ATTRIB_TEXTURE,
		0
	);

/* ===========================================================
	Render Mode
   =========================================================== */

	glEnableVertexArrayAttrib(
		data->vaos[VAO_DATA],
		ATTRIB_RENDER_MODE
	);

	glVertexArrayAttribIFormat(
		data->vaos[VAO_DATA],
		ATTRIB_RENDER_MODE,
		1,
		GL_UNSIGNED_INT,
		offsetof(struct gpu_vertex, render_mode)
	);

	glVertexArrayAttribBinding(
		data->vaos[VAO_DATA],
		ATTRIB_RENDER_MODE,
		0
	);

	/* ===========================================================
		Texture Layer
	=========================================================== */

	glEnableVertexArrayAttrib(
		data->vaos[VAO_DATA],
		ATTRIB_TEXTURE_LAYER
	);

	glVertexArrayAttribIFormat(
		data->vaos[VAO_DATA],
		ATTRIB_TEXTURE_LAYER,
		1,
		GL_UNSIGNED_SHORT,
		offsetof(struct gpu_vertex, texture_layer)
	);

	glVertexArrayAttribBinding(
		data->vaos[VAO_DATA],
		ATTRIB_TEXTURE_LAYER,
		0
	);

/* ===========================================================
   Palette ID
   =========================================================== */

	glEnableVertexArrayAttrib(
		data->vaos[VAO_DATA],
		ATTRIB_PALETTE_ID
	);

	glVertexArrayAttribIFormat(
		data->vaos[VAO_DATA],
		ATTRIB_PALETTE_ID,
		1,
		GL_UNSIGNED_SHORT,
		offsetof(struct gpu_vertex, palette_id)
	);

	glVertexArrayAttribBinding(
		data->vaos[VAO_DATA],
		ATTRIB_PALETTE_ID,
		0
	);
}

void gpu_receive_data(struct gpu_data *data)
{
	assert(data != NULL);

	glNamedBufferSubData(
		data->buffers[BUFFER_VERTEX],
		0,
		data->gpu_vertex_count * sizeof(struct gpu_vertex),
		data->gpu_primitive_stream
	);
}

void gpu_reset_stream(struct gpu_data *data)
{
	assert(data != NULL);
	data->gpu_vertex_count = 0;
}

void gpu_submit_triangle(
	struct gpu_data *gpu,
	struct gpu_vertex *a,
	struct gpu_vertex *b,
	struct gpu_vertex *c
)
{
	assert(gpu != NULL);
	assert(a != NULL);
	assert(b != NULL);
	assert(c != NULL);

	if (gpu->gpu_vertex_count + 3 > GPU_MAX_VERTICES) {
		fprintf(stderr, "GPU: primitive stream is full!\n");
		return;
	}

	gpu->gpu_primitive_stream[gpu->gpu_vertex_count++] = *a;
	gpu->gpu_primitive_stream[gpu->gpu_vertex_count++] = *b;
	gpu->gpu_primitive_stream[gpu->gpu_vertex_count++] = *c;
}

/*
 * Funkcja dla qsort() realizujaca algorytm malarza (Painter's Algorithm).
 * Sortuje trojkaty malejaco wzgledem glebokosci Z (od najdalszych do najblizszych),
 * dzieki czemu blizsze prymitywy nadpisuja dalsze bez uzycia sprzetowego Z-buffera.
 * Zamiast sredniej (z0 + z1 + z2) / 3 uzywamy samej sumy Z, aby uniknac kosztownego dzielenia.
 *  UWAGA: Wymaga back-face cullingu (odrzucania tylnych scianek),
 * aby zapobiec przenikaniu niewidocznych scian przez front bryly.
 *
 * Kontekst PSX:
 * Matematyka odpowiada sprzetowej instrukcji GTE AVSZ3 (srednie Z trojkata),
 * ale bez dzielenia przez 3 (sama suma Z daje identyczny porzadek sortowania).
 * Oryginalny PSX zamiast kosztownego qsort() i kopiowania danych w RAM uzywal
 * listy powiazanej Ordering Table (OT) w czasie O(1) oraz transferu DMA.
 * Tutaj sortuje ciagly bufor w miejscu pod jeden draw call OpenGL.
 */

static int compare_triangles_z(const void *p1, const void *p2)
{
    const struct gpu_vertex *t1 = (const struct gpu_vertex *)p1;
    const struct gpu_vertex *t2 = (const struct gpu_vertex *)p2;

    int32_t z1 = (int32_t)t1[0].z + t1[1].z + t1[2].z;
    int32_t z2 = (int32_t)t2[0].z + t2[1].z + t2[2].z;

    if (z1 < z2) return 1;
    if (z1 > z2) return -1;
    return 0;
}

void gpu_sort_triangles(struct gpu_data *gpu)
{
	qsort(gpu->gpu_primitive_stream, gpu->gpu_vertex_count / 3, sizeof(struct gpu_vertex) * 3, compare_triangles_z);
}

size_t gpu_get_vbo_capacity_bytes(void)
{
    return (size_t)GPU_MAX_VERTICES * sizeof(struct gpu_vertex);
}

size_t gpu_get_stream_used_bytes(const struct gpu_data *gpu)
{
    if (gpu == NULL) {
        return 0;
    }
    return (size_t)gpu->gpu_vertex_count * sizeof(struct gpu_vertex);
}

