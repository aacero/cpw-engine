#pragma once

#include "types.h"
#include <string_view>

int  com_send(std::string_view command);
int  com_sendmove(smove m);
int  com_uci(std::string_view command);
int  com_xboard(std::string_view command);
int  com_nothing(std::string_view command);
int  com();
int  com_init();
bool com_ismove(std::string_view command) noexcept;
