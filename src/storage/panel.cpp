#include "window.hpp"
#include "defaults.hpp"
#include <utility>

namespace rove {
using namespace std;

void Window::drawStorage(){
    if(!storageWindow)return;
    gtk_window_set_focus(GTK_WINDOW(storageWindow),nullptr);
    clearBox(storageRows);
    for(auto &d:devices){
        auto row=add(storageRows,style(box(14),"disk"));
        auto icon=add(row,gtk_image_new_from_icon_name(d.icon().c_str()));
        gtk_image_set_pixel_size(GTK_IMAGE(icon),26);
        auto text=add(row,box(4,true),true);
        add(text,clipped(label(d.name+"   ·   "+display(d.source),"diskname"),46));
        add(text,label(d.summary(),"dim"));
        if(!d.path.empty()){
            auto dir=d.path;
            auto pathLabel=add(text,clipped(label(display(dir),"dim"),45));
            gtk_label_set_selectable(GTK_LABEL(pathLabel),true);
            gtk_widget_set_tooltip_text(pathLabel,display(dir).c_str());
            add(row,btn("go-next-symbolic",display(dir),[this,dir]{
                gtk_widget_set_visible(storageWindow,false);go(dir);gtk_window_present(GTK_WINDOW(win));
            },"열기"));
        }
    }
}
void Window::showStorage(){
    if(!storageWindow){
        storageWindow=style(gtk_window_new(),"rove");
        gtk_window_set_title(GTK_WINDOW(storageWindow),"마운트 현황");
        gtk_window_set_transient_for(GTK_WINDOW(storageWindow),GTK_WINDOW(win));
        gtk_window_set_destroy_with_parent(GTK_WINDOW(storageWindow),true);
        gtk_window_set_hide_on_close(GTK_WINDOW(storageWindow),true);
        gtk_window_set_default_size(GTK_WINDOW(storageWindow),defaults::storageWidth,defaults::storageHeight);
        storageRows=box(0,true);
        gtk_window_set_child(GTK_WINDOW(storageWindow),scroll(storageRows));
    }
    updateStorage();
    gtk_window_present(GTK_WINDOW(storageWindow));
}
void Window::updateStorage(){
    devices=storageList(volumes);
    sidebar();drawStorage();
}
void Window::storageChanged(){
    if(closed||storageTimer)return;
    storageTimer=g_timeout_add(defaults::storageMs,[](void*p)->gboolean{
        auto s=(Window*)p;s->storageTimer=0;s->updateStorage();return false;
    },this);
}
void Window::watchStorage(){
    volumes=g_volume_monitor_get();
    mountEvents=g_unix_mount_monitor_get();
    g_signal_connect(mountEvents,"mounts-changed",G_CALLBACK(+[](GUnixMountMonitor*,void*p){
        ((Window*)p)->storageChanged();
    }),this);
    for(auto event:{"volume-added","volume-removed","volume-changed","mount-added","mount-removed","mount-changed"})
        g_signal_connect(volumes,event,G_CALLBACK(+[](GVolumeMonitor*,GObject*,void*p){
            ((Window*)p)->storageChanged();
        }),this);
    devices=storageList(volumes);
}

void Window::unwatchStorage(){
    if(auto id=exchange(storageTimer,0))g_source_remove(id);
    if(volumes)g_signal_handlers_disconnect_by_data(volumes,this);
    if(mountEvents)g_signal_handlers_disconnect_by_data(mountEvents,this);
    g_clear_object(&volumes);g_clear_object(&mountEvents);
}
} // namespace rove
