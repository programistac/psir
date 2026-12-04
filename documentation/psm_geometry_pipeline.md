# 04. Potok Geometrii: Format Binarny `.psm` i Bryły Wbudowane (`geometry/`, `tools/`)

## 1. Cel i założenia architektoniczne
Moduł geometrii rozdziela dane siatek 3D na dwie warstwy:
1. **Prymitywy wbudowane (`geometry/geometry.h`, `geometry/geometry.c`):** Statyczne bryły testowe i elementy UI (`geom_cube`, `geom_bg_quad`) przechowywane bezpośrednio w pamięci tylko do odczytu (`.rodata`) bez zajmowania dynamicznej pamięci RAM.
2. **Własny format binarny `.psm` (`geometry/psm.h`, `geometry/psm.c`):** Płaski, szybki format siatek 3D ładowany jednym blokiem z dysku bezpośrednio do struktur silnika (`fread`), przygotowywany przez narzędzie `tools/obj2psm.py` z plików `.obj` wyeksportowanych z Blendera.

---

## 2. Specyfikacja binarnego formatu `.psm` (`PSIR Mesh`)

Plik `.psm` zapisany jest w porządku **Little-Endian** i składa się z nagłówka (16 bajtów) oraz trzech sekcji danych:

### A. Nagłówek pliku (`16 bajtów`)

| Offset | Rozmiar | Pole | Opis |
| :--- | :---: | :--- | :--- |
| `0x00` | `4 B` | `magic` | Sygnatura formatu: `'P' 'S' 'M' '1'` (`0x314D5350`) |
| `0x04` | `4 B` | `vertex_count` | Całkowita liczba unikalnych wierzchołków (`uint32_t`) |
| `0x08` | `4 B` | `index_count` | Całkowita liczba indeksów (`3 × liczba_trójkątów`, `uint32_t`) |
| `0x0C` | `4 B` | `flags` | Flagi pliku (`bit 0 = 1`: plik zawiera tablicę normalnych) |

### B. Sekcje danych
1. **Tablica wierzchołków (`vertex_count × sizeof(struct gpu_vertex)`):**
   - Zawiera gotowe struktury `gpu_vertex` (`20 bajtów` na wierzchołek) ze współrzędnymi przeskalowanymi do stałoprzecinkowego formatu **`Q3.12` (`1.0 == 4096`)** oraz zmapowanymi współrzędnymi `u, v` (`0..255`).
2. **Tablica indeksów (`index_count × 2 B`):**
   - Indeksy `uint16_t` definiujące trójkąty w kolejności nawijania **CCW**.
3. **Opcjonalna tablica normalnych (`vertex_count × 6 B`):**
   - Znormalizowane wektory normalne `(nx, ny, nz)` zapisane jako `3 × int16_t` w `Q3.12` (`4096 = 1.0`).

---

## 3. Loader w silniku (`geometry/psm.h`, `geometry/psm.c`)

### Tryby ładowania (`enum psm_load_flags`)
- **`PSM_LOAD_VERTICES_ONLY`:** Wczytuje wyłącznie wierzchołki i indeksy (pomija normalne, oszczędzając `6 bajtów × vertex_count` w RAM — idealne dla obiektów z wypalonym oświetleniem lub płaskim cieniowaniem).
- **`PSM_LOAD_WITH_NORMALS`:** Wczytuje pełne dane wraz z normalnymi wierzchołków pod dynamiczne oświetlenie Lamberta (`gte_calc_lambert`).

### Główne funkcje API
- `psm_load(&mesh, "assets/model.psm", PSM_LOAD_WITH_NORMALS)` — waliduje nagłówek `PSM1`, alokuje pamięć i wczytuje siatkę.
- `psm_set_palette_and_image(&mesh, palette_id, texture_layer)` — przypisuje docelową paletę CLUT oraz warstwę tekstury wszystkim wierzchołkom siatki.
- `psm_get_ram_bytes(&mesh)` — zwraca dokładny rozmiar pamięci RAM zajmowanej przez model na CPU.
- `psm_destroy(&mesh)` — zwalnia bufory wierzchołków, indeksów i normalnych.

---

## 4. Konwerter `tools/obj2psm.py` (Blender -> PSIR)

Skrypt konwertuje standardowe pliki **Wavefront `.obj`** do formatu `.psm`, wykonując następujące kroki:
1. **Triangulacja:** Rozbija wielokąty (quady i n-gony) na trójkąty metodą wachlarza (*triangle fan*).
2. **Korekta układu osi i nawijania:** Dopasowuje współrzędne z przestrzeni Blendera do układu PSIR (`+X` prawo, `+Y` góra, `+Z` w głąb) oraz gwarantuje nawijanie **CCW**.
3. **Konwersja do `Q3.12` i deduplikacja:** Przelicza pozycje `float` na `int16_t` (`round(val * 4096)`), odwzorowuje UV na zakres `0..255` (z odwróceniem osi V) i łączy identyczne wierzchołki w tablicy indeksów.

### Użycie w terminalu:
```bash
python3 tools/obj2psm.py assets/model.obj assets/model.psm --scale 1.0 --normals
```

---

## 5. Bryły wbudowane i materiały prymitywów (`geometry/geometry.h`)

Dla wbudowanych brył statycznych (np. `geom_cube`) zdefiniowano lekką strukturę materiału:
```c
struct geom_material {
	uint16_t palette_id;
	uint16_t texture_layer;
	enum gpu_render_modes render_mode;
};
```
Funkcja `geom_apply_material(&a, &b, &c, &mat)` pozwala w locie przypisywać różne tekstury, palety CLUT i tryby renderowania do poszczególnych ścian bryły (np. `cube_faces[i / 2]` dla 6 ścian sześcianu) bez modyfikowania tablic stałych w pamięci `.rodata`.

