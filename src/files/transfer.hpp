#pragma once
#include "common.hpp"

namespace rove {
void checkError(GError *e);
void transfer(fs::path from,fs::path to,bool cut);
} // namespace rove
