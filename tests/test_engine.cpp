#include "0x88_math.h"
#include "board.h"
#include "book.h"
#include "chronos.h"
#include "com.h"
#include "eval.h"
#include "move.h"
#include "movegen.h"
#include "recognizer.h"
#include "search.h"
#include "transposition.h"
#include "types.h"
#include "util.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>

namespace {

int failures = 0;

#define CHECK(cond, msg)                                                           \
    do {                                                                           \
        if (!(cond)) {                                                             \
            std::fprintf(stderr, "FAIL [%s:%d]: %s\n", __FILE__, __LINE__, (msg)); \
            ++failures;                                                            \
        }                                                                          \
    } while (0)

void test_perft_positions() {
    struct PerftCase {
        const char* name;
        const char* fen;
        U8          depth;
        U64         expected;
    };

    const PerftCase cases[] = {
        {"startpos d1", STARTFEN, 1, 20ULL},
        {"startpos d2", STARTFEN, 2, 400ULL},
        {"startpos d3", STARTFEN, 3, 8902ULL},
        {"startpos d4", STARTFEN, 4, 197281ULL},
        {"startpos d5", STARTFEN, 5, 4865609ULL},
        {"kiwipete d1", "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1", 1, 48ULL},
        {"kiwipete d2", "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1", 2, 2039ULL},
        {"kiwipete d3", "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1", 3, 97862ULL},
        {"pos3 d3",     "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1", 3, 2812ULL},
        {"pos3 d4",     "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1", 4, 43238ULL},
        {"pos4 d3",     "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1", 3, 9467ULL},
        {"pos5 d3",     "rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8", 3, 62379ULL},
    };

    for (const auto& tc : cases) {
        CHECK(board_loadFromFen(tc.fen), tc.name);
        const U64 got = perft(tc.depth);
        if (got != tc.expected) {
            std::fprintf(stderr, "FAIL perft %s: expected %llu, got %llu\n",
                         tc.name, static_cast<unsigned long long>(tc.expected),
                         static_cast<unsigned long long>(got));
            ++failures;
        }
    }
}

void test_zobrist_and_make_unmake() {
    // Playing moves via algebraic_moves must produce exact same hash as loading resulting FEN
    CHECK(board_loadFromFen(STARTFEN), "load startpos");
    CHECK(algebraic_moves("e2e4 e7e5 g1f3 b8c6 f1b5 a7a6"), "play ruy lopez moves");
    const U64 hash_after_moves  = b.hash;
    const U64 phash_after_moves = b.phash;

    CHECK(board_loadFromFen("r1bqkbnr/1ppp1ppp/p1n5/1B2p3/4P3/5N2/PPPP1PPP/RNBQK2R w KQkq - 0 4"),
          "load ruy lopez fen");
    CHECK(b.hash == hash_after_moves,   "Zobrist hash matches between algebraic_moves and FEN");
    CHECK(b.phash == phash_after_moves, "Pawn hash matches between algebraic_moves and FEN");

    // Make/unmake round-trip on Kiwipete must preserve full board state byte-for-byte
    CHECK(board_loadFromFen("r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1"),
          "load kiwipete");
    const sboard original = b;

    smove mlist[MAX_MOVES];
    const U8 mcount = movegen(mlist, NO_TT_MOVE);
    CHECK(mcount > 0, "kiwipete has moves");

    for (U8 i = 0; i < mcount; ++i) {
        move_make(mlist[i]);
        move_unmake(mlist[i]);
        CHECK(b.hash == original.hash, "hash restored after make/unmake");
        CHECK(b.phash == original.phash, "phash restored after make/unmake");
        CHECK(b.castle == original.castle, "castle restored after make/unmake");
        CHECK(b.ep == original.ep, "ep restored after make/unmake");
        CHECK(b.ply == original.ply, "ply restored after make/unmake");
        CHECK(b.rep_index == original.rep_index, "rep_index restored after make/unmake");
        CHECK(std::memcmp(b.pieces, original.pieces, sizeof(b.pieces)) == 0, "pieces restored");
        CHECK(std::memcmp(b.pawn_ctrl, original.pawn_ctrl, sizeof(b.pawn_ctrl)) == 0, "pawn_ctrl restored");
    }
}

void test_recognizer_0x88_bounds() {
    // Kings on rank 8 (sq >= 64) previously triggered out-of-bounds read on is_rim[64]
    CHECK(board_loadFromFen("4k3/8/8/8/8/8/8/4K3 w - - 0 1"), "load K vs K");
    CHECK(isDraw(), "K vs K is draw");

    CHECK(board_loadFromFen("4k3/8/8/8/4N3/8/8/4K3 w - - 0 1"), "load KN vs K with black king on rim");
    CHECK(!isDraw(), "KN vs K with lone king on rim is guarded (not immediate draw)");

    CHECK(board_loadFromFen("8/8/4k3/8/4N3/8/4K3/8 w - - 0 1"), "load KN vs K with kings off rim");
    CHECK(isDraw(), "KN vs K with kings off rim is draw");
}

void test_eval_and_ini_fixes() {
    // Verify sqNearK symmetry for Black vs White
    CHECK(e.sqNearK[WHITE][E1][E3] == 1, "sqNearK WHITE includes E3 in front of E1");
    CHECK(e.sqNearK[BLACK][E8][E6] == 1, "sqNearK BLACK includes E6 in front of E8");
    CHECK(e.sqNearK[WHITE][E8][E6] == 0, "sqNearK WHITE does not include E6 in front of E8");

    // Verify INI parsing fixes
    const int orig_kp = e.P_KNIGHT_PAIR;
    const int orig_rp = e.P_ROOK_PAIR;
    const int orig_kb = e.P_KING_BLOCKS_ROOK;

    processIniString("PENALTY_ROOK_PAIR 42");
    CHECK(e.P_ROOK_PAIR == 42, "PENALTY_ROOK_PAIR updates P_ROOK_PAIR");
    CHECK(e.P_KNIGHT_PAIR == orig_kp, "PENALTY_ROOK_PAIR does not clobber P_KNIGHT_PAIR");

    processIniString("PENALTY_KING_BLOCKS_ROOK 33");
    CHECK(e.P_KING_BLOCKS_ROOK == 33, "PENALTY_KING_BLOCKS_ROOK updates P_KING_BLOCKS_ROOK");

    // Restore defaults
    e.P_ROOK_PAIR = orig_rp;
    e.P_KING_BLOCKS_ROOK = orig_kb;

    // Symmetric start position should evaluate to +TEMPO for side to move
    CHECK(board_loadFromFen(STARTFEN), "load startpos for eval");
    const int eval_w = eval(-INF, INF, false);
    CHECK(eval_w == e.TEMPO, "startpos eval for white equals TEMPO");

    CHECK(board_loadFromFen("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR b KQkq - 0 1"),
          "load startpos black to move");
    const int eval_b = eval(-INF, INF, false);
    CHECK(eval_b == e.TEMPO, "startpos eval for black equals TEMPO");
}

void test_search_tactics_and_terminal() {
    mode = PROTO_UCI;

    // Mate in 1: Rd8#
    tt_clear();
    CHECK(board_loadFromFen("6k1/5ppp/8/8/8/8/5PPP/3R2K1 w - - 0 1"), "load mate-in-1");
    time_over = false;
    task = TASK_SEARCH;
    chronos = structtime{};
    chronos.depth = 3;
    chronos.flags = FDEPTH;
    search_run();
    CHECK(algebraic_writemove(get_last_best_move()) == "d1d8", "finds mate in 1 (d1d8)");

    // Mate in 2 (Paul Morphy's problem): 1. Ra6! bxa6 2. b7# (or 1...B~ 2. Rxa7#)
    tt_clear();
    CHECK(board_loadFromFen("kbK5/pp6/1P6/8/8/8/8/R7 w - - 0 1"), "load mate-in-2");
    time_over = false;
    task = TASK_SEARCH;
    chronos = structtime{};
    chronos.depth = 4;
    chronos.flags = FDEPTH;
    search_run();
    CHECK(algebraic_writemove(get_last_best_move()) == "a1a6", "finds mate in 2 (a1a6)");

    // Terminal position (already checkmated, 0 legal moves) must not crash
    tt_clear();
    CHECK(board_loadFromFen("3R2k1/5ppp/8/8/8/8/5PPP/6K1 b - - 1 1"), "load checkmated pos");
    CHECK(move_countLegal() == 0, "checkmated position has 0 legal moves");
    time_over = false;
    task = TASK_SEARCH;
    chronos = structtime{};
    chronos.depth = 2;
    chronos.flags = FDEPTH;
    search_run();
}

void test_clock_and_malformed_inputs() {
    const S64 t0 = gettime();
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    const S64 dt = gettime() - t0;
    CHECK(dt >= 30 && dt < 500, "steady_clock gettime() reports real milliseconds (no 10x bug)");

    // Malformed FENs must fail safely without corrupting board
    CHECK(board_loadFromFen(STARTFEN), "load valid FEN before malformed test");
    const U64 saved_hash = b.hash;
    CHECK(!board_loadFromFen(""), "empty FEN rejected");
    CHECK(!board_loadFromFen("not-a-valid-fen"), "garbage FEN rejected");
    CHECK(b.hash == saved_hash, "board preserved after failed FEN load");
}

} // namespace

int main() {
    setDefaultEval();
    tt_init();
    tt_setsize(4ULL << 20);
    ttpawn_setsize(1ULL << 20);
    tteval_setsize(2ULL << 20);
    initBook();

    test_perft_positions();
    test_zobrist_and_make_unmake();
    test_recognizer_0x88_bounds();
    test_eval_and_ini_fixes();
    test_search_tactics_and_terminal();
    test_clock_and_malformed_inputs();

    if (failures > 0) {
        std::fprintf(stderr, "FAILED: %d test(s) failed.\n", failures);
        return 1;
    }

    std::printf("ALL TESTS PASSED.\n");
    return 0;
}
