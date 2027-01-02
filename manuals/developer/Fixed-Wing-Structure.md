# Fixed-wing structural inventory

This inventory covers the five armed fixed-wing aircraft. Counts come from
the Release loader's resolved vehicle report and cooked index. For each
aircraft the inspection joined the native XML axis sections to their
animation nodes and counted opaque triangles in the corresponding batches.
Pivot totals include cockpit objects and synthetic nodes created during
the wing cook. Part counts refer to assemblies with independent failure
states. A detached outer panel can carry several animated control meshes.

| Aircraft | Pivots | Batches | Physics panels | Separation enabled |
|---|---:|---:|---:|---|
| P-51D | 67 | 72 | 7 | 14 parts |
| P-38 | 78 | 86 | 0, aggregate flight model | 16 parts |
| F-14B | 169 | 169 | 15 | 6 parts |
| F-15D | 115 | 124 | 10 | 18 parts |
| F-16 | 98 | 107 | 12 | 12 parts |

## Reference aircraft

The Mustang has root-level aileronLeft and aileronRight nodes with
295 and 302 triangles respectively. Their section indices into the
aerodynamic panel array are 4 and 5. The elevator (2,039 triangles),
rudder (2,530) and two flap nodes (81 each) are also independent.
The flap sections act on the main wing panels. Removing a flap must
preserve the rest of that wing's aerodynamic area.

The Lightning's LeftAileron and RightAileron sections drive p38aileronG
and p38aileronD (236 triangles each). The existing solver averages the
two control contributions. Leaving the disconnected input at zero in that
average retains the surviving side's share of control. The elevator
p38profondeur (1,620), twin rudders p38directionG/D (682 each) and inner
and outer flap pairs p38voletG1/D1 (10 each) and G2/D2 (32 each) are
separate. The two rudders share a flight-control channel.

## Jet airframes

Start a scenario with `build\Release\Sim2027.exe --scenario TomcatWingBreakup.xml`.
Use F2 to follow the aircraft. Each jet demonstration starts with level 3
damage to the left outer wing. The fault progresses under airflow.

| Scenario | Independent assemblies | Cut from centerline in the original mesh | Lost area on the selected panel |
|---|---|---:|---:|
| TomcatWingBreakup.xml | Two outer wings, two stabilators and two rudders | 6.12 m | 33.6% |
| EagleWingBreakup.xml | Two outer wings, paired ailerons, flaps, rudders and stabilators, eight gear doors | 3.80 m | 19% |
| FalconWingBreakup.xml | Two outer wings, paired ailerons, flaps and stabilators, one rudder, three gear doors | 3.58 m | 95% |

The F-15D loses part of a main panel and releases the corresponding
aileron. On the F-16, the outer panels are separate from the inner
panels. The 95% loss applies to one outer panel only. Its aileron shares
that panel, so losing the aileron alone removes its travel while retaining
the panel. The leading-edge slat is split at the same station as the skin.

### Variable sweep

The Tomcat cook partitions WingL and WingR in their forward position.
Each cut, crease strip and rib remains under its original sweep pivot.
The cook also splits the flaps, brows, slats and spoilers at the same
station. Outboard portions follow their original animation sections until
release.

Each rudder uses two leaves of the same rotating section. Both leaves
share the same pivot and rotation axis within the mesh export tolerance.
A hit on either leaf damages that rudder. Both leaves separate together
as one body and the opposite rudder retains its own yaw panel.

The release transform includes sweep about the moving wing's hinge.
The remaining wing and its exposed rib can continue sweeping independently
of the detached tip. The ground contact moves to the cut before the hinge
transform. Separation disables the corresponding outboard spoiler panel.
The 33.6% fraction comes from the projected triangle area of the wing and
its controls on either side of the cut. The 130 kg outer wing,
90 kg stabilator and 27 kg rudder masses are estimates constrained by the airframe's
existing inertia budget.

The detached panel stores each moving control's rotation and translation
relative to the wing at separation. Subsequent actuator changes only
move the surviving inboard sections. Older version 13 saves have no
frozen transforms, so their detached controls load in neutral.
Control meshes use the outer panel slope across the crease region, so their
edges can diverge slightly from the locally wrinkled skin. The damage test
exercises both wings at 20°, 44° and 68° sweep, checks deformed skin hits
and ground contacts, then returns the parent to forward sweep after release.

## Outer wings and movable parts

Launch MustangWingBreakup.xml or LightningWingBreakup.xml in exterior
view. The Mustang loses its port outer wing and the Lightning its
starboard one. Each frees the same-side aileron as a second body.
The Mustang reduces the remaining main panel area. Outboard ground
contacts move inboard to the cut plane. The Lightning scales
aggregate lift and shifts the center of lift toward the surviving wing.
Flap failure removes control travel while retaining wing area. Gear
doors can separate without removing the wheels. Both aircraft also
support elevator and rudder loss.

The geometry cook clips triangles in the undeformed body frame, interpolating
texture coordinates and normals. Across the first 42 cm outboard of each
cut, six strips share displaced edges. A quadratic rise transitions to a
straight outer panel. The slope increases with the square of damage and
a local crease grows above 35 percent damage. The attached aileron
follows the outer slope. Hit tests invert the same shear used for drawing.
Snapshots reconstruct these transforms from existing surface damage.

On release, a two-sided rib follows the sampled skin envelope. Irregular
curled skin strips, recessed rib openings and two twisted I-section spar
ends become visible on both fracture faces. A brief spray of loose
fragments inherits the velocity at the break. These details are
illustrative. The openings have a continuous collision backing.
Detached wings retain their final bend. Run the geometry cook again
when packaging older installations. An older cooked wing without strips
uses a single slope and retains its original rib geometry.

## Structural response

The range computes impact velocity relative to the translating and
rotating aircraft at the hit point. The response combines 35 percent
of squared speed with 65 percent of squared normal speed, normalized
at 850 m/s and capped at 1.4. This scalar affects aircraft condition
and hit effects. Scripted component faults retain their authored levels.
Outer skin severity scales inversely with one plus the square root of
span times chord in metres, bounded to 0.15–0.65. Split control pieces
pass 35 percent of that severity to the outboard assembly. These are
simulation tuning values, independent of ammunition expenditure mass.

The air load on a loose part depends on local air density, air-relative
velocity, rotation of the aircraft and flow normal to the part. The
failure rate is bounded. An intact surface cannot break from this
calculation alone. Adjacent punctures in the same assembly interact
within a quarter chord, clamped to 8–35 cm, using the existing history
of up to 128 marks. Damage to removable controls is local. A flap passes
15 percent of hit severity to its wing zone, an outer wing 45 percent.
A hit on a gear door no longer triggers an engine failure or oil smoke.

For panel aircraft the solver sums the projected lift directions of
the creased strips and outer skin, then recomputes the pressure center
in the original wing frame before sweep. The P-38 aggregate model
uses the lost first moment to shift lift and the surviving effective
span to update induced drag. All calculations start from the original
aircraft definition, so repeating the same state cannot compound losses.

## Motion and limitations

The damage solver displaces the trailing edge by a linear shear in the
node frame and reduces commanded travel. The mesh draw and inverse
collision transform use the same bend. A separated piece reuses its
original vertices, material and attached punctures. Its rigid body
starts with the parent's translational and rotational point velocity.
An offset pressure force, drag, gravity and angular damping move it.
Contact uses the moving centroid. The piece retires on its first detected
terrain, water or mapped building contact or after 90 seconds.

Mass and diagonal inertia follow a rectangular plate approximation.
The remaining first moment corrects the resultant torque about the
shifted center of gravity. The visual model retains its original datum.
Dimensions, release timing and loads are illustrative. There is no
finite-element analysis, arbitrary fracture propagation, internal systems model,
terrain bounce or severing of entire wings.

Run `--damage-test` for contact and release checks, `--gun-view` for
the buckle, separation and fracture captures, `--resume-test` for continuation and
`--recording-test` for rewind. See the [vehicle reference](../reference/NativeVehicle.md#separable-ailerons)
for authoring and launch instructions.
