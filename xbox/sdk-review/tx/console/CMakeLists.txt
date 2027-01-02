# SPDX-License-Identifier: MIT
cmake_minimum_required(VERSION 3.20)
project(XODK_RamPeer LANGUAGES CXX)

if(NOT MODE MATCHES "^(shared|dual|timed)$")
  message(FATAL_ERROR "Select shared, dual or timed")
endif()
if(NOT CMAKE_BUILD_TYPE STREQUAL "Release" OR NOT KODI_XODK OR CMAKE_CONFIGURATION_TYPES)
  message(FATAL_ERROR "Use the XODK Release toolchain with a single-config generator")
endif()
file(SHA256 "${XODK_SDK}/lib/libxodk.a" sdk_hash)
if(NOT sdk_hash STREQUAL "0314327da0535b645bbd8baf0e4995fd7aa043cda71d4470b576c14bdb024e40")
  message(FATAL_ERROR "Expected the verified XODK 0.1.16 archive")
endif()
if(NOT HOST_PYTHON OR NOT EXISTS "${HOST_PYTHON}")
  message(FATAL_ERROR "Set HOST_PYTHON to the native Python executable")
endif()

execute_process(COMMAND "${HOST_PYTHON}" -I "${CMAKE_CURRENT_SOURCE_DIR}/prepare.py"
                WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}" COMMAND_ERROR_IS_FATAL ANY)
if(MODE STREQUAL "shared")
  add_executable(ram_peer "${CMAKE_CURRENT_BINARY_DIR}/shared.cpp" "${XODK_SOURCE}/tests/nic_shared_card/mock_debugger.cpp")
  target_include_directories(ram_peer PRIVATE "${XODK_SOURCE}/tests/nic_shared_card")
else()
  add_executable(ram_peer dual.cpp)
endif()
target_include_directories(ram_peer PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
set_target_properties(ram_peer PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS YES)
target_compile_definitions(ram_peer PRIVATE OMEGA_NIC_DIAG=0)
target_compile_options(ram_peer PRIVATE -Wall -Wextra -Werror=format)
set(driver "${XODK_SOURCE}/src/network/nic/nic.cpp")
file(SHA256 "${driver}" signature)
if(NOT signature STREQUAL "8687ef0a9d7c4d57278fafd26d04bc67b33f4ab0829e26391cf734d19a061636")
  message(FATAL_ERROR "unknown driver")
endif()
if(MODE STREQUAL "timed")
  target_sources(ram_peer PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/timed.cpp")
  target_compile_definitions(ram_peer PRIVATE MEASURE=1)
else()
  target_sources(ram_peer PRIVATE "${driver}")
endif()
foreach(name IN ITEMS xodk c++ c++abi unwind c clang_rt.builtins)
  target_link_libraries(ram_peer PRIVATE "${XODK_SDK}/lib/lib${name}.a")
endforeach()

set(tools "${XODK_SDK}/bin")
find_program(READ_OBJ llvm-readobj REQUIRED)
find_program(STRIP_DEBUG llvm-objcopy REQUIRED)
add_custom_command(TARGET ram_peer POST_BUILD
  COMMAND "${HOST_PYTHON}" -I "${tools}/check_kernel_imports.py" "${READ_OBJ}" "$<TARGET_FILE:ram_peer>"
  COMMAND "${CMAKE_COMMAND}" -E copy "$<TARGET_FILE:ram_peer>" ram_peer.exe
  COMMAND "${HOST_PYTHON}" -I "${tools}/compact_unwind_tables.py" ram_peer.exe
  COMMAND "${STRIP_DEBUG}" --strip-debug ram_peer.exe stripped.exe
  COMMAND "${CMAKE_COMMAND}" -E make_directory xiso
  COMMAND "${tools}/cxbe" "-OUT:xiso/default.xbe" "-TITLE:TX validation" -LIMIT64MB:no stripped.exe
  VERBATIM)
