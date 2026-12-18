cmake_minimum_required(VERSION 3.20)

if(NOT CPW_BIN)
    message(FATAL_ERROR "CPW_BIN must be set")
endif()

# Test 1: Standard UCI session reaching full depth 4
set(uci_input "${CMAKE_CURRENT_BINARY_DIR}/uci_input.txt")
file(WRITE "${uci_input}"
"uci
isready
setoption name Hash value 16
setoption name Ponder value false
ucinewgame
position startpos moves e2e4 e7e5 g1f3 b8c6
go depth 4
")

execute_process(
    COMMAND "${CPW_BIN}"
    INPUT_FILE "${uci_input}"
    OUTPUT_VARIABLE uci_out
    ERROR_VARIABLE uci_err
    RESULT_VARIABLE uci_rc
    TIMEOUT 15
)

if(NOT uci_rc EQUAL 0)
    message(FATAL_ERROR "UCI test exited with code ${uci_rc}\nstderr: ${uci_err}")
endif()

if(NOT uci_out MATCHES "id name CPW-Engine")
    message(FATAL_ERROR "Missing 'id name' in UCI output:\n${uci_out}")
endif()
if(NOT uci_out MATCHES "uciok")
    message(FATAL_ERROR "Missing 'uciok' in UCI output:\n${uci_out}")
endif()
if(NOT uci_out MATCHES "readyok")
    message(FATAL_ERROR "Missing 'readyok' in UCI output:\n${uci_out}")
endif()
if(NOT uci_out MATCHES "info depth 4")
    message(FATAL_ERROR "Did not reach depth 4 in UCI output:\n${uci_out}")
endif()
if(NOT uci_out MATCHES "bestmove [a-h][1-8][a-h][1-8]")
    message(FATAL_ERROR "Missing valid 'bestmove' in UCI output:\n${uci_out}")
endif()

# Test 2: EOF without explicit 'quit' must exit cleanly (not infinite-loop)
set(eof_input "${CMAKE_CURRENT_BINARY_DIR}/eof_input.txt")
file(WRITE "${eof_input}" "uci\nisready\n")

execute_process(
    COMMAND "${CPW_BIN}"
    INPUT_FILE "${eof_input}"
    OUTPUT_VARIABLE eof_out
    ERROR_VARIABLE eof_err
    RESULT_VARIABLE eof_rc
    TIMEOUT 5
)

if(NOT eof_rc EQUAL 0)
    message(FATAL_ERROR "EOF test exited with code ${eof_rc}\nstderr: ${eof_err}")
endif()
if(NOT eof_out MATCHES "readyok")
    message(FATAL_ERROR "EOF test missing 'readyok':\n${eof_out}")
endif()

# Test 3: movetime search finishes promptly (verifies clock accuracy)
set(mt_input "${CMAKE_CURRENT_BINARY_DIR}/mt_input.txt")
file(WRITE "${mt_input}"
"uci
position startpos
go movetime 150
quit
")

execute_process(
    COMMAND "${CPW_BIN}"
    INPUT_FILE "${mt_input}"
    OUTPUT_VARIABLE mt_out
    ERROR_VARIABLE mt_err
    RESULT_VARIABLE mt_rc
    TIMEOUT 5
)

if(NOT mt_rc EQUAL 0)
    message(FATAL_ERROR "movetime test exited with code ${mt_rc}\nstderr: ${mt_err}")
endif()
if(NOT mt_out MATCHES "bestmove [a-h][1-8][a-h][1-8]")
    message(FATAL_ERROR "movetime test missing valid 'bestmove':\n${mt_out}")
endif()

message(STATUS "UCI protocol integration tests passed.")
