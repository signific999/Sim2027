"""Compare stationary sky directions in the 17 frames from Sim2027 --cloud-pan."""
from pathlib import Path
import numpy as np

build = Path("build")
poses = np.loadtxt(build / "cloud-pan.csv", delimiter=",")
if poses.shape != (17, 11):
    raise ValueError("Run --cloud-pan first")

# Exclude ground and mountains. Fix a set of world rays from frame zero,
# crossing the 45-degree boundary between the east and north cube faces.
y, x = np.mgrid[40:560:2, 36:1400:2]
rays = np.stack([((x + .5) / 720 - 1) * poses[0, 9],
                 (1 - (y + .5) / 450) * poses[0, 10],
                 np.ones_like(x)], axis=-1) @ poses[0, :9].reshape(3, 3)

def sample(frame, pose):
    u, v, w = (rays @ pose[:9].reshape(3, 3).T).transpose(2, 0, 1)
    px = (u / w / pose[9] + 1) * 720 - .5
    py = (1 - v / w / pose[10]) * 450 - .5
    col, row = px.astype(int), py.astype(int)
    if px.min() < 0 or py.min() < 0 or px.max() >= 1439 or py.max() >= 899:
        raise ValueError("Reference rays left the camera view")
    fx, fy = px - col, py - row
    red = frame[:, :, 0]  # High contrast between blue sky and white clouds.
    upper = red[row, col] * (1 - fx) + red[row, col + 1] * fx
    lower = red[row + 1, col] * (1 - fx) + red[row + 1, col + 1] * fx
    return upper * (1 - fy) + lower * fy

failed = False
for level in (1, 2, 3):
    frames = np.memmap(build / f"pan{level}.rgba", dtype="u1", mode="r", shape=(17, 900, 1440, 4))
    samples = np.array([sample(frame, pose) for pose, frame in zip(poses, frames)])
    variation = samples.std(axis=0)
    rms = np.sqrt(np.mean(variation**2))
    tail = np.percentile(variation, 99)
    print(f"Quality {level}: RMS {rms:.3f}, p99 {tail:.3f}, max {variation.max():.3f} on a 0-255 scale")
    # Catch clipped faces as well as unstable filtering or an empty sky.
    failed |= rms > .40 or tail > 1.25 or variation.max() > 8 or samples[0].std() < 20
if failed:
    raise SystemExit("Cloud pan regression")
