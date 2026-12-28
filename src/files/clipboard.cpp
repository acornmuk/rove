#include "window.hpp"
#include "files/clipboard.hpp"
#include "files/transfer.hpp"

namespace rove {
using namespace std;

Paths unpack(GdkFileList *list){
    Paths paths;
    for(auto n=gdk_file_list_get_files(list);n;n=n->next){
        auto p=take(g_file_get_path(G_FILE(n->data)));
        if(!p.empty())paths.push_back(p);
    }
    return paths;
}
string joinPaths(const Paths &paths){
    string value;
    for(size_t i=0;i<paths.size();i++){
        if(i)value+='\n';
        value+=display(paths[i]);
    }
    return value;
}
GdkContentProvider* provider(Paths paths){
    vector<GFile*> items;
    for(auto &s:paths)items.push_back(g_file_new_for_path(s.c_str()));
    auto list=gdk_file_list_new_from_array(items.data(),items.size());
    auto files=gdk_content_provider_new_typed(GDK_TYPE_FILE_LIST,list);
    g_boxed_free(GDK_TYPE_FILE_LIST,list);
    for(auto f:items)g_object_unref(f);
    auto text=joinPaths(paths);
    GdkContentProvider *providers[]={
        gdk_content_provider_new_typed(G_TYPE_STRING,text.c_str()),
        files
    };
    return gdk_content_provider_new_union(providers,2);
}
static GdkContentProvider *cutData=nullptr;
void clearCut(){g_clear_object(&cutData);}
void Window::copy(bool cut){
    auto paths=selected();if(paths.empty())return;
    auto data=provider(paths);
    gdk_clipboard_set_content(gtk_widget_get_clipboard(win),data);
    g_set_object(&cutData,(cut?data:nullptr));g_object_unref(data);
    message(to_string(paths.size())+(cut?"개 잘라내기":"개 복사"));
}
void Window::paste(){
    auto cb=gtk_widget_get_clipboard(win);
    bool cut=cutData&&cutData==gdk_clipboard_get_content(cb);
    using Callback=function<void(Paths)>;
    auto fn=new Callback([weak=weak_from_this(),dir=path,cut](Paths files){
        if(auto s=weak.lock();s&&!s->closed){
            if(s->busy){s->message("파일 작업 중입니다");return;}
            if(files.empty()){s->message("붙여넣을 로컬 파일이 없습니다");return;}
            if(cut){
                if(!cutData||cutData!=gdk_clipboard_get_content(gtk_widget_get_clipboard(s->win)))return;
                g_clear_object(&cutData);
            }
            s->work([files,dir,cut]{for(auto &p:files)transfer(p,fs::path(dir)/base(p),cut);},
                    files.size()==1?(fs::path(dir)/base(files.front())).string():string{});
        }
    });
    gdk_clipboard_read_value_async(cb,GDK_TYPE_FILE_LIST,0,nullptr,[](GObject*o,GAsyncResult*r,void*p){
        unique_ptr<Callback> done((Callback*)p);
        auto v=gdk_clipboard_read_value_finish(GDK_CLIPBOARD(o),r,nullptr);
        (*done)(v?unpack((GdkFileList*)g_value_get_boxed(v)):Paths{});
    },fn);
}
} // namespace rove
