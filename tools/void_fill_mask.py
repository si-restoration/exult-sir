#!/usr/bin/env python3
"""Write void_fill.msk (the tile mask read by the engine's void fill) from the black-terrain survey and the game's
own illustrated map.
  void_fill_mask.py SURVEY_DIR OUT.msk --static SI_STATIC_DIR --worldmap worldmap_si.txt
                    [--debug-dir DIR] [--vote 2] [--water-box X0,Y0,X1,Y1 ...]
SURVEY_DIR is .agents/tasks/black-terrain of the mod repo. It holds free4.npy (the "never bothered" black tiles
of map 0 that show from outdoor ground at 1720x720, at least 6 tiles from any cave or dungeon floor), scan.npz
(the black share of every tile) and map_color.png (debug base only).
Which tiles may be filled (the candidates): the free4 tiles, plus the black tiles of the --water-box rectangles
(default: the north-west sea rectangle, 576,832,815,1151, and the Fawn bay island, 896,1504,1167,1631) that are at least 2 tiles from a tile that is neither
black nor sea. Tiles inside a "block" of worldmap_si.txt (interiors, dungeons and other lands packed into the map's
margins) and tiles outside its "inner" picture rectangle are never candidates: that black is deliberate.
Which fill a candidate gets comes from the player's cloth map (SPRITES.VGA shape 22 frame 0, 201 x 200, the picture the
world map uses) and the calibration in worldmap_si.txt (an affine map from tile to picture pixel, fitted to its
"point" lines by least squares, the same fit the engine does). The picture colour round the tile's position (a
majority vote over a (2 * vote + 1) square of picture pixels, to allow for the 3 to 5 pixel calibration error) says:
  ocean   blue (r < 60, b > 150, b - r > 100)                           -> class 3, the sea flat
  ice     pale lilac (b - r > 40, r >= 100): the frozen north           -> class 1, the snow texture
  rocky   everything else (grey and white mountain, green and brown)    -> class 2, the rock texture with snow patches
The classification is built once here, not at run time.
Round 4 changes (all optional arguments; without them the round 3 behaviour is kept):
  --tops tops.npy      Origin's own mountain tops: a 384 x 384 array, one value per 8 x 8 tile cell (1 snow top, 2 rock top).
                       A mountain tile takes the kind of the tops round it (a vote over +-6 cells); the cloth map decides
                       only where no top is near.
  --seakind kind.npy   3072 x 3072, the look of Origin's real sea at each sea tile (0 plain, 1 waves, 2 shore, 255 unknown).
                       Ocean tiles are filled with the kind of the nearest real sea (mask value 3 + kind).
  --all-ocean          every black tile that is ocean on the cloth map (not only the visible "free" ones), kept 2 tiles
                       from anything that is neither black nor sea.
  --v2                 write the 4-bit format.
File format, little endian: "SIRVFM01", u16 map, u16 chunk count, then per chunk u8 cx, u8 cy and 64 bytes:
the 256 tiles of the chunk row by row, 2 bits each (0 none, 1 ice, 2 rocky, 3 ocean), first tile in the low bits.
"SIRVFM02" is the same with 128 bytes per chunk, 4 bits each (0 none, 1 ice, 2 rocky, 3 + k ocean of kind k).
"""
import argparse
import struct
from pathlib import Path
import numpy as np
OCEAN, ICE, ROCKY = 3, 1, 2


def flex(data: bytes) -> list:
    n = struct.unpack_from("<I", data, 0x54)[0]
    out = []
    for i in range(n):
        off, ln = struct.unpack_from("<II", data, 0x80 + 8 * i)
        out.append(data[off:off + ln])
    return out


def decode_frame(entry: bytes, fr: int) -> list:
    """Pixels (x, y, colour) of one RLE frame of a shape, x and y relative to the hot spot."""
    first = struct.unpack_from("<I", entry, 4)[0]
    off = struct.unpack_from("<I", entry, 4 + 4 * fr)[0]
    p = off + 8
    pts = []
    assert first > 4
    while True:
        sl = struct.unpack_from("<H", entry, p)[0]
        p += 2
        if sl == 0:
            break
        ox, oy = struct.unpack_from("<hh", entry, p)
        p += 4
        enc, n = sl & 1, sl >> 1
        if not enc:
            pts += [(ox + i, oy, entry[p + i]) for i in range(n)]
            p += n
        else:
            b = 0
            while b < n:
                c = entry[p]
                p += 1
                cnt = c >> 1
                if c & 1:
                    pts += [(ox + b + i, oy, entry[p]) for i in range(cnt)]
                    p += 1
                else:
                    pts += [(ox + b + i, oy, entry[p + i]) for i in range(cnt)]
                    p += cnt
                b += cnt
    return pts


def cloth_map(static: Path) -> np.ndarray:
    """The 200 x 201 x 3 picture (palette 0)."""
    sprites = flex((static / "SPRITES.VGA").read_bytes())
    pal = flex((static / "PALETTES.FLX").read_bytes())[0]
    rgb = np.array([[min(255, pal[3 * i + k] * 4) for k in range(3)] for i in range(256)], np.uint8)
    img = np.zeros((200, 201, 3), np.uint8)
    for x, y, c in decode_frame(sprites[22], 0):
        X, Y = x + 100, y + 99
        if 0 <= X < 201 and 0 <= Y < 200:
            img[Y, X] = rgb[c]
    return img


def read_worldmap(path: Path):
    pts, blocks, inner = [], [], (12, 12, 188, 188)
    for line in path.read_text().splitlines():
        w = line.split()
        if not w or w[0].startswith("#"):
            continue
        if w[0] == "point":
            pts.append(tuple(float(v) for v in w[2:6]))
        elif w[0] == "block":
            blocks.append(tuple(int(v) for v in w[2:6]))
        elif w[0] == "inner":
            inner = tuple(int(v) for v in w[1:5])
    return pts, blocks, inner


def fit_affine(pts):
    a = np.array([[tx, ty, 1.0] for tx, ty, _, _ in pts])
    cx, *_ = np.linalg.lstsq(a, np.array([p[2] for p in pts]), rcond=None)
    cy, *_ = np.linalg.lstsq(a, np.array([p[3] for p in pts]), rcond=None)
    return cx, cy


def classify_pixels(img: np.ndarray) -> np.ndarray:
    r, g, b = (img[..., k].astype(int) for k in range(3))
    cls = np.full(r.shape, ROCKY, np.uint8)
    cls[(b - r > 40) & (r >= 100)] = ICE
    cls[(r < 60) & (b > 150) & (b - r > 100)] = OCEAN
    return cls


def grow(m: np.ndarray, k: int) -> np.ndarray:
    out = m.copy()
    for _ in range(k):
        o = out.copy()
        o[1:] |= out[:-1]
        o[:-1] |= out[1:]
        o[:, 1:] |= out[:, :-1]
        o[:, :-1] |= out[:, 1:]
        out = o
    return out


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("survey", type=Path)
    ap.add_argument("out", type=Path)
    ap.add_argument("--static", type=Path, required=True)
    ap.add_argument("--worldmap", type=Path, required=True)
    ap.add_argument("--debug-dir", type=Path)
    ap.add_argument("--vote", type=int, default=2, help="picture pixels each way from the tile's position")
    ap.add_argument("--tops", type=Path)
    ap.add_argument("--seakind", type=Path)
    ap.add_argument("--all-ocean", action="store_true")
    ap.add_argument("--v2", action="store_true")
    ap.add_argument("--water-box", action="append", default=[], help="X0,Y0,X1,Y1 in tiles")
    a = ap.parse_args()
    boxes = [tuple(int(v) for v in b.split(",")) for b in a.water_box] or [(576, 832, 815, 1151), (896, 1504, 1167, 1631)]
    sc = np.load(a.survey / "scan.npz")
    black = sc["black"] > 0.8
    n = black.shape[0]
    free = np.load(a.survey / "free4.npy")
    # Sea tiles: a not-black tile whose flat is blue water (the survey has the flat shape; sea shapes are 3, 6, 8, 10 ...)
    # are told from the picture instead, so only "neither black nor sea" matters here: use the survey's tile colour.
    col = np.load(a.survey / "tilecolor.npy").astype(int)
    sea = ~black & (col[..., 2] - col[..., 0] > 60) & (col[..., 0] < 80)
    near_other = grow(~black & ~sea, 1)
    cand = free.copy()
    for x0, y0, x1, y1 in boxes:
        box = np.zeros_like(free)
        box[y0:y1 + 1, x0:x1 + 1] = True
        cand |= box & black & ~near_other
    pts, blocks, inner = read_worldmap(a.worldmap)
    cx, cy = fit_affine(pts)
    for bx0, by0, bx1, by1 in blocks:
        cand[by0 * 16:(by1 + 1) * 16, bx0 * 16:(bx1 + 1) * 16] = False
    cloth = cloth_map(a.static)
    pcls = classify_pixels(cloth)
    # Ocean candidates: black tiles that are sea on the cloth map (round 4), kept off anything that is not black or sea.
    if a.all_ocean:
        gx = np.arange(n)
        PX = cx[0] * gx[None, :] + cx[1] * gx[:, None] + cx[2]
        PY = cy[0] * gx[None, :] + cy[1] * gx[:, None] + cy[2]
        oc = np.zeros((n, n), np.int32)
        for dy in range(-1, 2):
            for dx in range(-1, 2):
                X = np.clip(np.floor(PX).astype(int) + dx, 0, 200)
                Y = np.clip(np.floor(PY).astype(int) + dy, 0, 199)
                oc += (pcls[Y, X] == OCEAN)
        inner_ok = (PX >= inner[0]) & (PX < inner[2]) & (PY >= inner[1]) & (PY < inner[3])
        ocean_all = black & ~near_other & (oc >= 5) & inner_ok
        for bx0, by0, bx1, by1 in blocks:
            ocean_all[by0 * 16:(by1 + 1) * 16, bx0 * 16:(bx1 + 1) * 16] = False
        cand |= ocean_all
    ys, xs = np.nonzero(cand)
    px = cx[0] * xs + cx[1] * ys + cx[2]
    py = cy[0] * xs + cy[1] * ys + cy[2]
    inside = (px >= inner[0]) & (px < inner[2]) & (py >= inner[1]) & (py < inner[3])
    cand[ys[~inside], xs[~inside]] = False
    ys, xs, px, py = ys[inside], xs[inside], px[inside], py[inside]
    # Majority vote over the picture pixels round (px, py); ties go to rocky, then ice.
    counts = np.zeros((len(xs), 4), np.int32)
    for dy in range(-a.vote, a.vote + 1):
        for dx in range(-a.vote, a.vote + 1):
            X = np.clip(np.floor(px).astype(int) + dx, 0, 200)
            Y = np.clip(np.floor(py).astype(int) + dy, 0, 199)
            counts[np.arange(len(xs)), pcls[Y, X]] += 1
    counts[:, 0] = -1
    # Order of preference on a tie: rocky (2), ice (1), ocean (3).
    pref = counts * 4 + np.array([0, 2, 3, 1])
    pick = pref.argmax(axis=1).astype(np.uint8)
    if a.tops:
        # Snow or rock from Origin's own mountain tops: a vote over +-6 cells of 8 tiles, the cloth map where no top is near.
        tops = np.load(a.tops)
        def cum(m):
            return np.pad(m.astype(np.int32), ((1, 0), (1, 0))).cumsum(0).cumsum(1)
        ci, cr = cum(tops == 1), cum(tops == 2)
        r = 6
        def win(c, ccx, ccy):
            x0, x1 = np.clip(ccx - r, 0, 384), np.clip(ccx + r + 1, 0, 384)
            y0, y1 = np.clip(ccy - r, 0, 384), np.clip(ccy + r + 1, 0, 384)
            return c[y1, x1] - c[y0, x1] - c[y1, x0] + c[y0, x0]
        ccx, ccy = xs // 8, ys // 8
        ni, nr = win(ci, ccx, ccy), win(cr, ccx, ccy)
        mount = pick != OCEAN
        pick = np.where(mount & (ni > nr), ICE, np.where(mount & (nr > ni), ROCKY, pick)).astype(np.uint8)
    cls = np.zeros((n, n), np.uint8)
    cls[ys, xs] = pick
    if a.seakind:
        kind = np.load(a.seakind)
        cellk = np.full((n // 8, n // 8), 255, np.uint8)
        kk = kind.reshape(n // 8, 8, n // 8, 8).transpose(0, 2, 1, 3).reshape(n // 8, n // 8, 64)
        for k in (2, 1, 0):
            has = (kk == k).sum(axis=2) >= 8
            cellk[has] = k
        while (cellk == 255).any():
            o = cellk.copy()
            for sh, ax in ((1, 0), (-1, 0), (1, 1), (-1, 1)):
                nb = np.roll(cellk, sh, axis=ax)
                o = np.where((o == 255) & (nb != 255), nb, o)
            if (o == cellk).all():
                o[o == 255] = 0
            cellk = o
        kt = np.repeat(np.repeat(cellk, 8, axis=0), 8, axis=1)
        cls = np.where(cls == OCEAN, 3 + kt, cls).astype(np.uint8)
    recs = []
    for cyk in range(n // 16):
        for cxk in range(n // 16):
            t = cls[cyk * 16:(cyk + 1) * 16, cxk * 16:(cxk + 1) * 16].reshape(256)
            if not t.any():
                continue
            if a.v2:
                packed = t[0::2] | (t[1::2] << 4)
            else:
                b = np.minimum(t, 3).reshape(64, 4)
                packed = b[:, 0] | (b[:, 1] << 2) | (b[:, 2] << 4) | (b[:, 3] << 6)
            recs.append(struct.pack("<BB", cxk, cyk) + packed.astype(np.uint8).tobytes())
    a.out.write_bytes((b"SIRVFM02" if a.v2 else b"SIRVFM01") + struct.pack("<HH", 0, len(recs)) + b"".join(recs))
    print(f"{int((cls == ICE).sum())} ice tiles, {int((cls == ROCKY).sum())} rocky tiles, {int((cls >= OCEAN).sum())} ocean tiles, "
          f"{len(recs)} chunks, {a.out.stat().st_size} bytes")
    if a.debug_dir:
        write_debug(a, np.minimum(cls, 3), free | cand, cloth, cx, cy, black, blocks, inner)


def write_debug(a, cls, cand_all, cloth, cx, cy, black, blocks, inner) -> None:
    from PIL import Image, ImageDraw
    a.debug_dir.mkdir(parents=True, exist_ok=True)
    base = np.array(Image.open(a.survey / "map_color.png").convert("RGB")).astype(np.float32) * 0.45
    colour = {1: (255, 0, 255), 2: (255, 150, 0), 3: (0, 230, 255)}
    h = base.shape[0]
    step = cls.shape[0] // h
    sub = cls[::step, ::step]
    for k, c in colour.items():
        m = sub == k
        base[m] = 0.3 * base[m] + 0.7 * np.array(c)
    ex = cand_all[::step, ::step] & (sub == 0)
    base[ex] = 0.3 * base[ex] + 0.7 * np.array((255, 0, 0))
    img = Image.fromarray(base.clip(0, 255).astype(np.uint8))
    d = ImageDraw.Draw(img)
    for bx0, by0, bx1, by1 in blocks:
        d.rectangle([bx0 * 16 // step, by0 * 16 // step, (bx1 + 1) * 16 // step, (by1 + 1) * 16 // step], outline=(90, 90, 90))
    img.save(a.debug_dir / "classes.png")
    # The cloth map at 4x with the classified tiles projected onto it (checks the calibration).
    big = Image.fromarray(cloth).resize((804, 800), Image.NEAREST)
    arr = np.array(big).astype(np.float32)
    ys, xs = np.nonzero(cls[::4, ::4])
    for yy, xx in zip(ys, xs):
        tx, ty = xx * 4, yy * 4
        X = int((cx[0] * tx + cx[1] * ty + cx[2]) * 4)
        Y = int((cy[0] * tx + cy[1] * ty + cy[2]) * 4)
        if 0 <= X < 804 and 0 <= Y < 800:
            arr[Y, X] = colour[int(cls[ty, tx])]
    Image.fromarray(arr.astype(np.uint8)).save(a.debug_dir / "cloth-projected.png")
    big.save(a.debug_dir / "cloth.png")


if __name__ == "__main__":
    main()
