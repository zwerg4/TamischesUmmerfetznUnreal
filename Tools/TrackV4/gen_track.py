"""
Version 4 track generator ("Alpine Ring").
Creates everything the Unreal build script needs, in Tools/TrackV4/out:
  heightmap.r16      1009x1009 uint16 landscape heights (Z scale 200 -> value = 32768 + metres*64)
  masks.png          RGBA material masks over the landscape (R dirt, G meadow variation, B forest floor, A beach)
  track.json         road centre line (cm, UE space), start transform, lake, trees
  T_Road*.png etc.   road / kerb / start-line textures built from the Unity project's textures
Run with the UnityPort venv:  ../UnityPort/.venv/Scripts/python gen_track.py
"""
import json, math, os
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "out")
os.makedirs(OUT, exist_ok=True)
UNITY = r"C:\Users\fabio\Documents\Unity\tamischesummfetznALL-master\tamischesummfetznALL-master\Assets"
rng = np.random.default_rng(4)

# ----------------------------------------------------------------------------------- landscape grid
COMPONENTS, SECTIONS, QUADS = 8, 2, 63
N = COMPONENTS * SECTIONS * QUADS + 1          # 1009 vertices per side
CELL = 2.0                                     # metres per quad (landscape scale X/Y = 200)
SIZE = (N - 1) * CELL                          # 2016 m
xs = np.arange(N) * CELL
X, Y = np.meshgrid(xs, xs)                     # Y rows, X cols (UE X = column axis, UE Y = row axis)

def value_noise(cells, seed):
    r = np.random.default_rng(seed).random((cells + 3, cells + 3)).astype(np.float32)
    img = Image.fromarray(r, mode="F").resize((N + int(N / cells) * 3, N + int(N / cells) * 3), Image.BICUBIC)
    a = np.asarray(img)
    off = int(N / cells)
    return a[off:off + N, off:off + N] * 2.0 - 1.0

def fbm(octaves, seed):
    h = np.zeros((N, N), np.float32)
    for i, (cells, amp) in enumerate(octaves):
        h += value_noise(cells, seed + i) * amp
    return h

# ----------------------------------------------------------------------------------- track design
CTRL = [  # metres, closed loop, starts on the main straight (driving +X)
    (430, 470), (760, 430), (1080, 420), (1330, 470), (1520, 600), (1600, 800), (1560, 1010),
    (1640, 1230), (1600, 1460), (1470, 1640), (1260, 1720), (1050, 1660), (900, 1540),
    (760, 1420), (800, 1250), (700, 1090), (520, 1080), (380, 980), (300, 800), (330, 600),
]
LAKE = dict(x=1230.0, y=1310.0, rx=190.0, ry=135.0)

def catmull_rom_closed(pts, samples_per_seg=200, alpha=0.5):
    P = np.array(pts, dtype=np.float64)
    n = len(P)
    out = []
    for i in range(n):
        p0, p1, p2, p3 = P[(i - 1) % n], P[i], P[(i + 1) % n], P[(i + 2) % n]
        def tj(ti, pi, pj): return ti + np.linalg.norm(pj - pi) ** alpha
        t0 = 0.0; t1 = tj(t0, p0, p1); t2 = tj(t1, p1, p2); t3 = tj(t2, p2, p3)
        for t in np.linspace(t1, t2, samples_per_seg, endpoint=False):
            a1 = (t1 - t) / (t1 - t0) * p0 + (t - t0) / (t1 - t0) * p1
            a2 = (t2 - t) / (t2 - t1) * p1 + (t - t1) / (t2 - t1) * p2
            a3 = (t3 - t) / (t3 - t2) * p2 + (t - t2) / (t3 - t2) * p3
            b1 = (t2 - t) / (t2 - t0) * a1 + (t - t0) / (t2 - t0) * a2
            b2 = (t3 - t) / (t3 - t1) * a2 + (t - t1) / (t3 - t1) * a3
            out.append((t2 - t) / (t2 - t1) * b1 + (t - t1) / (t2 - t1) * b2)
    return np.array(out)

dense = catmull_rom_closed(CTRL)
seg = np.linalg.norm(np.diff(np.vstack([dense, dense[:1]]), axis=0), axis=1)
cum = np.concatenate([[0], np.cumsum(seg)])
LENGTH = cum[-1]
STEP = 2.0
d_samples = np.arange(0, LENGTH, STEP)
track_xy = np.stack([np.interp(d_samples, cum, np.append(dense[:, 0], dense[0, 0])),
                     np.interp(d_samples, cum, np.append(dense[:, 1], dense[0, 1]))], axis=1)
M = len(track_xy)

def headings(xy):
    d = np.roll(xy, -1, axis=0) - np.roll(xy, 1, axis=0)
    return np.arctan2(d[:, 1], d[:, 0])
hd = headings(track_xy)
dh = np.angle(np.exp(1j * (np.roll(hd, -5) - np.roll(hd, 5))))
radius = np.where(np.abs(dh) > 1e-6, (10 * STEP) / np.abs(dh), 1e9)
print("track length %.0f m, min radius %.0f m" % (LENGTH, radius.min()))

# ----------------------------------------------------------------------------------- terrain
base = fbm([(6, 38.0), (14, 14.0), (32, 5.0), (80, 1.6), (180, 0.5)], 10)
edge = np.minimum(np.minimum(X, Y), np.minimum(SIZE - X, SIZE - Y))
rim_t = np.clip((330.0 - edge) / 300.0, 0, 1)
rim_t = rim_t * rim_t * (3 - 2 * rim_t)
ridges = 1.0 - np.abs(fbm([(9, 1.0), (20, 0.5), (45, 0.25)], 77))       # ridged noise for peaks
mountains = rim_t * (95.0 + 150.0 * np.clip(ridges, 0, 1.6) + 40.0 * value_noise(5, 5))
H = 25.0 + base + mountains

# distance from every grid cell to the track centre (and the track's own height later)
R_INFL = 130.0
dist = np.full((N, N), 1e9, np.float32)
near_idx = np.zeros((N, N), np.int32)
rc = int(R_INFL / CELL) + 1
for i, (px, py) in enumerate(track_xy):
    cx, cy = int(round(px / CELL)), int(round(py / CELL))
    x0, x1, y0, y1 = max(cx - rc, 0), min(cx + rc + 1, N), max(cy - rc, 0), min(cy + rc + 1, N)
    dd = np.hypot(X[y0:y1, x0:x1] - px, Y[y0:y1, x0:x1] - py)
    m = dd < dist[y0:y1, x0:x1]
    dist[y0:y1, x0:x1][m] = dd[m]
    near_idx[y0:y1, x0:x1][m] = i

# calmer terrain close to the road
calm = np.clip((dist - 60.0) / 260.0, 0, 1)
H = 25.0 + base * (0.35 + 0.65 * calm) + mountains

# lake basin
lr = ((X - LAKE["x"]) / LAKE["rx"]) ** 2 + ((Y - LAKE["y"]) / LAKE["ry"]) ** 2
water_level = float(np.percentile(H[lr < 1.0], 20)) - 1.0
basin = np.clip(1.0 - lr, 0, 1)
shore = np.clip((1.6 - lr) / 0.6, 0, 1)
H = np.where(lr < 1.6, H * (1 - shore) + (water_level + 1.5) * shore, H)
H = H - basin * 7.0
LAKE["z"] = water_level

def sample(h, px, py):
    fx, fy = px / CELL, py / CELL
    x0, y0 = int(fx), int(fy)
    tx, ty = fx - x0, fy - y0
    return (h[y0, x0] * (1 - tx) * (1 - ty) + h[y0, x0 + 1] * tx * (1 - ty) + h[y0 + 1, x0] * (1 - tx) * ty + h[y0 + 1, x0 + 1] * tx * ty)

# road elevation: terrain along the line, heavily smoothed and grade-limited (closed loop)
raw = np.array([sample(H, px, py) for px, py in track_xy])
k = int(120 / STEP)
kern = np.exp(-0.5 * (np.arange(-3 * k, 3 * k + 1) / k) ** 2); kern /= kern.sum()
road_z = np.convolve(np.concatenate([raw[-3 * k:], raw, raw[:3 * k]]), kern, mode="same")[3 * k:-3 * k]
road_z = np.maximum(road_z, water_level + 2.5)
MAX_GRADE = 0.065
for _ in range(60):
    for i in range(M):
        j = (i + 1) % M
        road_z[j] = np.clip(road_z[j], road_z[i] - MAX_GRADE * STEP, road_z[i] + MAX_GRADE * STEP)
road_z = np.convolve(np.concatenate([road_z[-40:], road_z, road_z[:40]]), np.ones(41) / 41, mode="same")[40:-40]
print("road elevation %.1f .. %.1f m (water %.1f)" % (road_z.min(), road_z.max(), water_level))

# carve the road corridor: flat under road+shoulders, smooth embankment out to 45 m
CORE = 13.0
# embankment: blend over a distance that grows with the height difference (max ~1:2.5 slope)
corridor_z = road_z[near_idx] - 0.70
dz = np.abs(H - corridor_z)
blend_w = np.clip(dz * 2.5, 20.0, 115.0)
t = np.clip((dist - CORE) / blend_w, 0, 1)
t = t * t * (3 - 2 * t)
H = np.where(dist < 128.0, corridor_z * (1 - t) + H * t, H)

# make sure nothing pokes through the road near the corridor edge
H = np.where(dist < CORE, np.minimum(H, corridor_z), H)

hm = np.clip(32768 + H * 64.0, 0, 65535).astype("<u2")
hm.tofile(os.path.join(OUT, "heightmap.r16"))
print("terrain %.1f .. %.1f m" % (H.min(), H.max()))

# ----------------------------------------------------------------------------------- material masks
gy, gx = np.gradient(H, CELL)
slope = np.hypot(gx, gy)
dirt = np.clip(1.0 - (dist - CORE) / 14.0, 0, 1) * (0.55 + 0.45 * np.clip(value_noise(60, 3) + 0.3, 0, 1))
dirt = np.where(dist < CORE, 1.0, dirt)
meadow = np.clip(value_noise(10, 21) * 0.9 + 0.5, 0, 1)
forest_n = np.clip(value_noise(12, 31) * 1.4 + 0.15, 0, 1)
forest = forest_n * (dist > 30) * (lr > 1.8) * (slope < 0.6) * (H < 150)
beach = np.clip((2.2 - lr) / 0.8, 0, 1) * (lr > 0.6)
masks = np.stack([dirt, meadow, forest, beach], axis=-1)
img = Image.fromarray((masks * 255).astype(np.uint8), "RGBA").resize((1024, 1024), Image.BILINEAR)
img.save(os.path.join(OUT, "T_TerrainMasks.png"))

# ----------------------------------------------------------------------------------- trees
trees = []
cand = rng.random((9000, 2)) * SIZE
for px, py in cand:
    if len(trees) >= 1100: break
    ix, iy = int(px / CELL), int(py / CELL)
    if ix >= N - 1 or iy >= N - 1: continue
    f = forest[iy, ix]
    if dist[iy, ix] < 24 or lr[iy, ix] < 1.7 or slope[iy, ix] > 0.7 or H[iy, ix] > 165: continue
    if rng.random() > 0.08 + f * 0.92: continue
    z = sample(H, px, py) - 0.3
    trees.append(dict(x=px * 100, y=py * 100, z=z * 100, yaw=float(rng.random() * 360), s=float(0.75 + rng.random() * 0.6), t=int(rng.random() < 0.5)))
print("trees", len(trees))

# ----------------------------------------------------------------------------------- export track
pts = []
for i in range(0, M, 5):   # every 10 m, the spline is smooth anyway
    pts.append([float(track_xy[i, 0] * 100), float(track_xy[i, 1] * 100), float(road_z[i] * 100)])
start_d = LENGTH - 18.0   # car starts 18 m before the line
si = int(start_d / STEP) % M
start = dict(x=float(track_xy[si, 0] * 100), y=float(track_xy[si, 1] * 100), z=float(road_z[si] * 100), yaw=float(math.degrees(hd[si])))
info = dict(points=pts, length_m=float(LENGTH), start=start, lake=LAKE, trees=trees,
            landscape=dict(components=COMPONENTS, sections=SECTIONS, quads=QUADS, size_verts=N, scale_xy=CELL * 100, scale_z=200.0),
            road_z_range=[float(road_z.min()), float(road_z.max())])
json.dump(info, open(os.path.join(OUT, "track.json"), "w"))

# ----------------------------------------------------------------------------------- textures
def load(p): return Image.open(os.path.join(UNITY, p)).convert("RGB")

# road: 13 m wide x 48 m long -> 512 x 1890 px, asphalt tiled every 4 m, lines painted on
W_PX, L_PX = 512, 1890
px_per_m = W_PX / 13.0
asph = load(r"Textures\Asphalt001.jpg").resize((int(4 * px_per_m),) * 2, Image.LANCZOS)
asph_n = Image.open(os.path.join(UNITY, r"Textures\Asphalt00_n.jpg")).convert("RGB").resize(asph.size, Image.LANCZOS)
road = Image.new("RGB", (W_PX, L_PX)); road_n = Image.new("RGB", (W_PX, L_PX))
for ty in range(0, L_PX, asph.size[1]):
    for tx in range(0, W_PX, asph.size[0]):
        road.paste(asph, (tx, ty)); road_n.paste(asph_n, (tx, ty))
arr = np.asarray(road).astype(np.float32)
wear = np.asarray(Image.fromarray((rng.random((60, 16)) * 255).astype(np.uint8)).resize((W_PX, L_PX), Image.BICUBIC)).astype(np.float32) / 255
tyre = np.exp(-((np.arange(W_PX)[None, :] - W_PX * np.array([[0.3], [0.7]]).reshape(2, 1, 1)) ** 2) / (2 * (W_PX * 0.06) ** 2)).sum(axis=0)
arr = arr * (0.78 + 0.22 * wear[..., None]) * (1 - 0.18 * tyre[..., None])
road = Image.fromarray(np.clip(arr, 0, 255).astype(np.uint8))
d = ImageDraw.Draw(road)
lw, off = int(0.15 * px_per_m), int(0.3 * px_per_m)
d.rectangle([off, 0, off + lw, L_PX], fill=(225, 225, 215))
d.rectangle([W_PX - off - lw, 0, W_PX - off, L_PX], fill=(225, 225, 215))
cw = int(0.12 * px_per_m); dash = int(3 * L_PX / 48.0); gap = int(6 * L_PX / 48.0)
for y0 in range(0, L_PX, dash + gap):
    d.rectangle([W_PX // 2 - cw // 2, y0, W_PX // 2 + cw // 2, y0 + dash], fill=(235, 230, 205))
road = road.filter(ImageFilter.GaussianBlur(0.6))
road.resize((512, 2048), Image.LANCZOS).save(os.path.join(OUT, "T_Road.png"))
road_n.resize((512, 2048), Image.LANCZOS).save(os.path.join(OUT, "T_Road_N.png"))

kerb = Image.new("RGB", (64, 256), (230, 230, 230))
ImageDraw.Draw(kerb).rectangle([0, 0, 64, 127], fill=(200, 25, 25))
kerb.save(os.path.join(OUT, "T_Kerb.png"))

chk = Image.new("RGB", (64, 64), (240, 240, 240))
dc = ImageDraw.Draw(chk)
dc.rectangle([0, 0, 31, 31], fill=(15, 15, 15)); dc.rectangle([32, 32, 63, 63], fill=(15, 15, 15))
chk.save(os.path.join(OUT, "T_StartLine.png"))

# banner for the start gantry
ban = Image.new("RGB", (1024, 128), (20, 30, 70))
db = ImageDraw.Draw(ban)
for i in range(0, 1024, 64):
    db.rectangle([i, 0, i + 31, 15], fill=(240, 240, 240)); db.rectangle([i + 32, 112, i + 63, 127], fill=(240, 240, 240))
try:
    from PIL import ImageFont
    font = ImageFont.truetype(os.path.join(UNITY, r"Asset\Font\good times rg.ttf"), 64)
except Exception:
    font = None
db.text((512, 64), "TAMISCHES UMMERFETZN", fill=(250, 215, 60), anchor="mm", font=font)
ban.save(os.path.join(OUT, "T_Banner.png"))

prev = Image.fromarray(np.clip((H - H.min()) / (H.max() - H.min()) * 255, 0, 255).astype(np.uint8)).convert("RGB")
pd = ImageDraw.Draw(prev)
pd.line([(p[0] / CELL, p[1] / CELL) for p in track_xy] + [(track_xy[0, 0] / CELL, track_xy[0, 1] / CELL)], fill=(255, 40, 40), width=4)
pd.ellipse([(LAKE["x"] - LAKE["rx"]) / CELL, (LAKE["y"] - LAKE["ry"]) / CELL, (LAKE["x"] + LAKE["rx"]) / CELL, (LAKE["y"] + LAKE["ry"]) / CELL], outline=(60, 120, 255), width=3)
for tr in trees: pd.point((tr["x"] / 100 / CELL, tr["y"] / 100 / CELL), fill=(30, 160, 30))
prev.resize((512, 512)).save(os.path.join(OUT, "preview.png"))
print("done ->", OUT)
