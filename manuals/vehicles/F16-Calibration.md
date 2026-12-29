# F-16C first envelope calibration

Sim2027 Release / FlightLab / clean aircraft / standard atmosphere. Speeds are true mph except where marked. All results are simulation predictions. The pre-calibration .veh is preserved as build/f16-calibration/initial.xml.

## What changed

The main panel's Cd 0.045 and K 0.17 previously doubled as aircraft defaults on top of individual polar drag. Explicit residual Cd0 0.012 and induced factor 0.085 now account for the existing panel contributions. Wave multipliers are 4.0 at Mach 1.08 and 3.65 at Mach 2.05, relative to the smaller residual term. The complete high-altitude and Mach thrust schedules now match Engines/F110-GE-129.thrust.json. Static dry and augmented ratings are unchanged.

Roll and pitch effectiveness are provisionally 1.15 and 1.10. The flight computer blends rate demand with normal acceleration feedback as gear retracts, schedules push-over feedback with equivalent speed, and bounds pitch-rate demand using speed and requested acceleration. Limits act through surface commands. FlightLab now supplies gear position to that same logic. No attitude or velocity correction was added.

## Results

| Half fuel test | Before | Calibrated |
|---|---:|---:|
| Peak full-power Mach, 0 to 55,000 ft in 2,500 ft steps | 2.275 | 2.009 |
| Sea level maximum Mach | 1.023 | 1.11 |
| Best sampled lift/drag at 10,000 ft, 175 to 625 mph | 4.87 | 11.08 |
| Maximum speed solutions | 22/23 | 23/23 |
| Clean trim solutions | 19/19 | 19/19 |
| Sea level approach trim, gear down and full flaps, 150 to 220 mph | 8/8 | 8/8 |
| Steady full-power climb solutions at 10,000 ft | 3/9 | 1/9 |

The 90 pitch cases combine sea level, 10,000 and 30,000 ft, 20/50/100 percent fuel, 250/400/550/700/825 mph, and both full-stick directions. Hold two seconds then release for three seconds. The 88 valid histories ranged from -2.94 to +8.55 G. Both directions at 30,000 ft, 250 mph and full fuel failed initial trim. This is not proof of a stall boundary. The five-second airborne start ended at 0.999 G. Existing short direct and controlled rate checks and simulator dynamics tests passed.

## Reference quality and open work

The [USAF overview](https://www.af.mil/About-Us/Fact-Sheets/Display/Article/104505/f-16-fighting-falcon/) gives a broad Mach 2 reference. [Aircraft design notes, figure 7](https://thiagopurdue.github.io/AAE451_Advanced_Design_Notes/drag-polar/) indicate approximately 11 for subsonic maximum lift/drag. [Published simulator guidance](https://assets.chucksguides.com/aircraft/dcs/f-16cm/b7d7a3b5719ee620c1967688064faf1e/666.page.html) informed clean control targets. These are calibration anchors, not independent validation. The bundled chart describes the F-16/79 with different propulsion and loading and was excluded.

Only the 650 mph point converged in the steady climb sweep at 10,000 ft. At 250 through 600 mph inspect thrust-to-weight, drag and solver residuals before drawing conclusions. The nine valid energy points estimate excess power at level trim, not steady vertical velocity. Do not interpret invalid rows as zero performance. Further work should prioritize measured installed thrust and acceleration data, high-alpha trim, landing drag, sustained turns and pilot handling feedback. No real flight manual envelope or certification is implied.

Run python apps/FlightLab/f16_calibration.py and python apps/FlightLab/f16_checks.py from .. Raw tables are under build/f16-calibration. Valid=0 marks unresolved cases.