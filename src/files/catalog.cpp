#include "files/catalog.hpp"
#include "defaults.hpp"
#include <thread>
#include <sys/stat.h>

namespace rove {
using namespace std;
Catalog::~Catalog(){
    if(rows.size()>defaults::asyncReleaseRows)thread([items=move(rows)]{for(auto p:items)g_object_unref(p);}).detach();
    else for(auto p:rows)g_object_unref(p);
}

const string& Entry::dateText(){
    if(date.empty()){
        tm local{};localtime_r(&modifiedSec,&local);char buf[64]{};
        strftime(buf,sizeof buf,defaults::dateFormat,&local);date=buf;
    }
    return date;
}

shared_ptr<Catalog> scan(string path,GCancellable *cancel,string &err){
    auto data=make_shared<Catalog>();
    GFile *file=g_file_new_for_path(path.c_str());
    GError *e=nullptr;
    auto it=g_file_enumerate_children(file,"standard::name,standard::type,standard::size,standard::is-symlink,standard::is-hidden,time::modified,time::modified-usec",
        G_FILE_QUERY_INFO_NOFOLLOW_SYMLINKS,cancel,&e);
    g_object_unref(file);
    if(it){
        while(auto info=g_file_enumerator_next_file(it,cancel,&e)){
            auto a=new Entry{};
            a->name=g_file_info_get_name(info);
            a->text=display(a->name);
            a->fold=lower(a->text);
            a->key=take(g_utf8_collate_key_for_filename(a->fold.c_str(),-1));
            a->hidden=a->name.starts_with('.')||g_file_info_get_is_hidden(info)||a->name.ends_with('~');
            a->link=g_file_info_get_is_symlink(info);
            a->dir=g_file_info_get_file_type(info)==G_FILE_TYPE_DIRECTORY;
            if(a->link){struct stat st{};a->dir=stat((fs::path(path)/a->name).c_str(),&st)==0&&S_ISDIR(st.st_mode);}
            a->size=g_file_info_get_size(info);
            a->modifiedSec=g_file_info_get_attribute_uint64(info,G_FILE_ATTRIBUTE_TIME_MODIFIED);
            a->modifiedUsec=a->modifiedSec*G_USEC_PER_SEC+g_file_info_get_attribute_uint32(info,G_FILE_ATTRIBUTE_TIME_MODIFIED_USEC);
            auto pos=a->fold.rfind('.');
            if(pos!=string::npos&&pos>0)a->ext=a->fold.substr(pos+1);
            g_object_unref(info);
            auto obj=g_object_new(G_TYPE_OBJECT,nullptr);
            g_object_set_data_full(G_OBJECT(obj),"entry",a,[](void*p){delete (Entry*)p;});
            data->rows.push_back(obj);
        }
        g_object_unref(it);
    }
    if(e){err=e->message;g_error_free(e);}
    return data;
}
} // namespace rove
