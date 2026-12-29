# P-51D calibration

From the Sim2027 root run `python apps/FlightLab/p51_calibration.py` after a Release build.
It tests the default P51 variant and prints CSV. The limits of 8 mph, 125 ft/min,
3 mph stall and 0.6 seconds per roll are regression tolerances chosen for this fit.
They do not describe historical measurement accuracy.

## Conditions

[Wright Field 44-15342](https://www.wwiiaircraftperformance.org/mustang/p51d-15342.html)
provides the clean emergency power runs, 3000 rpm and up to 67 inHg.
Use standard atmosphere. Speed is true mph. Climb uses excess power at the listed
indicated mph converted to KIAS. Each point starts at its reported gross weight.
The estimated operating mass of 8510 lb includes crew, ammunition and oil.
With 1100 lb wing fuel and 150 lb fuselage fuel this gives 9760 lb.
FlightLab sets total fuel fraction (77.45% here), without matching tank distribution.
Full tanks give 10124 lb.

[Operating instructions](https://data.ntsb.gov/Docket/Document/docBLOB?FileExtension=.PDF&FileName=P51D+Normal+Operating+Instructions-Master.PDF&ID=40206631#page=2)
supply the 9500 lb power-off stall speeds. FlightLab estimates the 1g lift limit at sea level.
[Comparative test, Table III](https://wwiiaircraftperformance.com/com/others/endingtheargument.html)
supplies approximate roll targets for a different Mustang. Measure absolute bank travel
to 360 degrees at 200 KIAS and 10000 ft starting at 9760 lb. A held aileron command
without pilot coordination can lose altitude. The measured directional asymmetry is reversed.

## Tuning

The optional TurboPistonEngine PowerSchedule interpolates between Rating rows in feet
and between LowDynamicPa and HighDynamicPa using axial dynamic pressure.
LowHP and HighHP represent effective installed power at rated RPM. LowInHg and
HighInHg limit boost. The blower shift is approximated between 15800 and 16000 ft.
Climb power absorbs propeller and installation errors (1595 effective hp at sea
level versus 1780 chart hp). Fuel flow is approximate. Do not infer engine bench
performance, cruise economy or shift transients from this fit.

The panel model uses the wing and incremental aileron polars included in Airfoils.
The elevator and vertical tail use symmetric estimates. LiftScale is 1.145 to fit the
measured stall. RollAuthority is a deflection multiplier of 0.68. Recheck both stall configurations
after lift edits. Recheck speed and climb together after drag or propulsion edits.
The fitted range ends at 35000 ft. Pitch response, buffet and spins remain uncalibrated.
