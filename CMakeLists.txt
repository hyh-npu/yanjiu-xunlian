cmake_minimum_required(VERSION 3.20)
project(mil1553_sim VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

find_package(Threads REQUIRED)

add_library(mil1553_core STATIC
    src/words.cpp
    src/data.cpp
    src/serial_frame.cpp
    src/tcp.cpp
    src/sim_bus.cpp
    src/mch_sim.cpp
    src/app_support.cpp
    src/serial_port.cpp
)

target_include_directories(mil1553_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(mil1553_core PUBLIC Threads::Threads)

if(WIN32)
    target_link_libraries(mil1553_core PUBLIC ws2_32)
endif()

if(MSVC)
    target_compile_options(mil1553_core PRIVATE /W4 /permissive-)
else()
    target_compile_options(mil1553_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_executable(sim_bus apps/sim_bus_main.cpp)
target_link_libraries(sim_bus PRIVATE mil1553_core)

add_executable(node_demo apps/node_demo_main.cpp)
target_link_libraries(node_demo PRIVATE mil1553_core)

add_executable(adc_node apps/adc_node_main.cpp)
target_link_libraries(adc_node PRIVATE mil1553_core)

add_executable(ins_node apps/ins_node_main.cpp)
target_link_libraries(ins_node PRIVATE mil1553_core)

add_executable(mc_node apps/mc_node_main.cpp)
target_link_libraries(mc_node PRIVATE mil1553_core)

add_executable(bc_node apps/bc_node_main.cpp)
target_link_libraries(bc_node PRIVATE mil1553_core)

add_executable(mfd_node apps/mfd_node_main.cpp)
target_link_libraries(mfd_node PRIVATE mil1553_core)

add_executable(monitor apps/monitor_main.cpp)
target_link_libraries(monitor PRIVATE mil1553_core)

enable_testing()

add_executable(mil1553_tests tests/test_core.cpp)
target_link_libraries(mil1553_tests PRIVATE mil1553_core)
add_test(NAME mil1553_tests COMMAND mil1553_tests)

add_executable(mch_api_tests tests/test_mch.cpp)
target_link_libraries(mch_api_tests PRIVATE mil1553_core)
add_test(NAME mch_api_tests COMMAND mch_api_tests)

if(UNIX)
    find_program(BASH_PROGRAM bash)
    if(BASH_PROGRAM)
        add_test(NAME smoke_multiprocess COMMAND "${BASH_PROGRAM}" "${CMAKE_CURRENT_SOURCE_DIR}/scripts/smoke_multiprocess.sh")
        set_property(TEST smoke_multiprocess PROPERTY ENVIRONMENT
            "BIN=${CMAKE_BINARY_DIR}/bin" "PORT=56553")

        add_test(NAME smoke_formal COMMAND "${BASH_PROGRAM}" "${CMAKE_CURRENT_SOURCE_DIR}/scripts/smoke_formal.sh")
        set_property(TEST smoke_formal PROPERTY ENVIRONMENT
            "BIN=${CMAKE_BINARY_DIR}/bin" "BUS_PORT=56555" "SERIAL_PORT=56556")
    endif()
endif()

if(UNIX AND BASH_PROGRAM)
    add_test(NAME smoke_recovery COMMAND "${BASH_PROGRAM}" "${CMAKE_CURRENT_SOURCE_DIR}/scripts/smoke_recovery.sh" --bus-port 57653)
    set_tests_properties(smoke_recovery PROPERTIES TIMEOUT 60
        ENVIRONMENT "BIN=${CMAKE_BINARY_DIR}/bin;BUS_PORT=57653;SERIAL_PORT=57654")
endif()
