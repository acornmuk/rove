#pragma once
#include "common.hpp"

namespace rove {
struct Disk {
    string source,path,format,kind,capacity,name;
    bool readonly=false,external=false;
    string state() const;
    string icon() const;
    string summary() const;
    void identify();
};
vector<Disk> storageList(GVolumeMonitor *volumes);
} // namespace rove
