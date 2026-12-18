#include "search.h"
#include "0x88_math.h"
#include "attacks.h"
#include "book.h"
#include "chronos.h"
#include "com.h"
#include "console_ui.h"
#include "eval.h"
#include "move.h"
#include "movegen.h"
#include "quiescence.h"
#include "recognizer.h"
#include "transposition.h"
#include "util.h"

#include <algorithm>
#include <cinttypes>
#include <cstdio>
#include <cstdlib>
#include <string>

sSearchDriver sd;
bool time_over = false;

namespace {

constexpr bool DO_NULL = true;
constexpr bool NO_NULL = false;
constexpr bool IS_PV   = true;
constexpr bool NO_PV   = false;

constexpr int DRAW_OPENING = -10;
constexpr int DRAW_ENDGAME = 0;
constexpr int ASPIRATION   = 50;

U8    bestmove_id = NO_TT_MOVE;
smove move_to_make{};
bool  has_move_to_make = false;

int contempt() noexcept {
    int value = DRAW_OPENING;

    if (b.piece_material[sd.myside] < e.ENDGAME_MAT) {
        value = DRAW_ENDGAME;
    }

    return (b.stm == sd.myside) ? value : -value;
}

U64 countNps(U64 nodes, S64 elapsed_ms) noexcept {
    if (elapsed_ms <= 0) return 0;
    return (nodes * 1000ULL) / static_cast<U64>(elapsed_ms);
}

void setKillers(smove m, int ply) noexcept {
    if (ply < 0 || ply >= MAX_PLY) return;

    if (m.piece_cap == PIECE_EMPTY) {
        if (m.from != sd.killers[ply][0].from || m.to != sd.killers[ply][0].to) {
            sd.killers[ply][1] = sd.killers[ply][0];
        }
        sd.killers[ply][0] = m;
    }
}

void ReorderMoves(smove* m, U8 mcount, int ply) noexcept {
    if (ply < 0 || ply >= MAX_PLY) return;

    for (U8 j = 0; j < mcount; ++j) {
        if (m[j].from == sd.killers[ply][1].from
         && m[j].to   == sd.killers[ply][1].to
         && m[j].score < SORT_KILL - 1) {
            m[j].score = SORT_KILL - 1;
        }

        if (m[j].from == sd.killers[ply][0].from
         && m[j].to   == sd.killers[ply][0].to
         && m[j].score < SORT_KILL) {
            m[j].score = SORT_KILL;
        }
    }
}

int score_to_tt(int val, int ply) noexcept {
    if (val > INF - MAX_PLY)  return val + ply;
    if (val < -INF + MAX_PLY) return val - ply;
    return val;
}

int score_from_tt(int val, int ply) noexcept {
    if (val > INF - MAX_PLY)  return val - ply;
    if (val < -INF + MAX_PLY) return val + ply;
    return val;
}

void info_pv(int val) {
    char score[32];
    if (std::abs(val) < INF - 2000) {
        std::snprintf(score, sizeof(score), "cp %d", val);
    } else {
        if (val > 0) {
            std::snprintf(score, sizeof(score), "mate %d", (INF - val + 1) / 2);
        } else {
            std::snprintf(score, sizeof(score), "mate %d", -((INF + val + 1) / 2));
        }
    }

    const U64 nodes = sd.nodes;
    const S64 elapsed = std::max<S64>(0, gettime() - sd.starttime);
    const std::string pv = util_pv();

    char header[256];
    if (mode == PROTO_NOTHING) {
        std::snprintf(header, sizeof(header), " %2d. %9" PRIu64 "  %5" PRId64 " %5d ",
                      static_cast<int>(sd.depth), nodes, elapsed / 10, val);
    } else {
        std::snprintf(header, sizeof(header),
                      "info depth %d score %s time %" PRId64 " nodes %" PRIu64 " nps %" PRIu64 " pv ",
                      static_cast<int>(sd.depth), score, elapsed, nodes, countNps(nodes, elapsed));
    }

    std::string line(header);
    line += pv;
    com_send(line);
}

void ageHistoryTable() noexcept {
    for (int cl = 0; cl < 2; ++cl) {
        for (int i = 0; i < 128; ++i) {
            for (int j = 0; j < 128; ++j) {
                sd.history[cl][i][j] /= 8;
                sd.cutoff[cl][i][j] = 100;
            }
        }
    }
}

void search_clearDriver() {
    sd.myside    = b.stm;
    sd.starttime = gettime();
    sd.movetime  = 0;
    sd.depth     = 0;
    sd.nodes     = 0;
    sd.q_nodes   = 0;

    bestmove_id      = NO_TT_MOVE;
    move_to_make     = smove{};
    has_move_to_make = false;
}

int Search(int depth, int ply, int alpha, int beta, bool can_null, bool is_pv) {
    int  val = -INF;
    U8   bestmove = NO_TT_MOVE;
    U8   tt_move_index = NO_TT_MOVE;
    U8   tt_flag = TT_ALPHA;
    bool raised_alpha = false;
    bool f_prune = false;
    int  moves_tried = 0;
    const int mate_value = INF - ply;
    smove movelist[MAX_MOVES];

    tt_prefetch(b.hash);

    CheckInput();
    if (time_over) return 0;

    if (ply >= MAX_PLY - 1 || b.rep_index >= REP_STACK_SIZE - 2) {
        return eval(alpha, beta, true);
    }

    /* Mate distance pruning */
    if (alpha < -mate_value)    alpha = -mate_value;
    if (beta  > mate_value - 1) beta  = mate_value - 1;
    if (alpha >= beta) return alpha;

    /* Check extension */
    const bool flagInCheck = isAttacked(static_cast<U8>(b.stm ^ 1), b.king_loc[b.stm]);
    if (flagInCheck) depth += 1;

    if (depth < 1) {
        return Quiesce(alpha, beta);
    }

    sd.nodes++;

    if (isRepetition() || (!flagInCheck && (b.ply >= 100 || isDraw()))) {
        return contempt();
    }

    /* Transposition table probe */
    const U8 tt_depth = static_cast<U8>(std::clamp(depth, 0, 255));
    if ((val = tt_probe(tt_depth, alpha, beta, &tt_move_index)) != INVALID) {
        val = score_from_tt(val, ply);
        if (!is_pv || (val > alpha && val < beta)) {
            return val;
        }
    }

    /* Static null move / reverse futility pruning */
    if (depth < 3
     && !is_pv
     && !flagInCheck
     && std::abs(beta) < INF - MAX_PLY) {
        const int static_eval = eval(alpha, beta, true);
        const int eval_margin = 120 * depth;
        if (static_eval - eval_margin >= beta) {
            return static_eval - eval_margin;
        }
    }

    /* Adaptive null move pruning */
    if (depth > 2
     && can_null
     && !is_pv
     && eval(alpha, beta, true) > beta
     && b.piece_material[b.stm] > e.ENDGAME_MAT
     && !flagInCheck) {
        const S8 ep_old = b.ep;
        move_makeNull();

        const int R = (depth > 6) ? 3 : 2;
        val = -Search(depth - R - 1, ply + 1, -beta, -beta + 1, NO_NULL, NO_PV);

        move_unmakeNull(ep_old);

        if (time_over) return 0;
        if (val >= beta) return beta;
    }

    /* Razoring */
    if (!is_pv
     && !flagInCheck
     && tt_move_index == NO_TT_MOVE
     && can_null
     && depth <= 3) {
        const int threshold = alpha - 300 - (depth - 1) * 60;
        if (eval(alpha, beta, true) < threshold) {
            val = Quiesce(alpha, beta);
            if (val < threshold) return alpha;
        }
    }

    /* Futility pruning setup */
    static constexpr int fmargin[4] = {0, 200, 300, 500};
    if (depth <= 3
     && !is_pv
     && !flagInCheck
     && std::abs(alpha) < 9000
     && eval(alpha, beta, true) + fmargin[depth] <= alpha) {
        f_prune = true;
    }

    const U8 mcount = movegen(movelist, tt_move_index);
    ReorderMoves(movelist, mcount, ply);
    if (mcount > 0) {
        bestmove = movelist[0].id;
    }

    for (U8 i = 0; i < mcount; ++i) {
        const U8 cl = b.stm;
        movegen_sort(mcount, movelist, i);
        const smove move = movelist[i];
        move_make(move);

        /* filter illegal moves */
        if (isAttacked(b.stm, b.king_loc[b.stm ^ 1])) {
            move_unmake(move);
            continue;
        }

        const bool givesCheck = isAttacked(static_cast<U8>(b.stm ^ 1), b.king_loc[b.stm]);

        /* Futility pruning */
        if (f_prune
         && moves_tried > 0
         && !move_iscapt(move)
         && !move_isprom(move)
         && !givesCheck) {
            move_unmake(move);
            continue;
        }

        sd.cutoff[cl][move.from][move.to] -= 1;
        moves_tried++;
        int reduction_depth = 0;
        int new_depth = depth - 1;

        /* Late Move Reduction (LMR) */
        if (!is_pv
         && new_depth > 3
         && moves_tried > 3
         && !givesCheck
         && !flagInCheck
         && sd.cutoff[cl][move.from][move.to] < 50
         && (move.from != sd.killers[ply][0].from || move.to != sd.killers[ply][0].to)
         && (move.from != sd.killers[ply][1].from || move.to != sd.killers[ply][1].to)
         && !move_iscapt(move)
         && !move_isprom(move)) {
            sd.cutoff[cl][move.from][move.to] = 50;
            reduction_depth = 1;
            if (moves_tried > 6) reduction_depth += 1;
            new_depth -= reduction_depth;
        }

        auto do_pvs = [&](int search_depth) -> int {
            if (!raised_alpha) {
                return -Search(search_depth, ply + 1, -beta, -alpha, DO_NULL, is_pv);
            }
            int scout = -Search(search_depth, ply + 1, -alpha - 1, -alpha, DO_NULL, NO_PV);
            if (scout > alpha) {
                return -Search(search_depth, ply + 1, -beta, -alpha, DO_NULL, IS_PV);
            }
            return scout;
        };

        val = do_pvs(new_depth);

        if (reduction_depth > 0 && val > alpha) {
            new_depth += reduction_depth;
            val = do_pvs(new_depth);
        }

        move_unmake(move);
        if (time_over) return 0;

        if (val > alpha) {
            bestmove = move.id;
            sd.cutoff[cl][move.from][move.to] += 6;

            if (val >= beta) {
                if (!move_iscapt(move) && !move_isprom(move)) {
                    setKillers(move, ply);
                    sd.history[cl][move.from][move.to] += depth * depth;

                    if (sd.history[cl][move.from][move.to] > SORT_KILL) {
                        for (int c = 0; c < 2; ++c) {
                            for (int a = 0; a < 128; ++a) {
                                for (int d = 0; d < 128; ++d) {
                                    sd.history[c][a][d] /= 2;
                                }
                            }
                        }
                    }
                }
                tt_flag = TT_BETA;
                alpha = beta;
                break;
            }

            raised_alpha = true;
            tt_flag = TT_EXACT;
            alpha = val;
        }
    }

    if (moves_tried == 0) {
        bestmove = NO_TT_MOVE;
        alpha = flagInCheck ? (-INF + ply) : contempt();
    }

    tt_save(tt_depth, score_to_tt(alpha, ply), tt_flag, bestmove);
    return alpha;
}

int search_root(U8 depth, int alpha, int beta) {
    smove movelist[MAX_MOVES];
    int val = -INF;
    int best = -INF;

    int search_depth = depth;
    const bool flagInCheck = isAttacked(static_cast<U8>(b.stm ^ 1), b.king_loc[b.stm]);
    if (flagInCheck) ++search_depth;

    const U8 mcount = movegen(movelist, bestmove_id);

    for (U8 i = 0; i < mcount; ++i) {
        const U8 cl = b.stm;
        movegen_sort(mcount, movelist, i);

        if (movelist[i].piece_cap == KING) {
            alpha = INF;
            bestmove_id = movelist[i].id;
            move_to_make = movelist[i];
            has_move_to_make = true;
            return INF;
        }

        move_make(movelist[i]);

        if (isAttacked(b.stm, b.king_loc[b.stm ^ 1])) {
            move_unmake(movelist[i]);
            continue;
        }

        /* Ensure we always have at least one legal move selected */
        if (!has_move_to_make) {
            bestmove_id = movelist[i].id;
            move_to_make = movelist[i];
            has_move_to_make = true;
        }

        sd.cutoff[cl][movelist[i].from][movelist[i].to] -= 1;

        if (best == -INF) {
            val = -Search(search_depth - 1, 1, -beta, -alpha, DO_NULL, IS_PV);
        } else {
            val = -Search(search_depth - 1, 1, -alpha - 1, -alpha, DO_NULL, NO_PV);
            if (val > alpha) {
                val = -Search(search_depth - 1, 1, -beta, -alpha, DO_NULL, IS_PV);
            }
        }

        move_unmake(movelist[i]);

        if (time_over) break;

        if (val > best) best = val;

        if (val > alpha) {
            bestmove_id = movelist[i].id;
            move_to_make = movelist[i];
            has_move_to_make = true;

            if (val >= beta) {
                tt_save(static_cast<U8>(search_depth), score_to_tt(beta, 0), TT_BETA, bestmove_id);
                info_pv(beta);
                return beta;
            }

            alpha = val;
            tt_save(static_cast<U8>(search_depth), score_to_tt(alpha, 0), TT_EXACT, bestmove_id);
            info_pv(val);
        }
    }

    if (has_move_to_make) {
        tt_save(static_cast<U8>(search_depth), score_to_tt(alpha, 0), TT_EXACT, bestmove_id);
    }
    return alpha;
}

int search_widen(U8 depth, int val) {
    const int alpha = std::max(-INF, val - ASPIRATION);
    const int beta  = std::min( INF, val + ASPIRATION);

    int temp = search_root(depth, alpha, beta);
    if (!time_over && (temp <= alpha || temp >= beta)) {
        temp = search_root(depth, -INF, INF);
    }
    return temp;
}

void search_iterate() {
    const int move_count = move_countLegal();
    if (move_count == 0) {
        if (mode == PROTO_UCI) {
            com_send("bestmove 0000");
        }
        return;
    }

    sd.depth = 1;
    int val = search_root(sd.depth, -INF, INF);

    for (sd.depth = 2; sd.depth <= MAX_DEPTH; ++sd.depth) {
        if (time_stop_root() || time_over) break;
        if (move_count == 1 && sd.depth == 5) break;

        val = search_widen(sd.depth, val);
    }

    if (has_move_to_make) {
        com_sendmove(move_to_make);
    } else if (mode == PROTO_UCI) {
        com_send("bestmove 0000");
    }
}

} // namespace

void search_run() {
    if (chronos.flags & (FTIME | FINC | FMOVESTOGO)) {
        if (getBookMove(BOOK_BROAD)) return;
    }

    search_clearDriver();
    time_calc_movetime();
    ageHistoryTable();
    if (mode == PROTO_NOTHING) printSearchHeader();

    search_iterate();
}

bool isRepetition() noexcept {
    const int limit = std::min(b.rep_index, REP_STACK_SIZE);
    for (int i = 0; i < limit; ++i) {
        if (b.rep_stack[i] == b.hash) {
            return true;
        }
    }
    return false;
}

void clearHistoryTable() {
    for (int cl = 0; cl < 2; ++cl) {
        for (int i = 0; i < 128; ++i) {
            for (int j = 0; j < 128; ++j) {
                sd.history[cl][i][j] = 0;
                sd.cutoff[cl][i][j]  = 100;
            }
        }
    }
}

void clearKillers() {
    for (int p = 0; p < MAX_PLY; ++p) {
        sd.killers[p][0] = smove{};
        sd.killers[p][1] = smove{};
    }
}

void CheckInput() {
    if (!time_over && !(sd.nodes & 4095ULL)) {
        time_over = time_stop();
    }
}

smove get_last_best_move() noexcept {
    return move_to_make;
}
