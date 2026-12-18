#include "chronos.h"
#include "com.h"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <string_view>

structtime chronos;

namespace {

constexpr S64 TIMEBUFFER = 500;
constexpr int MOVESTOGO  = 24;

std::string_view next_token(std::string_view& sv) {
    while (!sv.empty() && (sv.front() == ' ' || sv.front() == '\t')) {
        sv.remove_prefix(1);
    }
    const std::size_t pos = sv.find_first_of(" \t\r\n");
    if (pos == std::string_view::npos) {
        std::string_view tok = sv;
        sv = {};
        return tok;
    }
    std::string_view tok = sv.substr(0, pos);
    sv.remove_prefix(pos);
    return tok;
}

template <typename Int>
bool parse_int(std::string_view sv, Int& out) {
    if (sv.empty()) return false;
    Int val{};
    const auto [ptr, ec] = std::from_chars(sv.data(), sv.data() + sv.size(), val);
    if (ec != std::errc{} || ptr != sv.data() + sv.size()) return false;
    out = val;
    return true;
}

} // namespace

S64 gettime() noexcept {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

void time_uci_go(std::string_view command) {
    time_over = false;
    task = TASK_SEARCH;
    chronos = structtime{};

    // Skip "go"
    (void)next_token(command);

    while (!command.empty()) {
        const std::string_view tok = next_token(command);
        if (tok.empty()) break;

        if (tok == "infinite") {
            chronos.flags |= FINFINITE;
        } else if (tok == "ponder") {
            chronos.flags |= FINFINITE;
            task = TASK_PONDER;
        } else if (tok == "searchmoves") {
            chronos.flags |= FINFINITE;
            break;
        } else if (tok == "wtime") {
            if (parse_int(next_token(command), chronos.time[WHITE])) {
                chronos.flags |= FTIME;
            }
        } else if (tok == "btime") {
            if (parse_int(next_token(command), chronos.time[BLACK])) {
                chronos.flags |= FTIME;
            }
        } else if (tok == "winc") {
            if (parse_int(next_token(command), chronos.inc[WHITE])) {
                chronos.flags |= FINC;
            }
        } else if (tok == "binc") {
            if (parse_int(next_token(command), chronos.inc[BLACK])) {
                chronos.flags |= FINC;
            }
        } else if (tok == "movestogo") {
            if (parse_int(next_token(command), chronos.movestogo)) {
                chronos.flags |= FMOVESTOGO;
            }
        } else if (tok == "depth") {
            if (parse_int(next_token(command), chronos.depth)) {
                chronos.flags |= FDEPTH;
            }
        } else if (tok == "nodes") {
            if (parse_int(next_token(command), chronos.nodes)) {
                chronos.flags |= FNODES;
            }
        } else if (tok == "mate") {
            if (parse_int(next_token(command), chronos.mate)) {
                chronos.flags |= (FMATE | FINFINITE);
            }
        } else if (tok == "movetime") {
            if (parse_int(next_token(command), chronos.movetime)) {
                chronos.flags |= FMOVETIME;
            }
        }
    }

    if (chronos.flags == 0) {
        chronos.flags |= FINFINITE;
    }
}

int time_uci_ponderhit() {
    if (task != TASK_PONDER) return 0;

    chronos.flags &= static_cast<U8>(~FINFINITE);
    sd.starttime = gettime();
    task = TASK_SEARCH;
    return 0;
}

void time_xboard_go() {
    time_over = false;
    task = TASK_SEARCH;
    if (!chronos.flags) {
        chronos.flags = FINFINITE;
    }
}

void time_nothing_go() {
    time_over = false;
    task = TASK_SEARCH;
}

void time_calc_movetime() {
    if (chronos.flags & (FINFINITE | FDEPTH | FNODES)) return;

    if (chronos.flags & FMOVETIME) {
        const S64 buffer = std::min<S64>(TIMEBUFFER, chronos.movetime / 10);
        sd.movetime = std::max<S64>(1, chronos.movetime - buffer);
        return;
    }

    sd.movetime = 0;
    int movestogo = MOVESTOGO;
    if (chronos.flags & FMOVESTOGO) {
        movestogo = std::max(1, chronos.movestogo + 2);
    }

    if (chronos.time[sd.myside] < 0) chronos.time[sd.myside] = 0;
    if (chronos.inc[sd.myside]  < 0) chronos.inc[sd.myside]  = 0;

    if (chronos.flags & FTIME) sd.movetime += chronos.time[sd.myside] / movestogo;
    if (chronos.flags & FINC)  sd.movetime += chronos.inc[sd.myside];

    if (sd.movetime > TIMEBUFFER) {
        sd.movetime -= TIMEBUFFER;
    } else {
        sd.movetime = -1;
    }
}

bool time_stop_root() {
    if (time_over) return true;

    com();
    if (task == TASK_NOTHING) return true;

    if (chronos.flags & FINFINITE) return false;
    if (chronos.flags & FDEPTH)    return sd.depth > chronos.depth;
    if (chronos.flags & FNODES)    return sd.nodes >= chronos.nodes;
    if (chronos.flags & FMOVETIME) return (gettime() - sd.starttime) >= sd.movetime;

    return ((gettime() - sd.starttime) * 2) > sd.movetime;
}

bool time_stop() {
    if (sd.depth <= 1) return false;

    com();
    if (task == TASK_NOTHING) return true;

    if (chronos.flags & FINFINITE) return false;
    if (chronos.flags & FDEPTH)    return sd.depth > chronos.depth;
    if (chronos.flags & FNODES)    return sd.nodes >= chronos.nodes;
    if (chronos.flags & FMOVETIME) return (gettime() - sd.starttime) >= chronos.movetime;

    const S64 elapsed = gettime() - sd.starttime;
    if (elapsed > sd.movetime) {
        int movestogo = MOVESTOGO;
        if (chronos.flags & FMOVESTOGO) movestogo = chronos.movestogo;

        if (movestogo > 5 && elapsed < (sd.movetime * 2) && sd.movetime > 5000) {
            return false;
        }
        return true;
    }

    return false;
}
