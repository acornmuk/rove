#include "files/preferences.hpp"
#include "defaults.hpp"
#include <thread>

namespace rove {
std::optional<GUserDirectory> viewScope(const string& path){
    if(path!=g_get_home_dir()){
        for(auto id:{G_USER_DIRECTORY_DOWNLOAD,G_USER_DIRECTORY_PICTURES,G_USER_DIRECTORY_VIDEOS}){
            auto dir=g_get_user_special_dir(id);
            if(dir&&path==dir)return id;
        }
    }
    return std::nullopt;
}

namespace {
constexpr char general[]="general";
constexpr struct {Sort field;const char* name;} fields[]={
    {Sort::Name,"name"},{Sort::Modified,"modified"},
    {Sort::Size,"size"},{Sort::Extension,"extension"}
};

string group(const string& path){
    return take(g_uri_escape_string(path.c_str(),"/",false));
}

struct Preferences {
    const fs::path location=fs::path(g_get_user_config_dir())/"rove"/"folders.ini";
    GKeyFile* entries=g_key_file_new();
    bool pending=false,dirty=false;

    Preferences(){
        g_key_file_load_from_file(entries,location.c_str(),G_KEY_FILE_NONE,nullptr);
        if(!g_key_file_has_key(entries,general,"grid",nullptr)){
            auto home=group(g_get_home_dir());
            if(g_key_file_has_key(entries,home.c_str(),"grid",nullptr))
                g_key_file_set_boolean(entries,general,"grid",g_key_file_get_boolean(entries,home.c_str(),"grid",nullptr));
        }
    }
    ~Preferences(){g_key_file_unref(entries);}

    void changed(){
        dirty=true;
        if(pending)return;
        pending=true;
        g_application_hold(g_application_get_default());
        g_timeout_add(defaults::preferencesMs,[](void* p)->gboolean{
            static_cast<Preferences*>(p)->save();
            return G_SOURCE_REMOVE;
        },this);
    }
    void save(){
        dirty=false;
        gsize length;
        std::unique_ptr<char,decltype(&g_free)> data(g_key_file_to_data(entries,&length,nullptr),g_free);
        std::thread([this,data=std::move(data),length]{
            g_mkdir_with_parents(location.parent_path().c_str(),0700);
            GError* error=nullptr;
            if(!g_file_set_contents_full(location.c_str(),data.get(),length,
                    G_FILE_SET_CONTENTS_CONSISTENT,0600,&error)){
                g_warning("폴더 설정 저장 실패: %s",error->message);
                g_error_free(error);
            }
            post([this]{
                pending=false;
                if(dirty)changed();
                g_application_release(g_application_get_default());
            });
        }).detach();
    }
};

Preferences& preferences(){
    static Preferences store;
    return store;
}
}

FolderPreferences folderPreferences(const string& path){
    FolderPreferences result;
    auto scope=viewScope(path);
    if(scope==G_USER_DIRECTORY_DOWNLOAD)result={{Sort::Modified,true},false,true};
    auto entries=preferences().entries;
    auto key=group(path);
    auto viewKey=scope?key.c_str():general;
    if(g_key_file_has_key(entries,viewKey,"grid",nullptr))
        result.grid=g_key_file_get_boolean(entries,viewKey,"grid",nullptr);
    if(!g_key_file_has_group(entries,key.c_str()))return result;
    auto field=take(g_key_file_get_string(entries,key.c_str(),"sort",nullptr));
    for(auto choice:fields)if(field==choice.name)
        result.order={choice.field,bool(g_key_file_get_boolean(entries,key.c_str(),"descending",nullptr))};
    return result;
}

void rememberOrder(const string& path,Order order){
    auto& store=preferences();
    auto key=group(path);
    for(auto choice:fields)if(order.field==choice.field)
        g_key_file_set_string(store.entries,key.c_str(),"sort",choice.name);
    g_key_file_set_boolean(store.entries,key.c_str(),"descending",order.descending);
    store.changed();
}

void rememberView(const string& path,bool grid){
    auto& store=preferences();
    auto key=viewScope(path)?group(path):general;
    g_key_file_set_boolean(store.entries,key.c_str(),"grid",grid);
    store.changed();
}
}
