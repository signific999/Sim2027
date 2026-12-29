# F-15D panel calibration

Run `python apps/FlightLab/f15d_checks.py` from the Sim2027 root after a Release build.
The suite uses the default F15D definition (f15c_all.veh), half fuel, about
39,800 lb gross and standard air. Its thresholds are regression checks.

## Sources and assumptions

[Introduction to Aircraft Flight Mechanics, Fig. 5.8, printed p. 184](https://avionicnorwegian.de/documents/AerospaceDocs/IntroAcftFlightMech.pdf#page=200)
shows whole-aircraft F-15B wind-tunnel lift at four tail incidences. The text
places the peak between 25 and 40 degrees. The model targets this broad trend.
A related variant and whole-aircraft curves cannot uniquely specify individual
surface forces. No measured F-15D panel polars were located.

The five files in vehicles/F15D/Airfoils are original estimates. Wing uses a
low-angle slope near 0.061 per degree with a small positive intercept and a
rounded peak. BodyLift adds nonlinear lift at higher incidence. Stabilator and
Tail use symmetric finite-span curves. Aileron gives increments against the
11 square foot panel area keyed to deflection. The rest of the wing already
contributes through Wing. Drag, pitching moments, negative angles and reverse
flow are approximate. The existing area reference is 600 square feet.
The model's neutral clean peak is CL 1.56 near 30 degrees. The FlightLab stall
test reports a static 1g lift limit. Actual controllable minimum speed also
depends on trim, attitude, stability and control limits.

The wing force point is estimated at 0.85 ft aft of the origin, moved forward
from 4.56 ft to restore pitch trim authority. Flap KFactor is 0.53 and rudder
speed scaling follows the ailerons. The body wave-drag multipliers peak at
1.65 and end at 1.20. These are tuning choices. The jet solver blends installed
dry and augmented ratings as afterburner increases.

The [USAF Eagle fact sheet](https://www.144fw.ang.af.mil/Resources/Fact-Sheets/Display/Article/2944270/f-15-eagle/)
gives a family speed specification without matching test conditions. The
simulation reaches Mach 2.54 at 45,000 ft in the sampled grid. Neither that
result nor the roll rates establish flight-test accuracy. Priorities for further
validation include rotation and approach speeds, transonic drag, pitch response
and sustained turns. The simulator runway check uses only 24 percent pitch
after 90 m/s and measures passage above 8 m, not wheel separation.
