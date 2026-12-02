cmake_minimum_required(VERSION 3.24)
project(MinecraftTU24WindowsIntegration LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# GitHub's Windows runner ships Clang 20 with a newer MSVC STL.
add_compile_definitions(_ALLOW_COMPILER_AND_STL_VERSION_MISMATCH)

if(NOT DEFINED TU24_SOURCE_ROOT OR NOT EXISTS "${TU24_SOURCE_ROOT}/generated_cpp")
  message(FATAL_ERROR "Set TU24_SOURCE_ROOT to the extracted Minecraft_TU24_Stage4_17_Register_State source directory.")
endif()

find_package(Threads REQUIRED)
include(CTest)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")

set(SDL2_DIR "$ENV{VULKAN_SDK}/cmake/SDL2" CACHE PATH "SDL2 CMake package")
add_subdirectory("${TU24_SOURCE_ROOT}/runtime/vulkan" "${CMAKE_BINARY_DIR}/vulkan")
target_include_directories(tu24_vulkan_startup PUBLIC
  "${TU24_SOURCE_ROOT}/runtime/gpu"
  "${CMAKE_CURRENT_SOURCE_DIR}/runtime/gpu"
  "${TU24_SOURCE_ROOT}/runtime/vulkan"
)

file(GLOB TU24_PPC_SOURCES "${TU24_SOURCE_ROOT}/generated_cpp/*.cpp")
if(NOT TU24_PPC_SOURCES)
  message(FATAL_ERROR "No generated PPC translation units found under ${TU24_SOURCE_ROOT}/generated_cpp")
endif()

add_library(tu24_generated OBJECT ${TU24_PPC_SOURCES})
target_include_directories(tu24_generated PRIVATE
  "${TU24_SOURCE_ROOT}/headers"
  "${TU24_SOURCE_ROOT}/third_party/simde"
)
target_compile_definitions(tu24_generated PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)

add_library(tu24_host_runtime STATIC
  "${TU24_SOURCE_ROOT}/runtime/kernel/xbox360_kernel_runtime.cpp"
  "${TU24_SOURCE_ROOT}/runtime/kernel/xbox360_unimplemented_imports.cpp"
  "${TU24_SOURCE_ROOT}/runtime/gpu/xenos_gpu_memory.cpp"
  "${TU24_SOURCE_ROOT}/runtime/gpu/xenos_command_stream.cpp"
  "${TU24_SOURCE_ROOT}/runtime/gpu/xenos_pm4_processor.cpp"
  "${TU24_SOURCE_ROOT}/runtime/gpu/xenos_pipeline_state.cpp"
  "${TU24_SOURCE_ROOT}/runtime/gpu/xenos_graphics_runtime.cpp"
  "${TU24_SOURCE_ROOT}/runtime/gpu/xenos_render_backend.cpp"
  runtime/compat/clang_float_builtins.cpp
)
target_include_directories(tu24_host_runtime PUBLIC
  "${TU24_SOURCE_ROOT}/headers"
  "${TU24_SOURCE_ROOT}/third_party/simde"
  "${TU24_SOURCE_ROOT}/runtime/kernel"
  "${TU24_SOURCE_ROOT}/runtime/gpu"
  "${TU24_SOURCE_ROOT}/runtime/vulkan"
)
target_link_libraries(tu24_host_runtime PUBLIC Threads::Threads tu24_vulkan_startup)
target_compile_definitions(tu24_host_runtime PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)

add_library(tu24_game_core STATIC $<TARGET_OBJECTS:tu24_generated>)

# The XEX loader maps the XEX2 flat basefile payload directly at its guest
# image base. This target is independent of title startup so it can be built
# and verified on Windows before a full XAM boot is available.
add_library(tu24_xex_loader STATIC runtime/loader/xbox360_pe_loader.cpp)
target_include_directories(tu24_xex_loader PUBLIC
  "${TU24_SOURCE_ROOT}/headers"
  "${TU24_SOURCE_ROOT}/third_party/simde"
  "${CMAKE_CURRENT_SOURCE_DIR}/runtime/loader"
)
target_compile_definitions(tu24_xex_loader PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)

add_executable(TU24_XEX_Load_Check runtime/loader/xex_load_check.cpp)
target_include_directories(TU24_XEX_Load_Check PRIVATE
  "${TU24_SOURCE_ROOT}/headers"
  "${CMAKE_CURRENT_SOURCE_DIR}/runtime/loader"
)
target_link_libraries(TU24_XEX_Load_Check PRIVATE tu24_xex_loader)

# Direct title-entry probe. This deliberately stops at the first unsupported
# XAM/kernel dependency; it is a diagnostic harness, not the playable app.
add_executable(TU24_Startup_Entry_Check runtime/loader/startup_entry_smoke_test.cpp)
target_include_directories(TU24_Startup_Entry_Check PRIVATE
  "${TU24_SOURCE_ROOT}/headers"
  "${TU24_SOURCE_ROOT}/third_party/simde"
  "${TU24_SOURCE_ROOT}/runtime/kernel"
  "${TU24_SOURCE_ROOT}/runtime/loader"
  "${TU24_SOURCE_ROOT}/runtime/gpu"
)
target_link_libraries(TU24_Startup_Entry_Check PRIVATE tu24_game_core tu24_xex_loader tu24_vulkan_startup)

target_link_libraries(tu24_game_core PUBLIC tu24_host_runtime)

if(BUILD_TESTING)
  add_executable(TU24_XEX_Loader_Unit_Test runtime/loader/xex_loader_unit_test.cpp)
  target_include_directories(TU24_XEX_Loader_Unit_Test PRIVATE
    "${TU24_SOURCE_ROOT}/headers"
    "${CMAKE_CURRENT_SOURCE_DIR}/runtime/loader"
  )
  target_link_libraries(TU24_XEX_Loader_Unit_Test PRIVATE tu24_xex_loader)
  add_test(NAME tu24_xex_loader_flat_image COMMAND TU24_XEX_Loader_Unit_Test)
endif()

if(BUILD_TESTING)
  add_executable(TU24_Xenos_Draw_Capture_Test runtime/gpu/xenos_draw_capture_test.cpp)
  target_include_directories(TU24_Xenos_Draw_Capture_Test PRIVATE
    "${TU24_SOURCE_ROOT}/runtime/gpu"
    "${CMAKE_CURRENT_SOURCE_DIR}/runtime/gpu"
  )
  target_link_libraries(TU24_Xenos_Draw_Capture_Test PRIVATE Threads::Threads)
  add_test(NAME tu24_xenos_draw_capture COMMAND TU24_Xenos_Draw_Capture_Test)
endif()

if(BUILD_TESTING)
  add_executable(TU24_Clang_Float_Builtins_Test runtime/compat/clang_float_builtins_test.cpp)
  target_link_libraries(TU24_Clang_Float_Builtins_Test PRIVATE tu24_host_runtime)
  add_test(NAME tu24_clang_float_builtins COMMAND TU24_Clang_Float_Builtins_Test)
endif()

if(BUILD_TESTING)
  add_executable(TU24_Xenos_Render_Bridge_Test runtime/gpu/xenos_render_bridge_test.cpp)
  target_include_directories(TU24_Xenos_Render_Bridge_Test PRIVATE
    "${TU24_SOURCE_ROOT}/headers"
    "${TU24_SOURCE_ROOT}/third_party/simde"
    "${TU24_SOURCE_ROOT}/runtime/gpu"
    "${CMAKE_CURRENT_SOURCE_DIR}/runtime/gpu"
  )
  target_link_libraries(TU24_Xenos_Render_Bridge_Test PRIVATE tu24_host_runtime)
  add_test(NAME tu24_xenos_render_bridge COMMAND TU24_Xenos_Render_Bridge_Test)
endif()
