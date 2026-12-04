#include "debug_hud.h"

#include <assert.h>
#include <stdio.h>

/* Kompaktowy font 8x8 (kazdy wiersz to 8 bitow od lewej do prawej) */
struct hud_glyph {
	char ch;
	uint8_t rows[8];
};

static const struct hud_glyph HUD_FONT[] = {
	{ '0', { 0x3C, 0x66, 0x6E, 0x76, 0x66, 0x66, 0x3C, 0x00 } },
	{ '1', { 0x18, 0x38, 0x18, 0x18, 0x18, 0x18, 0x7E, 0x00 } },
	{ '2', { 0x3C, 0x66, 0x06, 0x0C, 0x18, 0x30, 0x7E, 0x00 } },
	{ '3', { 0x3C, 0x66, 0x06, 0x1C, 0x06, 0x66, 0x3C, 0x00 } },
	{ '4', { 0x0C, 0x1C, 0x3C, 0x6C, 0x7E, 0x0C, 0x0C, 0x00 } },
	{ '5', { 0x7E, 0x60, 0x7C, 0x06, 0x06, 0x66, 0x3C, 0x00 } },
	{ '6', { 0x1C, 0x30, 0x60, 0x7C, 0x66, 0x66, 0x3C, 0x00 } },
	{ '7', { 0x7E, 0x66, 0x0C, 0x18, 0x18, 0x18, 0x18, 0x00 } },
	{ '8', { 0x3C, 0x66, 0x66, 0x3C, 0x66, 0x66, 0x3C, 0x00 } },
	{ '9', { 0x3C, 0x66, 0x66, 0x3E, 0x06, 0x0C, 0x38, 0x00 } },
	{ 'A', { 0x18, 0x3C, 0x66, 0x66, 0x7E, 0x66, 0x66, 0x00 } },
	{ 'B', { 0x7C, 0x66, 0x66, 0x7C, 0x66, 0x66, 0x7C, 0x00 } },
	{ 'F', { 0x7E, 0x60, 0x60, 0x7C, 0x60, 0x60, 0x60, 0x00 } },
	{ 'K', { 0x66, 0x6C, 0x78, 0x70, 0x78, 0x6C, 0x66, 0x00 } },
	{ 'M', { 0x63, 0x77, 0x7F, 0x6B, 0x63, 0x63, 0x63, 0x00 } },
	{ 'P', { 0x7C, 0x66, 0x66, 0x7C, 0x60, 0x60, 0x60, 0x00 } },
	{ 'R', { 0x7C, 0x66, 0x66, 0x7C, 0x6C, 0x66, 0x66, 0x00 } },
	{ 'S', { 0x3C, 0x66, 0x60, 0x3C, 0x06, 0x66, 0x3C, 0x00 } },
	{ 'V', { 0x66, 0x66, 0x66, 0x66, 0x66, 0x3C, 0x18, 0x00 } },
	{ 'm', { 0x00, 0x00, 0x6C, 0x7F, 0x6B, 0x63, 0x63, 0x00 } },
	{ 's', { 0x00, 0x00, 0x3E, 0x60, 0x3C, 0x06, 0x7C, 0x00 } },
	{ ':', { 0x00, 0x18, 0x18, 0x00, 0x18, 0x18, 0x00, 0x00 } },
	{ '.', { 0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x18, 0x00 } },
	{ ' ', { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 } },
	{ 'C', { 0x3C, 0x66, 0x60, 0x60, 0x60, 0x66, 0x3C, 0x00 } },
	{ 'G', { 0x3C, 0x66, 0x60, 0x6E, 0x66, 0x66, 0x3E, 0x00 } },
	{ 'U', { 0x66, 0x66, 0x66, 0x66, 0x66, 0x66, 0x3C, 0x00 } }
};

static const uint8_t *find_glyph_rows(char c)
{
	size_t i;
	size_t count = sizeof(HUD_FONT) / sizeof(HUD_FONT[0]);

	for (i = 0; i < count; ++i) {
		if (HUD_FONT[i].ch == c) {
			return HUD_FONT[i].rows;
		}
	}
	return NULL;
}

static void draw_pixel_rect(
		struct gpu_data *gpu,
		int screen_w,
		int screen_h,
		int px,
		int py,
		int pw,
		int ph,
		uint8_t r,
		uint8_t g,
		uint8_t b)
{
	int16_t x0 = (int16_t)(-4096 + (px * 8192) / screen_w);
	int16_t x1 = (int16_t)(-4096 + ((px + pw) * 8192) / screen_w);
	int16_t y0 = (int16_t)(4096 - (py * 8192) / screen_h);
	int16_t y1 = (int16_t)(4096 - ((py + ph) * 8192) / screen_h);

	struct gpu_vertex v0, v1, v2, v3;

	v0.x = x0; v0.y = y0; v0.z = 0;
	v0.r = r;  v0.g = g;  v0.b = b;  v0.a = 255;
	v0.u = 0;  v0.v = 0;
	v0.texture_layer = 0;
	v0.palette_id = 0;
	v0.render_mode = GPU_RENDER_FLAT;

	v1 = v0; v1.x = x0; v1.y = y1;
	v2 = v0; v2.x = x1; v2.y = y1;
	v3 = v0; v3.x = x1; v3.y = y0;

	/* Nawijanie CCW: lewy-gorny -> lewy-dolny -> prawy-dolny -> prawy-gorny */
	gpu_submit_triangle(gpu, &v0, &v1, &v2);
	gpu_submit_triangle(gpu, &v0, &v2, &v3);
}

static void draw_text_line(
		struct gpu_data *gpu,
		int screen_w,
		int screen_h,
		int start_x,
		int start_y,
		const char *text,
		uint8_t r,
		uint8_t g,
		uint8_t b)
{
	int cursor_x = start_x;
	const char *p = text;

	while (*p != '\0') {
		const uint8_t *rows = find_glyph_rows(*p);
		if (rows != NULL) {
			int row, col;
			for (row = 0; row < 8; ++row) {
				uint8_t bits = rows[row];
				if (bits == 0) {
					continue;
				}
				for (col = 0; col < 8; ++col) {
					if (bits & (uint8_t)(0x80 >> col)) {
						draw_pixel_rect(
							gpu,
							screen_w,
							screen_h,
							cursor_x + col,
							start_y + row,
							1,
							1,
							r,
							g,
							b
						);
					}
				}
			}
		}
		cursor_x += 7; /* 6px szerokosci znaku + 1px odstepu */
		++p;
	}
}

void debug_hud_draw_stats(
		struct gpu_data *gpu,
		int screen_w,
		int screen_h,
		unsigned int fps,
		double cpu_ms,
		double gpu_ms,
		size_t ram_bytes,
		size_t vram_bytes)
{
	char line[64];

	assert(gpu != NULL);

	sprintf(line, "FPS : %u", fps);
	draw_text_line(gpu, screen_w, screen_h, 6, 6, line, 0, 255, 0);

	sprintf(line, "CPU : %.2f ms", cpu_ms);
	draw_text_line(gpu, screen_w, screen_h, 6, 16, line, 0, 255, 0);

	sprintf(line, "GPU : %.2f ms", gpu_ms);
	draw_text_line(gpu, screen_w, screen_h, 6, 26, line, 0, 255, 0);

	sprintf(line, "RAM : %.1f KB", (double)ram_bytes / 1024.0);
	draw_text_line(gpu, screen_w, screen_h, 6, 36, line, 0, 255, 0);

	sprintf(line, "VRAM: %.1f KB", (double)vram_bytes / 1024.0);
	draw_text_line(gpu, screen_w, screen_h, 6, 46, line, 0, 255, 0);
}


