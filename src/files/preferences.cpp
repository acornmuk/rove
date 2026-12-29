#include "files/preferences.hpp"
#include "defaults.hpp"
#include <thread>
#include <utility>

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
constexpr struct {ViewMode mode;const char* name;} viewModes[]={
    {ViewMode::Grid,"grid"},{ViewMode::List,"list"},{ViewMode::Compact,"compact"}
};

std::optional<ViewMode> readView(GKeyFile* entries,const char* key){
    if(g_key_file_has_key(entries,key,"view",nullptr)){
        auto name=take(g_key_file_get_string(entries,key,"view",nullptr));
        for(auto choice:viewModes)if(name==choice.name)return choice.mode;
    }else if(g_key_file_has_key(entries,key,"grid",nullptr)){
        return g_key_file_get_boolean(entries,key,"grid",nullptr)?ViewMode::Grid:ViewMode::List;
    }
    return std::nullopt;
}

string group(const string& path){
    return take(g_uri_escape_string(path.c_str(),"/",false));
}

struct Preferences {
    const fs::path location=fs::path(g_get_user_config_dir())/"rove"/"folders.ini";
    GKeyFile* entries=g_key_file_new();
    GApplication* held=nullptr;
    bool pending=false,dirty=false;

    Preferences(){
        g_key_file_load_from_file(entries,location.c_str(),G_KEY_FILE_NONE,nullptr);
        if(!g_key_file_has_key(entries,general,"view",nullptr)&&!g_key_file_has_key(entries,general,"grid",nullptr)){
            auto home=group(g_get_home_dir());
            if(auto saved=readView(entries,home.c_str()))
                g_key_file_set_string(entries,general,"view",viewName(*saved));
        }
    }
    ~Preferences(){g_key_file_unref(entries);}

    void changed(){
        dirty=true;
        if(pending)return;
        pending=true;
        if(auto current=g_application_get_default()){
            held=G_APPLICATION(g_object_ref(current));
            g_application_hold(held);
        }
        g_timeout_add(defaults::preferencesMs,[](void* p)->gboolean{
            static_cast<Preferences*>(p)->save();
            return G_SOURCE_REMOVE;
        },this);
    }
    void save(){
        dirty=false;
        gsize length;
        std::unique_ptr<char,decltype(&g_free)> data(g_key_file_to_data(entries,&length,nullptr),g_free);
        fs::path target=location;
        std::thread([this,target=std::move(target),data=std::move(data),length]{
            g_mkdir_with_parents(target.parent_path().c_str(),0700);
            GError* error=nullptr;
            if(!g_file_set_contents_full(target.c_str(),data.get(),length,
                    G_FILE_SET_CONTENTS_CONSISTENT,0600,&error)){
                g_warning("폴더 설정 저장 실패: %s",error->message);
                g_error_free(error);
            }
            post([this]{
                pending=false;
                auto previous=std::exchange(held,nullptr);
                if(dirty)changed();
                if(previous){
                    g_application_release(previous);
                    g_object_unref(previous);
                }
            });
        }).detach();
    }
};

Preferences& preferences(){
    static Preferences store;
    return store;
}
}

const char* viewName(ViewMode mode){
    for(auto choice:viewModes)if(choice.mode==mode)return choice.name;
    return "grid";
}

FolderPreferences folderPreferences(const string& path){
    FolderPreferences result;
    auto scope=viewScope(path);
    if(scope==G_USER_DIRECTORY_DOWNLOAD)result={{Sort::Modified,true},ViewMode::List,true};
    auto entries=preferences().entries;
    auto key=group(path);
    auto viewKey=scope?key.c_str():general;
    if(auto saved=readView(entries,viewKey))result.view=*saved;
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

void rememberView(const string& path,ViewMode mode){
    auto& store=preferences();
    auto key=viewScope(path)?group(path):general;
    g_key_file_set_string(store.entries,key.c_str(),"view",viewName(mode));
    g_key_file_remove_key(store.entries,key.c_str(),"grid",nullptr);
    store.changed();
}
}
