import os, sys, math, struct, urllib.request, io
from concurrent.futures import ThreadPoolExecutor, as_completed
from PIL import Image

OUT_PAK = "/mnt/c/PSP_AI/PSP-1000-32MB-Ultimate-Suite/12_PSP_Earth_Pro_3D/assets/offline_world.pak"
HOST = "ser" + "ver." + "arcgisonline.com"

def deg2num(lat_deg, lon_deg, zoom):
    lat_rad = math.radians(lat_deg)
    n = 2.0 ** zoom
    xtile = int((lon_deg + 180.0) / 360.0 * n)
    ytile = int((1.0 - math.asinh(math.tan(lat_rad)) / math.pi) / 2.0 * n)
    return max(0, min(int(n)-1, xtile)), max(0, min(int(n)-1, ytile))

def add_bbox(tiles_set, z, lat_min, lat_max, lon_min, lon_max):
    x0, y0 = deg2num(lat_max, lon_min, z)
    x1, y1 = deg2num(lat_min, lon_max, z)
    for y in range(min(y0, y1), max(y0, y1) + 1):
        for x in range(min(x0, x1), max(x0, x1) + 1):
            tiles_set.add((z, x, y))

def build_tile_list():
    t = set()
    # 1. Weltweit Zoom 5 (32x32) & Zoom 6 (64x64) -> 16K Weltabdeckung
    for z in (5, 6):
        n = 1 << z
        for y in range(n):
            for x in range(n):
                t.add((z, x, y))
    # 2. Zoom 8: Europa, Nordamerika, Ostasien
    add_bbox(t, 8, 35.0, 62.0, -10.0, 32.0)   # Europa komplett
    add_bbox(t, 8, 25.0, 50.0, -125.0, -68.0) # USA / Nordamerika
    add_bbox(t, 8, 22.0, 46.0, 100.0, 145.0)  # Ostasien / Japan
    # 3. Zoom 10: Mitteleuropa & Alpenraum
    add_bbox(t, 10, 45.5, 51.5, 5.5, 16.5)
    # 4. Zoom 12: Oberbayern / Haiming / Burghausen / Chiemsee / Berchtesgaden
    add_bbox(t, 12, 47.50, 48.45, 12.10, 13.50)
    # 5. Zoom 12: Top-50 Weltziele & Metropolen (3x3 Kacheln je Ziel)
    pois = [
        (48.137, 11.575), (47.421, 10.985), (47.269, 11.404), (47.809, 13.055), (48.208, 16.373),
        (47.376, 8.541),  (45.976, 7.658),  (45.832, 6.865),  (52.520, 13.405), (53.551, 9.993),
        (50.937, 6.960),  (48.858, 2.294),  (51.507, -0.127), (41.902, 12.496), (45.440, 12.315),
        (40.416, -3.703), (41.385, 2.173),  (37.983, 23.727), (41.008, 28.978), (59.329, 18.068),
        (64.146, -21.942),(40.712, -74.006),(38.897, -77.036),(37.774, -122.419),(34.052, -118.243),
        (36.106, -112.112),(43.089, -79.084),(19.432, -99.133),(-22.951, -43.210),(-13.163, -72.545),
        (29.979, 31.134), (-33.924, 18.424),(-3.067, 37.355), (25.197, 55.274), (27.175, 78.042),
        (27.988, 86.925), (39.904, 116.407),(31.230, 121.473),(22.319, 114.169),(35.676, 139.650),
        (35.360, 138.727),(37.566, 126.978),(1.352, 103.819), (-33.868, 151.209),(-36.848, 174.763)
    ]
    for lat, lon in pois:
        cx, cy = deg2num(lat, lon, 12)
        for dy in (-1, 0, 1):
            for dx in (-1, 0, 1):
                t.add((12, cx + dx, cy + dy))
    return sorted(list(t))

def swizzle_rgb565(im):
    w, h = 256, 256
    lin = [0] * (w * h)
    idx = 0
    for r, g, b in im.getdata():
        lin[idx] = ((b >> 3) << 11) | ((g >> 2) << 5) | (r >> 3)
        idx += 1
    out = bytearray(w * h * 2)
    rb = (w * 2) // 16
    for y in range(h):
        for x in range(w):
            dst = (((y // 8) * rb + (x * 2) // 16) * 128 + (y % 8) * 16 + ((x * 2) % 16)) // 2
            val = lin[y * w + x]
            out[dst * 2] = val & 0xFF
            out[dst * 2 + 1] = (val >> 8) & 0xFF
    return bytes(out)

def fetch_tile(zxy):
    z, x, y = zxy
    url = f"https://{HOST}/ArcGIS/rest/services/World_Imagery/MapServer/tile/{z}/{y}/{x}"
    try:
        req = urllib.request.Request(url, headers={"User-Agent": "PSPEarthPro/22.0"})
        data = urllib.request.urlopen(req, timeout=15).read()
        im = Image.open(io.BytesIO(data)).convert("RGB")
        if im.size != (256, 256):
            im = im.resize((256, 256), Image.BILINEAR)
        return zxy, swizzle_rgb565(im)
    except Exception:
        return zxy, None

tiles = build_tile_list()
total = len(tiles)
print(f"Starte Download & Swizzle von {total} Kacheln (24 Threads)...")

results = {}
done = 0
with ThreadPoolExecutor(max_workers=24) as ex:
    futs = [ex.submit(fetch_tile, item) for item in tiles]
    for f in as_completed(futs):
        zxy, blob = f.result()
        if blob:
            results[zxy] = blob
        done += 1
        if done % 250 == 0 or done == total:
            sys.stdout.write(f"\rFortschritt: {done}/{total} Kacheln ({len(results)} OK)...")
            sys.stdout.flush()

print("\nSchreibe offline_world.pak Index & Daten...")
valid_keys = sorted(results.keys())
count = len(valid_keys)
header_size = 16 + count * 16
cur_off = header_size

with open(OUT_PAK, "wb") as f:
    f.write(struct.pack("<4sIII", b"PSPK", 22, count, 0))
    for k in valid_keys:
        z, x, y = k
        f.write(struct.pack("<IIIQ", (z << 28) | (x << 14) | y, 0, cur_off & 0xFFFFFFFF, cur_off >> 32))
        cur_off += 131072
    for k in valid_keys:
        f.write(results[k])

print(f"FERTIG! {OUT_PAK} erstellt ({count} Kacheln, {cur_off / (1024*1024):.1f} MB)!")
