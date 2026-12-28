#include "window.hpp"
#include "files/clipboard.hpp"

using namespace rove;
int main(int argc,char**argv){
    app=gtk_application_new(ROVE_APP_ID,G_APPLICATION_HANDLES_OPEN);
    g_signal_connect(app,"startup",G_CALLBACK(+[](GApplication*,void*){
        installTheme();
        gtk_window_set_default_icon_name(ROVE_APP_ID);
    }),nullptr);
    g_signal_connect(app,"activate",G_CALLBACK(+[](GApplication*,void*){Window::create(home);}),nullptr);
    g_signal_connect(app,"open",G_CALLBACK(+[](GApplication*,GFile**files,int n,const char*,void*){
        for(int i=0;i<n;i++){auto dir=take(g_file_get_path(files[i]));if(!dir.empty())Window::create(dir);}
    }),nullptr);
    int status=g_application_run(G_APPLICATION(app),argc,argv);clearCut();g_object_unref(app);return status;
}
