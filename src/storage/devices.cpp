#include "storage/devices.hpp"
#include <gio/gunixmounts.h>
#include <libudev.h>
#include <algorithm>

namespace rove {
using namespace std;
static constexpr const char* mediaRoots[]={"/media/","/mnt/","/run/media/"};
static constexpr uint64_t sectorBytes=512;

const char* Disk::kindName() const {
    switch(kind){
        case DiskKind::HardDisk:return "디스크";
        case DiskKind::Usb:return "USB";
        case DiskKind::SdCard:return "SD 카드";
        case DiskKind::Removable:return "이동식";
        case DiskKind::Network:return "네트워크";
        case DiskKind::Other:break;
    }
    return "기타";
}
string Disk::state() const {
    if(path.empty())return "미마운트";
    return readonly?"읽기 전용":"마운트됨";
}
string Disk::icon() const {
    if(kind==DiskKind::SdCard)return "media-flash-symbolic";
    if(kind==DiskKind::Network)return "folder-remote-symbolic";
    return external?"drive-removable-media-symbolic":"drive-harddisk-symbolic";
}
string Disk::summary() const {
    string text=kindName();
    for(auto &field:{capacity,format,state()})if(!field.empty())text+="  ·  "+field;
    return text;
}
void Disk::identify(){
    if(!source.starts_with("/dev/")){
        kind=source.starts_with("//")||source.find(':')!=string::npos?DiskKind::Network:DiskKind::Other;
        return;
    }
    auto sys="/sys/class/block/"+base(source);
    auto link=take(g_file_read_link(sys.c_str(),nullptr));
    auto read=[](string path){
        char *value=nullptr;
        if(!g_file_get_contents(path.c_str(),&value,nullptr,nullptr))return string();
        g_strstrip(value);return take(value);
    };
    auto disk=read(sys+"/partition").empty()?sys:sys+"/..";
    auto sectors=g_ascii_strtoull(read(sys+"/size").c_str(),nullptr,10);
    if(sectors)capacity=take(g_format_size_full(sectors*sectorBytes,G_FORMAT_SIZE_IEC_UNITS));
    external=true;
    if(read(disk+"/device/type")=="SD")kind=DiskKind::SdCard;
    else if(link.find("/usb")!=string::npos)kind=DiskKind::Usb;
    else if(read(disk+"/removable")=="1")kind=DiskKind::Removable;
    else {kind=DiskKind::HardDisk;external=false;}
}

vector<Disk> storageList(GVolumeMonitor *volumes){
    vector<Disk> result;
    auto mounts=g_unix_mounts_get(nullptr);
    for(auto m=mounts;m;m=m->next){
        auto entry=(GUnixMountEntry*)m->data;
        Disk d;
        d.path=g_unix_mount_get_mount_path(entry);
        d.source=g_unix_mount_get_device_path(entry);
        bool media=ranges::any_of(mediaRoots,[&](auto root){return d.path.starts_with(root);});
        if(!media&&(d.source.starts_with("/dev/loop")||!d.source.starts_with("/dev/")||
            (d.path!="/"&&g_unix_mount_is_system_internal(entry))))continue;
        d.format=g_unix_mount_get_fs_type(entry);
        d.readonly=g_unix_mount_is_readonly(entry);
        d.identify();
        d.name=d.path=="/"?"컴퓨터":display(base(d.path));
        result.push_back(move(d));
    }
    g_list_free_full(mounts,(GDestroyNotify)g_unix_mount_free);
    auto context=udev_new();
    auto list=g_volume_monitor_get_volumes(volumes);
    for(auto n=list;n;n=n->next){
        auto volume=G_VOLUME(n->data);
        Disk d;
        d.source=take(g_volume_get_identifier(volume,G_VOLUME_IDENTIFIER_KIND_UNIX_DEVICE));
        if(!d.source.starts_with("/dev/")||any_of(result.begin(),result.end(),[&](auto &r){return r.source==d.source;}))continue;
        d.identify();
        auto icon=g_volume_get_symbolic_icon(volume);
        string icons=icon?take(g_icon_to_string(icon)):"";
        g_clear_object(&icon);
        if(icons.find("flash-sd")!=string::npos){d.kind=DiskKind::SdCard;d.external=true;}
        auto drive=g_volume_get_drive(volume);
        if(drive&&g_drive_is_removable(drive)&&!d.external){d.kind=DiskKind::Removable;d.external=true;}
        g_clear_object(&drive);
        if(!d.external)continue;
        d.name=take(g_volume_get_name(volume));
        if(context){
            auto device=udev_device_new_from_subsystem_sysname(context,"block",base(d.source).c_str());
            if(device){
                if(auto type=udev_device_get_property_value(device,"ID_FS_TYPE"))d.format=type;
                udev_device_unref(device);
            }
        }
        result.push_back(move(d));
    }
    g_list_free_full(list,g_object_unref);
    if(context)udev_unref(context);
    stable_partition(result.begin(),result.end(),[](auto &d){return d.external;});
    return result;
}
} // namespace rove
