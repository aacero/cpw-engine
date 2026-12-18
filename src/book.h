#pragma once

#include <string_view>

void initBook();
bool getBookMove(int book_type);
void book_addline(int line_no, std::string_view movestring);
