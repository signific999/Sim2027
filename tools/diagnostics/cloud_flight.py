"""Analyze 30 Hz shallow-angle captures produced by --cloud-flight."""
from pathlib import Path
import numpy as np

failed = False
for quality in (1, 2, 3):
    frames = np.memmap(Path("build") / f"flight{quality}.rgba", mode="r",
                       dtype="uint8", shape=(2, 32, 720, 1280, 4))
    for capture, name in zip(frames, ("level", "climb")):
        # Red separates the illuminated cloud from the blue sky.
        strip = capture[:, 310:405, 50:-50, 0].astype(np.float32)
        change = np.diff(strip, axis=0)
        acceleration = np.diff(change, axis=0)
        tail = np.percentile(np.abs(acceleration), 99.9)
        print(f"{quality} {name}: contrast {strip.std():.3f}, change SD {change.std():.3f}, "
              f"second difference SD {acceleration.std():.3f}, abs p99.9 {tail:.1f}")
        # Guard against an empty sky as well as fast flicker on this fixed route.
        failed |= strip.std() < 10 or change.std() > .8 or tail > 5
if failed:
    raise SystemExit("Check cloud flight captures for a regression")
