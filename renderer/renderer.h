#ifndef RENDERER_H
#define RENDERER_H

#include <stdio.h>

#include "../gpu/framebuffer.h" /* framebuffer struct */
#include "../gpu/gpu.h" /* gpu geometry data */
#include "../gpu/postprocess.h" /* postprocess  */

enum renderer_clear_flags {
	RENDERER_CLEAR_COLOR = 1 << 0,
	RENDERER_CLEAR_DEPTH = 1 << 1,
	RENDERER_CLEAR_STENCIL = 1 << 2

};

struct renderer {
	struct framebuffer fb;
	struct postprocess postprocess;
	int postprocess_enabled;
	int wireframe_enabled;
	int resolution_width;
	int resolution_height;
	float clear_color[4]; /* background rgba */
	unsigned int gpu_timer_queries[2];
	int gpu_timer_index;
	double last_gpu_ms;
};

void renderer_initialize(struct renderer *r, int w, int h);
void renderer_log_info(const struct renderer *r);

void renderer_begin(struct renderer *r);
void renderer_end(struct renderer *r);

void renderer_draw_frame(struct gpu_data *data);

void renderer_present(struct renderer *r, int w, int h);
void renderer_destroy(struct renderer *r);

void renderer_set_clear_color(struct renderer *r, float re, float g, float b, float a);
void renderer_clear(struct renderer *r, int f);

void renderer_set_full_transparent_mode();
void renderer_set_semi_transparent_mode();

void renderer_destroy(struct renderer *r);
void renderer_set_resolution(struct renderer *r, int w, int h);

#endif
