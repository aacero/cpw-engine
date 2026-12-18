#pragma once

#include "types.h"
#include <string_view>

[[nodiscard]] S64 gettime() noexcept;
int  time_uci_ponderhit();
void time_uci_go(std::string_view command);
void time_xboard_go();
void time_nothing_go();
void time_calc_movetime();
bool time_stop_root();
bool time_stop();
