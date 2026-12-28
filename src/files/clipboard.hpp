#pragma once
#include "common.hpp"
#include <gtk/gtk.h>

namespace rove {
Paths unpack(GdkFileList *list);
string joinPaths(const Paths &paths);
GdkContentProvider* provider(Paths paths);
void clearCut();
} // namespace rove
