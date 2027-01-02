# Expert pilot qualification

Run `Sim2027.exe --scenario ExpertPilot.xml` from the repository root.
Press Enter to start. The lead is manual. The second P-51D starts at 120 m/s
and 3500 m MSL, turns right five degrees, climbs 10 m and requests 122 m/s.
It tracks absolute targets independently of the lead. This original cruise
fixture has no traffic awareness. There is no terrain avoidance, runway
search or automatic go-around. Author clear paths
with reachable targets. Test an arrival separately before combining traffic.

Add one direct child to a scenario vehicle and restart
the scenario. No vehicle change or asset cook is required.

```xml
<expertPilot airspeed="122" altitude="3510" heading="5"/>
```

* Fixed wings require `airspeed` in m/s TAS, greater than zero through 1500.
  This is a syntax limit. The pilot cannot guarantee the vehicle can reach it.
* `altitude` is metres MSL from -1000 through 100000. `heading` is degrees
  clockwise from north from 0 through 360. Both default to `current`.
* A configured startup hold, scenario autopilot, recovery or legacy air target
  conflicts with this controller. Duplicate controllers and unknown fields fail.
* The normal hold switch releases authority. Re-engaging captures the current
  altitude and heading and retains the configured speed. Active route
  guidance resumes on the current leg.

## Closed course

Run `Sim2027.exe --scenario ExpertCourse.xml` and press Enter.
The scenario uses the ArmoredCar, R44 and F14B assets. A parked expert
vehicle settles on its suspension before starting. It is then free to move.
Ground starts and landing routes are authored in scenario XML. The drone
inspector edits a different controller.

The two F-14Bs use separate KSLC runways. The departure starts on 35
and follows two waypoints. The arrival starts aligned with 34L, gear
and flaps deployed. The landing point is a guidance reference, not a
guaranteed touchdown location. The aircraft must have room to stop.

* Fixed wings use `airspeed`. For parked starts specify a running takeoff
  profile, a higher `altitude` and positive `rotateSpeed` in m/s TAS up to
  the desired airspeed. Align the vehicle with the runway before starting.
* Helicopters use `groundSpeed` (0–100 m/s) and an optional MSL altitude.
  Ground starts require a higher altitude. The starter and belt clutch
  sequence can take over a minute. The helicopter translates along the
  course while holding the assigned heading.
* Parked single-drive manual cars use `groundSpeed` and optional heading.
  The driver starts the motor, releases parking and selects first gear.
  Use low-speed courses within first gear. There is no road finding.
* Supply up to 64 `waypoint` children with required `east` and `north`
  offsets in metres from the initial vehicle position (200 km maximum
  radial distance). Aircraft waypoints require `altitude` in metres MSL.
  Capture depends on horizontal distance. The optional `radius` is in
  metres, greater than zero through 5000, default 150 for fixed wings
  and 3 otherwise. After the final waypoint cars brake, helicopters
  request zero speed and fixed wings continue on the last heading.
* Aircraft can end with a `land` child using the same horizontal fields
  and no altitude. Supply a clear, level surface. Fixed wings need an
  aligned approach at a suitable speed and unobstructed rollout distance.
  Rotorcraft descend inside the capture circle.

The controller observes exact simulated motion at the physics step.
Flight demands pass through normal damage, actuation and vehicle processing.
The fixed-wing power integrator uses the
existing checkpointed hold lever (`collective`). The last observation and
command are transient telemetry. Human perception and delay are not modeled.
Session format 22 stores each chase pilot's decision stream and approach state.
Format 21 adds chase timing and evader turn state. Format 20
adds the last gate errors to the format 19 pilot memory,
decision timing and course scores. Older saves remain readable.
Keep the original scenario available on resume.

## Objectives in World Editor

Select an airborne fixed-wing aircraft in the scenario Inspector. Choose
**Add expert pilot** on a vehicle without an active drone configuration,
profile hold or recovery assignment. Set true airspeed, choose the objective
and adjust Caution and Commitment. **Create circular patrol** fills an empty
route with 16 points scaled to the aircraft's speed. Check the entire circuit
for terrain and other traffic. Save and restart the scenario to fly it.

Run `Sim2027.exe --scenario PilotPatrol.xml` for a complete example. Press
Enter and cycle follow views with F5. The status line shows the current skill.

```xml
<expertPilot objective="escort" subject="Lead" airspeed="120"
             caution="0.6" commitment="0.8"/>
```

* `objective` accepts `route`, `escort` or `patrol`. Any objective or motivation
  attribute opts an airborne fixed wing into reasoning. Without them the
  existing expert cruise and course logic stays unchanged. A route with
  a final landing retains its dedicated approach controller.
* Route follows authored points once or holds heading and altitude without
  points. Patrol repeats at least two waypoints. Escort requires `subject`,
  another airborne aircraft's ID, and aims for a trailing position 200–300 m
  behind it. Patrol and escort reject a final landing.
* `caution` and `commitment` are dimensionless values from 0 through 1,
  default 0.5. Caution increases spacing and the preference to conserve
  power. Commitment raises the value of continuing the assignment.
  A preference for the current skill discourages repeated switching.
* Every 0.2 simulated seconds the scene samples all pilots before stepping
  any of them. The simplified visual model uses a 240-degree horizontal
  scan about the nose, capped at 6 km or the configured visibility,
  with sampled terrain occlusion. Nearby traffic within 120 m can be sensed
  in any direction. It does not simulate cloud occlusion, cockpit blind
  spots, lighting or individual sensor suites.
* On loss of contact, relative motion is extrapolated and confidence falls
  to zero over eight seconds. The pilot can fall back to its route earlier
  as confidence declines. Predicted close traffic within an eight-second
  horizon takes priority over the mission. The separation maneuver is a
  limited turn and climb response, not guaranteed collision avoidance.
  Conserve uses modeled engine health to reduce climb and acceleration
  demands. It does not select an emergency airport.

## Two-pilot pursuit and evasion

Run `Sim2027.exe --scenario PilotPursuit.xml` for an interactive spectator
match or `Sim2027.exe --pilot-competition PilotPursuit.xml` to produce a
take without opening a window. Open a take with **Live > Open recording**
or `WorldEditor.exe --playback "absolute path to the .simrec file"`.
The editor also accepts `--recording-test` with a take path to exercise
rendering and reverse seeks. Relative paths resolve from the project root.

Assign one airborne wing `objective="pursue"` and the other
`objective="evade"`. Each requires the other vehicle's ID as `subject`
and a nominal `airspeed` in m/s. Omit waypoints, landing, local pilot
occupancy and the precision course flag. These paired roles are authored
in scenario XML. The chase uses a simulated exercise transponder with
the same all-around 6 km range and sampled terrain checks for both pilots.
Both receive relative motion updates at 5 Hz. Their ordinary control,
damage and actuator processing remains active.

The pursuer estimates bearing rate from relative horizontal motion and
requests bank early. Extra bank authority tapers off below nominal speed.
Throttle responds to the range projected five seconds ahead with an
additional coasting allowance when Blue is both faster and closing.
The allowance is excess speed squared divided by twice an assumed
deceleration (4.5 m/s² for direct jet controls and 2.5 m/s² otherwise).
These are pilot estimates used to request throttle. Actual acceleration
comes from the vehicle and environment. Direct jet control uses the same
capability check as the flight hold pitch loop. The pursuer gives its
integrated pitch correction more authority on those surfaces.
The desired
spacing is 375 minus 50 times the existing unitless commitment (0 to 1,
default 0.5), in metres. With excess airspeed and a projected close pass
the pilot aims behind the contact to lengthen the path. All changes go
through the usual stick and throttle commands.

Run `python tools/diagnostics/pursuit_trials.py MyTrial` from the workspace
after building Release. This creates seven starts from PilotPursuit.xml
and writes each XML, verified tape, log and WorldEditor launcher to a new
`recordings/Competitions/MyTrial` directory. Use a fresh name for each run.
An optional second argument (integer seed) samples Blue's commitment once
per scenario in [0.2, 1]. Omit it for matched comparisons. The XML retains
the sampled value so playback and restarts require no random state.

Inside 550 m the evader chooses a turn offset that reduces the initial
heading change, alternating on near ties. It eases off the turn as separation
opens. During the break the requested speed is nominal airspeed times
(1.18 + 0.14 times commitment), subject to the normal throttle and aircraft
response. Beyond 680 m it returns to nominal speed. The referee measures 3D
separation after both updates and awards time per the
[review guide](../user/Recording-and-Playback.md). Scores are compared
to the nearest tenth of a second. There is no weapons operation. This is
an asymmetric exercise, so a single result cannot rank overall pilot skill.

### Aircraft proficiency

Run `python tools/diagnostics/proficiency_trials.py ProficiencyBefore`
with a Release build. An optional second argument names a specific executable.
Repeat under a fresh directory name after tuning, then run
`python tools/diagnostics/proficiency_report.py ProficiencyBefore ProficiencyFinal`.
Additional series between these two names appear in the CSV. The image compares
the first and last series. The report verifies XML equality for every pair.

Each series comprises 72 unarmed, 120-second flights. The P-51 and P-38 start
at 120 m/s and 3500 m MSL. The F-16 and F-15D start at 205 m/s and 4500 m MSL.
These reference conditions apply to Gold. Blue starts level and aligned at
350 m, 150 m higher and 20 m/s faster crossing at 750 m, or 150 m lower
and 15 m/s slower trailing at 1500 m. Each group includes both same-aircraft
pairings and both mixed directions. The pilot pairings are balanced/balanced,
assertive/cautious and cautious/assertive. Decision seeds are omitted to
isolate the controller and starting conditions.

The two `Flight` lines per chapter follow scenario order. Values are minimum
and maximum TAS in m/s, minimum and maximum metres MSL, seconds commanding
at least 99% throttle, and maximum absolute bank in degrees sampled at 60 Hz.
Compare aircraft within the same speed group, role, profile and trait pair.
The report measures performance on these starts only.

### Reproducible pilot choices

An airborne chase pilot can opt into variation with an integer
`decisionSeed` from 1 through 2147483647. Omit it to preserve the standard
controller. Set it independently on each pilot and reload the scenario.

```xml
<expertPilot objective="pursue" subject="Gold" airspeed="120"
             commitment="0.795" caution="0.414" decisionSeed="1379315484"/>
```

On a visible observation inside 550 m the pilot draws a preference and holds
it until observing separation beyond 680 m. The pursuer varies requested
spacing by up to 20 m. The evader uses the preference for a near-tie in turn
direction, a turn offset variation up to 0.10 rad and a speed request variation
up to 2.5% of nominal. The referee, separation override and flight model stay
unchanged. Run `Sim2027.exe --pilot-reasoning-test` to check seed validation,
choice persistence and checkpoint continuation.

To sample cautious, balanced and assertive pilots independently in both seats,
run `python tools/diagnostics/range_trials.py PilotSeed17 --seed 17` from the
workspace. Each pilot gets one trait pair and one decision stream per flight.
Repeat with PilotSeed83 and 83. Use fresh directory names for subsequent runs.
Run `python tools/diagnostics/personality_report.py GoldRange PilotSeed17 PilotSeed83`
to compare against the previous Gold baseline. First entry measures reaching
180-500 m, separately from detection. Each excursion beyond 500 m after entry
counts as an escape. A later return to the band ends that recovery interval.
Completed recovery medians exclude unfinished intervals. The CSV includes both.

Use `python tools/diagnostics/range_trials.py PilotPairings --seed 17 --pairings`
to isolate trait changes at a fixed 200 m level start. This uses the midpoint of
each personality's trait ranges and the same two decision streams throughout.
Pairing filenames list Blue first and Gold second.

### Range qualification

From the workspace run `python tools/diagnostics/range_trials.py RangeA`.
An optional second argument selects a specific simulator executable. Repeat
with a new label after the controller change, then run
`python tools/diagnostics/range_report.py RangeA RangeB` with Pillow installed.
The report checks the revised controller's 5 km, 8 km and separation results
and writes RangeComparison.csv and RangeHeatmap.png in recordings/Competitions.

The twelve nominal slant ranges use local scenario coordinates. Actual separation
can differ by a few metres after geographic placement. The four profiles
combine speed, altitude, bearing, course and personality, so compare builds
within each cell. Gold retains the same pilot settings throughout.
The pursuer increases requested speed along its assigned heading after one
second without contact in route mode. With contact, the extra speed allowance
depends on projected distance and diminishes in banked turns.

Starts from 3 km use `--pilot-competition file.xml --six-minutes`. Each
two-minute recording resets the referee while flight and pilot state continue.
Open the numbered chapters in order. CSV times span the whole flight.
Blank seen or first times indicate no contact or no entry into the scoring
band respectively. Scoring can begin before the first 5 Hz observation.
Retention measures time in band after first entry. Exits include crossing
either boundary. TAS is in m/s and altitude is in metres MSL.

For evader comparisons use `python tools/diagnostics/range_report.py RangeAfter GoldRange gold`.
GoldComparison.csv includes total Gold seconds and estimated seconds clear
after first entry. GoldHeatmap.png divides the latter by the remaining flight
time. The 100 m starts begin in neutral spacing. All other matrix starts
begin in or above the band. The three flights without contact contribute to
overall scores but have no post-entry percentage.

## Two-pilot precision exercise

Run `Sim2027.exe --scenario PilotChallenge.xml`. Both aircraft fly as AI
participants. Press Enter to begin, then F5 to follow either aircraft.
The status line shows gate counts, points and the result.

The scenario root flag `precisionCourse="1"` requires a spectator and two
explicit route objectives with equal nonzero gate counts and no landing.
The author supplies comparable lanes, speeds and vehicles. On first entry
into each horizontal gate, award 100 points minus the absolute altitude
error in metres and twice the absolute true airspeed error in m/s. Round
to the nearest point and clamp at zero. At completion or 120 simulated
seconds, more gates wins, then higher total score. Equal scores at equal
gate counts are a draw. The stock lanes are identical relative to each
starting point. The referee never changes flight dynamics.

The referee checks the result after both participants finish each update.
**PilotSpacing.xml** starts the same two Mustangs 110 m apart with different
caution settings. Scores measure gate precision only. They do not grade
proximity or establish overall pilot skill.

For a recorded unattended match from the repository root run
`build\Release\Sim2027.exe --pilot-competition PilotSpacing.xml`.
Omit the filename for PilotChallenge.xml. The runner uses 60 simulation
updates per second and the same recording path as the desktop match.
It writes a unique file in `recordings/Competitions`, reopens it, visits
the event frames, compares the result with the live referee and rewinds.
Interactive recording locations and review controls are in
[Recording and playback](../user/Recording-and-Playback.md).

Automatic takes sample at up to 30 Hz plus event frames. Competition frames
append a tagged PAI1 (precision) or PAI2 (pursuit) record after the normal SIMREC04 payloads. Existing
noncompetition frames keep their layout. Event bits 8, 16 and 32 indicate
gate passage or scoring range change, decision change and finish. Events on the same sample share an
index entry. Each sample stores both standings and decision summaries so
arbitrary seeks require no prior frames or re-execution of pilot logic.

Run `Sim2027.exe --resume-test` for the scenario check and automated
trim and step-response measurements. The P-51D and F-16 runs print trim,
true airspeed, heading, altitude and power at ten-second intervals.
Each run records normalized demands and replays them on an independent
session at the manual control boundary after device mapping. This checks
rigid-body motion, not hardware bindings or pilot reaction time.
The course checks the driver stop, helicopter lift and landing, fighter
departure, waypoint capture, arrival impact speeds and rollout. A separate
P-51D trial injects a level-one engine fault after cruise stabilizes and
checks the initial power response over ten seconds.
