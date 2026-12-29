#include "window.hpp"
#include "files/clipboard.hpp"
#include "files/filemanager.hpp"

using namespace rove;
int main(int argc,char**argv){
    app=gtk_application_new(ROVE_APP_ID,G_APPLICATION_HANDLES_OPEN);
    g_signal_connect(app,"startup",G_CALLBACK(+[](GApplication *application,void*){
        installTheme();
        gtk_window_set_default_icon_name(ROVE_APP_ID);
        registerFileManager(application);
    }),nullptr);
    g_signal_connect(app,"shutdown",G_CALLBACK(+[](GApplication *application,void*){
        unregisterFileManager(application);
    }),nullptr);
    g_signal_connect(app,"activate",G_CALLBACK(+[](GApplication*,void*){Window::create(home);}),nullptr);
    g_signal_connect(app,"open",G_CALLBACK(+[](GApplication*,GFile**files,int n,const char*,void*){
        for(int i=0;i<n;i++){
            auto target=take(g_file_get_path(files[i]));
            if(target.empty())continue;
            std::error_code ec;
            if(fs::exists(target,ec)&&!fs::is_directory(target,ec)){
                auto dir=fs::path(target).parent_path().string();
                Window::create(dir.empty()?"/":dir,target);
            }else Window::create(target);
        }
    }),nullptr);
    int status=g_application_run(G_APPLICATION(app),argc,argv);clearCut();g_object_unref(app);return status;
}
