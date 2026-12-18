#include "com.h"
#include "board.h"
#include "chronos.h"
#include "console_ui.h"
#include "eval.h"
#include "move.h"
#include "search.h"
#include "transposition.h"
#include "util.h"

#include <algorithm>
#include <charconv>
#include <cstdio>
#include <string>
#include <string_view>

eproto    mode = PROTO_NOTHING;
etask     task = TASK_NOTHING;
s_options options;
bool      should_quit = false;
bool      bench_mode = false;

namespace {

bool debug_mode = false;

#ifdef _WIN32
#include <windows.h>

bool   is_pipe = false;
HANDLE hstdin = nullptr;

bool input_ready() {
    if (task == TASK_NOTHING) return true;

    DWORD dw = 0;
    if (is_pipe) {
        if (!PeekNamedPipe(hstdin, nullptr, 0, nullptr, &dw, nullptr)) return true;
        return dw > 0;
    }

    GetNumberOfConsoleInputEvents(hstdin, &dw);
    if (dw > 1) {
        task = TASK_NOTHING;
        time_over = true;
    }
    return false;
}

#else
#include <poll.h>
#include <unistd.h>

bool input_ready() {
    if (task == TASK_NOTHING) return true;

    pollfd pfd{};
    pfd.fd = STDIN_FILENO;
    pfd.events = POLLIN;

    const int ret = poll(&pfd, 1, 0);
    if (ret <= 0) return false;
    return (pfd.revents & (POLLIN | POLLHUP | POLLERR)) != 0;
}
#endif

bool read_line(std::string& out) {
    out.clear();
    char chunk[1024];

    while (std::fgets(chunk, sizeof(chunk), stdin) != nullptr) {
        out.append(chunk);
        if (!out.empty() && out.back() == '\n') {
            break;
        }
    }

    if (out.empty() && (std::feof(stdin) || std::ferror(stdin))) {
        return false;
    }

    while (!out.empty() && (out.back() == '\n' || out.back() == '\r')) {
        out.pop_back();
    }
    return true;
}

std::string_view trim_left(std::string_view sv) {
    while (!sv.empty() && (sv.front() == ' ' || sv.front() == '\t')) {
        sv.remove_prefix(1);
    }
    return sv;
}

std::string_view trim(std::string_view sv) {
    sv = trim_left(sv);
    while (!sv.empty() && (sv.back() == ' ' || sv.back() == '\t')) {
        sv.remove_suffix(1);
    }
    return sv;
}

bool parse_int(std::string_view sv, int& out) {
    sv = trim(sv);
    if (sv.empty()) return false;
    int val = 0;
    const auto [ptr, ec] = std::from_chars(sv.data(), sv.data() + sv.size(), val);
    if (ec != std::errc{}) return false;
    out = val;
    return true;
}

} // namespace

int com_init() {
#ifdef _WIN32
    DWORD dw = 0;
    hstdin = GetStdHandle(STD_INPUT_HANDLE);
    is_pipe = !GetConsoleMode(hstdin, &dw);
    if (!is_pipe) {
        SetConsoleMode(hstdin, dw & ~(ENABLE_MOUSE_INPUT | ENABLE_WINDOW_INPUT));
        FlushConsoleInputBuffer(hstdin);
    }
#endif

    std::setvbuf(stdin,  nullptr, _IONBF, 0);
    std::setvbuf(stdout, nullptr, _IONBF, 0);

    chronos.movetime = 5000;
    chronos.flags    = FMOVETIME;
    return 0;
}

int com() {
    if (bench_mode || should_quit) return 0;
    if (!input_ready()) return 0;

    std::string line;
    if (!read_line(line)) {
        should_quit = true;
        if (task == TASK_PONDER || (chronos.flags & FINFINITE)) {
            task = TASK_NOTHING;
            time_over = true;
        }
        return 0;
    }

    const std::string_view cmd = trim(line);
    if (cmd.empty()) return 0;

    /* While searching or pondering, handle control commands without corrupting board state */
    if (task != TASK_NOTHING) {
        if (mode == PROTO_UCI) {
            if (cmd == "isready") {
                com_send("readyok");
            } else if (cmd == "ponderhit") {
                time_uci_ponderhit();
            } else if (cmd == "stop") {
                task = TASK_NOTHING;
                time_over = true;
            } else if (cmd == "quit") {
                should_quit = true;
                task = TASK_NOTHING;
                time_over = true;
            }
        } else {
            if (cmd == "quit") {
                should_quit = true;
            }
            task = TASK_NOTHING;
            time_over = true;
        }
        return 0;
    }

    switch (mode) {
    case PROTO_XBOARD:
        com_xboard(cmd);
        break;
    case PROTO_UCI:
        com_uci(cmd);
        break;
    case PROTO_NOTHING:
        com_nothing(cmd);
        break;
    }

    return 0;
}

int com_nothing(std::string_view command) {
    if (command == "xboard") {
        com_xboard(command);
    } else if (command == "uci") {
        com_uci(command);
    } else if (command == "perft" || command.starts_with("perft ")) {
        perft_start(command);
    } else if (command == "bench" || command.starts_with("bench ")) {
        util_bench(command);
    } else if (command == "eval") {
        printEval();
    } else if (command == "stat") {
        printStats();
    } else if (command == "d") {
        board_display();
    } else if (command == "new") {
        board_loadFromFen(STARTFEN);
    } else if (command.starts_with("pos ")) {
        if (!board_loadFromFen(command.substr(4))) {
            com_send("Invalid FEN string");
        }
    } else if (command == "go") {
        time_nothing_go();
    } else if (command == "quit") {
        should_quit = true;
    } else if (command == "help") {
        printHelp();
    } else if (com_ismove(command)) {
        if (algebraic_moves(command)) {
            time_nothing_go();
        } else {
            com_send("Sorry, this is not a legal move");
        }
    } else if (command.starts_with("st ")) {
        int secs = 0;
        if (parse_int(command.substr(3), secs) && secs > 0) {
            chronos.movetime = static_cast<S64>(secs) * 1000;
            chronos.flags = FMOVETIME;
        }
    } else if (command.starts_with("sd ")) {
        int d = 0;
        if (parse_int(command.substr(3), d) && d > 0) {
            chronos.depth = std::clamp(d, 1, MAX_DEPTH);
            chronos.flags = FDEPTH;
        }
    } else {
        std::string msg(command);
        msg += " - UNKNOWN COMMAND (type 'help' for a list of commands)";
        com_send(msg);
    }

    return 0;
}

int com_xboard(std::string_view command) {
    if (command == "xboard") {
        mode = PROTO_XBOARD;
    } else if (command == "new") {
        board_loadFromFen(STARTFEN);
    } else if (command == "force") {
        task = TASK_NOTHING;
    } else if (command == "white") {
        sd.myside = WHITE;
    } else if (command == "black") {
        sd.myside = BLACK;
    } else if (command.starts_with("st ")) {
        int secs = 0;
        if (parse_int(command.substr(3), secs) && secs > 0) {
            chronos.movetime = static_cast<S64>(secs) * 1000;
            chronos.flags = FMOVETIME;
        }
    } else if (command.starts_with("sd ")) {
        int d = 0;
        if (parse_int(command.substr(3), d) && d > 0) {
            chronos.depth = std::clamp(d, 1, MAX_DEPTH);
            chronos.flags = FDEPTH;
        }
    } else if (command.starts_with("time ")) {
        int centisecs = 0;
        if (parse_int(command.substr(5), centisecs)) {
            chronos.time[sd.myside] = static_cast<S64>(centisecs) * 10;
            chronos.flags = FTIME;
        }
    } else if (command.starts_with("otim ")) {
        int centisecs = 0;
        if (parse_int(command.substr(5), centisecs)) {
            chronos.time[sd.myside ^ 1] = static_cast<S64>(centisecs) * 10;
            chronos.flags = FTIME;
        }
    } else if (command == "go") {
        time_xboard_go();
    } else if (command == "quit") {
        should_quit = true;
    } else if (com_ismove(command)) {
        if (algebraic_moves(command)) {
            time_xboard_go();
        }
    }

    return 0;
}

int com_uci(std::string_view command) {
    if (command == "uci") {
        mode = PROTO_UCI;

        std::string id_name = std::string("id name CPW-Engine ") + VERSION_STRING;
        com_send(id_name);
        com_send("id author Computer Chess Wiki");
        com_send("option name Hash type spin default 64 min 1 max 1024");
        com_send("option name Ponder type check default true");
        com_send("uciok");
    } else if (command == "isready") {
        com_send("readyok");
    } else if (command.starts_with("setoption")) {
        const std::size_t name_pos = command.find("name ");
        if (name_pos != std::string_view::npos) {
            std::string_view rest = command.substr(name_pos + 5);
            std::string_view opt_name;
            std::string_view opt_val;

            const std::size_t val_pos = rest.find(" value ");
            if (val_pos != std::string_view::npos) {
                opt_name = trim(rest.substr(0, val_pos));
                opt_val  = trim(rest.substr(val_pos + 7));
            } else {
                opt_name = trim(rest);
            }

            if (opt_name == "Ponder") {
                options.ponder = (opt_val == "true");
            } else if (opt_name == "Hash") {
                int val = 0;
                if (parse_int(opt_val, val)) {
                    const std::size_t mb = static_cast<std::size_t>(std::clamp(val, 1, 1024));
                    tt_setsize(mb << 20);
                    ttpawn_setsize(mb << 18);
                    tteval_setsize(mb << 19);
                }
            }
        }
    } else if (command == "ucinewgame") {
        tt_clear();
        ttpawn_clear();
        tteval_clear();
        clearHistoryTable();
        clearKillers();
        board_loadFromFen(STARTFEN);
    } else if (command.starts_with("position")) {
        const std::size_t moves_pos = command.find(" moves ");
        const std::string_view pos_part = (moves_pos != std::string_view::npos)
            ? command.substr(0, moves_pos)
            : command;

        if (pos_part.starts_with("position fen ")) {
            board_loadFromFen(pos_part.substr(13));
        } else if (pos_part.starts_with("position startpos")) {
            board_loadFromFen(STARTFEN);
        }

        if (moves_pos != std::string_view::npos) {
            algebraic_moves(command.substr(moves_pos + 7));
        }
    } else if (command == "go" || command.starts_with("go ")) {
        time_uci_go(command);
    } else if (command.starts_with("debug ")) {
        debug_mode = (command != "debug off");
    } else if (command == "ponderhit") {
        time_uci_ponderhit();
    } else if (command == "stop") {
        task = TASK_NOTHING;
        time_over = true;
    } else if (command == "quit") {
        should_quit = true;
        task = TASK_NOTHING;
        time_over = true;
    }

    (void)debug_mode;
    return 0;
}

int com_send(std::string_view command) {
    std::printf("%.*s\n", static_cast<int>(command.size()), command.data());
    std::fflush(stdout);
    return 0;
}

int com_sendmove(smove m) {
    std::string out;
    switch (mode) {
    case PROTO_XBOARD:  out = "move ";     break;
    case PROTO_UCI:     out = "bestmove "; break;
    case PROTO_NOTHING: out = "CPW: ";     break;
    }

    out += algebraic_writemove(m);
    com_send(out);

    if (mode == PROTO_XBOARD || mode == PROTO_NOTHING) {
        move_make(m);
    }

    return 0;
}

bool com_ismove(std::string_view command) noexcept {
    if (command.size() < 4) return false;

    const bool coords_ok =
        command[0] >= 'a' && command[0] <= 'h'
     && command[1] >= '1' && command[1] <= '8'
     && command[2] >= 'a' && command[2] <= 'h'
     && command[3] >= '1' && command[3] <= '8';

    if (!coords_ok) return false;
    if (command.size() == 4) return true;

    const char c4 = command[4];
    return c4 == ' ' || c4 == '\t' || c4 == '\n' || c4 == '\r'
        || c4 == '-' || c4 == 'q'  || c4 == 'r'  || c4 == 'b' || c4 == 'n';
}
