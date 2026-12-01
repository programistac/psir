#!/usr/bin/env python3
import sys
import struct

FIX_ONE = 4096

def clamp_int16(val):
    if val < -32768:
        return -32768
    if val > 32767:
        return 32767
    return int(round(val))

def parse_obj(filepath):
    positions = []
    texcoords = []
    normals = []
    faces = []

    with open(filepath, "r", encoding="utf-8") as f:
        for line in f:
            line = line.strip()
            if not line or line.startswith("#"):
                continue
            parts = line.split()
            prefix = parts[0]

            if prefix == "v":
                positions.append((float(parts[1]), float(parts[2]), float(parts[3])))
            elif prefix == "vt":
                texcoords.append((float(parts[1]), float(parts[2])))
            elif prefix == "vn":
                normals.append((float(parts[1]), float(parts[2]), float(parts[3])))
            elif prefix == "f":
                face_verts = []
                for token in parts[1:]:
                    vals = token.split("/")
                    v_idx = int(vals[0]) - 1
                    vt_idx = int(vals[1]) - 1 if len(vals) > 1 and vals[1] else -1
                    vn_idx = int(vals[2]) - 1 if len(vals) > 2 and vals[2] else -1
                    face_verts.append((v_idx, vt_idx, vn_idx))

                # Triangulacja wachlarzowa (gdyby sciana miala 4+ wierzcholki)
                # Odwracamy kolejnosc wierzcholkow (CW -> CCW), zeby sciany byly
                # nawiniete na zewnatrz zgodnie z konwencja PSIR / OpenGL (GL_CCW)
                for i in range(1, len(face_verts) - 1):
                    faces.append((face_verts[0], face_verts[i+1], face_verts[i]))

    return positions, texcoords, normals, faces

def convert_obj_to_psm(obj_path, psm_path, scale=1.0, tex_layer=0xffff, pal_id=0xffff, render_mode=0):
    positions, texcoords, normals, faces = parse_obj(obj_path)

    unique_map = {}
    out_vertices = []
    out_normals = []
    out_indices = []

    for tri in faces:
        for corner in tri:
            if corner not in unique_map:
                v_idx, vt_idx, vn_idx = corner

                px, py, pz = positions[v_idx]
                x = clamp_int16(px * scale * FIX_ONE)
                y = clamp_int16(py * scale * FIX_ONE)
                z = clamp_int16(pz * scale * FIX_ONE)

                if vt_idx >= 0 and vt_idx < len(texcoords):
                    fu, fv = texcoords[vt_idx]
                    u = max(0, min(255, int(round((fu % 1.0 if fu != 1.0 else 1.0) * 255.0))))
                    v = max(0, min(255, int(round((fv % 1.0 if fv != 1.0 else 1.0) * 255.0))))
                else:
                    u, v = 0, 0

                if vn_idx >= 0 and vn_idx < len(normals):
                    nx, ny, nz = normals[vn_idx]
                    inx = clamp_int16(nx * FIX_ONE)
                    iny = clamp_int16(ny * FIX_ONE)
                    inz = clamp_int16(nz * FIX_ONE)
                else:
                    inx, iny, inz = 0, 0, -FIX_ONE

                new_idx = len(out_vertices)
                unique_map[corner] = new_idx

                # Domyslny neutralny kolor 128, 128, 128, 255 (styl PSX)
                out_vertices.append((x, y, z, 128, 128, 128, 255, u, v, tex_layer, pal_id, render_mode))
                out_normals.append((inx, iny, inz))

            out_indices.append(unique_map[corner])

    if len(out_vertices) > 65535:
        raise ValueError("Za duzo wierzcholkow (max 65535 dla uint16_t indeksow)!")

    with open(psm_path, "wb") as out:
        # 1. Naglowek: "PSM1" (4B), version=1 (2B), flags=0 (2B), vertex_count (4B), index_count (4B) = 16B
        header = struct.pack("<4sHHII", b"PSM1", 1, 0, len(out_vertices), len(out_indices))
        out.write(header)

        # 2. Tablica struct gpu_vertex (20B kazdy)
        for v in out_vertices:
            out.write(struct.pack("<hhhBBBBBBHHI", *v))

        # 3. Tablica uint16_t indices
        for idx in out_indices:
            out.write(struct.pack("<H", idx))

        # 4. Tablica int16_t normals [vertex_count * 3]
        for n in out_normals:
            out.write(struct.pack("<hhh", *n))

    print(f"Sukces! Zapisano '{psm_path}': {len(out_vertices)} wierzcholkow, {len(out_indices) // 3} trojkatow.")

if __name__ == "__main__":
    if len(sys.argv) < 3:
        print("Uzycie: python3 obj2psm.py input.obj output.psm [scale] [tex_layer] [pal_id] [render_mode]")
        sys.exit(1)

    in_obj = sys.argv[1]
    out_psm = sys.argv[2]
    sc = float(sys.argv[3]) if len(sys.argv) > 3 else 1.0
    tl = int(sys.argv[4]) if len(sys.argv) > 4 else 0
    pi = int(sys.argv[5]) if len(sys.argv) > 5 else 0
    rm = int(sys.argv[6]) if len(sys.argv) > 6 else 2

    convert_obj_to_psm(in_obj, out_psm, sc, tl, pi, rm)

