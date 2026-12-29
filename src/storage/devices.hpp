#pragma once
#include "common.hpp"

namespace rove {
enum class DiskKind { HardDisk, Usb, SdCard, Removable, Network, Other };
struct Disk {
    string source,path,format,capacity,name;
    DiskKind kind=DiskKind::HardDisk;
    bool readonly=false,external=false;
    const char* kindName() const;
    string state() const;
    string icon() const;
    string summary() const;
    void identify();
};
vector<Disk> storageList(GVolumeMonitor *volumes);
} // namespace rove
