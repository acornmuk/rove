#pragma once
#include "files/sort.hpp"
#include <optional>

namespace rove {
enum class ViewMode { Grid, List, Compact };
const char* viewName(ViewMode mode);
struct FolderPreferences {
    Order order;
    ViewMode view=ViewMode::Grid;
    bool downloads=false;
};
std::optional<GUserDirectory> viewScope(const string& path);
FolderPreferences folderPreferences(const string& path);
void rememberOrder(const string& path,Order order);
void rememberView(const string& path,ViewMode mode);
}
