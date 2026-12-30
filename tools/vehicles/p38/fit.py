"""Common simulator dimensions in mm. X forward, Y port, Z up."""
from math import atan2, degrees, sqrt
from typing import NamedTuple


class Leg(NamedTuple):
    key: str
    pivot: tuple
    axle: tuple
    stowed_z: float
    diameter: float   # inches, nominal
    width: float      # inches, section width

    @property
    def arm(self):
        return tuple(a - p for a, p in zip(self.axle, self.pivot))

    @property
    def angle(self):
        x, _, z = self.arm
        height = self.stowed_z - self.pivot[2]
        aft = -sqrt(x*x + z*z - height*height)
        return degrees(atan2(z, x) - atan2(height, aft)) % 360


LEGS = (
    Leg('A', (2155, 0, -210), (2590, 0, -1542), -296, 27, 9.42),
    Leg('G', (-860, 2174, -22), (-441, 2402, -1300), 156, 36, 12.8),
    Leg('D', (-860, -2174, -22), (-441, -2402, -1300), 156, 36, 12.8),
)
EYE_Z = 835
SCALE = 3.2776804 * .3048
LEG_TIMES = (.32, 1.65)
DOOR_TIMES = (1.68, 2.)
