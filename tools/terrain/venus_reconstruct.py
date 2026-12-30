"""Cook a reversible Venus stereo correction and support mask from cached Magellan data.

The original 600 m PDS raster is used only to classify support. The input
heights are the same 1,200 m residuals used by the original runtime. The
product is for visualization, not a replacement scientific measurement.
"""
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parents[2]
MAPS = ROOT / "data/orbit"
SOURCE = ROOT / "build/venus-input/mosaic_allstereo.img"
OUT = MAPS / "Venus.reconstruction"
SIDE, ROWS, COLS = 128, 85, 135
W, H = 17252, 10774
HALO = 16


def smooth(a, passes):
    """Separable binomial filter with a finite footprint."""
    for _ in range(passes):
        a = np.pad(a, 1, mode="edge")
        a = (a[:-2]+2*a[1:-1]+a[2:])*.25
        a = (a[:, :-2]+2*a[:, 1:-1]+a[:, 2:])*.25
    return a


def support(raw):
    # Repeated adjacent heights at the precision of the original float
    # reveal sample replication. Do not flag shallow slopes by magnitude.
    good = (raw > 5000) & (raw < 25000)
    same = np.zeros(raw.shape, "f")
    for axis in (0, 1):
        a, b = np.moveaxis(raw, axis, 0), np.moveaxis(same, axis, 0)
        mask = (a[1:] == a[:-1]) & np.moveaxis(good, axis, 0)[1:]
        b[:-1] += mask
        b[1:] += mask
    rows, cols = raw.shape
    def blocks(a):
        return a.reshape(rows//2, 2, cols//2, 2)
    valid = blocks(good).all((1, 3))
    repeated = smooth(blocks(same).mean((1, 3))*.25, 3)
    t = np.clip((repeated-.18)/.50, 0, 1)
    strength = t*t*(3-2*t)
    return valid, strength


def reconstruct(base, delta, valid, strength):
    # Never mix a no-data sentinel into a height. The original residual
    # already tapers to zero at gaps. Preserve that edge and reliable cells.
    full = base+delta
    coverage = smooth(valid.astype("f"), 5)
    filtered = smooth(full*valid, 5)/np.maximum(coverage, 1.e-5)
    mask = strength*valid*np.clip((coverage-.96)*25, 0, 1)
    # Bound the adjustment even at a lone bad match beside a sharp scarp.
    adjustment = mask*np.clip(filtered-full, -350, 350)
    return np.rint(delta+adjustment).astype("<i2")


def main():
    base = np.memmap(MAPS/"Venus.global", "<i2", "r", shape=(4096, 8192))
    index = np.memmap(MAPS/"Venus.stereo", "<u4", "r", shape=(ROWS, COLS))
    tiles = np.memmap(MAPS/"Venus.stereo", "<i2", "r", offset=index.nbytes).reshape(-1, SIDE, SIDE)
    if not np.array_equal(index[index != 0], np.arange(1, len(tiles)+1)):
        raise ValueError("Unrecognized stereo directory")
    raw = np.memmap(SOURCE, "<f4", "r", shape=(21549, 34505))
    step = 8192/(2*np.pi*6051800)
    u = (np.arange(W)*1200+600-1690078.35735304)*step + 4095.5
    x = u.astype(int)
    fx = (u-x).astype("f")
    table = np.zeros_like(index, subok=False)
    mask_tiles = []
    changed, maximum, count = 0, 0, 0
    temp = OUT.with_suffix(".reconstruction.tmp")
    with temp.open("wb") as output:
        output.write(b"VSRF0001")
        table.tofile(output)
        for j in range(ROWS):
            first, stop = max(0, j*SIDE-HALO), min(H, (j+1)*SIDE+HALO)
            if not index[j].any():
                continue
            block = np.zeros((stop-first, COLS*SIDE), "f")
            for k in range(first//SIDE, (stop-1)//SIDE+1):
                a, b = max(first, k*SIDE), min(stop, (k+1)*SIDE)
                for col in np.flatnonzero(index[k]):
                    block[a-first:b-first, col*SIDE:(col+1)*SIDE] = tiles[
                        int(index[k, col])-1, a-k*SIDE:b-k*SIDE]
            v = 2047.5-(8143885.38509742-np.arange(first, stop)*1200-600)*step
            y = v.astype(int)[:, None]
            fy = (v[:, None]-y).astype("f")
            def row(k):
                return base[k, x%8192]*(1-fx)+base[k, (x+1)%8192]*fx
            field = row(y)*(1-fy)+row(y+1)*fy-800
            valid, strength = support(raw[first*2:stop*2, :W*2])
            delta = reconstruct(field, block[:, :W], valid, strength)
            i = j*SIDE-first
            strip = np.zeros((SIDE, COLS*SIDE), "<i2")
            score = np.zeros_like(strip, dtype="u1")
            n = min(SIDE, H-j*SIDE)
            strip[:n, :W] = delta[i:i+n]
            score[:n, :W] = np.rint(valid[i:i+n]*(1-strength[i:i+n])*254+valid[i:i+n])
            for col in np.flatnonzero(index[j]):
                band = slice(col*SIDE, (col+1)*SIDE)
                before = tiles[int(index[j, col])-1]
                tile = strip[:, band]
                changed += np.count_nonzero(tile != before)
                maximum = max(maximum, int(np.abs(tile-before).max()))
                count += 1
                table[j, col] = count
                tile.tofile(output)
                mask_tiles.append(np.rint(score[:, band].reshape(32,4,32,4).mean((1,3))).astype("u1"))
        for mask in mask_tiles:
            mask.tofile(output)
        output.seek(8)
        table.tofile(output)
    if count != len(tiles) or maximum > 350 or not changed:
        raise ValueError("Reconstruction validation failed")
    temp.replace(OUT)
    print(count, "tiles,", changed, "adjusted cells, peak change", maximum, "m")


if __name__ == "__main__":
    main()
