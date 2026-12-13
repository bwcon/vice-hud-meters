# Runs build\HudMeters.asi in VISE's own offline core, with VISE's own ViceHook.dll. Not needed to build the mod.
#   cmake -S vise-test -B build\vise -DVISE_DIR=<a copy of github.com/letilav0/VISE>
#   cmake --build build\vise --config Release --target visehost
#   build\vise\Release\visehost.exe build\vise-run build\HudMeters.asi
cmake_minimum_required(VERSION 3.24)
project(HudMetersViseTest LANGUAGES C CXX)
set(VISE_DIR "" CACHE PATH "The source folder of VISE")
set(VISE_BUILD_CORE ON CACHE BOOL "" FORCE)
add_subdirectory("${VISE_DIR}" vise)
add_executable(visehost visehost.cpp)
target_compile_features(visehost PRIVATE cxx_std_20)
target_link_libraries(visehost PRIVATE vise::offline_core vise::compat_vicehook_headers)
add_dependencies(visehost vise_compat_vicehook)
target_compile_definitions(visehost PRIVATE VICEHOOK_DLL=LR"p\($<TARGET_FILE:vise_compat_vicehook>\)p")

add_library(fakemenu SHARED fakemenu.cpp)
target_compile_features(fakemenu PRIVATE cxx_std_20)
target_compile_options(fakemenu PRIVATE /utf-8)
target_include_directories(fakemenu PRIVATE "${VISE_DIR}/plugins/vise-menu/src" "${VISE_DIR}/sdk/include" "${VISE_DIR}/core/include")
set_target_properties(fakemenu PROPERTIES OUTPUT_NAME vise-menu SUFFIX .asi)
add_dependencies(visehost fakemenu)
target_compile_definitions(visehost PRIVATE MENU_DLL=LR"p\($<TARGET_FILE:fakemenu>\)p")
