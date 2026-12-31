cmake_minimum_required(VERSION 3.10)
project(mil1553_vc6_legacy CXX)

set(CMAKE_CXX_STANDARD 98)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

enable_testing()

find_package(Threads REQUIRED)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

set(MIL1553_SOURCES
    src/compat.cpp
    src/words.cpp
    src/data.cpp
    src/serial_frame.cpp
    src/tcp.cpp
    src/serial_port.cpp
    src/win32_serial_port.cpp
    src/sim_bus.cpp
    src/mch_sim.cpp
    src/app_support.cpp
)

add_library(mil1553_core STATIC ${MIL1553_SOURCES})
target_include_directories(mil1553_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(mil1553_core PUBLIC Threads::Threads)
if(WIN32)
    target_link_libraries(mil1553_core PUBLIC ws2_32)
endif()

foreach(app sim_bus adc_node ins_node mc_node bc_node mfd_node)
    add_executable(${app} apps/${app}_main.cpp)
    target_link_libraries(${app} PRIVATE mil1553_core)
endforeach()

add_executable(mil1553_tests tests/test_core.cpp)
target_link_libraries(mil1553_tests PRIVATE mil1553_core)
add_test(NAME mil1553_tests COMMAND mil1553_tests)

add_executable(mch_api_tests tests/test_mch.cpp)
target_link_libraries(mch_api_tests PRIVATE mil1553_core)
add_test(NAME mch_api_tests COMMAND mch_api_tests)

if(UNIX)
    find_program(BASH_PROGRAM bash)
    if(BASH_PROGRAM)
        add_test(NAME smoke_formal COMMAND "${BASH_PROGRAM}" "${CMAKE_CURRENT_SOURCE_DIR}/scripts/smoke_formal.sh")
        set_property(TEST smoke_formal PROPERTY ENVIRONMENT
            "BIN=${CMAKE_BINARY_DIR}/bin" "BUS_PORT=56653" "SERIAL_PORT=56654")
    endif()
endif()

if(UNIX AND BASH_PROGRAM)
    add_test(NAME smoke_recovery COMMAND "${BASH_PROGRAM}" "${CMAKE_CURRENT_SOURCE_DIR}/../../scripts/smoke_recovery.sh" )
    set_tests_properties(smoke_recovery PROPERTIES TIMEOUT 60
        ENVIRONMENT "BIN=${CMAKE_BINARY_DIR}/bin;BUS_PORT=58653;SERIAL_PORT=58654")
endif()

if(UNIX)
    find_package(Python3 COMPONENTS Interpreter QUIET)
    if(Python3_Interpreter_FOUND)
        add_test(NAME mfd_link COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_mfd_link.py" "$<TARGET_FILE:mfd_node>")
        set_tests_properties(mfd_link PROPERTIES TIMEOUT 30)
    endif()
endif()
