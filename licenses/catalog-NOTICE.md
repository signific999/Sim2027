# HYG v4.1 star data

The file hyg.bin is an adaptation of the [HYG Database v4.1](https://github.com/astronexus/HYG-Database/tree/main/hyg/CURRENT) by David Nash, Astronexus. Both the catalog and this derived dataset are licensed under [Creative Commons Attribution-ShareAlike 4.0 International](https://creativecommons.org/licenses/by-sa/4.0/). [Original license](https://github.com/astronexus/HYG-Database/blob/main/hyg/CURRENT/LICENSE).

Sim2027 removes the Sun, sorts by apparent visual magnitude, converts equatorial coordinates and proper motion to J2000 Cartesian direction and tangent velocity, and fills missing B-V indices from spectral class or a neutral fallback. Each record is eight little-endian 32-bit floats in that order with magnitude after direction and B-V last. Run stars.py to reproduce the conversion. Keep this notice with copies of the data.
