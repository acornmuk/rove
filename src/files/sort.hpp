#pragma once
#include "common.hpp"

namespace rove {
enum class Sort { Name, Modified, Size, Extension };
struct Order {
    Sort field=Sort::Name;
    bool descending=false;
    bool operator==(const Order&) const=default;
};
void sortRows(vector<gpointer>& rows,Order order,bool downloads=false);
}
