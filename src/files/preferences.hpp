#pragma once
#include "files/sort.hpp"
#include <optional>

namespace rove {
struct FolderPreferences {
    Order order;
    bool grid=true;
    bool downloads=false;
};
std::optional<GUserDirectory> viewScope(const string& path);
FolderPreferences folderPreferences(const string& path);
void rememberOrder(const string& path,Order order);
void rememberView(const string& path,bool grid);
}
