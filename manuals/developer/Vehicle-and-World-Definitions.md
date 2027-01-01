# Vehicle and world definitions in Sim2027

**Implementation update.** The audit below records the pre-P0 baseline. [Native vehicle definitions](../reference/NativeVehicle.md) describes current validation, explicit sound and expedition settings, and compatibility fallbacks. Truman now declares its Marine category and World Editor uses deck capability for framing. The broader roadmap remains prospective.

## Decision

Prioritize the ability to **add another example of an existing capability without rebuilding Sim2027**. Start with vehicle identity, diagnostics and regional scenery. Keep new physics, flight computers, surface algorithms and rendering techniques in reviewed native code. Defer a general scripting language, binary plugin interface and fully user-defined solar systems.

The distinction that matters is between a new instance and a new behavior. A different six-wheel rover, an airport and another island should be ordinary content projects. A new tire model, a new guidance computer and the first deformable terrain system are engine projects. The first implementation of a capability can be specialized. It should still have explicit inputs, a way to select it and a test that demonstrates what it does.

### Scope and evidence

Working-tree review including local P38 and planetary work. I parsed XML and traced loaders, simulation, editor and rendering paths. This is a static audit. Counts describe authored inputs, not successful flights, validated assets or release contents. Paths and symbols below refer to this checkout. The legacy [schema inventory](../reference/VehicleSchema.md) describes the earlier C# model. Treat the current readers and consumers as the implementation of record.

| Local input | Observed | Interpretation |
|---|---:|---|
| vehicles/*/*.veh | 14 in 13 folders | XML, including two ArmoredCar variants and an untracked P38 |
| vehicles/*/vehicle.xml | 8 | Seven XML-only folders. F15D also has a .veh which wins normal folder resolution |
| scenarios/*.xml | 17 | Session compositions |
| airports/*/Airport.xml | 9 | Discoverable airport definitions |
| Body / surfaceSites | 19 bodies / 16 site rows | Different sets. Some bodies have multiple sites, others have orbital views, Earth/Moon/Mars have separate paths |
| WorldEntries.txt | 2 saved rows | Additional destinations, alongside compiled presets |

Keep four layers distinct during design and support. A definition describes intent. An asset supplies samples or geometry. A cooked resource is a derived representation designed for loading. The executable determines what any of these mean. A writable binary map on disk does not by itself give an author a supported way to register another map.

## Vehicle path from folder to forces

1. [vehicles.h](../../src/vehicles/vehicles.h) scans immediate vehicle directories, sorts .veh files, promotes a marked default and retains the folder ID. Multiple definitions also receive folder/filename IDs including the default. The [launcher](../../apps/Sim2027/launcher.h) aliases that duplicate. Adding a second definition can change the meaning of an old folder reference if the default changes. An explicit .veh path loads directly.
2. [startInfo](../../src/vehicles/vehicle_start.h) reads name, category, liveries and startup metadata separately. It infers ground starts from airfoils/rotors and recognizes some profile names when Environment is absent. The launcher assigns demo groups by ID and moves Truman to Marine. A UI category does not select a physics solver.
3. The compact vehicle.xml v1 reader handles wing, rotor, car, space and passive bodies with its own vocabulary. Trainer, Jet, Fanjet, Helicopter, Roadster, Explorer and Pontoon use this route. Editing F15D/vehicle.xml can appear ineffective because folder loading picks f15c_all.veh. Keep this small format useful for labs and fixtures. Avoid implementing every full vehicle feature twice.
4. For .veh, [loadNative and assemble](../../src/vehicles/loading/native_vehicle.h#L406) read the element tree into model specifications and a runtime rig. Motor types, links, airfoils, hulls and explicit selectors govern dispatch. [prepareVehicle](../../src/simulation/loader.cpp) resolves mesh, material, seat and node information. Geometry can supply physical reference dimensions and contacts. A visual re-export can therefore affect handling. The [editor](../user/VehicleEditor.md) can preview geometry without validating a flight model.
5. [Session](../../src/vehicles/drive.h) combines the model, start state, terrain and atmosphere. [systems.cpp](../../src/simulation/systems.cpp) updates controls and systems. [dynamics.cpp](../../src/simulation/dynamics/dynamics.cpp) computes forces using environment and model state, including separate panel and simpler aerodynamic paths. Animation and instruments consume rig state. Test both the commanded force and visible mechanism.

### Fleet evidence

The three numbers are wheel elements, operator positions and startup profiles in the file. They measure declarations. An operator position need not have an independent control system.

| Definition | Counts | Authored differences | Where behavior comes from |
|---|---|---|---|
| ArmoredCar / ArmoredCarEV | 4/1/1 each | Piston versus electric, transmission, wheel links, RoadDynamics | [car loader](../../src/vehicles/loading/car_loader.inl) and [automobile](../../src/simulation/ground/automobile.h). This is the best existing variant example |
| Bavaria / CorvetteC6 | 4/1/0 each | Piston drivetrains, chassis, mirrors, road parameters | Shared vehicle mechanics, model-specific audio selection |
| Kestrel | 6/1/1 | Electric, steering and drive links | Shared rover mechanics plus a name-dependent environmental adjustment described below |
| F14B | 4/4/3 | Two advanced turbofans, surfaces, controls, HUD bindings | F14SweepGoverner is a recognized legacy token with an implemented schedule |
| F15D | 3/1/0 | Two turbofans, aerodynamic panels and thrust curves | Shared turbine and panel code |
| F16 | 3/1/2 | One turbofan, FlyByWire selector and arguments | Compiled control law, named control groups and display behavior |
| P51 / P38 | 3/2/4 and 3/1/0 | One versus two TurboPistonEngine elements, tanks, propeller and airfoil definitions | [prop loader](../../src/vehicles/loading/prop_loader.inl) and [propulsion](../../src/simulation/propulsion/propeller.inl). Twin-engine declarations alone do not prove asymmetric flight or cockpit fidelity |
| R44 / AH64 | 0/1/0 and 3/2/3 | Piston with rotor links versus two turboshafts, rotor definitions and ground gear | [rotor loader](../../src/vehicles/loading/rotor_loader.inl), blade integration and hover trim. Current shaft recognition requires exactly two turboshafts and one linked transmission |
| Truman | 0/22/1 | MarinePropeller, buoyancy, surface and ship detail data | [buoyancy](../../src/simulation/marine/buoyancy.inl), [deck mesh](../../src/vehicles/carrier/deck_mesh.inl), deck operations, helm and visibility code |
| Raceta | 0/11/2 | Two rockets, inertia, seats, lights, actuators and display materials | FlightSystem=Raceta takes an early assembly path. [Cruiser code](../../src/vehicles/raceta/raceta.inl) owns behavior. RocketEngine alone cannot create an arbitrary new native rocket architecture |

### Which edits work and where the boundary leaks

* **Tuning.** FlightDynamics accepts a checked set of coefficients. RoadDynamics, contact stiffness, damping, friction, gear ratios, engine limits and propeller settings feed existing models. Jet altitude and Mach multipliers are read from ordered XML tables in [native_vehicle.h](../../src/vehicles/loading/native_vehicle.h#L662). The presence of Engines/*.thrust.json beside a vehicle does not establish a live override. Trace exported values back to the .veh before calibrating. Keep unit conversions explicit. Raceta alone illustrates pounds to kilograms, pounds-force to newtons and axis remapping.
* **Binding.** Commands, group links, scalers, actuators, startup profiles and supported instrument sources are data. The source list is finite. Unknown motors throw, while an unsupported group source can print “Inactive PCFS source” and continue. F16 looks for a particular CustomForce string and groups named Ailerons, Stabilators and Rudder. This is a built-in adapter, not dynamic loading of an arbitrary class. Wing area selection also uses Role and name heuristics. Give new authors explicit roles and preserve older spellings through import aliases. Do not claim support for Weapons or every legacy field from XML presence alone.
* **Presentation.** Mesh and livery references, glass node sets, material parameters, mirrors and operator locations are good data. Lens rendering, rotating blades, HUD symbology, Raceta synthetic vision and carrier occlusion remain algorithms. RacetaMFD, RacetaNavMFD and AirlockController map to specific display slots in loader.cpp. Expose display type, target material, inputs and layout independently of the code that draws it.
* **Identity changes physics.** [drive.h](../../src/vehicles/drive.h#L178) checks the ID stem Kestrel and electric drive. On Titan it multiplies peak and powerKW by 1.25 and sets slip allowance to 0.65. Across worlds it scales springs and bars by min(1, 0.64 × local gravity / Titan gravity), dampers by its square root. A renamed copy can lose all of this. Declare the opt-in suspension policy, reference gravity, limits and power profile. Keep the scaling algorithm in C++. Review whether the extra power is a vehicle mode or a scenario aid before extending it to other rovers.
* **Identity changes sound.** [sim_sound.h](../../src/audio/sim_sound.h#L163) selects Corvette, Bavaria, ArmoredCar, R44 and fighter behavior by name. Corvette already has external mix gains. Separate bank selection, samples, looping, RPM/gain curves and insulation settings from DSP and synthesis. Give cloned vehicles a portable bank reference. Distinguish these runtime checks from the many legitimate model names in test commands.
* **Shipping.** [The cooker](../../installer/cook_vehicles.py) invokes --check-vehicle, collects caches and packages rig buffers. [resource.h](../../src/vehicles/loading/resource.h) supports cooked geometry. The [vehicle cache](../../src/vehicles/loading/vehicle_cache.h) is a derived optimization. Local discovery, editor source access and release packaging are separate capabilities. Document which changes invalidate a cook and provide a redistributable example with cleared assets.

## World path from destination to visible and physical surface

**Body → coverage → destination → scenario** are separate choices. [session.h](../../src/world/session.h) defines Body, names, radii, site slots, gravity, height decoding, material numbers, atmosphere classification and preset destinations. [world_entries.h](../../src/world/world_entries.h) accepts additional camera locations on eligible bodies using numeric body IDs. Reordering the enum risks changing old saves. The [Truman scenario](../../scenarios/Truman.xml) selects Oahu, a swell, a floating ship, the pilot and a Tomcat on Cat1. It composes working systems. It cannot define catapult mechanics or the Oahu survey.

| Layer | Current inputs | Compiled decisions and implications |
|---|---|---|
| Elevation | [world.h](../../src/world/world.h) reads numbered .bin patches for Earth, Moon and Mars, Earth base.bin and slc.bin, lunar/Mars overview and site data, optional relief and Mars delta | Grid indexing, dimensions, interpolation, local coverage, fallbacks and derived basin maps live in code. Replacing compatible samples differs from adding coverage with another projection |
| Earth imagery | earth.rgba, west.rgba, slc.rgba, basin.rgba, aerial.rgba, provo.bc7 | Dimensions, texture slots, mip choices and Utah/Hawaii residency transitions are explicit in [world.h](../../src/world/world.h#L299). A new filename has no automatic binding |
| Hawaii | [hawaii.h](../../src/world/scenery/hawaii.h) consumes index.bin, terrain.bin, satellite and optional airport BC7 | Sparse 1/12-degree pages, a 312×144 index, 904-wide DEM pages and seven airport image slices are implementation contracts. Preserve shared CPU/GPU footprints and border samples |
| Roads and buildings | roads.bin, roadside.bin, street pages, roof masks, streetlights, Utah and island building records | [roads.h](../../src/world/scenery/roads.h) fixes six geographic layouts and folders. [airfield_lights.inl](../../src/world/airports/airfield_lights.inl) selects city records. Mesh/material generation, masks, lights and road contact queries require coordinated registration |
| Airports | [airport catalog](../../src/world/airports/airport_catalog.inl) scans airports/*/Airport.xml, references Scenery.txt and supports Ground.bin via GroundMap | Sorted spatial lookup, paving and lighting are implemented. An additional compatible airport can be discovered. Custom aerial insets and local clearance hacks do not follow automatically |
| Ground clutter | Density controls, tree atlas, road clearance, roof masks and airport information | [clutter.inl](../../src/rendering/clutter.inl) allocates bounded GPU buckets. [csPopulate](../../shaders/terrain/clutter.hlsli#L147) seeds geographic cells, selects persistent distant trees and rejects candidates. It also embeds Utah apron and city rectangles and island exceptions. Move exclusions to masks, retain deterministic sampling and draw limits |
| Contact material | surfaces.csv rectangles, airport and road queries | [drive.h](../../src/vehicles/drive.h#L243) checks Earth airport pavement first, then mapped compacted/paved roads, then last matching rectangle, default dirt. Elsewhere this function returns regolith for manual cars and rock otherwise. A texture or a visible rock alone establishes no tire or collision behavior |
| Water | [water_data.h](../../src/environment/ocean/water_data.h) uses banks, water, reservoirs and lake data. Scenario Water and [WaterLive.xml controls](../../src/input/water_controls.h) set sea conditions | Lake reconstruction, local elevation assumptions, wave sampling and hull response are code. Keep shoreline, water height, visual waves and buoyancy synchronized |
| Planetary detail | [planet_site.h](../../src/world/planetary/planet_site.h) references Copernicus and Meridian assets. [roaming.h](../../src/world/roaming.h) selects Mercury, Titan and Venus data. [Venus survey](../../src/world/venus_survey.h) adds material, stereo, reconstruction, regions and radar inputs | Site selection, projection, global fallback, landing and special shaders are coupled. [REG1](../../src/planetary/regions.h) is a useful local precedent for bounded georeferenced overlays. It is a byte material format, not a universal elevation loader |
| Atmospheric appearance | Scenario clouds and up to four airRegion elements, placement, presets, wind and command-line overrides | [weather.h](../../src/environment/weather.h) and [session.h](../../src/world/session.h#L355) validate settings. Atmospheric scattering, basin effects, orbital views and [Venus rendering](../../shaders/space/venus.hlsli) execute separately from aerodynamic density |
| Physical atmosphere | Body, height, geographic position, time and relevant weather state | [air()](../../src/simulation/dynamics/dynamics.h#L136) uses layered Earth air, exponential Mars/Titan profiles, a Venus column or vacuum. [drive.h](../../src/vehicles/drive.h#L73) applies Venus shear, Earth aircraft wind and Mars manual-car wind selectively. An appearance preset cannot create a new flight atmosphere |

The main risk is disagreement between consumers. A visually correct runway can still be bumpy or have dirt friction. A new settlement can duplicate procedural buildings. An editor preview can use a different elevation level from a landed vehicle. Make each layer specify which queries it affects. Require sampling tests at tile boundaries, overlapping coverage, level changes and missing data.

## What a third party could deliver

| Goal | Without simulator source changes today? | Remaining constraint |
|---|---|---|
| Livery, seats, tuning, new engine curve, variant or scenario | Generally yes | Existing bindings, valid geometry and tables, compatible startup and assets |
| New conventional airplane, helicopter or car | Conditional | Match a supported topology and control vocabulary. Custom cockpit logic, engine counts, named audio and special handling need separate review |
| New carrier or spacecraft | Partial | Reuse an existing model's assumptions. A clean-sheet flight computer, launch system or naval simulation needs code |
| New destination or compatible airport | Yes within existing coverage and formats | A destination gives no additional terrain resolution. Airport discovery does not reserve all clutter or imagery |
| New city with DEM, orthophoto, roads, buildings and vegetation | No general additive route | Existing binary slots can be regenerated with tools. Geographic registration, masks and shader assumptions still intervene |
| A new moon with known materials, or a different atmospheric chemistry | Requires code today | Aim to enable the first through profiles later. New physical laws, orbital integration and novel optics remain engineering work |

## Proposed architecture and priorities

### First release — make existing behavior portable and inspectable

1. Give each package and definition a stable namespaced ID, version, dependencies and explicit default variant. Retain folder IDs, numeric body IDs and old scenario references through a compatibility map. Detect duplicate IDs and ambiguous defaults. Add optional metadata alongside existing files only where needed. Keep a single authoritative copy of each parameter.
2. Build a resolved-definition view shared by the launcher, editors, labs and simulator. Show the selected file, inferred roles, active solvers, units, source of each override, unresolved links, cache state and dependencies. Extend --check-vehicle to report inactive controls and unsupported features in machine-readable form. Use errors for missing required capabilities and warnings for optional cosmetics. Preserve permissive import for historical files with visible diagnostics.
3. Move the Kestrel policy, sound-bank selection and launcher grouping into declarations first. Resolve legacy names once during import. Compare a renamed copy with the original on Earth and Titan. Compare forces, ride height, wheel slip, selected samples and startup state. Retain explicit selectors for F16 and Raceta until there is a real second implementation to generalize against.
4. Generate a supported-field reference from the actual readers and tests. Record type, unit, valid range, default, consumer and reload requirements. Include one working template per supported topology. A tag that parses but has no effect must be identifiable.

### Next — prove one independent scenery package

Use a small area outside existing special cases. Package a height tile, aerial image, short road, airport, a few buildings and a vegetation exclusion. Install alongside stock content without replacing any stock file. This is a stronger test than porting Utah first.

* Declare the parent body, bounds, coordinate system, longitude wrap, vertical datum, units, pixel-center convention, resolution, no-data value, priority, coverage mask, dependencies and asset versions. Compile source GIS data offline to a small set of supported grid and texture layouts. Avoid general map reprojection in frame loops.
* Build a spatial index and bounded resident page tables. Resolve coverage once for CPU queries and GPU uploads. Preserve independent imagery and elevation resolution. Use explicit replacement or offset semantics for height, cutouts for exclusions, stable object IDs for duplicates and deterministic precedence for overlaps. Reject ambiguous equal-priority replacements. Fall through no-data to the underlying layer.
* Separate physical contact, rendered material, water, structures, lights and procedural scatter. Give roads and airports explicit clearance masks. Keep the existing GPU seed and capacity logic. Precompute geographic exceptions. Avoid one shader branch, texture slot or draw submission per installed region.
* Validate editor, desktop, VR, tire contact and landing at the same survey points, including entry from orbit, teleports, missing tiles and uninstall. Compare cold load, peak RAM/VRAM, frame-time percentiles, streaming stalls and CPU/GPU elevation error against the current implementation on the same route. Set tolerances from the survey resolution and baseline measurements.

### Later — extract body profiles only as real demand appears

First generate the existing enum-compatible tables, shader constants and editor choices from one checked catalog. Separate radius, gravity reference, orbit/rotation provider, atmosphere, surface capability, site metadata and material profile. Require explicit vacuum or a supported atmospheric model. Keep atmospheric coefficients distinct from optical properties, with consistent altitude and datum definitions. Preserve gas-giant orbital-only cases. Test old saved destinations and cross-body transitions before enabling additional bodies. A new row alone cannot supply ephemerides, a local reference frame or safe landing behavior.

### AI-assisted specialization and performance

AI makes it cheaper to write adapters, importers, calibration tools, diagnostics, tests and highly specialized solvers. It also makes it easy to duplicate a gravity constant or add a one-off coordinate condition in five places. A third party still needs compatible builds, reproducible results, review and upgrades. A generated source patch is a poor delivery mechanism for a new livery or runway.

Read and validate data once, convert to SI and local coordinates, resolve names to indices, precompute tables, group similar components and choose native kernels at load time. A configured thrust curve can use the same contiguous array as a compiled one. Real costs arise from per-step interpretation, excessive indirect dispatch, divergent shaders, unbounded residency and unnecessary generality. For a measured bottleneck, specialize a kernel or cook a shader permutation for a capability class. Keep a reference path and compare numerical and timing results. There is no benchmark in this audit demonstrating an inherent advantage for either representation.

Use new code immediately when the mathematics, state evolution or hardware access is genuinely new. For example, a rotor wake solver deserves its own implementation. Blade dimensions and measured polars belong in data. For one-off avionics, expose typed sensor inputs, commands and display targets, then allow a reviewed built-in module to own its state. Consider a bounded scripting interface only when repeated third-party requests demonstrate the missing behavior. Avoid making unrestricted native DLLs a prerequisite for content.

For external distribution, keep add-ons separate from managed base files. Validate paths, decoded sizes, indices, dependencies and required versions before activation. Put limits on texture memory, mesh counts and active layers. Provide an offline validator and reproducible cooker, attribution metadata, a clean uninstall path and a scenario report listing resolved package versions. Test that a malformed optional add-on can be disabled without losing the stock launcher.

## Acceptance gate

Ship the first changes when the stock fleet resolves identically, the renamed rover and audio tests pass, and a new variant can be inspected, cooked, installed and removed without touching source. Count regional extensibility as delivered when the independent scenery package passes the same test with matching contact and visible terrain. Until then, describe support by capability and example. Defer a public plugin ABI until a concrete extension cannot be expressed by these contracts and has a credible maintenance and performance plan.
