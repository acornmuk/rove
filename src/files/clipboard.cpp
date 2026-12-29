#include "window.hpp"
#include "files/clipboard.hpp"
#include "files/transfer.hpp"

namespace rove {
using namespace std;

Paths unpack(GdkFileList *list){
    Paths paths;
    if(!list)return paths;
    for(auto n=gdk_file_list_get_files(list);n;n=n->next){
        auto p=take(g_file_get_path(G_FILE(n->data)));
        if(!p.empty())paths.push_back(p);
    }
    return paths;
}
string joinPaths(const Paths &paths){
    string value;
    size_t length=0;
    for(auto &path:paths)length+=path.size()+1;
    value.reserve(length);
    for(size_t i=0;i<paths.size();i++){
        if(i)value+='\n';
        value+=display(paths[i]);
    }
    return value;
}
struct RovePathProvider {
    GdkContentProvider parent_instance;
    Paths *paths;
};
struct RovePathProviderClass {
    GdkContentProviderClass parent_class;
};
G_DEFINE_TYPE(RovePathProvider,rove_path_provider,GDK_TYPE_CONTENT_PROVIDER)

static GdkContentFormats* pathFormats(GdkContentProvider*){
    auto builder=gdk_content_formats_builder_new();
    gdk_content_formats_builder_add_gtype(builder,G_TYPE_STRING);
    gdk_content_formats_builder_add_gtype(builder,GDK_TYPE_FILE_LIST);
    return gdk_content_formats_builder_free_to_formats(builder);
}
static gboolean pathValue(GdkContentProvider *base,GValue *value,GError **error){
    auto &paths=*((RovePathProvider*)base)->paths;
    if(G_VALUE_HOLDS(value,G_TYPE_STRING)){
        g_value_set_string(value,joinPaths(paths).c_str());
        return true;
    }
    if(G_VALUE_HOLDS(value,GDK_TYPE_FILE_LIST)){
        vector<GFile*> items;
        items.reserve(paths.size());
        for(auto &path:paths)items.push_back(g_file_new_for_path(path.c_str()));
        g_value_take_boxed(value,gdk_file_list_new_from_array(items.data(),items.size()));
        for(auto item:items)g_object_unref(item);
        return true;
    }
    return GDK_CONTENT_PROVIDER_CLASS(rove_path_provider_parent_class)->get_value(base,value,error);
}
static void rove_path_provider_init(RovePathProvider*){}
static void rove_path_provider_class_init(RovePathProviderClass *type){
    G_OBJECT_CLASS(type)->finalize=[](GObject *object){
        delete ((RovePathProvider*)object)->paths;
        G_OBJECT_CLASS(rove_path_provider_parent_class)->finalize(object);
    };
    auto content=GDK_CONTENT_PROVIDER_CLASS(type);
    content->ref_formats=pathFormats;
    content->ref_storable_formats=pathFormats;
    content->get_value=pathValue;
}
GdkContentProvider* provider(Paths paths){
    auto data=(RovePathProvider*)g_object_new(rove_path_provider_get_type(),nullptr);
    data->paths=new Paths(move(paths));
    return GDK_CONTENT_PROVIDER(data);
}
static GWeakRef cutData;
static bool isCut(GdkClipboard *cb){
    auto data=g_weak_ref_get(&cutData);
    if(!data)return false;
    bool same=data==(gpointer)gdk_clipboard_get_content(cb);
    g_object_unref(data);
    return same;
}
void clearCut(){g_weak_ref_set(&cutData,nullptr);}
void Window::copy(bool cut){
    auto paths=selected();if(paths.empty())return;
    auto count=paths.size();
    clearCut();
    auto data=provider(move(paths));
    bool ok=gdk_clipboard_set_content(gtk_widget_get_clipboard(win),data);
    if(cut&&ok)g_weak_ref_set(&cutData,data);
    g_object_unref(data);
    message(to_string(count)+(cut?"개 잘라내기":"개 복사"));
}
void Window::paste(){
    auto cb=gtk_widget_get_clipboard(win);
    bool cut=isCut(cb);
    using Callback=function<void(Paths)>;
    auto fn=new Callback([weak=weak_from_this(),dir=path,cut](Paths files){
        if(auto s=weak.lock();s&&!s->closed){
            if(s->busy){s->message("파일 작업 중입니다");return;}
            if(files.empty()){s->message("붙여넣을 로컬 파일이 없습니다");return;}
            if(cut){
                if(!isCut(gtk_widget_get_clipboard(s->win)))return;
                clearCut();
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
