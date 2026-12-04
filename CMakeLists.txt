cmake_minimum_required(VERSION 3.18)
project(acr LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# ---------------------------------------------------------------------------
# Options
# ---------------------------------------------------------------------------
# Sanitizers are mutually exclusive build modes: AddressSanitizer and
# ThreadSanitizer cannot be combined in one binary. Use one build directory
# per mode (see docs/decisions/0004-build-and-test-policy.md).
set(ACR_SANITIZER "none" CACHE STRING "Sanitizer: none | address | thread | undefined")
set_property(CACHE ACR_SANITIZER PROPERTY STRINGS none address thread undefined)

option(ACR_BUILD_TESTS "Build C++ unit tests (CTest)" ON)
option(ACR_BUILD_PYTHON "Build the pybind11 module (needs pybind11 and Python)" ON)
option(ACR_WERROR "Treat compiler warnings as errors" OFF)

if(NOT ACR_SANITIZER MATCHES "^(none|address|thread|undefined)$")
    message(FATAL_ERROR "ACR_SANITIZER must be none, address, thread or undefined (got '${ACR_SANITIZER}')")
endif()

if(NOT ACR_SANITIZER STREQUAL "none")
    add_compile_options(-fsanitize=${ACR_SANITIZER} -fno-omit-frame-pointer -g)
    add_link_options(-fsanitize=${ACR_SANITIZER})
    if(ACR_BUILD_PYTHON)
        message(WARNING "ACR_SANITIZER=${ACR_SANITIZER}: the Python module needs a sanitizer "
                        "runtime preloaded into the interpreter. Consider -DACR_BUILD_PYTHON=OFF.")
    endif()
endif()

if(ACR_BUILD_TESTS)
    enable_testing()
endif()

add_subdirectory(cognitive-engine)
