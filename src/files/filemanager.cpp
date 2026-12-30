#include "files/filemanager.hpp"
#include "window.hpp"
#include <set>

namespace rove {
using namespace std;

namespace {
constexpr char serviceName[]="org.freedesktop.FileManager1";
constexpr char objectPath[]="/org/freedesktop/FileManager1";
constexpr char introspectionXml[]=R"(
<node>
  <interface name='org.freedesktop.FileManager1'>
    <method name='ShowFolders'>
      <arg type='as' name='URIs' direction='in'/>
      <arg type='s' name='StartupId' direction='in'/>
    </method>
    <method name='ShowItems'>
      <arg type='as' name='URIs' direction='in'/>
      <arg type='s' name='StartupId' direction='in'/>
    </method>
    <method name='ShowItemProperties'>
      <arg type='as' name='URIs' direction='in'/>
      <arg type='s' name='StartupId' direction='in'/>
    </method>
  </interface>
</node>
)";

GDBusNodeInfo *nodeInfo=nullptr;
guint registrationId=0;
guint ownerId=0;

string normalizePath(string path){
    while(path.size()>1&&path.back()=='/')path.pop_back();
    return path;
}

string uriToPath(const char *uri){
    if(!uri||!*uri)return {};
    auto target=g_file_new_for_commandline_arg(uri);
    auto path=take(g_file_get_path(target));
    g_object_unref(target);
    return normalizePath(move(path));
}

void showItem(const string &target,const string &startupId,std::set<string> &opened){
    if(target.empty())return;
    string dir=target=="/"?"/":fs::path(target).parent_path().string();
    if(dir.empty())dir="/";
    if(!opened.insert(dir).second)return;
    Window::create(dir,target=="/"?string{}:target,startupId);
}

void showFolder(const string &target,const string &startupId,std::set<string> &opened){
    if(target.empty())return;
    error_code ec;
    if(fs::exists(target,ec)&&!fs::is_directory(target,ec)){
        showItem(target,startupId,opened);
        return;
    }
    if(!opened.insert(target).second)return;
    Window::create(target,{},startupId);
}

void handleCall(GDBusConnection*,const char*,const char*,const char*,const char *method,
                GVariant *parameters,GDBusMethodInvocation *invocation,void*){
    GVariantIter *uris=nullptr;
    const char *startupId="";
    g_variant_get(parameters,"(as&s)",&uris,&startupId);
    string startup=startupId?startupId:"";
    std::set<string> opened;
    const char *uri=nullptr;
    bool folderOnly=string(method)=="ShowFolders",properties=string(method)=="ShowItemProperties";
    Paths targets;
    while(g_variant_iter_next(uris,"&s",&uri)){
        auto path=uriToPath(uri);
        if(properties){
            if(!path.empty()&&opened.insert(path).second)targets.push_back(move(path));
        }else if(folderOnly)showFolder(path,startup,opened);
        else showItem(path,startup,opened);
    }
    g_variant_iter_free(uris);
    if(!targets.empty())showPropertiesDialog(move(targets),nullptr,startup);
    g_dbus_method_invocation_return_value(invocation,nullptr);
}

constexpr GDBusInterfaceVTable vtable={handleCall,nullptr,nullptr,{}};
} // namespace

void registerFileManager(GApplication *application){
    if(registrationId||ownerId)return;
    auto connection=g_application_get_dbus_connection(application);
    if(!connection)return;
    GError *error=nullptr;
    nodeInfo=g_dbus_node_info_new_for_xml(introspectionXml,&error);
    if(!nodeInfo){
        if(error){g_warning("FileManager1 XML 파싱 실패: %s",error->message);g_error_free(error);}
        return;
    }
    registrationId=g_dbus_connection_register_object(
        connection,objectPath,nodeInfo->interfaces[0],&vtable,nullptr,nullptr,&error);
    if(!registrationId){
        if(error){g_warning("FileManager1 객체 등록 실패: %s",error->message);g_error_free(error);}
        g_clear_pointer(&nodeInfo,g_dbus_node_info_unref);
        return;
    }
    ownerId=g_bus_own_name_on_connection(
        connection,serviceName,
        GBusNameOwnerFlags(G_BUS_NAME_OWNER_FLAGS_ALLOW_REPLACEMENT|G_BUS_NAME_OWNER_FLAGS_REPLACE),
        nullptr,nullptr,nullptr,nullptr);
}

void unregisterFileManager(GApplication *application){
    if(ownerId){g_bus_unown_name(ownerId);ownerId=0;}
    if(registrationId){
        if(auto connection=g_application_get_dbus_connection(application))
            g_dbus_connection_unregister_object(connection,registrationId);
        registrationId=0;
    }
    g_clear_pointer(&nodeInfo,g_dbus_node_info_unref);
}
} // namespace rove
