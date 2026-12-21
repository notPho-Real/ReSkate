# This separate directory is entered before developer definitions are
# enabled. Match targeted/CMakeLists.txt's disabled wallplant test.
add_library(dingosdk_preflight_wallplant_disabled OBJECT EXCLUDE_FROM_ALL
    "${PROJECT_SOURCE_DIR}/Extension/ArcadeMode/Test/arcade_wallplant_disabled_tests.cpp"
    "${PROJECT_SOURCE_DIR}/Extension/ArcadeMode/arcade_wallplant_runtime.cpp")
set_target_properties(dingosdk_preflight_wallplant_disabled PROPERTIES
    CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF
    MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
target_include_directories(dingosdk_preflight_wallplant_disabled PRIVATE "${PROJECT_SOURCE_DIR}")
target_compile_options(dingosdk_preflight_wallplant_disabled PRIVATE /W4 /WX /permissive- /EHsc)
