#include "window.hpp"
#include <fstream>
using namespace rove;
using namespace std;
static constexpr int fileCount=20000, warmupMs=400, sampleMs=5;
static fs::path folder,configDir;
static gint64 start,last,gap,setupTime;
static shared_ptr<Window> test;
static int switches;
static void painted(GdkFrameClock *clock,void *loop);
static ViewMode nextView(ViewMode mode){
    return mode==ViewMode::Grid?ViewMode::List:(mode==ViewMode::List?ViewMode::Compact:ViewMode::Grid);
}
static gboolean switchView(void *loop){
    auto clock=gtk_widget_get_frame_clock(test->win);
    g_signal_connect(clock,"after-paint",G_CALLBACK(painted),loop);
    start=g_get_monotonic_time();
    test->buildView(nextView(test->viewMode));
    setupTime=g_get_monotonic_time()-start;
    return G_SOURCE_REMOVE;
}
static void painted(GdkFrameClock *clock,void *loop){
    auto elapsed=g_get_monotonic_time()-start;
    g_signal_handlers_disconnect_by_func(clock,(gpointer)painted,loop);
    g_print("%s frame %.1f ms (setup %.1f ms)\n",viewName(test->viewMode),elapsed/1000.,setupTime/1000.);
    if(++switches==20)g_main_loop_quit((GMainLoop*)loop);
    else g_timeout_add(100,switchView,loop);
}
int main(){
    configDir=take(g_dir_make_tmp("rove-bench-cfg-XXXXXX",nullptr));
    if(configDir.empty())return 1;
    atexit([]{error_code error;fs::remove_all(configDir,error);});
    g_setenv("XDG_CONFIG_HOME",configDir.c_str(),true);
    gtk_init();
    folder=take(g_dir_make_tmp("rove-bench-XXXXXX",nullptr));
    if(folder.empty())return 1;
    for(int i=0;i<fileCount;i++){
        ofstream out(folder/("file"+to_string(i)+".txt"));
        if(!out)return 1;
    }
    app=gtk_application_new(ROVE_APP_ID ".Test",G_APPLICATION_NON_UNIQUE);
    g_application_register(G_APPLICATION(app),nullptr,nullptr);
    installTheme();
    GMainLoop *loop=g_main_loop_new(nullptr,false);
    test=make_shared<Window>();test->win=style(gtk_application_window_new(app),"rove");
    test->build();test->buildView(ViewMode::Grid);gtk_window_present(GTK_WINDOW(test->win));
    g_timeout_add(warmupMs,[](void*l)->gboolean{
        start=last=g_get_monotonic_time();
        test->go(folder);
        g_timeout_add(sampleMs,[](void*l)->gboolean{
            auto now=g_get_monotonic_time();gap=max(gap,now-last);last=now;
            if(!test->loading){
                g_print("%s n=%u, model ready %.1f ms, max main loop interval %.1f ms\n",test->order.descending?"resort":"load",g_list_model_get_n_items(G_LIST_MODEL(test->sel)),(now-start)/1000.,gap/1000.);
                if(!test->order.descending){
                    start=last=now;gap=0;
                    test->applyOrder({Sort::Name,true});
                    return true;
                }
                g_timeout_add(warmupMs,switchView,l);return false;
            }
            return true;
        },l);
        return false;
    },loop);
    g_main_loop_run(loop);
    test->stop();
    gtk_window_destroy(GTK_WINDOW(test->win));
    test.reset();
    g_main_loop_unref(loop);
    g_object_unref(app);
    for(int i=0;i<fileCount;i++)fs::remove(folder/("file"+to_string(i)+".txt"));
    fs::remove(folder);
}
