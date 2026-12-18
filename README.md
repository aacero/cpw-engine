# CPW-Engine

A public-domain didactic 0x88 chess engine from the [Chessprogramming Wiki](https://www.chessprogramming.org/CPW-Engine), originally created by Edmund Moshammer and Pawel Koziol and modernized to C++23.

## Building

Requires CMake 3.20+ and a C++23 compiler (GCC, Clang, or MSVC).

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
```

To build with AddressSanitizer + UndefinedBehaviorSanitizer enabled:

```bash
cmake -B build-san -DCMAKE_BUILD_TYPE=Debug -DCPW_ENABLE_SANITIZERS=ON
cmake --build build-san -j
ctest --test-dir build-san --output-on-failure
```

## Usage

`cpw` is a standalone chess engine binary (`./build/cpw`) meant to be used either through a **chess GUI** or directly from the **command line**.

### 1. With a Chess GUI (Recommended — UCI)

Point any UCI-compliant chess GUI (e.g. **Cute Chess**, **Arena**, **BanksiaGUI**, **Scid vs. PC**, **En Croissant**, **Nibbler**) to the `cpw` executable.

Supported UCI commands and options:
- `uci`, `isready`, `ucinewgame`, `stop`, `ponderhit`, `quit`
- `position [startpos | fen <fen>] [moves <m1> <m2> ...]`
- `go [wtime | btime | winc | binc | movestogo | depth | nodes | movetime | infinite | ponder]`
- `setoption name Hash value <1..1024>` (MB)
- `setoption name Ponder value <true|false>`

### 2. XBoard / WinBoard Protocol

Send `xboard` to switch to basic Chess Engine Communication Protocol (CECP) mode (`new`, `force`, `white`, `black`, `st`, `sd`, `time`, `otim`, `go`, `quit`, coordinate moves).

### 3. Interactive Console / Diagnostics

Run `./build/cpw` directly in a terminal and enter commands:

| Command | Description |
|---|---|
| `d` | Display the current board |
| `e2e4` | Play a move in coordinate notation (engine replies automatically) |
| `go` | Ask the engine to search and play for the side to move |
| `new` | Reset to the starting position |
| `pos <FEN>` | Load a position from FEN |
| `sd <n>` | Set fixed search depth (plies) |
| `st <n>` | Set fixed search time (seconds) |
| `eval` | Print detailed static evaluation breakdown |
| `stat` | Print search node and quiescence statistics |
| `perft <n>` | Run move-generation performance/correctness test up to depth `n` |
| `bench <n>` | Benchmark search speed to depth `n` |
| `help` | List available commands |
| `quit` | Exit |

### Optional Configuration Files

Place either file in the working directory when launching `cpw`:
- **`cpw.ini`** — Overrides evaluation weights (`PAWN_VALUE`, `BISHOP_PAIR`, `ROOK_OPEN`, `TEMPO`, etc.; `;` starts a comment line).
- **`cpw_book.txt`** — Custom opening book lines in coordinate notation (`e2e4 e7e5 ...`; append `-` after a move to exclude it; `;` starts a comment line). Falls back to the built-in opening book if omitted.

## References

- Chessprogramming Wiki page (recovered from the old `wikispaces.com` site): https://chessprogramming.org/CPW-Engine
- Original upstream repository: https://github.com/nescitus/cpw-engine
- Maintained fork: https://github.com/aacero/cpw-engine
