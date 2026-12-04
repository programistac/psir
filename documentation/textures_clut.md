# 01. System Tekstur Indeksowanych i Palet CLUT (`gpu/texture.h`, `gpu/texture.c`)

## 1. Cel i założenia architektoniczne
Moduł emuluje sprzętowy potok teksturowania konsoli **Sony PlayStation 1 (PSX)** oparty na rozdzieleniu:
- **Danych pikseli (indeksów)** — jednokanałowej mapy liczb całkowitych `0..255` (`1 bajt / piksel`),
- **Tablicy kolorów (CLUT — Color Look-Up Table)** — 15-bitowej palety barw w formacie `RGB5_A1` (`2 bajty / wpis`, czyli `512 bajtów` na pełną paletę 256 kolorów).

### Główne korzyści tego podejścia:
1. **Oszczędność pamięci VRAM:** Pojedyncza tekstura `64×64` zajmuje tylko `4096 bajtów` (`4 KB`) zamiast `16 KB` (RGBA8).
2. **Palette Swapping (współdzielenie tekstur):** Jedna warstwa indeksów pikseli może korzystać z wielu różnych palet kolorów (`palette_id`), co pozwala zmieniać wygląd przeciwników, ubrań lub trybów lokacji (np. przejście do *Otherworld*) za koszt zaledwie `512 bajtów` na nową paletę — bez duplikowania tekstur w VRAM.
3. **Brak interpolacji kolorów (Nearest-Neighbor):** Pobieranie indeksów i kolorów odbywa się przez `texelFetch()` we Fragment Shaderze, co gwarantuje ostre piksele bez rozmycia (*point filtering*).

---

## 2. Struktury danych i układ pamięci GPU

### `struct texture_clut_palette_atlas` (Atlas palet CLUT)
Przechowuje wszystkie załadowane palety w jednej teksturze 2D na GPU o wymiarach **`256 × count`** i formacie **`GL_RGB5_A1`** (`GL_UNSIGNED_SHORT_5_5_5_1`):
- **Układ bitowy pojedynczego koloru (16 bitów):**
  `RRRRR GGGGG BBBBB A`
  - Bity `15..11` — kanał czerwony (`R`, 5 bitów, wartości `0..31`)
  - Bity `10..6` — kanał zielony (`G`, 5 bitów, wartości `0..31`)
  - Bity `5..1` — kanał niebieski (`B`, 5 bitów, wartości `0..31`)
  - Bit `0` — bit przezroczystości (`A`, 1 bit: `1` = nieprzezroczysty, `0` = całkowicie przezroczysty, mapowany automatycznie z chunku PNG `tRNS`).
- **Indeksowanie w shaderze (`uPaletteTex`, `layout(binding = 0)`):**
  - Współrzędna `X` (`0..255`) to indeks koloru odczytany z tekstury indeksowanej.
  - Współrzędna `Y` (`0..count - 1`) to numer palety przypisany do trójkąta (`vertex_palette_id`).

### `struct texture_clut_indexed_atlas` (Atlas tekstur indeksowanych)
Przechowuje warstwy pikseli w obiekcie **`GL_TEXTURE_2D_ARRAY`** o formacie **`GL_R8UI`** (`1 bajt` bez znaku na piksel):
- Wszystkie warstwy w jednym atlasie **muszą mieć identyczne wymiary** (`width × height`).
- **Indeksowanie w shaderze (`uIndexTex`, `layout(binding = 1)`):**
  - `texelFetch(uIndexTex, ivec3(texel_x, texel_y, int(vertex_texture_layer)), 0).r` zwraca surowy indeks `0..255`.

### `struct texture_clut_indexed_image`
Tymczasowy bufor po stronie CPU służący wyłącznie do wczytania indeksów z pliku PNG i przesłania ich na GPU. Po wywołaniu `texture_clut_indexed_atlas_upload_layer()` należy go zwolnić przez `texture_clut_indexed_image_destroy()`.

---

## 3. Wymagania wobec plików źródłowych PNG
Loader oparty na bibliotece `libpng` wymaga, aby pliki wejściowe spełniały następujące warunki:
1. **Tryb koloru:** wyłącznie **Indexed Color (`PNG_COLOR_TYPE_PALETTE`)** — pliki RGB lub RGBA są odrzucane.
2. **Głębia bitowa:** obsługiwane są palety **1-, 2-, 4- oraz 8-bitowe** (mniejsze głębie są automatycznie rozpakowywane przez `png_set_packing()` do pełnego bajtu na piksel).
3. **Rozmiar palety:** maksymalnie `256` kolorów w chunku `PLTE`.
4. **Orientacja osi Y:** przy wczytywaniu wiersze obrazu są odwracane w pionie, aby dopasować układ współrzędnych tekstur do konwencji OpenGL / PSIR (`(0, 0)` w lewym dolnym rogu).

---

## 4. Typowy przepływ pracy (Workflow w kodzie)

### A. Ładowanie tekstury wraz z paletą
```c
struct texture_clut_palette_atlas palettes = {0};
struct texture_clut_indexed_atlas textures = {0};
struct texture_clut_indexed_image image = {0};

/* 1. Wyciągnięcie palety (otrzymuje palette_id = 0) */
texture_load_clut_png_extract_palette(&palettes, "assets/tex0.png");

/* 2. Wyciągnięcie indeksów pikseli i utworzenie tablicy tekstur (np. na 3 warstwy) */
texture_load_clut_png_extract_indices(&image, "assets/tex0.png");
texture_clut_indexed_atlas_create(&textures, image.width, image.height, 3);
texture_clut_indexed_atlas_upload_layer(&textures, 0, &image);
texture_clut_indexed_image_destroy(&image);

/* 3. Wysłanie atlasu palet na GPU */
texture_clut_palette_atlas_upload(&palettes);
```

### B. Doładowanie alternatywnej palety dla już istniejącej tekstury
Aby stworzyć wariant kolorystyczny istniejącej warstwy bez duplikowania jej pikseli:
1. Plik PNG z nową paletą musi posiadać **identyczny układ indeksów `0..255`** w chunku `PLTE` (np. edycja istniejącej mapy kolorów w GIMP/Aseprite bez ponownej kwantyzacji).
2. Wywołujemy wyłącznie ekstrakcję palety (otrzyma ona kolejny wolny numer `palette_id`):
   ```c
   texture_load_clut_png_extract_palette(&palettes, "assets/tex0_alt.png");
   texture_clut_palette_atlas_upload(&palettes);
   ```
3. W geometrii (lub modelu `.psm`) pozostawiamy ten sam `texture_layer`, zmieniając jedynie pole `palette_id`.

### C. Bindowanie przed rysowaniem klatki i zwalnianie pamięci
```c
/* W pętli renderowania (przed draw call): */
texture_clut_palette_atlas_bind(&palettes);
texture_clut_indexed_atlas_bind(&textures);

/* Przy zamykaniu programu: */
texture_clut_palette_atlas_destroy(&palettes);
texture_clut_indexed_atlas_destroy(&textures);
```

---

## 5. Budżet VRAM i diagnostyka
Funkcje pomocnicze udostępniają dokładny rozmiar zasobów na GPU:
- `texture_get_palette_vram_bytes(&palettes)` = `count × 256 × 2 B`
- `texture_get_indexed_vram_bytes(&textures)` = `width × height × count × 1 B`

## 6. Znane ograniczenia / uwagi na przyszłość
- **Jednolity rozmiar wszystkich tekstur w atlasie:** Ponieważ wszystkie warstwy indeksów współdzielą jeden obiekt `GL_TEXTURE_2D_ARRAY`, **każda załadowana tekstura musi mieć dokładnie te same wymiary (`width × height`)** zdefiniowane przy wywołaniu `texture_clut_indexed_atlas_create()`. Obecnie nie można mieszać w jednym atlasie tekstur o różnych rozmiarach (np. `16×16`, `32×32` i `64×64`).
  - *Obejście / plan na przyszłość:* Mniejsze tekstury (np. cztery sprity `32×32` lub szesnaście `16×16`) można pakować obok siebie na jednej wspólnej warstwie `64×64` (tzw. **sub-texel atlas / tile page**, dokładnie jak na stronach VRAM TPage w PlayStation 1) i wycinać odpowiednimi współrzędnymi `u, v`, albo utrzymywać osobne atlasy dla różnych klas rozmiarów (np. jeden `64×64` dla świata/postaci i osobny `16×16` dla czcionek/cząsteczek).
- **Kolejność indeksów palet:** Każde wywołanie `texture_load_clut_png_extract_palette()` dopisuje paletę na koniec tablicy (`atlas->count++`). Przy mieszaniu tekstur z wieloma paletami należy pilnować przypisanego numeru `palette_id` dla każdego materiału.
- **Dynamiczne ładowanie w locie:** Rozmiar `GL_TEXTURE_2D_ARRAY` (`count` warstw) jest ustalany raz podczas `texture_clut_indexed_atlas_create()`. W docelowym silniku należy prealokować stałą pulę warstw (np. 32 sloty) i podmieniać ich zawartość w locie przez `texture_clut_indexed_atlas_upload_layer()` (`glTexSubImage3D`) bez przebudowywania całego obiektu tekstury.


