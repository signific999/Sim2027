# Sim2027 architecture

Sim2027 is a C++20 Windows application suite. The repository root is the working directory for commands, CTest and runtime data. The four main launchers and build/Release layout are stable entry points.

## Finding the code

| Area | Responsibility |
| --- | --- |
| apps/Sim2027 | Process entry, launcher, application loop and tour |
| apps/FlightLab | Vehicle performance analysis, desktop lab and regressions |
| apps/VehicleEditor and apps/WorldEditor | Editor windows, tools, resources and panels |
| src/core | Shared formats, units, performance recording and telemetry |
| src/simulation | Dynamics, aerodynamic surfaces, propulsion, rotors, tires and marine forces |
| src/vehicles | Definition loading, systems, animation, instruments, carrier and Raceta behavior |
| src/world | Session settings, geographic data, planetary sites, airports, scenery and residency |
| src/environment | Atmosphere, wind, solar and wave calculations |
| src/rendering | D3D12 resources, vehicle meshes, scenery and effects |
| src/input, src/audio, src/xr | Controls, sound and OpenXR integration |
| shaders | world.hlsl and its domain-specific includes |
| tests | Integration checks, simulation cases, image tests and performance captures |
| tools | Offline asset preparation, diagnostics, packaging and scenery tools |
| scripts/launch | Scenario and vehicle launch presets |

Keep runtime inputs in the original data, vehicles, sounds, airports, actors, scenarios and catalog directories. The vehicles directory holds content. Code that interprets that content belongs in src/vehicles.

## Build and dependency boundaries

CMakeLists.txt defines the targets. cmake/Dependencies.cmake locates dependencies, cmake/Shaders.cmake compiles shaders into embedded resources and cmake/Tests.cmake registers checks. The Visual Studio SourceBrowser target groups headers, implementation fragments and shaders for navigation.

- SimPhysics compiles the dynamics solver without GPU, input or Windows UI headers. Keep pure simulation calculations independent of rendering.
- SimulationEngine links SimPhysics and contains systems, loading and ufbx. FlightLab uses this library.
- VehicleRendering links SimulationEngine and provides the shared graphics path for Sim2027 and the two editors. Each embeds its own shader resources.
- The WorldEditor build target also refreshes Sim2027. The executable target is WorldEditorApp. Keep this distinction to avoid a dependency cycle.
- apps/Sim2027/main.cpp handles entry and errors. Application.cpp owns the simulation loop and command dispatch. tests/performance/Capture.cpp implements captures, benchmarks and terrain sweeps.
- src/world/streaming/Residency.h calculates regional entry and retention independently of rendering. world.h applies those decisions synchronously. Predictive loading and a background upload queue are future work.

Some older implementation fragments still depend on their surrounding class or local scope. Move them behind explicit arguments and tests before extracting a separate translation unit. The vehicle rig still includes world and GPU declarations. Isolating CPU-side rig data is the next step in reducing that dependency.

## Validation

Run commands from the project root after bootstrap and configuration.

```powershell
cmake --build build --config Release --parallel 4
ctest --test-dir build -C Release -L source --output-on-failure
ctest --test-dir build -C Release -N
```

The source label needs no scenery. Content checks use the world, vehicles and integration labels. Configure again after changing optional content. Some tests require a GPU, desktop or particular asset combinations. To reproduce the imagery benchmark use [Performance](Performance.md). When testing an alternate build, launch its executable with the repository as the working directory. Diagnostic captures are still written under build/.

## Authoring and publication

Run Python tools from the project root, for example python tools/diagnostics/performance_report.py. Imports between related scripts stay in the same tool directory. Keep generated binaries, private data and screenshots out of source discovery. The public GitHub Pages site lives in docs/ and is separate from these manuals. Releases use a reviewed source snapshot and a separate content catalog.
