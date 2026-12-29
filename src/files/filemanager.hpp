#pragma once
#include <gio/gio.h>

namespace rove {
void registerFileManager(GApplication *application);
void unregisterFileManager(GApplication *application);
} // namespace rove
