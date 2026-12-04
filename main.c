#define SDL_MAIN_HANDLED

#include <SDL2/SDL.h>
#include <GL/glew.h>

#include <stdio.h>
#include <stddef.h>

#include "platform/platform_sdl.h"
#include "math/math3d.h"
#include "gpu/gpu.h"
#include "gte/gte.h"
#include "gpu/shader.h"
#include "gpu/framebuffer.h"
#include "renderer/renderer.h"
#include "renderer/debug_hud.h"
#include "gpu/texture.h"
#include "geometry/geometry.h"
#include "geometry/psm.h"

#define WIN_W 1280
#define WIN_H 720

#define INTERNAL_W 320 /* 512x256 w Tomb Raider3 */
#define INTERNAL_H 240 /* 240 = NTSC 256 = PAL*/


int main(int argc,char *argv[])
{       
	struct platform_sdl platform = { 0 };
	struct gpu_data gpu = { 0 };
	struct renderer renderer = { 0 };
	struct gte_transform trojkat = { 0 };
	struct gte_transform background_transform = { 0 };
	
	unsigned int program;
	struct texture_clut_palette_atlas palettes = {0};
	struct texture_clut_indexed_atlas textures = {0};
	struct texture_clut_indexed_image image = {0};
	unsigned int texture_width;
	unsigned int texture_height;

	int frame_angle;
	int rotation_velocity; /* kierunek i predkosc obrotu */
	
	/* Wierzcholki robocze */
	struct gpu_vertex a;
	struct gpu_vertex b;
	struct gpu_vertex c;

	int i; /* licznik dla petli for */

	/* Światło padające z kierunku: prawo (+X), góra (+Y), tył (+Z) */
	/* 1. Przygotowanie światła (raz na obiekt przed trójkątami!) */
	int16_t world_light[3] = { 2365, 2365, 2365 }; /* directional light */ 
	int16_t to_light[3];
	int16_t light_pos[3] = {5*FIX_ONE, 0, 0};
	int16_t local_light[3];
	int16_t inv_rot[9];	

	/* Przygotowanie kamery */
	struct gte_transform cam_transform = { 0 };
	int16_t cam_yaw = 0;
	int16_t cam_pitch = 0;

	struct gte_transform view_transform  = { 0 }; /* wynikowa transformacja obiektu wzgledem kamery */


	struct psm_mesh man = { 0 };
	uint32_t t;
	uint32_t tri_count;
	struct gte_transform man_transform = { 0 };

	/* Material dla wbudowanej geometri */

	struct geom_material cube_faces[6] = {
		{ 0, 0, GPU_RENDER_TEXTURED_GOURAUD }, /* Sciana 0 (przod) */
		{ 1, 1, GPU_RENDER_TEXTURED_GOURAUD }, /* Sciana 1 (tyl) */
		{ 2, 1, GPU_RENDER_TEXTURED_GOURAUD }, /* Sciana 2 (lewa - np. czerwona paleta) */
		{ 0, 0, GPU_RENDER_TEXTURED_GOURAUD }, /* Sciana 3 (prawa) */
		{ 1, 1, GPU_RENDER_TEXTURED_GOURAUD }, /* Sciana 4 (gora) */
		{ 0, 0, GPU_RENDER_TEXTURED_GOURAUD }  /* Sciana 5 (dol) */
	};

	
	/* FOG */
	struct gte_fog_settings fog = { 0, 3 * FIX_ONE, 7 * FIX_ONE, 2*FIX_ONE, 95, 88, 102 };
	gte_set_fog(&fog);

	if (psm_load(&man, "assets/man.psm", PSM_LOAD_WITH_NORMALS)) {
		psm_set_render_mode(&man, GPU_RENDER_FLAT_GOURAUD);
		/* lub jeśli mam dla niego teksturę i paletę CLUT: */
		psm_set_palette_and_image(&man, 3, 2);
		psm_set_render_mode(&man, GPU_RENDER_TEXTURED_GOURAUD);
	}

	tri_count = man.index_count / 3;


	  /* Uciszenie kompilatora - informuje, że świadomie ich nie używamy */
        (void)argc;
        (void)argv;


	platform_initialize(&platform, WIN_W, WIN_H, "PSX DEMO", 0, 25.0);

	SDL_ShowCursor(SDL_DISABLE);

	gpu_create(&gpu);
	program = create_psx_program();

	renderer_initialize(&renderer, INTERNAL_W, INTERNAL_H);
	renderer_log_info(&renderer);

	/* =========================================
	   LOAD TEXTURE
	   ========================================= */
	/* =========================================
	   Load palette and indexed image 0
	   ========================================= */

	texture_load_clut_png_extract_palette(
		&palettes,
		"assets/clut.png"
	);

	texture_load_clut_png_extract_indices(
		&image,
		"assets/clut.png"
	);

	/* All indexed textures must have the same dimensions. */
	texture_width = image.width;
	texture_height = image.height;

    /* -------------------------------------------------
       Create texture array.
       Two layers = two indexed textures.
       ------------------------------------------------- */

	texture_clut_indexed_atlas_create(
		&textures,
		texture_width,
		texture_height,
		3
	);

	texture_clut_indexed_atlas_upload_layer(
		&textures,
		0,
		&image
	);

	texture_clut_indexed_image_destroy(&image);

	/* -------------------------------------------------
	Load palette and indexed image 1
	------------------------------------------------- */

	texture_load_clut_png_extract_palette(
		&palettes,
		"assets/clut2.png"
	); /* 1 paleta kolorow */

	texture_load_clut_png_extract_palette(
			&palettes, 
			"assets/clut2_red.png"
	); /* 2 paleta kolorow */ 


	texture_load_clut_png_extract_indices(
		&image,
		"assets/clut2.png"
	);

	texture_clut_indexed_atlas_upload_layer(
		&textures,
		1,
		&image
	);

	texture_clut_indexed_image_destroy(&image);
	
	
	/* -------------------------------------------------
	Load palette and indexed image 1
	------------------------------------------------- */

	texture_load_clut_png_extract_palette(
		&palettes,
		"assets/man_tex.png"
	);

	texture_load_clut_png_extract_indices(
		&image,
		"assets/man_tex.png"
	);

	texture_clut_indexed_atlas_upload_layer(
		&textures,
		2,
		&image
	);

	texture_clut_indexed_image_destroy(&image);

    /* -------------------------------------------------
       Upload palette atlas to GPU.
       ------------------------------------------------- */

	texture_clut_palette_atlas_upload(&palettes);


	/* zaimplementowane wlasne sortowanie */
	/* glEnable(GL_DEPTH_TEST); */
	/*glEnable(GL_CULL_FACE);
	glCullFace(GL_BACK);
	glFrontFace(GL_CCW);*/

	
	/* identity(trojkat.m); */
	trojkat.v[0] = 0;
	trojkat.v[1] = 1024;
	trojkat.v[2] = 1*FIX_ONE;
	trojkat.is_identity = 0;


	identity(background_transform.m);
	background_transform.v[0] = 0;
	background_transform.v[1] = 0;
	background_transform.v[2] = 0;
	background_transform.is_identity = 1;

	identity(man_transform.m);
	man_transform.v[0] = 0;
	man_transform.v[1] = 0;
	man_transform.v[2] = 1*FIX_ONE;
	man_transform.is_identity = 1;

	math3d_initialize_sin_lut();
	frame_angle = 0;
	rotation_velocity = -2;

	/* Inicializacja kamery */
	identity(cam_transform.m);
	cam_transform.v[0] = 0;
	cam_transform.v[1] = 2*FIX_ONE;
	cam_transform.v[2] = 0;
	cam_transform.is_identity = 0;

	while(platform.running) {
	        int16_t s[9];
		int16_t r[9];
		int16_t m[9];

		/* kamera */
		int16_t cam_rx[9], cam_ry[9], cam_inv_rot[9];
		int16_t rel_pos[3];
	
		platform_begin_frame(&platform);

		platform_poll_events(&platform);
		/* Obsluga wejscia oparta na stanie klatki 
		 * (bez bezposredniego dotykania SDL_Event) 
		 */
		if (platform_key_pressed(&platform, SDL_SCANCODE_F1)) {
			renderer.postprocess_enabled = 
				!renderer.postprocess_enabled;
		}

		if (platform_key_pressed(&platform, SDL_SCANCODE_F2)) {
			renderer.wireframe_enabled = !renderer.wireframe_enabled;
		}

		if (platform_key_pressed(&platform, SDL_SCANCODE_F3)) {
			fog.enabled = !fog.enabled;
			gte_set_fog(&fog);
		}

		/*if (platform_key_pressed(&platform, SDL_SCANCODE_W)) {
			trojkat.v[2] += 1024;
		}

		if (platform_key_pressed(&platform, SDL_SCANCODE_S)) {
			trojkat.v[2] -= 1024;
		}*/

		/* --- 1. Sterowanie kamera (obrot strzalkami, ruch WSAD) --- */
if (platform_key_down(&platform, SDL_SCANCODE_LEFT))  cam_yaw   = (cam_yaw - 4) & LUT_MASK;
if (platform_key_down(&platform, SDL_SCANCODE_RIGHT)) cam_yaw   = (cam_yaw + 4) & LUT_MASK;
if (platform_key_down(&platform, SDL_SCANCODE_UP))    cam_pitch = (cam_pitch - 4) & LUT_MASK;
if (platform_key_down(&platform, SDL_SCANCODE_DOWN))  cam_pitch = (cam_pitch + 4) & LUT_MASK;

if (platform_key_down(&platform, SDL_SCANCODE_W)) cam_transform.v[2] += 256;
if (platform_key_down(&platform, SDL_SCANCODE_S)) cam_transform.v[2] -= 256;
if (platform_key_down(&platform, SDL_SCANCODE_A)) cam_transform.v[0] -= 256;
if (platform_key_down(&platform, SDL_SCANCODE_D)) cam_transform.v[0] += 256;

		renderer_begin(&renderer);
		renderer_set_clear_color(&renderer, 0.372f, 0.345f, 0.400f, 1.0f);
		renderer_clear(&renderer, RENDERER_CLEAR_COLOR | 
				RENDERER_CLEAR_DEPTH);

		/* =======================================================
		   RENDER
		   ======================================================= */

		/*scale(s, sx, sy, sz);
		  rotate_x(rx, angle_x);
		  rotate_y(ry, angle_y);
		  rotate_z(rz, angle_z);

		  Skala -> rotacja X -> rotacja Y -> rotacja Z.
		  multiply_mxm(temp, s, rx);
		  multiply_mxm(m, temp, ry);
		  multiply_mxm(temp, m, rz);*/

		/* rotate_y(trojkat.m, DEG_TO_RAD(t * 16)); */
		

		/* Budujemy macierz rotacji kamery oraz jej odwrotnosc (transpozycje) */
		if (cam_pitch > 1024)  cam_pitch = 1024;
		if (cam_pitch < -1024) cam_pitch = -1024;
		rotate_x(cam_rx, cam_pitch);
		rotate_y(cam_ry, cam_yaw);
		multiply_mxm(cam_transform.m, cam_rx, cam_ry);
		transpose_m(cam_inv_rot, cam_transform.m);

		/* Budujemy macierz rotacji obiektu*/
		scale(s, FIX_ONE, FIX_ONE, FIX_ONE);
		/* TODO: tabela z wartosciami sin/cos  */
		/* przed przepelnieniem chroni operacja bitowa AND*/
		frame_angle = (frame_angle + rotation_velocity) & LUT_MASK;
		
		rotate_y(r, frame_angle);

		multiply_mxm(m, s, r);

		memcpy(trojkat.m, m, sizeof(m));

		/* wylicz kierunek swiatla */
		sub_v3(to_light, light_pos, trojkat.v);
		normalize_v3(world_light, to_light); 

		/* Pobieramy odwrotność rotacji obiektu i przenosimy światło do przestrzeni lokalnej */
		transpose_m(inv_rot, trojkat.m);
	
		/* -------------------------------------------------------------------------- */
		/* ZASADA PRZENOSZENIA SWIATLA DO PRZESTRZENI LOKALNEJ OBIEKTU:               */
		/*                                                                            */
		/* 1. Tryb Per-Object (szybki, styl PSX GTE - wspolny kierunek dla bryly):    */
		/*    Normalizujemy wektor OD RAZU (dlugosc = 4096) przed multiply_vxm(),     */
		/*    poniewaz przenosimy sam KIERUNEK padania promieni.                      */
		/*                                                                            */
		/* 2. Tryb Per-Vertex (dokladny Point Light / latarka):                       */
		/*    Przenosimy NIEZNORMALIZOWANY wektor (light_pos - obj_pos), aby          */
		/*    zachowac prawdziwa POZYCJE i odleglosc zrodla swiatla. Normalizujemy    */
		/*    dopiero dla kazdego wierzcholka po odjeciu jego pozycji (local - v).    */
		/* -------------------------------------------------------------------------- */
		multiply_vxm(local_light, world_light, inv_rot);


		/* --- 4. Zlozenie obiektu z kamera do wspolnego cam_transform --- */
		multiply_mxm(view_transform.m, trojkat.m, cam_inv_rot);
		sub_v3(rel_pos, trojkat.v, cam_transform.v);
		multiply_vxm(view_transform.v, rel_pos, cam_inv_rot);
		cam_transform.is_identity = 0;

		
		/* =============================================
		   Pre-Renderowane Tlo.				
		   ============================================= */
	/*	a = geom_bg_quad[0];
		b = geom_bg_quad[1];
		c = geom_bg_quad[2];

		if (gte_project_fullscreen(&a.x, &a.y, &a.x, &background_transform) &&
				gte_project_fullscreen(&b.x, &b.y, &b.x, &background_transform) &&
				gte_project_fullscreen(&c.x, &c.y, &c.x, &background_transform))
		{
			gpu_submit_triangle(&gpu, &a, &b, &c);
		}

		 Trojkat 2  
		a = geom_bg_quad[0];
		b = geom_bg_quad[2];
		c = geom_bg_quad[3];

		if (gte_project_fullscreen(&a.x, &a.y, &a.x, &background_transform) &&
				gte_project_fullscreen(&b.x, &b.y, &b.x, &background_transform) &&
				gte_project_fullscreen(&c.x, &c.y, &c.x, &background_transform))
		{
			gpu_submit_triangle(&gpu, &a, &b, &c);
		}*/

		/* ============================================================================
		* MODUL GEOMETRII (PSIR)
		* ============================================================================
		* Przechowuje wbudowane prymitywy 3D/2D (wierzcholki, normalne, indeksy, UV
		* oraz dane oswietlenia) w pamieci tylko do odczytu (.rodata).
		*
		* Konwencja ukladu wspolrzednych i nawijania:
		*   - Skala lokalna: format staloprzecinkowy 3.12 (1.0 == FIX_ONE == 4096)
		*   - Osie lokalne: +X prawo, +Y gora, -Z przod (w strone kamery), +Z tyl
		*   - Nawijanie scian (Winding Order): CCW (przeciwnie do ruchu wskazowek zegara)
		*   - Mapowanie UV: (0, 0) = lewy-dolny rog, (255, 255) = prawy-gorny rog
		*   - Oswietlenie trojkatow:
		*       0 = BAKED (wypalone wartosci jasnosci z tablicy geom_cube_baked_light)
		*       1 = DYNAMIC (oswietlenie Lamberta liczone w locie z normalnych)
		* ============================================================================ */

		for (i = 0; i < GEOM_CUBE_TRI_COUNT; ++i) {
		        uint8_t i0 = geom_cube_indices[i * 3 + 0];
			uint8_t i1 = geom_cube_indices[i * 3 + 1];
			uint8_t i2 = geom_cube_indices[i * 3 + 2];

			a = geom_cube_verts[i0];
			b = geom_cube_verts[i1];
			c = geom_cube_verts[i2];

			a.u = geom_cube_uvs[i * 6 + 0];
			a.v = geom_cube_uvs[i * 6 + 1];
			b.u = geom_cube_uvs[i * 6 + 2];
			b.v = geom_cube_uvs[i * 6 + 3];
			c.u = geom_cube_uvs[i * 6 + 4];
			c.v = geom_cube_uvs[i * 6 + 5];

			/* Przypisanie tekstury, palety i trybu renderowania dla danej sciany (i / 2) */
			geom_apply_material(&a, &b, &c, &cube_faces[i / 2]);

			if (geom_cube_light_mode[i]) {
				gte_apply_vertex_light(&a, gte_calc_lambert(&geom_cube_normals[i0 * 3], local_light, 20, 255));
				gte_apply_vertex_light(&b, gte_calc_lambert(&geom_cube_normals[i1 * 3], local_light, 20, 255));
				gte_apply_vertex_light(&c, gte_calc_lambert(&geom_cube_normals[i2 * 3], local_light, 20, 255));
			} else {
				gte_apply_vertex_light(&a, geom_cube_baked_light[i * 3 + 0]);
				gte_apply_vertex_light(&b, geom_cube_baked_light[i * 3 + 1]);
				gte_apply_vertex_light(&c, geom_cube_baked_light[i * 3 + 2]);
			}

			/*gte_submit_triangle_3d(&gpu, &a, &b, &c, &view_transform, INTERNAL_W, INTERNAL_H);*/
		}

		
		/* wylicz kierunek swiatla */
		memcpy(man_transform.m, m, sizeof(m));
		man_transform.is_identity = 0;

		sub_v3(to_light, light_pos, man_transform.v);
		normalize_v3(world_light, to_light); 
		transpose_m(inv_rot, man_transform.m);
		multiply_vxm(local_light, world_light, inv_rot);                
                multiply_mxm(view_transform.m, man_transform.m, cam_inv_rot);         
                sub_v3(rel_pos, man_transform.v, cam_transform.v);                    
                multiply_vxm(view_transform.v, rel_pos, cam_inv_rot);           
                cam_transform.is_identity = 0;    


		for (t = 0; t < tri_count; ++t) {
    uint16_t i0 = man.indices[t * 3 + 0];
    uint16_t i1 = man.indices[t * 3 + 1];
    uint16_t i2 = man.indices[t * 3 + 2];

    a = man.vertices[i0];
    b = man.vertices[i1];
    c = man.vertices[i2];

    if (man.normals != NULL) {
        gte_apply_vertex_light(&a, gte_calc_lambert(&man.normals[i0 * 3], local_light, 20, 140));
        gte_apply_vertex_light(&b, gte_calc_lambert(&man.normals[i1 * 3], local_light, 20, 140));
        gte_apply_vertex_light(&c, gte_calc_lambert(&man.normals[i2 * 3], local_light, 20, 140));
    }

    gte_submit_triangle_3d(&gpu, &a, &b, &c, &view_transform, INTERNAL_W, INTERNAL_H);
}

		
		/* Bind Textures and Palettes*/
		texture_clut_palette_atlas_bind(&palettes);
		texture_clut_indexed_atlas_bind(&textures);


		/* =======================================================
		   CPU -> GPU
		   ======================================================= */
		shader_use_program(program);

		{
			size_t ram_bytes  = psm_get_memory_bytes(&man) 
					+ gpu_get_stream_used_bytes(&gpu);
			size_t vram_bytes = framebuffer_get_vram_bytes(&renderer.fb)
			                  /*+ gpu_get_stream_used_bytes(&gpu)*/
			                  + texture_get_palette_vram_bytes(&palettes)
			                  + texture_get_indexed_vram_bytes(&textures);

			debug_hud_draw_stats(
				&gpu,
				INTERNAL_W,
				INTERNAL_H,
				platform.display_fps,
				platform.display_frame_ms,
				renderer.last_gpu_ms,
				ram_bytes,
				vram_bytes
			);
		}


		gpu_sort_triangles(&gpu);
		gpu_receive_data(&gpu);
		renderer_draw_frame(&gpu);

		/* Statystyki 
		{
		size_t ram_bytes  = psm_get_memory_bytes(&man);
		size_t fb_bytes   = framebuffer_get_vram_bytes(&renderer.fb);
		size_t vram_bytes = fb_bytes
			+ gpu_get_stream_used_bytes(&gpu)
			+ texture_get_palette_vram_bytes(&palettes)
			+ texture_get_indexed_vram_bytes(&textures);

		printf("FPS: %u | MS: %.2f ms | RAM: %.1f KB |" 
				"VRAM: %.1f KB (FB: %.1f KB)\n",
			platform.display_fps,
			platform.display_frame_ms,
			(double)ram_bytes / 1024.0,
			(double)vram_bytes / 1024.0,
			(double)fb_bytes / 1024.0);
		}*/
		gpu_reset_stream(&gpu);
		renderer_end(&renderer);

		/* SDL_GetWindowSize(platform.window, &screenW, &screenH); */
		/* TODO: przeniesc Viewport...*/
		glViewport(0, 0, platform.window_w, platform.window_h);

		renderer_set_clear_color(&renderer, 0.0f, 0.0f, 0.0f, 1.0f);
		renderer_clear(&renderer, RENDERER_CLEAR_COLOR);
		renderer_present(&renderer, platform.window_w, platform.window_h);

		platform_end_frame(&platform);
	}

	texture_clut_palette_atlas_destroy(&palettes);
	texture_clut_indexed_atlas_destroy(&textures);
	glUseProgram(0);
	glDeleteProgram(program);
	gpu_destroy(&gpu);
	renderer_destroy(&renderer);
	platform_shutdown(&platform);

	psm_destroy(&man);

	return 0;
}
