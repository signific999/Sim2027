# Shader includes are shared across entry points. Track new includes on reconfigure.
file(GLOB_RECURSE shader_inputs CONFIGURE_DEPENDS
    "${CMAKE_SOURCE_DIR}/shaders/*.hlsl" "${CMAKE_SOURCE_DIR}/shaders/*.hlsli")
foreach(entry vsRiver psRiver vsParticle psParticle vsStar psStar vsField psField vsTerrain psTerrain vsSky psSky psCloud psCloudBlend psOcclusion psFilterAO vsPart psPart vsGlare psGlare vsMesh psMesh psShadow psPartShadow csMeter csValley csHighlight csScatter csVeil psTone csVolume csSkyAir csRidge csPopulate vsClutter psClutter psClutterShadow psClutterDepth)
 string(SUBSTRING ${entry} 0 2 type)
 add_custom_command(OUTPUT ${entry}.cso COMMAND "${DXC}" -T ${type}_6_0 -E ${entry} -Fo ${entry}.cso "${CMAKE_SOURCE_DIR}/shaders/world.hlsl" DEPENDS ${shader_inputs} VERBATIM)
 list(APPEND shaders ${entry}.cso)
 string(APPEND shader_resources "SHADER_${entry} RCDATA \"${CMAKE_CURRENT_BINARY_DIR}/${entry}.cso\"\n")
endforeach()
add_custom_command(OUTPUT psEarthShared.cso
 COMMAND "${DXC}" -T ps_6_0 -E psTerrain -D EARTH_SHARED=1 -Fo psEarthShared.cso "${CMAKE_SOURCE_DIR}/shaders/world.hlsl"
 DEPENDS ${shader_inputs} VERBATIM)
list(APPEND shaders psEarthShared.cso)
string(APPEND shader_resources "SHADER_psEarthShared RCDATA \"${CMAKE_CURRENT_BINARY_DIR}/psEarthShared.cso\"\n")
# Keep the root signature and bytecode together even on single-target builds.
file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/shader_resources.in" CONTENT "${shader_resources}")
add_custom_command(OUTPUT shader_resources.rc
 COMMAND ${CMAKE_COMMAND} -E copy shader_resources.in shader_resources.rc
 DEPENDS ${shaders} "${CMAKE_CURRENT_BINARY_DIR}/shader_resources.in" VERBATIM)
add_custom_target(VehicleShaders DEPENDS shader_resources.rc)
