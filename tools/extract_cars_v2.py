"""Extract all 25 external playable Coche* prefabs and the 3 true moving NPC
traffic cars (Dispatch, Lumpi, Passena) from Unity assets into EXNAT001 .bin
packs matching world.bin's exact Coche1 coordinate & part conventions.
"""
from pathlib import Path
import collections, hashlib, os, struct
import numpy as np
import UnityPy
from UnityPy.helpers.MeshHelper import MeshHandler

ROOT = Path(__file__).resolve().parents[1]
ASSETS = ROOT / "assets"
UNITY_DATA = Path("/tmp/unity_assets/assets/bin/Data")
REFLECT = np.diag([1.0, 1.0, -1.0, 1.0])

# Map Coche prefab name -> (output_filename, display_name)
PLAYABLE_MAP = {
    "Coche21": ("baylon.bin", "BAYLON"),
    "Coche17": ("laferroti.bin", "LAFERROTI"),
    "Coche23": ("hurraca.bin", "HURRACA"),
    "Coche27": ("aligera.bin", "ALIGERA"),
    "Coche18": ("nisun.bin", "NISUN GTR"),
    "Coche22": ("buhaira.bin", "BUHAIRA"),
    "Coche20": ("tungsten.bin", "TUNGSTEN"),
    "Coche31": ("meven.bin", "MEVEN"),
    "Coche45": ("proteus.bin", "PROTEUS"),
    "Coche47": ("zacab.bin", "ZACAB"),
    "Coche46": ("skimal.bin", "SKIMAL"),
    "Coche48": ("sorvete.bin", "SORVETE"),
    "Coche28": ("camaron.bin", "CAMARON"),
    "Coche26": ("rubito.bin", "RUBITO"),
    "Coche25": ("piper.bin", "PIPER"),
    "Coche37": ("quattro.bin", "QUATTRO"),
    "Coche38": ("grumerati.bin", "GRUMERATI"),
    "Coche42": ("porfist.bin", "PORFIST"),
    "Coche30": ("limpeza.bin", "LIMPEZA"),
    "Coche35": ("recho.bin", "RECHO"),
    "Coche36": ("treseteta.bin", "TRESETETA"),
    "Coche24": ("traptor.bin", "TRAPTOR"),
    "Coche7":  ("homer.bin", "HOMER SUV"),
    "Coche8":  ("suv2.bin", "X-SUV"),
    "Coche4":  ("buggy.bin", "MONSTER TRUCK"),
}

NPC_MAP = {
    "Dispatch": "dispatch.bin",
    "Lumpi":    "lumpi.bin",
    "Passena":  "passena.bin",
}

def key(o): return (o.assets_file.name, o.path_id)
def ptr(p): return p.deref() if p and p.m_PathID else None
def sbytes(s):
    b = s.encode("utf-8")
    return struct.pack("<I", len(b)) + b

def tr_local_mat(t, include_tr=True):
    s = np.array([t.m_LocalScale.x, t.m_LocalScale.y, t.m_LocalScale.z], dtype=float)
    if not include_tr:
        m = np.eye(4)
        m[:3, :3] = np.diag(s)
        return m
    x, y, z, w = t.m_LocalRotation.x, t.m_LocalRotation.y, t.m_LocalRotation.z, t.m_LocalRotation.w
    r = np.array([
        [1 - 2*(y*y + z*z), 2*(x*y - z*w),     2*(x*z + y*w)],
        [2*(x*y + z*w),     1 - 2*(x*x + z*z), 2*(y*z - x*w)],
        [2*(x*z - y*w),     2*(y*z + x*w),     1 - 2*(x*x + y*y)],
    ], dtype=float)
    m = np.eye(4)
    m[:3, :3] = r @ np.diag(s)
    m[:3, 3] = [t.m_LocalPosition.x, t.m_LocalPosition.y, t.m_LocalPosition.z]
    return m

class Extractor:
    def __init__(self):
        self.env = UnityPy.load(str(UNITY_DATA))
        self.cache = {}
        self.meshes = {}
        self.go_tr = {}
        self.tr_children = collections.defaultdict(list)
        self.go_mr = {}
        self.go_mf = {}
        for o in self.env.objects:
            tn = o.type.name
            if tn == "Transform":
                t = self.read(o)
                go = ptr(t.m_GameObject)
                if go: self.go_tr[key(go)] = o
                f = ptr(t.m_Father)
                if f: self.tr_children[key(f)].append(o)
            elif tn == "MeshRenderer":
                mr = self.read(o)
                go = ptr(mr.m_GameObject)
                if go: self.go_mr[key(go)] = o
            elif tn == "MeshFilter":
                mf = self.read(o)
                go = ptr(mf.m_GameObject)
                if go: self.go_mf[key(go)] = o

    def read(self, o):
        k = key(o)
        if k not in self.cache:
            self.cache[k] = o.read(check_read=False)
        return self.cache[k]

    def load_mesh(self, o):
        k = key(o)
        if k not in self.meshes:
            d = self.read(o)
            h = MeshHandler(d)
            h.process()
            v = np.asarray(h.m_Vertices, dtype=np.float32)[:, :3]
            n = np.asarray(h.m_Normals, dtype=np.float32)[:, :3] if h.m_Normals else np.tile([0.0, 1.0, 0.0], (len(v), 1)).astype(np.float32)
            uv = np.asarray(h.m_UV0, dtype=np.float32)[:, :2] if h.m_UV0 else np.zeros((len(v), 2), dtype=np.float32)
            tris = [np.array(t, dtype=np.uint32).reshape(-1, 3) for t in h.get_triangles()]
            self.meshes[k] = (v, n, uv, tris)
        return self.meshes[k]

    def extract_material(self, mat_o, materials, mat_ids):
        k = key(mat_o)
        if k in mat_ids:
            return mat_ids[k]
        t = mat_o.read_typetree()
        props = t["m_SavedProperties"]
        colors = {n["name"]: v for n, v in props.get("m_Colors", [])}
        floats = {n["name"]: v for n, v in props.get("m_Floats", [])}
        texenv = {n["name"]: v for n, v in props.get("m_TexEnvs", [])}
        c = colors.get("_Color", {"r": 1.0, "g": 1.0, "b": 1.0, "a": 1.0})
        color = [float(c.get(x, 1.0)) for x in ["r", "g", "b", "a"]]
        try:
            shader_name = self.read(mat_o).m_Shader.read().m_Name.lower()
        except Exception:
            shader_name = ""
        if shader_name in ["mobile-diffuse", "mobile/diffuse"] or "daynight" in shader_name:
            color = [1.0, 1.0, 1.0, 1.0]
        cutout = any(x in shader_name for x in ["cutout", "alphatest", "alpha test"])
        glass = any(x in shader_name for x in ["transparent", "glass", "particle-alpha"]) and not cutout
        mname_low = t["m_Name"].lower()
        if "vidrio" in mname_low or "lunas" in mname_low or "glass" in mname_low:
            glass = True
        if not glass:
            color[3] = 1.0
        cutoff = max(0.03, min(0.8, float(floats.get("_Cutoff", 0.5)))) if cutout else (-1.0 if glass else 0.0)
        if max(color[:3]) < 0.08:
            color[:3] = [0.65, 0.68, 0.72]
        info = texenv.get("_MainTex") or texenv.get("_Diffuse")
        texture = ""
        uv = [1.0, 1.0, 0.0, 0.0]
        if info:
            p = info["m_Texture"]
            uv = [info["m_Scale"]["x"], info["m_Scale"]["y"], info["m_Offset"]["x"], info["m_Offset"]["y"]]
            if p["m_PathID"]:
                texreader = self.read(mat_o).m_SavedProperties.m_TexEnvs
                for pair in texreader:
                    if getattr(pair[0], "name", pair[0]) in ["_MainTex", "_Diffuse"] and pair[1].m_Texture.m_PathID:
                        td = pair[1].m_Texture.read()
                        ident = hashlib.sha256((td.object_reader.assets_file.name + str(td.object_reader.path_id)).encode()).hexdigest()[:12]
                        texture = "textures/" + ident + ".png"
                        out_path = ASSETS / texture
                        if not out_path.exists():
                            out_path.parent.mkdir(parents=True, exist_ok=True)
                            im = td.image.convert("RGBA")
                            if max(im.size) > 1024:
                                im.thumbnail((1024, 1024))
                            im.save(out_path)
                        break
        mid = len(materials)
        mat_ids[k] = mid
        materials.append({
            "name": t["m_Name"],
            "texture": texture,
            "color": color,
            "uv": uv,
            "cutoff": cutoff,
        })
        return mid

    def classify_part(self, goname, parent_names, layer, is_npc):
        low = goname.lower()
        if not is_npc and (layer == 17 or any("interior" in p.lower() for p in parent_names) or "steering" in low or "volante" in low):
            return 4
        # Wheel detection
        is_wheel = False
        if "steering" not in low and "brake" not in low and "caliper" not in low:
            if "wheel" in low or "whee_" in low or "rueda" in low:
                is_wheel = True
            elif any(x in low for x in ("left_front", "right_front", "left_rear", "right_rear")):
                is_wheel = True
        if is_wheel:
            if any(x in low for x in ("_fl", "_fr", "_f_", "front", "fl_", "fr_")):
                return 2
            if any(x in low for x in ("_rl", "_rr", "_r_", "rear", "rl_", "rr_")):
                return 3
            return 2  # fallback refined by Z later
        return 1

    def export_prefab(self, root_name, root_tr, out_path, is_npc=False):
        materials = []
        mat_ids = {}
        batches = collections.defaultdict(list)
        seen_mesh_keys = set()

        def walk(tr_o, parent_mat, depth, parent_names):
            t = self.read(tr_o)
            go_o = ptr(t.m_GameObject)
            if not go_o:
                return
            g = self.read(go_o)
            if not g.m_IsActive:
                return
            name = g.m_Name
            low = name.lower()
            # Skip LOD1/LOD2, shadows, colliders, triggers, flares, projectors, hit boxes, lights quads
            if depth > 0 and (low == "com" or any(skip in low for skip in (
                "lod1", "lod2", "lod3", "shadow", "collider", "trigger",
                "flare", "projector", "hitfront", "hitleft", "hitright",
                "positionlights", "brakelight", "quad", "audio", "cameras", "fixedcameras",
                "instantiatecar"
            ))):
                return
            # At depth 0, preserve root scale (e.g. Coche4 scale=0.55) while zeroing root pos/rot!
            local_m = tr_local_mat(t, include_tr=(depth > 0))
            cur_m = parent_mat @ local_m

            mr_o = self.go_mr.get(key(go_o))
            mf_o = self.go_mf.get(key(go_o))
            if mr_o and mf_o:
                mr = self.read(mr_o)
                if mr.m_Enabled:
                    mesh_o = ptr(self.read(mf_o).m_Mesh)
                    if mesh_o:
                        # Deduplicate identical sibling/nested mesh at exact same transform (e.g. Baylon Interior duplicate)
                        sig = (key(mesh_o), tuple(np.round(cur_m.flatten(), 4)))
                        if sig not in seen_mesh_keys:
                            seen_mesh_keys.add(sig)
                            v, n, uv, sub = self.load_mesh(mesh_o)
                            m = REFLECT @ cur_m
                            vv = (np.c_[v, np.ones(len(v))] @ m.T)[:, :3]
                            # Handle negative determinant (mirroring) safely for normals and winding
                            det = np.linalg.det(m[:3, :3])
                            nn = n @ np.linalg.inv(m[:3, :3])
                            nn /= np.maximum(np.linalg.norm(nn, axis=1, keepdims=True), 1e-8)
                            part = self.classify_part(name, parent_names, g.m_Layer, is_npc)
                            # Wheel pivot = transformed mesh bounding center (exact visual spin center!)
                            if part in (2, 3):
                                pivot = (vv.min(axis=0) + vv.max(axis=0)) * 0.5
                            else:
                                pivot = np.zeros(3)
                            for j, mp in enumerate(mr.m_Materials):
                                if j >= len(sub) or not len(sub[j]):
                                    continue
                                mat_o = ptr(mp)
                                if not mat_o:
                                    continue
                                try:
                                    sh = self.read(mat_o).m_Shader.read().m_Name.lower()
                                except Exception:
                                    sh = ""
                                if "flare" in self.read(mat_o).m_Name.lower() or "additive" in sh or "particle-add" in sh:
                                    continue
                                mid = self.extract_material(mat_o, materials, mat_ids)
                                # REFLECT has det=-1, so if cur_m has det>0 -> m has det<0 -> flip winding (0,2,1).
                                # If cur_m has negative scale (mirrored wheel) -> m has det>0 -> keep (0,1,2)!
                                tri = sub[j][:, [0, 2, 1]] if det < 0 else sub[j][:, [0, 1, 2]]
                                used, inv = np.unique(tri, return_inverse=True)
                                verts = np.c_[vv[used], nn[used], uv[used]].astype("<f4")
                                bkey = (part, mid, tuple(np.round(pivot, 4)) if part in (2, 3) else (0.0, 0.0, 0.0))
                                batches[bkey].append((verts, inv.reshape(-1).astype("<u4")))

            for c in self.tr_children.get(key(tr_o), []):
                walk(c, cur_m, depth + 1, parent_names + [name])

        walk(root_tr, np.eye(4), 0, [])

        merged = []
        for (part, mid, pivot), pieces in batches.items():
            vs, is_, off = [], [], 0
            for v, idx in pieces:
                vs.append(v); is_.append(idx + off); off += len(v)
            merged.append({
                "part": part,
                "material": mid,
                "pivot": np.array(pivot, dtype=float),
                "vertices": np.concatenate(vs),
                "indices": np.concatenate(is_),
            })

        # Center X/Z and ground Y=0 using exterior + wheels (part 1,2,3)
        ext = [m["vertices"][:, :3] for m in merged if m["part"] in (1, 2, 3)]
        allv = np.concatenate(ext if ext else [m["vertices"][:, :3] for m in merged])
        center = (allv.min(axis=0) + allv.max(axis=0)) * 0.5
        shift = np.array([center[0], allv[:, 1].min(), center[2]])
        for m in merged:
            m["vertices"][:, :3] -= shift
            if m["part"] in (2, 3):
                m["pivot"] = m["pivot"] - shift
                # Verify front (-Z) vs rear (+Z) consistency
                m["part"] = 2 if m["pivot"][2] < 0.0 else 3
            else:
                m["pivot"] = np.zeros(3)

        # Write EXNAT001 with 1 dummy route (Scene::load requires routes non-empty)
        out_path.parent.mkdir(parents=True, exist_ok=True)
        with out_path.open("wb") as f:
            f.write(b"EXNAT001")
            f.write(struct.pack("<4I4f", len(materials), len(merged), 0, 1, 0.0, 0.0, 0.0, 0.0))
            for mat in materials:
                f.write(sbytes(mat["name"]) + sbytes(mat["texture"]) +
                        struct.pack("<9f", *mat["color"], *mat["uv"], mat["cutoff"]))
            for m in merged:
                v, idx = m["vertices"], m["indices"]
                lo = v[:, :3].min(axis=0); hi = v[:, :3].max(axis=0)
                c = (lo + hi) * 0.5; rad = float(np.linalg.norm(hi - lo) * 0.5)
                f.write(struct.pack("<4I7f", m["part"], m["material"], len(v), len(idx), *c, rad, *m["pivot"]))
                f.write(v.astype("<f4").tobytes())
                f.write(idx.astype("<u4").tobytes())
            # 1 minimal route (2 points)
            f.write(struct.pack("<I6f", 2, 0.0, 0.0, 0.0, 0.0, 0.0, -1.0))

        # Stats
        ext_all = np.concatenate([m["vertices"][:, :3] for m in merged if m["part"] in (1, 2, 3)])
        w = ext_all[:, 0].max() - ext_all[:, 0].min()
        h = ext_all[:, 1].max() - ext_all[:, 1].min()
        l = ext_all[:, 2].max() - ext_all[:, 2].min()
        wf = sum(1 for m in merged if m["part"] == 2)
        wr = sum(1 for m in merged if m["part"] == 3)
        p1 = sum(1 for m in merged if m["part"] == 1)
        p4 = sum(1 for m in merged if m["part"] == 4)
        print(f"  {root_name:10s} -> {out_path.name:16s}  W={w:.2f} H={h:.2f} L={l:.2f}  "
              f"p1={p1:2d} frontW={wf} rearW={wr} p4={p4:2d} mats={len(materials):2d}")

    def run(self):
        # Delete old wrong NPC files
        npc_dir = ASSETS / "npc"
        if npc_dir.exists():
            for p in npc_dir.glob("*.bin"):
                p.unlink()

        roots = {}
        for o in self.env.objects:
            if o.type.name == "GameObject":
                g = self.read(o)
                if g.m_Name in PLAYABLE_MAP or g.m_Name in NPC_MAP:
                    tr = self.go_tr.get(key(o))
                    if tr and not ptr(self.read(tr).m_Father):
                        roots[g.m_Name] = tr

        print("=== PLAYABLE CARS (25 external) ===")
        for cname, (fname, _) in PLAYABLE_MAP.items():
            assert cname in roots, f"Missing playable prefab {cname}"
            self.export_prefab(cname, roots[cname], ASSETS / "cars" / fname, is_npc=False)

        print("=== TRUE MOVING NPC TRAFFIC CARS (3) ===")
        for nname, fname in NPC_MAP.items():
            assert nname in roots, f"Missing NPC prefab {nname}"
            self.export_prefab(nname, roots[nname], ASSETS / "npc" / fname, is_npc=True)

if __name__ == "__main__":
    Extractor().run()
