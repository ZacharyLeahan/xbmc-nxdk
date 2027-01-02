# SPDX-License-Identifier: MIT
cmake_minimum_required(VERSION 3.20)
project(xodk_release_example LANGUAGES CXX)
include(Package.cmake)
add_executable(ram main.cpp)
package_xodk_title(ram)
