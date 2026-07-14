cmake_minimum_required(VERSION 3.15)
project(medimuse_example_plugins VERSION 1.2.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(GNUInstallDirs)
include(FindPkgConfig)

# =============================================================================
# Target Definition
# =============================================================================

add_subdirectory(TestBSPPlugin)

