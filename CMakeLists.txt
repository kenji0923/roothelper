cmake_minimum_required(VERSION 3.23 FATAL_ERROR)
project(roothelper)

# CTest discovers tests from the top-level build directory for either -S . or -S src.
include(CTest)
add_subdirectory(src)
