#include "util.h"
#include "0x88_math.h"
#include "attacks.h"
#include "chronos.h"
#include "move.h"
#include "movegen.h"
#include "search.h"
#include "transposition.h"

#include <algorithm>
#include <charconv>
#include <cinttypes>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <string_view>

namespace {

bool parse_depth_arg(std::string_view command, int default_depth, int& out_depth) {
    out_depth = default_depth;
    const std::size_t sp = command.find(' ');
    if (sp == std::string_view::npos) return true;

    std::string_view rest = command.substr(sp + 1);
    while (!rest.empty() && (rest.front() == ' ' || rest.front() == '\t')) {
        rest.remove_prefix(1);
    }
    if (rest.empty()) return true;

    int parsed = 0;
    const auto [ptr, ec] = std::from_chars(rest.data(), rest.data() + rest.size(), parsed);
    if (ec != std::errc{} || parsed < 1) return false;
    out_depth = std::clamp(parsed, 1, MAX_DEPTH);
    return true;
}

} // namespace

/* Retrieve principal variation from transposition table safely */
std::string util_pv() {
    const sboard rootb = b;
    std::string pv;

    U64 visited[MAX_DEPTH + 1]{};
    int visited_cnt = 0;

    smove m[MAX_MOVES];

    for (U8 depth = 1; depth <= sd.depth && depth <= MAX_DEPTH; ++depth) {
        U8 best = NO_TT_MOVE;
        tt_probe(0, 0, 0, &best);
        if (best == NO_TT_MOVE) break;

        /* Detect TT cycles */
        bool cycle = false;
        for (int k = 0; k < visited_cnt; ++k) {
            if (visited[k] == b.hash) {
                cycle = true;
                break;
            }
        }
        if (cycle) break;
        visited[visited_cnt++] = b.hash;

        const U8 mcount = movegen(m, NO_TT_MOVE);
        bool applied = false;

        for (U8 i = 0; i < mcount; ++i) {
            if (m[i].id == best) {
                move_make(m[i]);
                if (isAttacked(b.stm, b.king_loc[b.stm ^ 1])) {
                    move_unmake(m[i]);
                    break;
                }
                if (!pv.empty()) pv.push_back(' ');
                pv += algebraic_writemove(m[i]);
                applied = true;
                break;
            }
        }

        if (!applied) break;
    }

    b = rootb;
    return pv;
}

void perft_start(std::string_view command) {
    int depth = 4;
    if (!parse_depth_arg(command, 4, depth)) {
        std::printf("Usage: perft <depth>\n");
        return;
    }

    const S64 starttime = gettime();
    std::printf("Performance Test\n");
    for (int d = 1; d <= depth; ++d) {
        const U64 nodes = perft(static_cast<U8>(d));
        const S64 elapsed = gettime() - starttime;
        std::printf("%d:\t%" PRId64 " ms\t%" PRIu64 "\n", d, elapsed, nodes);
        std::fflush(stdout);
    }
}

U64 perft(U8 depth) {
    if (depth == 0) return 1;

    U64 nodes = 0;
    smove m[MAX_MOVES];
    const U8 mcount = movegen(m, NO_TT_MOVE);

    for (U8 i = 0; i < mcount; ++i) {
        move_make(m[i]);
        if (!isAttacked(b.stm, b.king_loc[b.stm ^ 1])) {
            nodes += perft(static_cast<U8>(depth - 1));
        }
        move_unmake(m[i]);
    }

    return nodes;
}

void util_bench(std::string_view command) {
    int depth = 6;
    if (!parse_depth_arg(command, 6, depth)) {
        std::printf("Usage: bench <depth>\n");
        return;
    }

    const S64 starttime = gettime();

    time_over = false;
    sd.myside    = b.stm;
    sd.starttime = starttime;
    sd.depth     = 0;
    sd.nodes     = 0;

    task = TASK_SEARCH;
    bench_mode = true;
    chronos.depth = depth;
    chronos.flags = FDEPTH;

    search_run();
    bench_mode = false;
    task = TASK_NOTHING;

    const S64 elapsed = std::max<S64>(1, gettime() - starttime);
    const U64 nps = (sd.nodes * 1000ULL) / static_cast<U64>(elapsed);

    std::printf("Nodes:\t%" PRIu64 "\nTime:\t%" PRId64 " ms\nNPS:\t%" PRIu64 "\n",
                sd.nodes, elapsed, nps);
    std::fflush(stdout);
}

smove strToMove(std::string_view a) {
    smove m{};
    if (a.size() < 4) return m;

    const int from = convert_a_0x88(a.substr(0, 2));
    const int to   = convert_a_0x88(a.substr(2, 2));
    if (!IS_SQ(from) || !IS_SQ(to)) return m;

    m.id         = 0;
    m.from       = static_cast<U8>(from);
    m.to         = static_cast<U8>(to);
    m.piece_from = b.pieces[from];
    m.piece_to   = b.pieces[from];
    m.piece_cap  = b.pieces[to];
    m.flags      = MFLAG_NORMAL;
    m.castle     = b.castle;
    m.ep         = b.ep;
    m.ply        = b.ply;
    m.score      = 0;

    /* default promotion to queen */
    if (m.piece_from == PAWN && (ROW(to) == ROW_1 || ROW(to) == ROW_8)) {
        m.piece_to = QUEEN;
        m.flags |= MFLAG_PROMOTION;
    }

    if (a.size() >= 5) {
        switch (a[4]) {
        case 'q': m.piece_to = QUEEN;  m.flags |= MFLAG_PROMOTION; break;
        case 'r': m.piece_to = ROOK;   m.flags |= MFLAG_PROMOTION; break;
        case 'b': m.piece_to = BISHOP; m.flags |= MFLAG_PROMOTION; break;
        case 'n': m.piece_to = KNIGHT; m.flags |= MFLAG_PROMOTION; break;
        default: break;
        }
    }

    // Castling
    if (m.piece_from == KING
     && ((from == E1 && (to == G1 || to == C1))
      || (from == E8 && (to == G8 || to == C8)))) {
        m.flags = MFLAG_CASTLE;
    }

    // En passant capture
    if (m.piece_from == PAWN
     && m.piece_cap == PIECE_EMPTY
     && (std::abs(from - to) == 15 || std::abs(from - to) == 17)) {
        m.flags = MFLAG_EPCAPTURE;
    }

    // Double pawn push
    if (m.piece_from == PAWN && std::abs(from - to) == 32) {
        m.flags |= MFLAG_EP;
    }

    return m;
}

bool algebraic_moves(std::string_view moves) {
    bool found_match = false;
    std::size_t pos = 0;

    while (pos < moves.size()) {
        while (pos < moves.size() && (moves[pos] == ' ' || moves[pos] == '\t')) {
            ++pos;
        }
        if (pos >= moves.size()) break;

        std::size_t end = pos;
        while (end < moves.size() && moves[end] != ' ' && moves[end] != '\t') {
            ++end;
        }

        const std::string_view tok = moves.substr(pos, end - pos);
        pos = end;

        const smove m = strToMove(tok);
        found_match = move_isLegal(m);
        if (!found_match) {
            break;
        }

        move_make(m);

        if (m.piece_from == PAWN || move_iscapt(m) || (m.flags & MFLAG_CASTLE)) {
            b.rep_index = 0;
            b.rep_stack[0] = b.hash;
        }
    }

    return found_match;
}

std::string algebraic_writemove(smove m) {
    static constexpr char parray[5] = {'\0', 'q', 'r', 'b', 'n'};

    char buf[6]{};
    convert_0x88_a(m.from, buf);
    convert_0x88_a(m.to, buf + 2);

    std::string out(buf, 4);
    if (m.piece_to != m.piece_from && m.piece_to >= QUEEN && m.piece_to <= KNIGHT) {
        out.push_back(parray[m.piece_to]);
    }
    return out;
}

void convert_0x88_a(int sq, char* a) noexcept {
    a[0] = static_cast<char>(COL(sq) + 'a');
    a[1] = static_cast<char>(ROW(sq) + '1');
    a[2] = '\0';
}

int convert_a_0x88(std::string_view a) noexcept {
    if (a.size() < 2) return -1;
    if (a[0] < 'a' || a[0] > 'h' || a[1] < '1' || a[1] > '8') return -1;
    return (a[0] - 'a') + (a[1] - '1') * 16;
}
