#include "window.hpp"
#include <algorithm>

namespace rove {
using namespace std;

static fs::path pinsFile(){return fs::path(g_get_user_config_dir())/"rove"/"pins";}
static Paths& sharedPins(){
    static Paths pins=[]{
        Paths saved;
        char *buf=nullptr;gsize length=0;
        if(g_file_get_contents(pinsFile().c_str(),&buf,&length,nullptr)){
            for(size_t i=0;i<length;){string val=buf+i;if(!val.empty())saved.push_back(val);i+=val.size()+1;}
            g_free(buf);
        }
        return saved;
    }();
    return pins;
}
bool Window::pinned(){auto &pins=sharedPins();return find(pins.begin(),pins.end(),path)!=pins.end();}
void Window::sidebar(){
    sidebarItems.clear();
    clearBox(rail);
    auto &pins=sharedPins();
    auto shortcut=[this](string icon,string name,string dir){
        auto b=add(rail,btn(icon,display(dir),[this,dir]{go(dir);},name));
        sidebarItems.push_back({b,dir,false});
    };
    add(rail,label("바로가기","section"));
    shortcut("user-home-symbolic","홈",home);
    struct Shortcut { GUserDirectory id; const char *name; const char *icon; };
    static constexpr Shortcut folders[]={
        {G_USER_DIRECTORY_DOWNLOAD,"다운로드","folder-download-symbolic"},
        {G_USER_DIRECTORY_DESKTOP,"바탕 화면","user-desktop-symbolic"},
        {G_USER_DIRECTORY_DOCUMENTS,"문서","folder-documents-symbolic"},
        {G_USER_DIRECTORY_PICTURES,"사진","folder-pictures-symbolic"},
        {G_USER_DIRECTORY_VIDEOS,"동영상","folder-videos-symbolic"},
        {G_USER_DIRECTORY_MUSIC,"음악","folder-music-symbolic"}
    };
    for(auto &folder:folders){
        auto dir=g_get_user_special_dir(folder.id);
        if(dir&&dir!=home)shortcut(folder.icon,folder.name,dir);
    }
    auto &devices=storageDevices();
    if(!devices.empty()&&devices.front().external)add(rail,label("이동식 장치","section"));
    for(auto &d:devices)if(d.external){
        auto dir=d.path;
        auto b=add(rail,btn(d.icon(),display(d.source)+"\n"+d.summary()+"\n"+display(dir),
            [this,dir]{if(dir.empty())showStorage();else go(dir);}));
        auto row=box(9);gtk_button_set_child(GTK_BUTTON(b),row);
        add(row,gtk_image_new_from_icon_name(d.icon().c_str()));
        auto text=add(row,box(2,true),true);
        add(text,clipped(label(string(d.kindName())+" · "+d.name),14));
        add(text,label(base(d.source)+" · "+d.state(),"dim"));
        if(!dir.empty())sidebarItems.push_back({b,dir,true});
    }
    if(!pins.empty())add(rail,label("즐겨찾기","section"));
    for(auto &p:pins)shortcut("starred-symbolic",display(base(p)),p);
    add(rail,label("위치","section"));
    shortcut("drive-harddisk-symbolic","컴퓨터","/");
    for(auto &d:devices)if(!d.external&&d.path!="/"&&d.path!="/boot"&&!d.path.starts_with("/boot/")&&!d.path.empty())
        shortcut(d.icon(),d.name,d.path);
    updateSidebar();
}
void Window::updateSidebar(){
    for(auto &item:sidebarItems){
        bool inside=item.prefix&&path.size()>item.dir.size()&&path[item.dir.size()]=='/'&&path.starts_with(item.dir);
        active(item.button,path==item.dir||inside);
    }
}
void Window::togglePin(){
    auto &pins=sharedPins();
    if(pinned())erase(pins,path);else pins.push_back(path);
    string data;
    for(auto &p:pins)data+=p+'\0';
    auto target=pinsFile();
    g_mkdir_with_parents(target.parent_path().c_str(),0700);
    if(!g_file_set_contents(target.c_str(),data.data(),data.size(),nullptr))message("즐겨찾기를 저장할 수 없습니다");
    header();sidebar();
    for(auto node=gtk_application_get_windows(app);node;node=node->next)
        if(auto other=instance(node->data);other&&other!=this){other->header();other->sidebar();}
}
} // namespace rove
