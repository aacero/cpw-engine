#pragma once

#include "types.h"

void search_run();
void clearHistoryTable();
void clearKillers();
bool isRepetition() noexcept;
void CheckInput();

/* Exposed for testing & diagnostics */
smove get_last_best_move() noexcept;
