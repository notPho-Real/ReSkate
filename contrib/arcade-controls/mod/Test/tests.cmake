# Development-only regression of the separately installable Luau mod.
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(control_mod "${PROJECT_SOURCE_DIR}/contrib/arcade-controls/mod")
add_executable(dingosdk_control_plugin_vm "${control_mod}/Test/luau_test.cpp")
target_link_libraries(dingosdk_control_plugin_vm PRIVATE dingosdk_luau)
foreach(policy setup push binding manual camera ramp landing takeoff wallplant casper)
    add_executable(dingosdk_control_${policy}_reference "${control_mod}/Test/${policy}_reference.cpp")
    target_include_directories(dingosdk_control_${policy}_reference PRIVATE "${PROJECT_SOURCE_DIR}")
    add_test(NAME control_plugin_${policy} COMMAND "${Python3_EXECUTABLE}" -I -B
        "${control_mod}/Test/${policy}_parity.py"
        --reference $<TARGET_FILE:dingosdk_control_${policy}_reference>
        --luau-runner $<TARGET_FILE:dingosdk_control_plugin_vm>
        --output "${CMAKE_CURRENT_BINARY_DIR}/control-plugin-tests/${policy}")
    set_tests_properties(control_plugin_${policy} PROPERTIES TIMEOUT 30)
    add_dependencies(dingosdk_control_program_tests dingosdk_control_${policy}_reference)
endforeach()
foreach(test native_program run)
    add_test(NAME control_plugin_${test} COMMAND "${Python3_EXECUTABLE}" -I -B
        "${control_mod}/Test/${test}.py"
        --luau-runner $<TARGET_FILE:dingosdk_control_plugin_vm>
        --output "${CMAKE_CURRENT_BINARY_DIR}/control-plugin-tests/${test}")
    set_tests_properties(control_plugin_${test} PROPERTIES TIMEOUT 30)
endforeach()
add_dependencies(dingosdk_control_program_tests dingosdk_control_plugin_vm)

# The documented portable balance model uses ordered binary32 scalar steps.
if(MSVC)
    target_compile_options(dingosdk_control_manual_reference PRIVATE /fp:strict)
else()
    target_compile_options(dingosdk_control_manual_reference PRIVATE -ffp-contract=off)
endif()

# Geometry boundaries use the retained ordered binary32 arithmetic.
if(MSVC)
    target_compile_options(dingosdk_control_ramp_reference PRIVATE /fp:strict)
else()
    target_compile_options(dingosdk_control_ramp_reference PRIVATE -ffp-contract=off)
endif()

# Landing admission preserves ordered native binary32 comparisons.
if(MSVC)
    target_compile_options(dingosdk_control_landing_reference PRIVATE /fp:strict)
else()
    target_compile_options(dingosdk_control_landing_reference PRIVATE -ffp-contract=off)
endif()

# Departure thresholds preserve the original ordered binary32 arithmetic.
if(MSVC)
    target_compile_options(dingosdk_control_takeoff_reference PRIVATE /fp:strict)
else()
    target_compile_options(dingosdk_control_takeoff_reference PRIVATE -ffp-contract=off)
endif()

# Reuse the exact retained production sampling function, with a recording
# backend. This oracle never substitutes its clear fixture for native admission.
set(clearance_source "${PROJECT_SOURCE_DIR}/Extension/ArcadeMode/arcade_surface_geometry.cpp")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${clearance_source}")
file(READ "${clearance_source}" clearance_source_text)
string(FIND "${clearance_source_text}" "bool query_vert_clearance(" clearance_start)
string(FIND "${clearance_source_text}" "SurfaceGeometrySample query_surface_geometry(" clearance_end)
if(clearance_start LESS 0 OR clearance_end LESS clearance_start)
    message(FATAL_ERROR "Cannot locate retained clearance query for policy comparison")
endif()
math(EXPR clearance_length "${clearance_end}-${clearance_start}")
string(SUBSTRING "${clearance_source_text}" ${clearance_start} ${clearance_length} clearance_query)
configure_file("${control_mod}/Test/clearance_reference.cpp.in" "${CMAKE_CURRENT_BINARY_DIR}/control_clearance_reference.cpp" @ONLY)
add_executable(dingosdk_control_clearance_reference "${CMAKE_CURRENT_BINARY_DIR}/control_clearance_reference.cpp")
target_include_directories(dingosdk_control_clearance_reference PRIVATE "${PROJECT_SOURCE_DIR}")
if(MSVC)
    target_compile_options(dingosdk_control_clearance_reference PRIVATE /fp:strict)
else()
    target_compile_options(dingosdk_control_clearance_reference PRIVATE -ffp-contract=off)
endif()
add_dependencies(dingosdk_control_program_tests dingosdk_control_clearance_reference)
add_test(NAME control_plugin_clearance COMMAND "${Python3_EXECUTABLE}" -I -B
    "${control_mod}/Test/clearance_parity.py"
    --reference $<TARGET_FILE:dingosdk_control_clearance_reference>
    --luau-runner $<TARGET_FILE:dingosdk_control_plugin_vm>
    --output "${CMAKE_CURRENT_BINARY_DIR}/control-plugin-tests/clearance")
set_tests_properties(control_plugin_clearance PROPERTIES TIMEOUT 30)

add_test(NAME control_plugin_vocabulary COMMAND "${Python3_EXECUTABLE}" -I -B
    "${control_mod}/Test/vocabulary.py"
    --luau-runner "$<TARGET_FILE:dingosdk_control_plugin_vm>"
    --output "${CMAKE_CURRENT_BINARY_DIR}/control-plugin-tests/vocabulary")
set_tests_properties(control_plugin_vocabulary PROPERTIES TIMEOUT 30)

# Keep response arithmetic in the retained binary32 order.
if(MSVC)
    target_compile_options(dingosdk_control_wallplant_reference PRIVATE /fp:strict)
else()
    target_compile_options(dingosdk_control_wallplant_reference PRIVATE -ffp-contract=off)
endif()

target_sources(dingosdk_control_casper_reference PRIVATE "${PROJECT_SOURCE_DIR}/Extension/AnimationStudio/anim_core.cpp")
target_link_libraries(dingosdk_control_casper_reference PRIVATE dingosdk_json)

if(MSVC)
    target_compile_options(dingosdk_control_casper_reference PRIVATE /fp:strict)
else()
    target_compile_options(dingosdk_control_casper_reference PRIVATE -ffp-contract=off)
endif()
