#include "board.h"
#include "book.h"
#include "com.h"
#include "eval.h"
#include "search.h"
#include "transposition.h"
#include "types.h"

int main() {
    com_init();
    setDefaultEval();
    tt_init();
    tt_setsize(64ULL << 20);     // 64 MB main TT
    ttpawn_setsize(16ULL << 20); // 16 MB pawn hash
    tteval_setsize(32ULL << 20); // 32 MB eval hash
    initBook();

    board_loadFromFen(STARTFEN);

    while (!should_quit) {
        if (task == TASK_NOTHING) {
            com();
        } else {
            search_run();
            task = TASK_NOTHING;
        }
    }

    return 0;
}
