#include "window.hpp"
#include "files/preferences.hpp"
#include "defaults.hpp"
#include <thread>
#include <algorithm>

namespace rove {
using namespace std;

void Window::schedule(){
    if(closed)return;
    if(loading||busy){dirty=true;return;}
    if(refresh)return;
    refresh=g_timeout_add(defaults::refreshMs,[](void*p)->gboolean{auto s=(Window*)p;s->refresh=0;s->load(false);return false;},this);
}
void Window::load(bool reset){
    if(cancel){g_cancellable_cancel(cancel);g_clear_object(&cancel);}
    if(refresh){g_source_remove(refresh);refresh=0;}
    cancel=g_cancellable_new();
    dirty=false;loadError.clear();
    if(reset){
        pendingView.reset();syncViews();
        g_clear_object(&monitor);
        gtk_editable_set_text(GTK_EDITABLE(search),"");
        query.clear();
        g_list_store_remove_all(store);
        catalog.reset();
        auto prefs=folderPreferences(path);
        downloads=prefs.downloads;
        order=prefs.order;
        updateSort();
        if(!view||viewMode!=prefs.view)buildView(prefs.view);
        updateSidebar();header();
    }
    arrange(reset?Update::Navigate:Update::Refresh);
    status();
}

void Window::chooseOrder(Order nextOrder){
    if(order==nextOrder)return;
    rememberOrder(path,nextOrder);
    applyOrder(nextOrder);
}

void Window::applyOrder(Order nextOrder){
    order=nextOrder;
    updateSort();
    if(loading)return;
    arrange(Update::Sort,move(catalog),loadError);
}

void Window::arrange(Update reason,shared_ptr<Catalog> data,string error){
    loading=true;
    gtk_spinner_start(GTK_SPINNER(spin));
    auto token=shared_ptr<GCancellable>((GCancellable*)g_object_ref(cancel),g_object_unref);
    thread([weak=weak_from_this(),dir=path,mode=order,downloads=downloads,token,reason,data=move(data),error=move(error)]() mutable {
        if(!data)data=scan(dir,token.get(),error);
        if(g_cancellable_is_cancelled(token.get()))return;
        sortRows(data->rows,mode,downloads);
        post([weak,token,data=move(data),error=move(error),mode,reason]() mutable {
            auto s=weak.lock();if(!s||s->closed||token.get()!=s->cancel)return;
            if(mode!=s->order){
                s->arrange(reason,move(data),move(error));
                return;
            }
            s->catalog.swap(data);
            s->loadError=move(error);
            s->showRows(reason);
        });
    }).detach();
}

void Window::showRows(Update reason){
    string target;
    target.swap(revealPath);
    auto saved=target.empty()?selected(true):Paths{base(target)};
    loading=false;
    gtk_spinner_stop(GTK_SPINNER(spin));
    g_list_store_splice(store,0,g_list_model_get_n_items(G_LIST_MODEL(store)),catalog->rows.data(),catalog->rows.size());
    if(!saved.empty()){
        sort(saved.begin(),saved.end());
        GtkBitset *bits=gtk_bitset_new_empty();
        guint index=0;
        for(auto row:catalog->rows){
            if(!gtk_filter_match(GTK_FILTER(filter),row))continue;
            if(binary_search(saved.begin(),saved.end(),entry(row)->name)){
                gtk_bitset_add(bits,index);
                if(gtk_bitset_get_size(bits)==saved.size())break;
            }
            ++index;
        }
        gtk_selection_model_set_selection(GTK_SELECTION_MODEL(sel),bits,bits);
        if(reason==Update::Sort||!target.empty())reveal(gtk_bitset_get_minimum(bits));
        gtk_bitset_unref(bits);
    }
    if(reason!=Update::Refresh&&saved.empty())gtk_adjustment_set_value(gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(pane)),0);
    status();
    if(reason!=Update::Sort&&!loadError.empty()&&!catalog->rows.empty())message(loadError);
    if(!monitor&&loadError.empty()){
        monitor=g_file_monitor_directory(file(path).get(),G_FILE_MONITOR_NONE,nullptr,nullptr);
        if(monitor)g_signal_connect(monitor,"changed",G_CALLBACK(+[](GFileMonitor*,GFile*,GFile*,GFileMonitorEvent,void*p){
            ((Window*)p)->schedule();
        }),this);
    }
    if(dirty)schedule();
}
} // namespace rove
