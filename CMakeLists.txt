cmake_minimum_required(VERSION 3.21)
project(EditorTools VERSION 4.2.1 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)

if (NOT DEFINED ENV{GEODE_SDK})
    message(FATAL_ERROR "Set GEODE_SDK or use the GitHub Actions workflow.")
endif()
if (NOT WIN32 AND NOT ANDROID)
    message(FATAL_ERROR "Supported platforms: Windows and Android.")
endif()

add_library(EditorTools SHARED
    src/main.cpp
    src/vendor/paim/StructureOptimizerCore.cpp
    src/vendor/paim/svg/services/ColorSpace.cpp
    src/vendor/paim/svg/services/GifArtVectorizer.cpp
    src/vendor/paim/svg/services/GifMotionPlanner.cpp
    src/vendor/paim/svg/services/GifParallel.cpp
    src/vendor/paim/svg/services/GifShapeRaster.cpp
    src/vendor/paim/svg/services/GifStampCatalog.cpp
    src/vendor/paim/svg/services/GifSvgImporter.cpp
    src/vendor/paim/svg/services/GifVectorMath.cpp
)
if (WIN32)
    target_sources(EditorTools PRIVATE src/OpenVectorEngine.cpp)
    target_compile_definitions(EditorTools PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
    target_link_libraries(EditorTools opengl32 user32 gdi32 comctl32 dwmapi ole32 windowscodecs mfplat mfreadwrite mfuuid bcrypt)
else()
    target_sources(EditorTools PRIVATE src/MobileVectorEngine.cpp)
    target_link_libraries(EditorTools GLESv2)
endif()
add_subdirectory("$ENV{GEODE_SDK}" "${CMAKE_CURRENT_BINARY_DIR}/geode")
setup_geode_mod(EditorTools)
