# SPDX-License-Identifier: GPL-2.0-or-later
include(FetchContent)
FetchContent_Declare(xbox_projectm
  URL https://codeload.github.com/projectM-visualizer/projectm/tar.gz/51d5e1720b83b77e2ca9d5781bcd871971aa8566
  URL_HASH SHA256=1f70ccee6409d88048874771ca1f4697f94a352092cbae0bcd56206df4925b02)
FetchContent_GetProperties(xbox_projectm)
if(NOT xbox_projectm_POPULATED)
  FetchContent_Populate(xbox_projectm)
endif()
set(pm "${xbox_projectm_SOURCE_DIR}/src/libprojectM")
add_library(xbox_classic_visualizer STATIC XboxProjectM.cpp ProjectMDirectory.cpp)
# Apply only to private build copies. Source overrides stay usable by other builds.
find_package(Git REQUIRED)
set(patched "${CMAKE_CURRENT_BINARY_DIR}/classic")
foreach(file projectM.cpp PipelineMerger.cpp PipelineMerger.hpp Renderer/FBO.cpp Renderer/TextureManager.cpp)
  configure_file("${pm}/${file}" "${patched}/${file}" COPYONLY)
endforeach()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_LIST_DIR}/classic-xbox.patch")
execute_process(COMMAND "${GIT_EXECUTABLE}" apply --unidiff-zero --whitespace=nowarn "${CMAKE_CURRENT_LIST_DIR}/classic-xbox.patch"
  WORKING_DIRECTORY "${patched}" COMMAND_ERROR_IS_FATAL ANY)
target_sources(xbox_classic_visualizer PRIVATE
  "${pm}/ConfigFile.cpp"
  "${pm}/Preset.cpp"
  "${pm}/PresetLoader.cpp"
  "${pm}/timer.cpp"
  "${pm}/KeyHandler.cpp"
  "${pm}/PresetChooser.cpp"
  "${pm}/TimeKeeper.cpp"
  "${pm}/PCM.cpp"
  "${pm}/PresetFactory.cpp"
  "${pm}/fftsg.cpp"
  "${pm}/wipemalloc.cpp"
  "${patched}/PipelineMerger.cpp"
  "${pm}/PresetFactoryManager.cpp"
  "${patched}/projectM.cpp"
  "${pm}/Renderer/SOIL2/image_DXT.c"
  "${pm}/Renderer/SOIL2/image_helper.c"
  "${pm}/Renderer/SOIL2/SOIL2.c"
  "${pm}/Renderer/SOIL2/etc1_utils.c"
  "${patched}/Renderer/FBO.cpp"
  "${pm}/Renderer/MilkdropWaveform.cpp"
  "${pm}/Renderer/PerPixelMesh.cpp"
  "${pm}/Renderer/Pipeline.cpp"
  "${pm}/Renderer/Renderer.cpp"
  "${pm}/Renderer/ShaderEngine.cpp"
  "${pm}/Renderer/UserTexture.cpp"
  "${pm}/Renderer/Waveform.cpp"
  "${pm}/Renderer/Filters.cpp"
  "${pm}/Renderer/PerlinNoise.cpp"
  "${pm}/Renderer/PipelineContext.cpp"
  "${pm}/Renderer/Renderable.cpp"
  "${pm}/Renderer/BeatDetect.cpp"
  "${pm}/Renderer/Shader.cpp"
  "${patched}/Renderer/TextureManager.cpp"
  "${pm}/Renderer/VideoEcho.cpp"
  "${pm}/Renderer/RenderItemDistanceMetric.cpp"
  "${pm}/Renderer/RenderItemMatcher.cpp"
  "${pm}/MilkdropPresetFactory/BuiltinFuncs.cpp"
  "${pm}/MilkdropPresetFactory/Func.cpp"
  "${pm}/MilkdropPresetFactory/BuiltinParams.cpp"
  "${pm}/MilkdropPresetFactory/IdlePreset.cpp"
  "${pm}/MilkdropPresetFactory/Parser.cpp"
  "${pm}/MilkdropPresetFactory/InitCond.cpp"
  "${pm}/MilkdropPresetFactory/PerFrameEqn.cpp"
  "${pm}/MilkdropPresetFactory/CustomShape.cpp"
  "${pm}/MilkdropPresetFactory/PerPixelEqn.cpp"
  "${pm}/MilkdropPresetFactory/CustomWave.cpp"
  "${pm}/MilkdropPresetFactory/MilkdropPreset.cpp"
  "${pm}/MilkdropPresetFactory/PerPointEqn.cpp"
  "${pm}/MilkdropPresetFactory/Eval.cpp"
  "${pm}/MilkdropPresetFactory/MilkdropPresetFactory.cpp"
  "${pm}/MilkdropPresetFactory/PresetFrameIO.cpp"
  "${pm}/MilkdropPresetFactory/Expr.cpp"
  "${pm}/MilkdropPresetFactory/Param.cpp")
set_target_properties(xbox_classic_visualizer PROPERTIES CXX_STANDARD 14 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS ON)
target_include_directories(xbox_classic_visualizer SYSTEM PRIVATE "${pm}" "${pm}/Renderer" "${pm}/MilkdropPresetFactory" "${XODK_SOURCE}/src/engines/opengl/include")
target_compile_definitions(xbox_classic_visualizer PRIVATE USE_GLES1 DISABLE_NATIVE_PRESETS SOIL_GLES1 SOIL_NO_EGL
  SYSCONFDIR="." opendir=xbox_pm_opendir readdir=xbox_pm_readdir closedir=xbox_pm_closedir
  glGenerateMipmapOES=xbox_pm_generate_mipmap)
target_compile_options(xbox_classic_visualizer PRIVATE -O2 -UWIN32 -Wno-deprecated-declarations
  "$<$<COMPILE_LANGUAGE:CXX>:SHELL:-include stdio.h -include dirent.h -include GL/gl.h -include cmath>"
  "$<$<COMPILE_LANGUAGE:CXX>:-DprojectM_isnan=std::isnan>"
  "$<$<COMPILE_LANGUAGE:CXX>:-DprojectM_fmax=std::fmax>"
  "$<$<COMPILE_LANGUAGE:CXX>:-DprojectM_fmin=std::fmin>")
