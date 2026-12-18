cmake_minimum_required(VERSION 3.20)

project(cpw-engine
    VERSION 1.2.0
    DESCRIPTION "Didactic 0x88 chess engine from the Chessprogramming Wiki"
    LANGUAGES CXX
)

option(CPW_ENABLE_SANITIZERS "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
option(CPW_BUILD_TESTS "Build automated test suite" ON)

add_library(cpw_core STATIC
    src/attacks.cpp
    src/board0x88.cpp
    src/book.cpp
    src/chronos.cpp
    src/com.cpp
    src/console_ui.cpp
    src/eval.cpp
    src/eval_init.cpp
    src/move.cpp
    src/movegen.cpp
    src/quiescence.cpp
    src/recognizer.cpp
    src/search.cpp
    src/see.cpp
    src/transposition.cpp
    src/util.cpp
)

target_include_directories(cpw_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_features(cpw_core PUBLIC cxx_std_23)
set_target_properties(cpw_core PROPERTIES CXX_EXTENSIONS OFF)

if(MSVC)
    target_compile_options(cpw_core PUBLIC /W4 /permissive-)
else()
    target_compile_options(cpw_core PUBLIC -Wall -Wextra -Wpedantic -Wshadow)
endif()

if(CPW_ENABLE_SANITIZERS)
    if(MSVC)
        target_compile_options(cpw_core PUBLIC /fsanitize=address)
    else()
        target_compile_options(cpw_core PUBLIC -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(cpw_core PUBLIC -fsanitize=address,undefined)
    endif()
endif()

add_executable(cpw src/main.cpp)
target_link_libraries(cpw PRIVATE cpw_core)

if(CPW_BUILD_TESTS)
    include(CTest)
    if(BUILD_TESTING)
        add_executable(cpw_tests tests/test_engine.cpp)
        target_link_libraries(cpw_tests PRIVATE cpw_core)
        add_test(NAME cpw_unit_and_perft COMMAND cpw_tests)

        add_test(
            NAME cpw_uci_protocol
            COMMAND ${CMAKE_COMMAND} -DCPW_BIN=$<TARGET_FILE:cpw> -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_uci.cmake
        )
    endif()
endif()
