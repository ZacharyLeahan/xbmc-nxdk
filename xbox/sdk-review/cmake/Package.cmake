# SPDX-License-Identifier: MIT
# SPDX-FileCopyrightText: 2027 Kodi Xbox contributors
function(package_xodk_title target)
  if(NOT XODK_SDK OR CMAKE_CONFIGURATION_TYPES)
    message(FATAL_ERROR "Use the release toolchain and a single-configuration generator")
  endif()
  find_package(Python3 3.10 COMPONENTS Interpreter REQUIRED)
  find_program(readobj llvm-readobj PATHS "${XODK_LLVM}/bin" NO_DEFAULT_PATH REQUIRED)
  find_program(objcopy llvm-objcopy PATHS "${XODK_LLVM}/bin" NO_DEFAULT_PATH REQUIRED)
  find_program(cxbe cxbe PATHS "${XODK_SDK}/bin" NO_DEFAULT_PATH REQUIRED)
  foreach(name IN ITEMS xodk c++ c++abi unwind c clang_rt.builtins)
    target_link_libraries(${target} PRIVATE "${XODK_SDK}/lib/lib${name}.a")
  endforeach()
  set(dir "${CMAKE_CURRENT_BINARY_DIR}/${target}-xbe")
  set(tools "${XODK_SDK}/bin")
  add_custom_command(OUTPUT "${dir}/default.xbe"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${dir}"
    COMMAND "${Python3_EXECUTABLE}" -I "${tools}/check_kernel_imports.py" "${readobj}" "$<TARGET_FILE:${target}>"
    COMMAND "${CMAKE_COMMAND}" -E copy "$<TARGET_FILE:${target}>" "${dir}/compact.exe"
    COMMAND "${Python3_EXECUTABLE}" -I "${tools}/compact_unwind_tables.py" "${dir}/compact.exe"
    COMMAND "${objcopy}" --strip-debug "${dir}/compact.exe" "${dir}/stripped.exe"
    COMMAND "${cxbe}" "-OUT:${dir}/default.xbe" "-TITLE:${target}" "-LIMIT64MB:no" "${dir}/stripped.exe"
    DEPENDS ${target} "${cxbe}" "${tools}/check_kernel_imports.py" "${tools}/compact_unwind_tables.py"
    BYPRODUCTS "${dir}/compact.exe" "${dir}/stripped.exe"
    VERBATIM)
  add_custom_target(${target}_xbe ALL DEPENDS "${dir}/default.xbe")
endfunction()
