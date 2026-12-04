# 03. Strumień Prymitywów GPU, Shadery PSX i Postproces CRT (`gpu/`, `renderer/`)

## 1. Cel i założenia architektoniczne
Moduł emuluje układ **GPU (Graphics Processing Unit)** konsoli **Sony PlayStation 1 (PSX)** przy użyciu nowoczesnego potoku **OpenGL 4.5 Core**.

### Kluczowe założenia:
1. **Brak sprzętowego Z-Buffera podczas rysowania sceny 3D:**
   - Na oryginalnym PlayStation 1 nie istniał sprzętowy bufor głębi (Z-Buffer). Kolejność nakładania się trójkątów wyznaczana jest na CPU za pomocą **algorytmu malarza (Painter's Algorithm)** przed wysłaniem bufora do OpenGL.
2. **Pojedynczy dynamiczny strumień prymitywów (`gpu_primitive_stream`):**
   - Wszystkie trójkąty z danej klatki (geometria 3D, pre-renderowane tło oraz tekst HUD-a) trafiają do jednej ciągłej tablicy o stałej pojemności `GPU_MAX_VERTICES` (`65 536` wierzchołków), wysyłanej na GPU jednym transferem (`glBufferSubData`).
3. **Niskorozdzielczy bufor ekranu (`FBO` `320×240`) + Postproces CRT:**
   - Cała scena renderowana jest najpierw do offscreen framebuffera `320×240` z filtrowaniem `GL_NEAREST`, a następnie skalowana do okna docelowego z opcjonalnym shaderem CRT (`F1`).

---

## 2. Struktura wierzchołka i strumień prymitywów (`gpu/gpu.h`, `gpu/gpu.c`)

### `struct gpu_vertex` (20 bajtów na wierzchołek)
```c
struct gpu_vertex {
	int16_t x, y, z;               /* Pozycja ekranowa po projekcji GTE (Q3.12 / Guard-Band) */
	uint8_t r, g, b, a;            /* Kolor / jasnosc oswietlenia (RGB) + widocznosc we mgle (A) */
	uint8_t u, v;                  /* Wspolrzedne tekstury (0..255) */
	uint16_t texture_layer;        /* Warstwa w GL_TEXTURE_2D_ARRAY */
	uint16_t palette_id;           /* Wiersz palety w atlasie CLUT */
	enum gpu_render_modes render_mode; /* Tryb cieniowania PSX (0..3) */
};
```
- **Oszczędność pamięci:** Pozycja `int16_t` (`6 B`), kolor `uint8_t` (`4 B`), UV `uint8_t` (`2 B`), indeksy tekstury/palety (`4 B`) oraz tryb renderowania (`4 B`) dają dokładnie **20 bajtów** na wierzchołek (cały bufor `65 536` wierzchołków zajmuje `1280 KB`).

### Cykl życia klatki w module GPU:
1. `gpu_submit_triangle(&gpu, &a, &b, &c)` — dopisuje 3 wierzchołki do `gpu_primitive_stream` i zwiększa `gpu_vertex_count`.
2. `gpu_sort_triangles(&gpu)` — sortuje trójkąty w strumieniu od **najdalszego (`max Z`) do najbliższego (`min Z`)**, dzięki czemu bliższe ściany i obiekty nadpisują dalsze, a półprzezroczyste elementy mieszają się poprawnie z tłem.
3. `gpu_receive_data(&gpu)` — wysyła posortowany strumień wierzchołków do bufora VBO na karcie graficznej.
4. `gpu_reset_stream(&gpu)` — zeruje `gpu_vertex_count = 0` na koniec klatki (bez zwalniania ani realokacji pamięci).

---

## 3. Shadery PSX (`gpu/shader.c`)

### Vertex Shader (`psx_vertex_shader_source`)
- Konwertuje współrzędne ekranowe `int16_t` przeskalowane przez `8× Guard-Band` (`±4096` = krawędź ekranu NDC `±1.0`) do przestrzeni `gl_Position`.
- Normalizuje współrzędne UV z zakresu `0..255` do `0.0..1.0` z kwalifikatorem **`noperspective`** — wiernie odtwarzając brak korekcji perspektywicznej tekstur (*affine texture mapping*) charakterystyczny dla PlayStation 1.
- Przekazuje `vertex_render_mode`, `vertex_texture_layer` oraz `vertex_palette_id` z kwalifikatorem **`flat`** (wartość pobierana z wierzchołka wiodącego trójkąta).

### Fragment Shader (`psx_fragment_shader_source`) — 4 tryby renderowania PSX:

| Tryb (`enum gpu_render_modes`) | Wartość | Opis działania w shaderze |
| :--- | :---: | :--- |
| **`GPU_RENDER_FLAT`** | `0u` | Cieniowanie płaskie z kwantyzacją kolorów do 15-bitowej przestrzeni PSX (`floor(rgb * 31.0) / 31.0`). |
| **`GPU_RENDER_FLAT_GOURAUD`** | `1u` | Płynna interpolacja kolorów wierzchołków (cieniowanie Gourauda) bez tekstury. |
| **`GPU_RENDER_TEXTURED_FLAT`** | `2u` | Pobranie indeksu piksela z `uIndexTex` i koloru z `uPaletteTex` przez `texelFetch()` bez oświetlenia. |
| **`GPU_RENDER_TEXTURED_GOURAUD`** | `3u` | Tekstura CLUT przemnożona przez oświetlenie Gourauda (`128` = `1.0×` jasności, `>128` = efekt overbright PSX). |

### Wspólny etap mgły głębi we Fragment Shaderze:
- Kanał `vertex_color.a` niesie zinterpolowany współczynnik widoczności we mgle (`1.0` = brak mgły, `0.0` = pełne zanurzenie).
- Na końcu `main()` kolor piksela mieszany jest liniowo z kolorem mgły: `mix(uFogColor, base_color.rgb, vertex_color.a)` przy zachowaniu oryginalnej przezroczystości palety `base_color.a`.

---

## 4. Renderer, Framebuffer i Postproces CRT (`renderer/`, `gpu/framebuffer.c`)

### Potok renderowania (`renderer_begin` -> `renderer_draw_frame` -> `renderer_present` -> `renderer_end`)
1. **`renderer_begin(&renderer)`:**
   - Uruchamia sprzętowe zapytanie czasu GPU (`glBeginQuery(GL_TIME_ELAPSED, ...)`).
   - Przełącza tryb rasteryzacji wielokątów (`GL_LINE` dla trybu debugowego Wireframe `F2` lub `GL_FILL` dla normalnego renderowania).
2. **`renderer_draw_frame(&gpu)`:**
   - Binduje niskorozdzielczy bufor `FBO` (`320×240`) i rysuje cały posortowany strumień prymitywów jednym wywołaniem `glDrawArrays(GL_TRIANGLES, 0, gpu->gpu_vertex_count)`.
3. **`renderer_present(&renderer, window_w, window_h)`:**
   - Przywraca `GL_FILL` (aby quad pełnoekranowy nigdy nie rysował się jako siatka).
   - Skaluje obraz `320×240` do okna z zachowaniem proporcji (`letterbox / pillarbox`):
     - Gdy `postprocess_enabled == 1` (`F1`): rysuje pełnoekranowy quad przez shader CRT (zakrzywienie kineskopu, aberracja chromatyczna RGB, linie skanowania *scanlines*, maska luminoforu).
     - Gdy `postprocess_enabled == 0`: wykonuje szybkie kopiowanie `glBlitFramebuffer(..., GL_NEAREST)`.
   - Zamyka zapytanie `GL_TIME_ELAPSED` i odczytuje asynchronicznie wynik z poprzedniej klatki (`last_gpu_ms`, metoda ping-pong bez blokowania CPU).

### Wbudowany HUD Diagnostyczny (`renderer/debug_hud.h`, `renderer/debug_hud.c`)
- Zawiera wbudowaną bitmapową czcionkę `8×8` (zero zależności zewnętrznych) rysowaną jako prostokąty 2D (`GPU_RENDER_FLAT`, `z = 0`) bezpośrednio do strumienia `gpu_primitive_stream`.
- Wyświetla na żywo w lewym górnym rogu ekranu: `FPS`, czas CPU (`MS`), czas GPU (`MS`), zużycie `RAM` geometrii oraz `VRAM` (FBO + tekstury + palety CLUT).

