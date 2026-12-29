#include "window.hpp"

namespace rove {
using namespace std;

void Window::go(string dir,bool record,string reveal){
    if(dir.empty())return;
    if(dir=="~"||dir.starts_with("~/"))dir=home+dir.substr(1);
    dir=take(g_canonicalize_filename(dir.c_str(),path.empty()?nullptr:path.c_str()));
    if(record&&dir!=path){
        history.resize(++cursor);history.push_back(dir);
    }
    revealPath=!reveal.empty()?move(reveal):(dir!=path&&fs::path(path).parent_path()==dir?path:"");
    gtk_widget_set_visible(notice,false);
    path=dir;
    load(true);location(false);
}
void Window::travel(int delta){
    if(cursor+delta>=0&&cursor+delta<(int)history.size()){cursor+=delta;go(history[cursor],false);}
}
void Window::location(bool show){
    gtk_widget_set_visible(address,show);gtk_widget_set_visible(crumbs,!show);
    if(show){gtk_editable_set_text(GTK_EDITABLE(address),display(path).c_str());gtk_widget_grab_focus(address);gtk_editable_select_region(GTK_EDITABLE(address),0,-1);}
    else gtk_widget_grab_focus(view);
}
void Window::header(){
    gtk_widget_set_sensitive(back,cursor>0);gtk_widget_set_sensitive(next,cursor+1<(int)history.size());
    gtk_button_set_icon_name(GTK_BUTTON(pin),pinned()?"starred-symbolic":"non-starred-symbolic");
    set(title,path==home?"홈":display(base(path)));
    clearBox(crumbs);
    Paths parts;
    for(fs::path d=path;parts.size()<3;d=d.parent_path()){
        parts.push_back(d);if(d==home||d=="/")break;
    }
    for(auto it=parts.rbegin();it!=parts.rend();++it){
        if(it!=parts.rbegin())add(crumbs,label("›","dim"));
        auto d=*it;
        auto b=btn("",display(d),[this,d]{go(d);},d==home?"홈":display(base(d)));
        clipped(gtk_widget_get_first_child(gtk_button_get_child(GTK_BUTTON(b))),12);
        add(crumbs,b);
    }
}
string Window::full(Entry *a){return path=="/"?"/"+a->name:path+"/"+a->name;}
Paths Window::selected(bool namesOnly){
    auto bits=gtk_selection_model_get_selection(GTK_SELECTION_MODEL(sel));GtkBitsetIter it;guint i;Paths paths;
    paths.reserve(gtk_bitset_get_size(bits));
    for(bool ok=gtk_bitset_iter_init_first(&it,bits,&i);ok;ok=gtk_bitset_iter_next(&it,&i)){
        auto item=g_list_model_get_item(G_LIST_MODEL(sel),i);paths.push_back(namesOnly?entry(item)->name:full(entry(item)));g_object_unref(item);
    }
    gtk_bitset_unref(bits);return paths;
}
void Window::open(guint i){
    auto item=g_list_model_get_item(G_LIST_MODEL(sel),i);if(!item)return;
    auto a=entry(item);auto target=full(a);
    if(a->dir)go(target);
    else{
        auto launch=gtk_file_launcher_new(file(target).get());
        gtk_file_launcher_launch(launch,GTK_WINDOW(win),nullptr,[](GObject*obj,GAsyncResult*r,void*p){
            unique_ptr<weak_ptr<Window>> weak((weak_ptr<Window>*)p);
            GError *e=nullptr;gtk_file_launcher_launch_finish(GTK_FILE_LAUNCHER(obj),r,&e);
            if(e){if(auto s=weak->lock();s&&!s->closed)s->message(e->message);g_error_free(e);}
        },new weak_ptr<Window>(weak_from_this()));
        g_object_unref(launch);
    }
    g_object_unref(item);
}
} // namespace rove
