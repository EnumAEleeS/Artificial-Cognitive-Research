# Header-only engine library.
add_library(acr_engine INTERFACE)
target_include_directories(acr_engine INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_features(acr_engine INTERFACE cxx_std_20)
find_package(Threads REQUIRED)
target_link_libraries(acr_engine INTERFACE Threads::Threads)

# Warnings applied to our own targets only.
add_library(acr_warnings INTERFACE)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(acr_warnings INTERFACE -Wall -Wextra -Wpedantic)
    if(ACR_WERROR)
        target_compile_options(acr_warnings INTERFACE -Werror)
    endif()
endif()

# ---------------------------------------------------------------------------
# C++ unit tests (no third-party dependencies)
# ---------------------------------------------------------------------------
if(ACR_BUILD_TESTS)
    foreach(name audit_log attention self_model global_workspace engine)
        add_executable(test_${name} tests/test_${name}.cpp)
        target_link_libraries(test_${name} PRIVATE acr_engine acr_warnings)
        add_test(NAME cpp.${name} COMMAND test_${name})
    endforeach()
endif()

# ---------------------------------------------------------------------------
# Python module
# ---------------------------------------------------------------------------
if(ACR_BUILD_PYTHON)
    find_package(Python REQUIRED COMPONENTS Interpreter Development.Module)
    find_package(pybind11 CONFIG REQUIRED)

    pybind11_add_module(cognitive_engine bindings/bindings.cpp)
    target_link_libraries(cognitive_engine PRIVATE acr_engine acr_warnings)

    if(ACR_BUILD_TESTS)
        add_test(NAME python.bindings
                 COMMAND ${Python_EXECUTABLE} -m unittest discover
                         -s ${CMAKE_CURRENT_SOURCE_DIR}/tests/python -v)
        set_tests_properties(python.bindings PROPERTIES
            ENVIRONMENT "PYTHONPATH=$<TARGET_FILE_DIR:cognitive_engine>")
    endif()

    install(TARGETS cognitive_engine LIBRARY DESTINATION lib)
endif()
