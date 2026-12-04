#!/usr/bin/env python3
import sys
from PIL import Image

if len(sys.argv) < 3:
    print("Uzycie: python3 swap_clut.py input.png output_red.png")
    sys.exit(1)

img = Image.open(sys.argv[1])
if img.mode != "P":
    raise ValueError("Plik wejsciowy musi byc indeksowanym PNG (mode P)!")

pal = img.getpalette() # Lista [R0, G0, B0, R1, G1, B1, ...]
new_pal = []

for i in range(0, len(pal), 3):
    r, g, b = pal[i], pal[i + 1], pal[i + 2]
    # Przeliczamy jasnosc i mapujemy na krwista czerwien / rdze (Otherworld Silent Hill)
    lum = int(0.3 * r + 0.59 * g + 0.11 * b)
    new_r = min(255, int(lum * 1.8) + 25)
    new_g = int(lum * 0.22)
    new_b = int(lum * 0.22)
    new_pal.extend([new_r, new_g, new_b])

img.putpalette(new_pal)
img.save(sys.argv[2])
print(f"Zapisano indeksowany PNG z nowa paleta CLUT: {sys.argv[2]}")

