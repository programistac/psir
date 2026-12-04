# 02. Matematyka Stałoprzecinkowa i Potok GTE (`math/math3d.h`, `gte/gte.h`)

## 1. Cel i założenia architektoniczne
Moduł realizuje programową emulację jednostki **GTE (Geometry Transformation Engine)** konsoli **Sony PlayStation 1 (PSX)** w czystym standardzie **ISO C89** — bez użycia arytmetyki zmiennoprzecinkowej (`float` / `double`) w głównym potoku transformacji 3D.

### Główne założenia:
1. **Format stałoprzecinkowy `Q3.12` (`int16_t`):**
   - `1.0` reprezentowane jest jako `FIX_ONE = 4096` (`1 << 12`).
   - Zakres wartości `int16_t`: od `-32768` (`-8.0`) do `+32767` (`+7.9997`).
   - Wszystkie wyniki pośrednie mnożenia wykonywane są w **`int32_t` / `int64_t`** (format `Q24`), a następnie przesuwane bitowo (`>> FIX_SHIFT`) i przycinane makrem `FIX_CLAMP()`.
2. **Deterministyczna trygonometria (`LUT`):**
   - Funkcje `sin` / `cos` oparte są na prekompilowanej tablicy przeglądowej (`LUT`), indeksowanej maską bitową `& LUT_MASK` (ochrona przed przepełnieniem kąta bez instrukcji warunkowych).
3. **Konwencja układu współrzędnych i nawijania:**
   - **Układ lokalny i świata:** `+X` w prawo, `+Y` w górę, `+Z` w głąb sceny (przed kamerą).
   - **Nawijanie ścian (Winding Order):** **CCW** (przeciwnie do ruchu wskazówek zegara) dla ścian zwróconych na zewnątrz.

---

## 2. Moduł Matematyczny (`math/math3d.h`, `math/math3d.c`)

### Operacje macierzowe (`3×3` w układzie tablicy 9-elementowej `int16_t m[9]`)
- `identity(m)` — ustawia macierz jednostkową (`4096` na przekątnej).
- `scale(out, sx, sy, sz)` — buduje macierz skalowania.
- `rotate_x(out, angle)`, `rotate_y(out, angle)`, `rotate_z(out, angle)` — budują macierze obrotu wokół osi na podstawie tablicy LUT.
- `multiply_mxm(out, a, b)` — mnożenie dwóch macierzy `3×3` (bezpieczne dla wywołań w miejscu, np. `multiply_mxm(m, m, r)`).
- `transpose_m(out, m)` — transpozycja macierzy `3×3` (dla macierzy rotacji stanowi jej błyskawiczną **odwrotność**, wykorzystywaną przy macierzy kamery oraz przenoszeniu kierunku światła do przestrzeni lokalnej obiektu).

### Operacje wektorowe (`1×3` w układzie `int16_t v[3]`)
- `translate_v3(out, v, t)` — przesunięcie wektora o wektor translacji `t`.
- `sub_v3(out, a, b)` — odejmowanie wektorów (`out = a - b`).
- `multiply_vxm(out, v, m)` — mnożenie wektora wierszowego przez macierz `3×3`.
- `dot_product(a, b)` — iloczyn skalarny dwóch wektorów w `Q3.12`.
- `isqrt32(n)` — całkowicie całkowitoliczbowy pierwiastek kwadratowy (`uint32_t -> uint16_t`), bez zależności od `<math.h>`.
- `length_v3(v)` oraz `normalize_v3(out, v)` — długość wektora i normalizacja do jednostki `FIX_ONE` (`4096`).
- `lerp_q12(a, b, t_q12)` oraz `lerp_v3(out, a, b, t_q12)` — interpolacja liniowa w `Q3.12`.

---

## 3. Potok Transformacji 3D w GTE (`gte/gte.h`, `gte/gte.c`)

### Struktura transformacji (`struct gte_transform`)
```c
struct gte_transform {
	int16_t m[9];    /* Macierz 3x3 (skala + rotacja) w Q3.12 */
	int16_t v[3];    /* Wektor przesuniecia (translacja) w Q3.12 */
	int is_identity; /* Optymalizacja: 1 pomija mnozenie przez macierz m */
};
```
Dla każdego obiektu w scenie składana jest macierz widoku (`view_transform`) łącząca transformację modelu z odwrotnością transformacji kamery (`cam_inv_rot`).

### Kolejność etapów w `gte_submit_triangle_3d()`
1. **Transformacja do przestrzeni kamery (`gte_transform_to_view`):**
   - Każdy z 3 wierzchołków trójkąta zostaje przeniesiony do przestrzeni kamery (`cam_v`), gdzie oko kamery znajduje się w `(0, 0, 0)`, a kierunek patrzenia to `+Z`.
2. **CPU Back-face Culling (w przestrzeni 3D kamery):**
   - Wyliczane są dwie krawędzie trójkąta `e1 = B - A` oraz `e2 = C - A`, a następnie pełny 64-bitowy iloczyn wektorowy `N = e1 × e2` (bez przesunięcia `>> 12`, aby zachować pełną precyzję nawet dla bardzo małych trójkątów).
   - Sprawdzany jest znak iloczynu skalarnego `facing = dot(N, A)`. Dla ścian nawiniętych **CCW** skierowanych przodem do kamery `facing > 0`. Trójkąty z `facing <= 0` są natychmiast odrzucane przed clippingiem, dzieleniem perspektywicznym i sortowaniem (~50% redukcji geometrii).
3. **3D Near-Plane Clipping (`GTE_NEAR_PLANE`):**
   - Jeśli wszystkie 3 wierzchołki mają `cam_z < GTE_NEAR_PLANE`, trójkąt jest odrzucany.
   - Jeśli trójkąt przecina płaszczyznę `GTE_NEAR_PLANE`, funkcja `gte_clip_triangle_near()` przycina krawędzie (interpolując pozycje 3D, kolory RGB oraz współrzędne UV za pomocą `lerp_q12`), zwracając `3` lub `4` wierzchołki (czyli `1` lub `2` poprawne trójkąty).
4. **Mgła głębi (`gte_apply_fog_vertex`):**
   - Jeśli mgła jest włączona (`g_gte_fog.enabled`), wyliczany jest współczynnik odległości `t_q12` między `start_z` a `end_z` przemnożony przez `density_q12`.
   - Odwrotność nasycenia mgły zapisywana jest w kanale **`vertex_color.a`** (`255` = pełna widoczność, `0` = całkowite zanurzenie we mgle), co pozwala sprzętowo interpolować mgłę po powierzchni trójkąta we wszystkich trybach renderowania (płaskich i teksturowanych).
5. **Projekcja perspektywiczna i `8×` Guard-Band (`gte_project_view`):**
   - Współrzędne `x, y` są dzielone przez `cam_z` z uwzględnieniem proporcji ekranu (`internal_w`, `internal_h`), a następnie przesuwane o `>> 3` (skalowanie `8× Guard-Band`), aby uniknąć przepełnienia 16-bitowych współrzędnych ekranowych dla dużych trójkątów blisko kamery.
6. **Przekazanie do strumienia GPU (`gpu_submit_triangle`):**
   - Gotowe wierzchołki trafiają do bufora `gpu_primitive_stream` w celu posortowania od najdalszego do najbliższego.

---

## 4. Model oświetlenia Lamberta (`gte_calc_lambert`, `gte_apply_vertex_light`)
- **Tryb Per-Object (styl PS1 GTE):** Wektor kierunku światła przenoszony jest raz na obiekt do jego przestrzeni lokalnej (`multiply_vxm(local_light, world_light, inv_rot)`).
- **Wyliczenie jasności:** `dot_product(normal, local_light)` mapowany jest na zakres `[ambient, max_light]` (`0..255`).
- **Modulacja koloru:** W trybach teksturowanych (`GPU_RENDER_TEXTURED_GOURAUD`) wartość `128` (`0.5` w shaderze) odpowiada neutralnej jasności `1.0×` tekstury, a wartości powyżej `128` pozwalają na efekt overbright (`> 1.0×`), wierny sprzętowej modulacji kolorów na PSX.

