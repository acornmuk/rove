#pragma once
#include "common.hpp"
#include <gtk/gtk.h>

namespace rove {
Paths unpack(GdkFileList *list);
GdkContentProvider* provider(Paths paths);
void clearCut();
} // namespace rove
