#include "console_ui.h"
#include "types.h"

#include <cinttypes>
#include <cstdio>

void printWelcome() {
    std::printf(" CPW chess engine %s\n", VERSION_STRING);
    std::printf(" built %s\n", __DATE__);
    std::printf(" created by members of the Chessprogramming Wiki\n");
    std::printf(" https://www.chessprogramming.org/CPW-Engine\n\n");
    std::printf(" type 'help' for a list of commands\n\n");
    std::fflush(stdout);
}

void printHelp() {
    std::printf("------------------------------------------\n");
    std::printf("d        =  display current board position\n");
    std::printf("bench n  =  test search speed to depth n\n");
    std::printf("perft n  =  test perft numbers up to depth n\n");
    std::printf("eval     =  display evaluation details\n");
    std::printf("stat     =  display search statistics\n");
    std::printf("go       =  play for the side to move\n");
    std::printf("new      =  start a new game\n");
    std::printf("pos FEN  =  load position from FEN\n");
    std::printf("sd n     =  set search depth to n plies\n");
    std::printf("st n     =  set search time to n seconds\n");
    std::printf("uci      =  enter UCI protocol mode\n");
    std::printf("xboard   =  enter XBoard protocol mode\n");
    std::printf("quit     =  exit CPW engine\n");
    std::printf("\n");
    std::printf("Enter moves in coordinate notation (e.g. e2e4 d7d5 e4d5 ... b7b8q)\n");
    std::printf("or connect to a chess GUI compliant with the UCI protocol.\n");
    std::printf("------------------------------------------\n");
    std::fflush(stdout);
}

void printStats() {
    const U64 nodes = sd.nodes > 0 ? sd.nodes : 1;

    std::printf("-----------------------------\n");
    std::printf("Nodes       : %" PRIu64 "\n", sd.nodes);
    std::printf("Quiesc nodes: %" PRIu64 "\n", sd.q_nodes);
    std::printf("Ratio       : %" PRIu64 " %%\n", (sd.q_nodes * U64{100}) / nodes);
    std::printf("-----------------------------\n");
    std::fflush(stdout);
}

void printSearchHeader() {
    std::printf("-------------------------------------------------------\n");
    std::printf("ply      nodes   time score pv\n");
    std::printf("-------------------------------------------------------\n");
    std::fflush(stdout);
}
