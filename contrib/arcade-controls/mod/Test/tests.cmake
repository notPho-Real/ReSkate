# Development-only regression of the separately installable Luau mod.
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(control_mod "${PROJECT_SOURCE_DIR}/contrib/arcade-controls/mod")
add_executable(dingosdk_control_plugin_vm "${control_mod}/Test/luau_test.cpp")
target_link_libraries(dingosdk_control_plugin_vm PRIVATE dingosdk_luau)
foreach(policy setup push binding manual camera ramp landing takeoff)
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
