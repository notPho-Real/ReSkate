# Loaded only by the preflight configure. Both standalone diagnostics have
# a main function. Compile each as an object without linking or running it.
file(WRITE "${CMAKE_BINARY_DIR}/preflight-msbuild.txt" "${CMAKE_VS_MSBUILD_COMMAND}")
add_subdirectory("${CMAKE_CURRENT_LIST_DIR}/preflight" preflight-disabled EXCLUDE_FROM_ALL)
function(dingosdk_preflight_sources)
    add_library(dingosdk_preflight_probes OBJECT EXCLUDE_FROM_ALL
        Extension/Skater/Test/air_curve_trace_tests.cpp
        Extension/ArcadeMode/Test/balance_envelope.cpp)
    dingosdk_configure_target(dingosdk_preflight_probes)
endfunction()
cmake_language(DEFER CALL dingosdk_preflight_sources)
