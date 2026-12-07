"""
Extracts everything the Unreal port needs from the old Unity project.
Run with the venv python (needs UnityPy, numpy, pillow, miniaudio):
    .venv/Scripts/python extract.py
Output goes to Tools/UnityPort/out. All transforms in scene_*.json are already
converted to Unreal space (cm, X=fwd(Unity z), Y=right(Unity x), Z=up(Unity y)).
"""
import os, re, json, struct, shutil
import numpy as np
from PIL import Image
import unity_yaml as u
from scene_dump import Scene, qmul, qrot

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "out")
os.makedirs(OUT, exist_ok=True)
G = u.build_guid_map()

# ---------------------------------------------------------------- conversions
def ue_pos(p):   return [p[2] * 100.0, p[0] * 100.0, p[1] * 100.0]
def ue_quat(q):  return [q[2], q[0], q[1], q[3]]          # x,y,z,w
def ue_scale(s): return [s[2], s[0], s[1]]
def ue_xform(p, r, s): return {"pos": ue_pos(p), "quat": ue_quat(r), "scale": ue_scale(s)}

def obj_v(p_ue):
    # Unreal's OBJ importer maps (x,y,z)_obj -> (x,-y,z)_ue (calibrated)
    return (p_ue[0], -p_ue[1], p_ue[2])

# ---------------------------------------------------------------- scene
def vec(s, key):
    m = re.search(key + r": \{x: ([-\d.eE]+), y: ([-\d.eE]+), z: ([-\d.eE]+)(?:, w: ([-\d.eE]+))?\}", s)
    return [float(x) for x in m.groups() if x is not None] if m else None

def prefab_root(prefab_path):
    docs = u.parse_docs(os.path.join(u.ASSETS, prefab_path))
    for fid, (cid, t, txt, s) in docs.items():
        if t == "Transform" and re.search(r"m_Father: \{fileID: 0\}", txt):
            return fid, vec(txt, "m_LocalPosition"), vec(txt, "m_LocalRotation"), vec(txt, "m_LocalScale")
    raise RuntimeError(prefab_path)

def extract_scene(scene_file, out_name):
    sc = Scene(os.path.join(u.ASSETS, "Scenes", scene_file))
    res = {"trees": [], "walls": [], "car": None, "objects": [], "lights": []}
    root_cache = {}
    for fid, (cid, t, txt, s) in sc.docs.items():
        if t != "PrefabInstance":
            continue
        src = re.search(r"m_SourcePrefab: \{fileID: -?\d+, guid: (\w+)", txt).group(1)
        path = G.get(src)
        if not path:
            continue
        if path not in root_cache:
            root_cache[path] = prefab_root(path)
        rfid, p, r, sc_ = root_cache[path]
        p, r, sc_ = list(p), list(r), list(sc_)
        for m in re.finditer(r"- target: \{fileID: (-?\d+), guid: \w+,\s*type: 3\}\s+propertyPath: (.*)\s+value: (.*)", txt):
            tgt, prop, val = m.group(1), m.group(2).strip(), m.group(3).strip()
            if tgt != rfid:
                continue
            for key, arr, comps in (("m_LocalPosition", p, "xyz"), ("m_LocalRotation", r, "xyzw"), ("m_LocalScale", sc_, "xyz")):
                if prop.startswith(key + "."):
                    arr[comps.index(prop[-1])] = float(val)
        parent = re.search(r"m_TransformParent: \{fileID: (-?\d+)", txt).group(1)
        if parent != "0" and parent in sc.tr and sc.tr[parent]["pos"] is not None:
            fp, fr, fs = sc.world(parent)
            p = [a + b for a, b in zip(fp, qrot(fr, [p[0] * fs[0], p[1] * fs[1], p[2] * fs[2]]))]
            r = qmul(fr, r); sc_ = [sc_[0] * fs[0], sc_[1] * fs[1], sc_[2] * fs[2]]
        x = ue_xform(p, r, sc_)
        name = os.path.splitext(os.path.basename(path))[0]
        if name.startswith("Tree_"):
            x["proto"] = name; res["trees"].append(x)
        elif name == "Wall":
            res["walls"].append(x)
        elif name == "RallyCar":
            res["car"] = x
        else:
            print("unhandled prefab", path)

    for tfid, t in sc.tr.items():
        if t["rect"] or t["go"] not in sc.go or t["pos"] is None:
            continue
        go = sc.go[t["go"]]
        p, r, s = sc.world(tfid)
        o = {"name": go["name"], "path": sc.path(tfid), "active": sc.active_in_hierarchy(tfid)}
        o.update(ue_xform(p, r, s))
        for c in go["comps"]:
            d = sc.docs.get(c)
            if not d:
                continue
            typ, body = d[1], d[2]
            if typ == "MeshFilter":
                m = re.search(r"m_Mesh: \{fileID: (-?\d+)", body)
                o["mesh"] = {"10202": "Cube", "10206": "Cylinder", "10207": "Sphere", "10209": "Plane", "10210": "Quad"}.get(m.group(1), m.group(1))
            elif typ == "MeshRenderer":
                o["render"] = re.search(r"m_Enabled: (\d)", body).group(1) == "1"
                mats = [G.get(x, x) for x in re.findall(r"guid: (\w+)", body.split("m_Materials:")[1].split("m_StaticBatchInfo")[0])]
                o["materials"] = mats
            elif typ == "BoxCollider":
                o["box"] = {"trigger": re.search(r"m_IsTrigger: (\d)", body).group(1) == "1", "size": vec(body, "m_Size"), "center": vec(body, "m_Center")}
            elif typ == "MeshCollider":
                o["meshcollider"] = True
            elif typ == "Light":
                o["light"] = {"type": int(re.search(r"m_Type: (\d)", body).group(1)), "intensity": float(re.search(r"m_Intensity: ([\d.]+)", body).group(1))}
            elif typ == "MonoBehaviour":
                m = re.search(r"m_Script: \{fileID: -?\d+, guid: (\w+)", body)
                if m and m.group(1) in G:
                    o.setdefault("scripts", []).append(os.path.basename(G[m.group(1)]))
        if "mesh" in o or "light" in o or "scripts" in o or go["name"] in ("Start",):
            res["objects"].append(o)

    rs = [d for d in sc.docs.values() if d[1] == "RenderSettings"]
    with open(os.path.join(OUT, out_name), "w") as f:
        json.dump(res, f, indent=1)
    print(out_name, "trees", len(res["trees"]), "walls", len(res["walls"]), "objects", len(res["objects"]))

# ---------------------------------------------------------------- terrain
def extract_terrain():
    import UnityPy
    env = UnityPy.load(os.path.join(u.ASSETS, "New Terrain.asset"))
    tt = None
    for obj in env.objects:
        if obj.type.name == "TerrainData":
            tt = obj.read_typetree()
        if obj.type.name == "Texture2D":
            obj.read().image.save(os.path.join(OUT, "T_TerrainSplat.png"))
    hm = tt["m_Heightmap"]
    res = hm["m_Resolution"]
    sx, sy, sz = hm["m_Scale"]["x"], hm["m_Scale"]["y"], hm["m_Scale"]["z"]
    h = np.array(hm["m_Heights"], dtype=np.float64).reshape(res, res) / 32766.0 * sy   # [z][x], metres
    size_x, size_z = (res - 1) * sx, (res - 1) * sz
    # write OBJ (positions in UE space via obj_v), uv = splat uv
    lines = ["# terrain %dx%d" % (res, res)]
    for j in range(res):          # z
        for i in range(res):      # x
            ue = ue_pos([i * sx, h[j, i], j * sz])
            v = obj_v(ue)
            lines.append("v %.3f %.3f %.3f" % v)
    for j in range(res):
        for i in range(res):
            lines.append("vt %.6f %.6f" % (i / (res - 1), j / (res - 1)))
    dhdz, dhdx = np.gradient(h, sz, sx)
    for j in range(res):
        for i in range(res):
            n = np.array([-dhdx[j, i], 1.0, -dhdz[j, i]]); n /= np.linalg.norm(n)
            lines.append("vn %.5f %.5f %.5f" % obj_v([n[2], n[0], n[1]]))
    idx = lambda i, j: j * res + i + 1
    for j in range(res - 1):
        for i in range(res - 1):
            a, b, c, d = idx(i, j), idx(i + 1, j), idx(i, j + 1), idx(i + 1, j + 1)
            lines.append("f %d/%d/%d %d/%d/%d %d/%d/%d" % (a, a, a, b, b, b, c, c, c))
            lines.append("f %d/%d/%d %d/%d/%d %d/%d/%d" % (b, b, b, d, d, d, c, c, c))
    with open(os.path.join(OUT, "SM_Terrain.obj"), "w") as f:
        f.write("\n".join(lines))
    # terrain layers
    f0 = list(env.files.values())[0]
    gs = lambda b: "".join("%x%x" % (x & 0xF, x >> 4) for x in b)
    layers = []
    for ref in tt["m_SplatDatabase"]["m_TerrainLayers"]:
        lp = G[gs(f0.externals[ref["m_FileID"] - 1].guid)]
        txt = open(os.path.join(u.ASSETS, lp), encoding="utf-8").read()
        dif = re.search(r"m_DiffuseTexture: \{fileID: \d+, guid: (\w+)", txt).group(1)
        nrm = re.search(r"m_NormalMapTexture: \{fileID: \d+, guid: (\w+)", txt)
        ts = vec(txt.replace("m_TileSize: {x: ", "m_TileSize: {x: ").replace("}", ", z: 0}", 1), "m_TileSize") if False else None
        m = re.search(r"m_TileSize: \{x: ([\d.]+), y: ([\d.]+)\}", txt)
        layers.append({"diffuse": G.get(dif), "normal": G.get(nrm.group(1)) if nrm else None,
                       "tile": [float(m.group(1)), float(m.group(2))]})
    info = {"size_m": [size_x, size_z], "height_m": sy, "layers": layers}
    json.dump(info, open(os.path.join(OUT, "terrain.json"), "w"), indent=1)
    print("terrain", res, size_x, layers)

# ---------------------------------------------------------------- tree meshes from YAML prefab
def yaml_mesh_to_obj(prefab_path, out_obj, mat_names):
    txt = open(os.path.join(u.ASSETS, prefab_path), encoding="utf-8").read()
    mesh_doc = txt.split("--- !u!43 ")[1].split("\n--- ")[0]
    subs = [(int(a), int(b), int(c), int(d)) for a, b, c, d in re.findall(
        r"firstByte: (\d+)\s+indexCount: (\d+)\s+topology: \d+\s+baseVertex: (\d+)\s+firstVertex: (\d+)", mesh_doc)]
    ib = bytes.fromhex(re.search(r"m_IndexBuffer: ([0-9a-f]+)", mesh_doc).group(1))
    ifmt = int(re.search(r"m_IndexFormat: (\d)", mesh_doc).group(1))
    vc = int(re.search(r"m_VertexCount: (\d+)", mesh_doc).group(1))
    ch = [(int(a), int(b), int(c), int(d)) for a, b, c, d in re.findall(
        r"- stream: (\d+)\s+offset: (\d+)\s+format: (\d+)\s+dimension: (\d+)", mesh_doc)]
    vd = bytes.fromhex(re.search(r"_typelessdata: ([0-9a-f]+)", mesh_doc).group(1))
    stride = len(vd) // vc
    assert all(c[2] == 0 for c in ch if c[3]), "only float channels supported"
    def chan(i):
        st, off, fm, dim = ch[i]
        return [struct.unpack_from("<%df" % dim, vd, v * stride + off) for v in range(vc)]
    pos, nrm, uv = chan(0), chan(1), chan(4)
    lines = []
    for p in pos:
        lines.append("v %.5f %.5f %.5f" % obj_v(ue_pos(p)))
    for t in uv:
        lines.append("vt %.6f %.6f" % (t[0], t[1]))
    for n in nrm:
        nn = obj_v([n[2], n[0], n[1]])
        lines.append("vn %.5f %.5f %.5f" % nn)
    fmt, isz = ("<H", 2) if ifmt == 0 else ("<I", 4)
    for si, (first, count, base, fv) in enumerate(subs):
        lines.append("g %s\nusemtl %s" % (mat_names[si], mat_names[si]))
        for k in range(0, count, 3):
            a, b, c = [struct.unpack_from(fmt, ib, first + (k + q) * isz)[0] + base + 1 for q in range(3)]
            lines.append("f %d/%d/%d %d/%d/%d %d/%d/%d" % (a, a, a, c, c, c, b, b, b))
    open(out_obj, "w").write("\n".join(lines))
    print("tree mesh", out_obj, vc, "verts", [s[1] // 3 for s in subs], "tris")

def tree_proto_info():
    """Tree_2 / Tree_4 wrapper prefabs: trunk collider (Cylinder) local transform relative to the root."""
    info = {}
    for name in ("Tree_2", "Tree_4"):
        docs = u.parse_docs(os.path.join(u.ASSETS, "Trees", name + ".prefab"))
        for fid, (cid, t, txt, s) in docs.items():
            if t == "Transform" and not re.search(r"m_Father: \{fileID: 0\}", txt):
                info[name] = ue_xform(vec(txt, "m_LocalPosition"), vec(txt, "m_LocalRotation"), vec(txt, "m_LocalScale"))
    json.dump(info, open(os.path.join(OUT, "trees.json"), "w"), indent=1)

# ---------------------------------------------------------------- materials
def extract_materials():
    mats = {}
    wanted = [p for p in G.values() if p.endswith(".mat") and (
        p.startswith(r"RCK 2.3\Models\Vahicles\RallyCar\Materials") or os.path.basename(p) in
        ("Wall.mat", "OrangeLight.mat", "Stylize Water.mat"))]
    for p in wanted:
        t = open(os.path.join(u.ASSETS, p), encoding="utf-8").read()
        texs = dict(re.findall(r"(_\w+):\s+m_Texture: \{fileID: \d+, guid: (\w+)", t))
        cols = {k: [float(x) for x in re.findall(r"[rgba]: ([-\d.eE]+)", v)] for k, v in re.findall(r"- (_\w*Color): (\{.*?\})", t)}
        flt = {k: float(v) for k, v in re.findall(r"- (_\w+): ([-\d.eE]+)$", t, re.M)}
        tex = texs.get("_BaseMap") or texs.get("_MainTex")
        mats[os.path.splitext(os.path.basename(p))[0]] = {
            "tex": G.get(tex) if tex else None,
            "color": cols.get("_BaseColor") or cols.get("_Color") or [1, 1, 1, 1],
            "emission": cols.get("_EmissionColor", [0, 0, 0, 0]),
            "metallic": flt.get("_Metallic", 0.0), "smoothness": flt.get("_Smoothness", flt.get("_Glossiness", 0.5)),
            "transparent": flt.get("_Surface", 0) == 1 or flt.get("_Mode", 0) >= 2,
        }
    json.dump(mats, open(os.path.join(OUT, "materials.json"), "w"), indent=1)
    print("materials", {k: (v["tex"], v["color"], v["transparent"]) for k, v in mats.items()})

# ---------------------------------------------------------------- audio
def convert_audio():
    import miniaudio, wave
    d = os.path.join(OUT, "Audio"); os.makedirs(d, exist_ok=True)
    jobs = {
        "Music_Menu": r"Audio\Starset - MONSTER (Official Audio)-[AudioTrimmer.com].mp3",
        "Music_Game": r"Audio\01 - Stories from the Grave.ogg",
        "GetReady": r"Audio\FX\GetReady.wav", "GoAudio": r"Audio\FX\GoAudio.wav",
        "Engine_Idle": r"RCK 2.3\Sounds\NewSounds\Car\Idle.wav", "Engine_Low": r"RCK 2.3\Sounds\NewSounds\Car\Low.wav",
        "Engine_High": r"RCK 2.3\Sounds\NewSounds\Car\High.wav", "Nitro": r"RCK 2.3\Sounds\Nitro.wav",
        "SwitchGear": r"RCK 2.3\Sounds\SwitchGear2.WAV", "Crash": r"RCK 2.3\Sounds\HardCrash.mp3",
        "Brake": r"RCK 2.3\Sounds\Brake2.wav", "BrakeGrass": r"RCK 2.3\Sounds\Brake4(Grass).wav",
    }
    for name, rel in jobs.items():
        src = os.path.join(u.ASSETS, rel)
        dst = os.path.join(d, name + ".wav")
        # always re-encode to plain 16-bit PCM so Unreal's importer accepts it
        dec = miniaudio.decode_file(src, output_format=miniaudio.SampleFormat.SIGNED16)
        with wave.open(dst, "wb") as w:
            w.setnchannels(dec.nchannels); w.setsampwidth(2); w.setframerate(dec.sample_rate)
            w.writeframes(dec.samples.tobytes())
        print("audio", name, dec.nchannels, dec.sample_rate, round(dec.duration, 1), "s")

if __name__ == "__main__":
    extract_scene("Track_Easter.unity", "scene_easter.json")
    tree_proto_info()
    yaml_mesh_to_obj(r"Asset\Tree9\Tree9_2.prefab", os.path.join(OUT, "SM_Tree9_2.obj"), ["Bark", "Leaves"])
    yaml_mesh_to_obj(r"Asset\Tree9\Tree9_4.prefab", os.path.join(OUT, "SM_Tree9_4.obj"), ["Bark", "Leaves"])
    extract_materials()
    extract_terrain()
    import sys
    if "--audio" in sys.argv: convert_audio()
