cmake_minimum_required(VERSION 3.24)
project(Sim2027 LANGUAGES C CXX RC)
set(CMAKE_CXX_STANDARD 20)
set_property(GLOBAL PROPERTY USE_FOLDERS ON)
include(cmake/Dependencies.cmake)
include(cmake/Shaders.cmake)

add_library(SimPhysics STATIC src/simulation/dynamics/dynamics.cpp)
target_include_directories(SimPhysics PUBLIC .)
target_compile_definitions(SimPhysics PUBLIC NOMINMAX)
target_compile_options(SimPhysics PRIVATE /EHsc)


add_library(SimulationEngine STATIC
    src/simulation/systems.cpp
    src/simulation/loader.cpp
    third_party/ufbx/ufbx.c
)
target_include_directories(SimulationEngine PUBLIC . deps/include)
target_compile_definitions(SimulationEngine PUBLIC NOMINMAX XR_USE_PLATFORM_WIN32 XR_USE_GRAPHICS_API_D3D12 PRIVATE WIN32_LEAN_AND_MEAN)
target_compile_options(SimulationEngine PRIVATE $<$<COMPILE_LANGUAGE:CXX>:/EHsc>)
target_link_libraries(SimulationEngine PUBLIC SimPhysics windowscodecs shlwapi xmllite ole32)

add_executable(FlightLab
    apps/FlightLab/main.cpp
    apps/FlightLab/tests.cpp
    apps/FlightLab/window.cpp
    apps/FlightLab/flightlab.rc
)
target_link_libraries(FlightLab PRIVATE SimulationEngine user32 gdi32 comdlg32)
target_compile_definitions(FlightLab PRIVATE WIN32_LEAN_AND_MEAN)
target_compile_options(FlightLab PRIVATE /EHsc)
set_property(TARGET FlightLab PROPERTY VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")

add_library(PlanetSurface INTERFACE)
target_include_directories(PlanetSurface INTERFACE .)
target_compile_features(PlanetSurface INTERFACE cxx_std_20)
add_library(PlanetSurfaceVenus INTERFACE)
target_link_libraries(PlanetSurfaceVenus INTERFACE PlanetSurface)
add_library(PlanetSurfaceD3D12 INTERFACE)
target_link_libraries(PlanetSurfaceD3D12 INTERFACE PlanetSurfaceVenus d3d12 dxgi)

add_library(VehicleRendering STATIC
    src/rendering/vehicles/vehicle_render.cpp
    deps/astronomy.c
    src/rendering/d3d12/gpu.h
    src/vehicles/pcfs.h
    src/vehicles/animation/rig_pose.inl
    src/vehicles/loading/native_vehicle.h
    src/rendering/vehicles/native_mesh.h
    src/rendering/vehicles/normal_maps.inl
    src/vehicles/loading/vehicle_cache.h
)
add_dependencies(VehicleRendering VehicleShaders)
target_compile_definitions(VehicleRendering INTERFACE WIN32_LEAN_AND_MEAN)
set_source_files_properties(src/rendering/vehicles/vehicle_render.cpp PROPERTIES COMPILE_DEFINITIONS WIN32_LEAN_AND_MEAN)
target_compile_options(VehicleRendering PRIVATE $<$<COMPILE_LANGUAGE:CXX>:/EHsc>)
target_compile_definitions(VehicleRendering PUBLIC NOMINMAX XR_USE_PLATFORM_WIN32 XR_USE_GRAPHICS_API_D3D12)
target_include_directories(VehicleRendering PUBLIC . deps/include)
target_link_libraries(VehicleRendering PUBLIC SimulationEngine PlanetSurfaceD3D12 windowscodecs user32 gdi32 comctl32 shell32 ole32 dinput8 dxguid)

add_executable(Sim2027
    apps/Sim2027/main.cpp
    apps/Sim2027/Application.cpp
    tests/performance/Capture.cpp
    apps/Sim2027/launcher.rc
)
target_compile_options(Sim2027 PRIVATE $<$<COMPILE_LANGUAGE:CXX>:/EHsc> $<$<AND:$<CONFIG:Release>,$<COMPILE_LANGUAGE:C,CXX>>:/O2>)
# The simulator translation unit includes offscreen diagnostics and can
# exceed the standard COFF section count in optimized MSVC builds.
set_property(SOURCE apps/Sim2027/Application.cpp APPEND PROPERTY COMPILE_OPTIONS /bigobj)
target_link_libraries(Sim2027 PRIVATE VehicleRendering "${XR}/lib/openxr_loader.lib")
# The launcher runs driver callbacks inside runSimulator, whose Release frame
# alone approaches the default 1 MiB stack. Reserve address space, commit on demand.
target_link_options(Sim2027 PRIVATE /STACK:8388608)

add_executable(VehicleEditor WIN32
    apps/VehicleEditor/editor.cpp
    apps/VehicleEditor/editor.rc
    apps/VehicleEditor/document.h
    apps/VehicleEditor/operations.h
    apps/VehicleEditor/rig_tools.h
    apps/VehicleEditor/inspector.inl
    apps/VehicleEditor/vehicle_tree.h
    apps/VehicleEditor/browser.inl
    apps/VehicleEditor/viewport.h
    apps/VehicleEditor/test.h
)
target_link_libraries(VehicleEditor PRIVATE VehicleRendering comdlg32 gdiplus oleaut32 optimized comsuppw debug comsuppwd)
target_compile_options(VehicleEditor PRIVATE $<$<COMPILE_LANGUAGE:CXX>:/EHsc>)
set_property(TARGET VehicleEditor PROPERTY VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")
add_custom_command(TARGET Sim2027 POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different "${XR}/bin/openxr_loader.dll" "$<TARGET_FILE_DIR:Sim2027>")
set_property(TARGET Sim2027 PROPERTY VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")

add_executable(BuildingBudget EXCLUDE_FROM_ALL tests/performance/BuildingBudget.cpp)
target_compile_options(BuildingBudget PRIVATE /EHsc)
add_executable(CookEvergreens EXCLUDE_FROM_ALL tools/scenery/cook_evergreens.cpp)
target_link_libraries(CookEvergreens PRIVATE windowscodecs ole32)
target_compile_options(CookEvergreens PRIVATE /EHsc)
add_executable(WorldEditorApp WIN32 apps/WorldEditor/world_editor.cpp apps/WorldEditor/world_editor.rc)
target_link_libraries(WorldEditorApp PRIVATE VehicleRendering)
foreach(app Sim2027 VehicleEditor WorldEditorApp)
 target_sources(${app} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/shader_resources.rc")
endforeach()
target_compile_options(WorldEditorApp PRIVATE /EHsc /bigobj)
set_property(TARGET WorldEditorApp PROPERTY VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")

# Both public build targets refresh the applications embedding shared shaders.
# Use an internal editor executable target to keep the dependency graph acyclic.
set_target_properties(WorldEditorApp PROPERTIES OUTPUT_NAME WorldEditor)
add_dependencies(Sim2027 WorldEditorApp)
add_custom_target(WorldEditor)
add_dependencies(WorldEditor Sim2027)
set_target_properties(WorldEditor PROPERTIES
 VS_DEBUGGER_COMMAND "$<TARGET_FILE:WorldEditorApp>"
 VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")

set_target_properties(SimPhysics SimulationEngine VehicleRendering PROPERTIES FOLDER Libraries)
set_target_properties(Sim2027 VehicleEditor FlightLab WorldEditorApp WorldEditor PROPERTIES FOLDER Applications)
set_target_properties(CookEvergreens VehicleShaders PROPERTIES FOLDER Tools)
# Give headers and shader sources a navigable tree without compiling them twice.
file(GLOB_RECURSE browser_files CONFIGURE_DEPENDS
    "src/*.h" "src/*.inl" "apps/*.h" "apps/*.inl" "tests/*.h" "tests/*.inl")
source_group(TREE "${CMAKE_SOURCE_DIR}" FILES ${browser_files} ${shader_inputs})
add_custom_target(SourceBrowser SOURCES ${browser_files} ${shader_inputs})
set_target_properties(SourceBrowser PROPERTIES FOLDER Tools)
include(cmake/Tests.cmake)
