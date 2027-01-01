"""
Builds Marina Studio's CC0 sculpted anatomical 3D mannequin binary asset (.m3d)
from MakeHuman hm08 CC0 1.0 Public Domain basemesh, skeleton, weights, and morph targets.
"""
import json
import math
import pathlib
import struct

ROOT = pathlib.Path(r"C:\Proyectos\MarinaStudio\tools\mh_cc0")
OUT_PATH = pathlib.Path(r"C:\Proyectos\MarinaStudio\tools\mannequin_cc0.m3d")

# 50-bone topological skeleton (parent < idx always)
BONES = [
    ("root", -1, "root"),
    ("spine_low", 0, "spine05"),
    ("spine_mid", 1, "spine03"),
    ("chest", 2, "spine01"),
    ("neck", 3, "neck01"),
    ("head", 4, "head"),
    ("clavicle.L", 3, "clavicle.L"),
    ("upperarm.L", 6, "upperarm01.L"),
    ("lowerarm.L", 7, "lowerarm01.L"),
    ("hand.L", 8, "wrist.L"),
    # Left fingers (10..24)
    ("finger1-1.L", 9, "finger1-1.L"),
    ("finger1-2.L", 10, "finger1-2.L"),
    ("finger1-3.L", 11, "finger1-3.L"),
    ("finger2-1.L", 9, "finger2-1.L"),
    ("finger2-2.L", 13, "finger2-2.L"),
    ("finger2-3.L", 14, "finger2-3.L"),
    ("finger3-1.L", 9, "finger3-1.L"),
    ("finger3-2.L", 16, "finger3-2.L"),
    ("finger3-3.L", 17, "finger3-3.L"),
    ("finger4-1.L", 9, "finger4-1.L"),
    ("finger4-2.L", 19, "finger4-2.L"),
    ("finger4-3.L", 20, "finger4-3.L"),
    ("finger5-1.L", 9, "finger5-1.L"),
    ("finger5-2.L", 22, "finger5-2.L"),
    ("finger5-3.L", 23, "finger5-3.L"),
    # Right arm (25..28)
    ("clavicle.R", 3, "clavicle.R"),
    ("upperarm.R", 25, "upperarm01.R"),
    ("lowerarm.R", 26, "lowerarm01.R"),
    ("hand.R", 27, "wrist.R"),
    # Right fingers (29..43)
    ("finger1-1.R", 28, "finger1-1.R"),
    ("finger1-2.R", 29, "finger1-2.R"),
    ("finger1-3.R", 30, "finger1-3.R"),
    ("finger2-1.R", 28, "finger2-1.R"),
    ("finger2-2.R", 32, "finger2-2.R"),
    ("finger2-3.R", 33, "finger2-3.R"),
    ("finger3-1.R", 28, "finger3-1.R"),
    ("finger3-2.R", 35, "finger3-2.R"),
    ("finger3-3.R", 36, "finger3-3.R"),
    ("finger4-1.R", 28, "finger4-1.R"),
    ("finger4-2.R", 38, "finger4-2.R"),
    ("finger4-3.R", 39, "finger4-3.R"),
    ("finger5-1.R", 28, "finger5-1.R"),
    ("finger5-2.R", 41, "finger5-2.R"),
    ("finger5-3.R", 42, "finger5-3.R"),
    # Legs (44..49)
    ("thigh.L", 0, "upperleg01.L"),
    ("shin.L", 44, "lowerleg01.L"),
    ("foot.L", 45, "foot.L"),
    ("thigh.R", 0, "upperleg01.R"),
    ("shin.R", 47, "lowerleg01.R"),
    ("foot.R", 48, "foot.R"),
]

BONE_IDX = {name: i for i, (name, _, _) in enumerate(BONES)}


def map_mh_bone(mh_name: str) -> int:
    if mh_name in BONE_IDX:
        return BONE_IDX[mh_name]
    if mh_name in ("pelvis.L", "pelvis.R", "root"):
        return BONE_IDX["root"]
    if mh_name in ("spine05", "spine04"):
        return BONE_IDX["spine_low"]
    if mh_name in ("spine03", "spine02"):
        return BONE_IDX["spine_mid"]
    if mh_name in ("spine01", "breast.L", "breast.R"):
        return BONE_IDX["chest"]
    if mh_name.startswith("neck"):
        return BONE_IDX["neck"]
    if mh_name in ("clavicle.L", "shoulder01.L"):
        return BONE_IDX["clavicle.L"]
    if mh_name in ("clavicle.R", "shoulder01.R"):
        return BONE_IDX["clavicle.R"]
    if mh_name.startswith("upperarm") and mh_name.endswith(".L"):
        return BONE_IDX["upperarm.L"]
    if mh_name.startswith("upperarm") and mh_name.endswith(".R"):
        return BONE_IDX["upperarm.R"]
    if mh_name.startswith("lowerarm") and mh_name.endswith(".L"):
        return BONE_IDX["lowerarm.L"]
    if mh_name.startswith("lowerarm") and mh_name.endswith(".R"):
        return BONE_IDX["lowerarm.R"]
    if (mh_name.startswith("wrist") or mh_name.startswith("metacarpal")) and mh_name.endswith(".L"):
        return BONE_IDX["hand.L"]
    if (mh_name.startswith("wrist") or mh_name.startswith("metacarpal")) and mh_name.endswith(".R"):
        return BONE_IDX["hand.R"]
    if mh_name.startswith("upperleg") and mh_name.endswith(".L"):
        return BONE_IDX["thigh.L"]
    if mh_name.startswith("upperleg") and mh_name.endswith(".R"):
        return BONE_IDX["thigh.R"]
    if mh_name.startswith("lowerleg") and mh_name.endswith(".L"):
        return BONE_IDX["shin.L"]
    if mh_name.startswith("lowerleg") and mh_name.endswith(".R"):
        return BONE_IDX["shin.R"]
    if (mh_name.startswith("foot") or mh_name.startswith("toe")) and mh_name.endswith(".L"):
        return BONE_IDX["foot.L"]
    if (mh_name.startswith("foot") or mh_name.startswith("toe")) and mh_name.endswith(".R"):
        return BONE_IDX["foot.R"]
    # All facial / eye / jaw / ear / tongue bones belong to head
    return BONE_IDX["head"]


def load_obj(path: pathlib.Path):
    verts = []
    faces = []
    keep_groups = {"body", "helper-l-eye", "helper-r-eye"}
    cur_group = ""
    for line in path.read_text().splitlines():
        if line.startswith("v "):
            p = line.split()
            verts.append((float(p[1]), float(p[2]), float(p[3])))
        elif line.startswith("g "):
            cur_group = line[2:].strip()
        elif line.startswith("f ") and cur_group in keep_groups:
            idxs = [int(tok.split("/")[0]) - 1 for tok in line.split()[1:]]
            if len(idxs) == 3:
                faces.append((idxs[0], idxs[1], idxs[2]))
            elif len(idxs) == 4:
                faces.append((idxs[0], idxs[1], idxs[2]))
                faces.append((idxs[0], idxs[2], idxs[3]))
    return verts, faces


def load_target(path: pathlib.Path, n_verts: int):
    deltas = [(0.0, 0.0, 0.0)] * n_verts
    for line in path.read_text().splitlines():
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        p = line.split()
        if len(p) >= 4:
            vi = int(p[0])
            if 0 <= vi < n_verts:
                deltas[vi] = (float(p[1]), float(p[2]), float(p[3]))
    return deltas


def avg_verts(verts, vlist):
    sx = sy = sz = 0.0
    for vi in vlist:
        vx, vy, vz = verts[vi]
        sx += vx
        sy += vy
        sz += vz
    n = max(1, len(vlist))
    return (sx / n, sy / n, sz / n)


def main():
    all_verts, raw_tris = load_obj(ROOT / "base.obj")
    n_all = len(all_verts)
    print(f"Loaded base.obj: {n_all} total verts, {len(raw_tris)} body+eye triangles")

    # Compact only vertices used by body+eyes
    used = sorted({vi for tri in raw_tris for vi in tri})
    old_to_new = {old: new for new, old in enumerate(used)}
    n_v = len(used)
    tris = [(old_to_new[a], old_to_new[b], old_to_new[c]) for a, b, c in raw_tris]

    # Compute normalization: scale height to ~1.72 units, feet at y=0, centered X/Z
    ys = [all_verts[i][1] for i in used]
    min_y, max_y = min(ys), max(ys)
    scale = 1.72 / (max_y - min_y)
    print(f"Body Y range: {min_y:.3f} .. {max_y:.3f}, scale={scale:.5f}")

    def norm_pt(p):
        return (p[0] * scale, (p[1] - min_y) * scale, p[2] * scale)

    def norm_delta(d):
        return (d[0] * scale, d[1] * scale, d[2] * scale)

    base_pos = [norm_pt(all_verts[i]) for i in used]

    # Load skeleton & weights
    skel = json.loads((ROOT / "default.mhskel").read_text())
    mh_bones = skel["bones"]
    mh_joints = skel["joints"]
    w_data = json.loads((ROOT / "default_weights.mhw").read_text())["weights"]

    # Map vertex weights to our 50 bones
    vert_weights = [{} for _ in range(n_v)]
    for mh_bname, pairs in w_data.items():
        bi = map_mh_bone(mh_bname)
        for old_vi, weight in pairs:
            if old_vi in old_to_new and weight > 1e-4:
                nvi = old_to_new[old_vi]
                vert_weights[nvi][bi] = vert_weights[nvi].get(bi, 0.0) + float(weight)

    # For eye vertices (which might have no weight or eye.L/R weight), ensure head weight
    skin_indices = []
    skin_weights = []
    missing_w = 0
    for i in range(n_v):
        items = sorted(vert_weights[i].items(), key=lambda x: -x[1])[:4]
        if not items:
            missing_w += 1
            items = [(BONE_IDX["head"], 1.0)]
        total = sum(w for _, w in items)
        idx4 = [0, 0, 0, 0]
        w4 = [0, 0, 0, 0]
        rem = 255
        for k, (bi, w) in enumerate(items):
            idx4[k] = bi
            if k == len(items) - 1:
                w4[k] = max(0, rem)
            else:
                q = int(round((w / total) * 255.0))
                q = min(q, rem)
                w4[k] = q
                rem -= q
        skin_indices.append(tuple(idx4))
        skin_weights.append(tuple(w4))
    print(f"Skinning mapped: {n_v} verts ({missing_w} fallback to head)")

    # Compute rest bone head & tail positions
    def compute_bone_positions(vert_array):
        heads = []
        tails = []
        for _, _, mh_ref in BONES:
            bd = mh_bones[mh_ref]
            h_vlist = mh_joints[bd["head"]]
            t_vlist = mh_joints[bd["tail"]]
            heads.append(norm_pt(avg_verts(vert_array, h_vlist)))
            tails.append(norm_pt(avg_verts(vert_array, t_vlist)))
        return heads, tails

    rest_heads, rest_tails = compute_bone_positions(all_verts)

    # Load morph targets: 0=Male, 1=Female, 2=Anime, 3=Muscle, 4=Heavy, 5=Slim
    t_male = load_target(ROOT / "caucasian-male-young.target", n_all)
    t_female = load_target(ROOT / "caucasian-female-young.target", n_all)
    t_anime_raw = load_target(ROOT / "asian-female-young.target", n_all)
    t_muscle = load_target(ROOT / "muscle.target", n_all)
    t_heavy = load_target(ROOT / "heavy.target", n_all)
    t_slim = load_target(ROOT / "slim.target", n_all)

    # Build Anime morph: asian-female + slightly larger head & slimmer torso
    head_y_thresh = rest_heads[BONE_IDX["neck"]][1]
    head_center = rest_heads[BONE_IDX["head"]]
    t_anime = []
    for old_i in range(n_all):
        dx, dy, dz = t_anime_raw[old_i]
        # Blend slight stylized anime head scale (+7%) above neck
        pt = norm_pt((all_verts[old_i][0] + dx, all_verts[old_i][1] + dy, all_verts[old_i][2] + dz))
        if pt[1] > head_y_thresh:
            t_factor = min(1.0, (pt[1] - head_y_thresh) / 0.08)
            sx = (pt[0] - head_center[0]) * 0.07 * t_factor / scale
            sy = (pt[1] - head_center[1]) * 0.07 * t_factor / scale
            sz = (pt[2] - head_center[2]) * 0.06 * t_factor / scale
            dx += sx
            dy += sy
            dz += sz
        t_anime.append((dx, dy, dz))

    morph_list = [t_male, t_female, t_anime, t_muscle, t_heavy, t_slim]
    morph_deltas_compact = []
    morph_bone_head_deltas = []
    for m_all in morph_list:
        m_verts = [norm_delta(m_all[i]) for i in used]
        morph_deltas_compact.append(m_verts)
        morphed_all = [
            (all_verts[i][0] + m_all[i][0], all_verts[i][1] + m_all[i][1], all_verts[i][2] + m_all[i][2])
            for i in range(n_all)
        ]
        mh, _ = compute_bone_positions(morphed_all)
        bh_delta = [
            (mh[b][0] - rest_heads[b][0], mh[b][1] - rest_heads[b][1], mh[b][2] - rest_heads[b][2])
            for b in range(len(BONES))
        ]
        morph_bone_head_deltas.append(bh_delta)

    # Write compact binary .m3d v1 format:
    # Header: magic "M3D1" (4B), uint32 nVerts, uint32 nTris, uint32 nBones, uint32 nMorphs
    # Bones: nBones * (int32 parent, float hx, hy, hz, float tx, ty, tz)
    # Morph bone head deltas: nMorphs * nBones * (float dx, dy, dz)
    # Base verts: nVerts * (float x, y, z)
    # Skin: nVerts * (uint8 b0,b1,b2,b3, uint8 w0,w1,w2,w3)
    # Morphs (quantized int16, scale = 1/10000.0): nMorphs * nVerts * (int16 dx, dy, dz)
    # Tris: nTris * (uint16 a, b, c)
    buf = bytearray()
    buf += b"M3D1"
    buf += struct.pack("<IIII", n_v, len(tris), len(BONES), len(morph_list))

    for bi, (_, parent, _) in enumerate(BONES):
        hx, hy, hz = rest_heads[bi]
        tx, ty, tz = rest_tails[bi]
        buf += struct.pack("<iffffff", parent, hx, hy, hz, tx, ty, tz)

    for m_bh in morph_bone_head_deltas:
        for dx, dy, dz in m_bh:
            buf += struct.pack("<fff", dx, dy, dz)

    for x, y, z in base_pos:
        buf += struct.pack("<fff", x, y, z)

    for bi4, bw4 in zip(skin_indices, skin_weights):
        buf += struct.pack("<BBBBBBBB", *bi4, *bw4)

    qscale = 10000.0
    for m_verts in morph_deltas_compact:
        for dx, dy, dz in m_verts:
            qx = max(-32767, min(32767, int(round(dx * qscale))))
            qy = max(-32767, min(32767, int(round(dy * qscale))))
            qz = max(-32767, min(32767, int(round(dz * qscale))))
            buf += struct.pack("<hhh", qx, qy, qz)

    for a, b, c in tris:
        buf += struct.pack("<HHH", a, b, c)

    OUT_PATH.write_bytes(buf)
    print(f"Wrote {OUT_PATH} ({len(buf) / 1024:.1f} KB): {n_v} verts, {len(tris)} tris, {len(BONES)} bones, {len(morph_list)} morphs")


if __name__ == "__main__":
    main()
