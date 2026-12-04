#ifndef DEBUG_HUD_H
#define DEBUG_HUD_H

#include "../gpu/gpu.h"
#include <stddef.h>

/* Rysuje zielony licznik wydajnosci (FPS, MS, RAM, VRAM) w lewym gornym rogu ekranu */
void debug_hud_draw_stats(
		struct gpu_data *gpu,
		int screen_w,
		int screen_h,
		unsigned int fps,
		double cpu_ms,
		double gpu_ms,
		size_t ram_bytes,
		size_t vram_bytes);

#endif

