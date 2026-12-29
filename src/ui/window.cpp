#include "window.hpp"
#include "defaults.hpp"
#include <utility>

namespace rove {
using namespace std;

Window::~Window(){
    if(!closed)release();
    g_clear_object(&sel);
}
void Window::release(){
    unwatchStorage();
    if(auto id=exchange(timer,0))g_source_remove(id);
    if(auto id=exchange(refresh,0))g_source_remove(id);
    if(cancel){g_cancellable_cancel(cancel);g_clear_object(&cancel);}
    g_clear_object(&monitor);
}
void Window::stop(){
    if(closed)return;
    closed=true;
    pendingView.reset();
    syncViews();
    unwatchSurface();
    release();
    closeMenu();
}
void Window::unwatchSurface(){
    auto id=exchange(surfaceState,0);
    auto surface=gtk_native_get_surface(GTK_NATIVE(win));
    if(id&&surface)g_signal_handler_disconnect(surface,id);
}
void Window::message(string s){
    if(closed)return;
    if(timer)g_source_remove(timer);
    set(notice,display(s));gtk_widget_set_visible(notice,true);
    timer=g_timeout_add(defaults::noticeMs,[](void*p)->gboolean{
        auto self=(Window*)p;self->timer=0;gtk_widget_set_visible(self->notice,false);return false;
    },this);
}
void Window::applySearch(){
    auto text=lower(gtk_editable_get_text(GTK_EDITABLE(search)));
    if(text==query)return;
    query=move(text);
    gtk_filter_changed(GTK_FILTER(filter),GTK_FILTER_CHANGE_DIFFERENT);
    status();
}
void Window::status(){
    guint n=g_list_model_get_n_items(G_LIST_MODEL(sel));
    auto bits=gtk_selection_model_get_selection(GTK_SELECTION_MODEL(sel));
    auto count=gtk_bitset_get_size(bits);
    string detail;
    if(count==1&&!busy&&!loading){
        auto item=g_list_model_get_item(G_LIST_MODEL(sel),gtk_bitset_get_minimum(bits));
        auto a=entry(item);
        detail=a->text+"   ·   "+(a->dir?"폴더":sizeText(a->size))+"   ·   "+a->dateText();
        g_object_unref(item);
    }else if(count)detail=to_string(count)+"개 선택";
    gtk_bitset_unref(bits);
    set(total,to_string(n)+"개");
    if(hidden)detail+=(detail.empty()?"":"   ·   ")+string("숨김 파일 표시 중");
    set(foot,busy?"파일 작업 중…":loading?"폴더 읽는 중…":detail);
    gtk_widget_set_visible(empty,!loading&&!n);
    if(!loading&&!n){
        bool failed=!loadError.empty(),filtered=!query.empty();
        gtk_image_set_from_icon_name(GTK_IMAGE(emptyIcon),failed?"dialog-warning-symbolic":filtered?"system-search-symbolic":"folder-symbolic");
        set(emptyText,failed?loadError:filtered?"검색 결과 없음":"빈 폴더");
        gtk_button_set_label(GTK_BUTTON(emptyAction),failed?"다시 시도":filtered?"검색 지우기":"새 폴더");
    }
}
static bool isHiddenPath(const string &target){
    auto name=base(target);
    if(name.starts_with('.')||name.ends_with('~'))return true;
    auto info=g_file_query_info(file(target).get(),"standard::is-hidden",G_FILE_QUERY_INFO_NOFOLLOW_SYMLINKS,nullptr,nullptr);
    bool flag=info&&g_file_info_get_is_hidden(info);
    g_clear_object(&info);
    return flag;
}
void Window::create(string dir,string reveal,string startupId){
    auto s=make_shared<Window>();
    s->win=style(gtk_application_window_new(app),"rove");
    g_object_set_data_full(G_OBJECT(s->win),"instance",new shared_ptr<Window>(s),[](void*p){delete (shared_ptr<Window>*)p;});
    g_signal_connect(s->win,"close-request",G_CALLBACK(+[](GtkWindow*,void*p)->gboolean{((Window*)p)->stop();return false;}),s.get());
    s->build();
    if(!reveal.empty()&&isHiddenPath(reveal))s->hidden=true;
    s->go(move(dir),true,move(reveal));
    if(!startupId.empty())gtk_window_set_startup_id(GTK_WINDOW(s->win),startupId.c_str());
    gtk_window_present(GTK_WINDOW(s->win));
}
void Window::build(){
    g_signal_connect(win,"destroy",G_CALLBACK(+[](W,void*p){((Window*)p)->stop();}),this);
    store=g_list_store_new(G_TYPE_OBJECT);
    filter=gtk_custom_filter_new([](void*obj,void*p)->gboolean{
        auto a=entry(obj);auto s=(Window*)p;
        return (s->hidden||!a->hidden)&&a->fold.find(s->query)!=string::npos;
    },this,nullptr);
    sel=gtk_multi_selection_new(G_LIST_MODEL(gtk_filter_list_model_new(G_LIST_MODEL(store),GTK_FILTER(filter))));
    gtk_window_set_title(GTK_WINDOW(win),"Rove");
    gtk_window_set_default_size(GTK_WINDOW(win),defaults::windowWidth,defaults::windowHeight);
    W dummy=box();gtk_window_set_titlebar(GTK_WINDOW(win),dummy);gtk_widget_set_visible(dummy,false);
    W root=box();gtk_window_set_child(GTK_WINDOW(win),root);
    W side=add(root,style(box(0,true),"rail"));gtk_widget_set_hexpand(side,false);gtk_widget_set_size_request(side,defaults::sidebarWidth,-1);
    W handle=add(side,gtk_window_handle_new());W logo=style(box(9),"brand");
    gtk_window_handle_set_child(GTK_WINDOW_HANDLE(handle),logo);
    auto image=add(logo,gtk_image_new_from_icon_name(ROVE_APP_ID));gtk_image_set_pixel_size(GTK_IMAGE(image),defaults::brandIconSize);
    add(logo,label("Rove"));
    rail=box(3,true);add(side,scroll(rail));
    watchStorage();sidebar();
    add(side,btn("drive-multidisk-symbolic","",[this]{showStorage();},"마운트 현황"));
    add(side,btn("window-new-symbolic","Ctrl+N",[this]{create(path);},"새 창"));
    W main=add(root,box(0,true),true);
    W bar=add(main,gtk_window_handle_new());W top=style(box(3),"rove-toolbar");gtk_window_handle_set_child(GTK_WINDOW_HANDLE(bar),top);
    back=add(top,btn("go-previous-symbolic","뒤로  Alt+←",[this]{travel(-1);}));
    next=add(top,btn("go-next-symbolic","앞으로  Alt+→",[this]{travel(1);}));
    add(top,btn("go-up-symbolic","상위 폴더  Alt+↑",[this]{go(fs::path(path).parent_path());}));
    crumbs=add(top,box(2),true);
    address=add(top,gtk_entry_new(),true);
    g_signal_connect(address,"activate",G_CALLBACK(+[](W w,void*p){((Window*)p)->go(gtk_editable_get_text(GTK_EDITABLE(w)));}),this);
    add(top,btn("document-edit-symbolic","경로 입력  Ctrl+L",[this]{location(true);}));
    pin=add(top,btn("non-starred-symbolic","즐겨찾기  Ctrl+D",[this]{togglePin();}));
    add(top,btn("view-refresh-symbolic","새로고침  F5",[this]{load(false);}));
    auto controls=add(top,gtk_window_controls_new(GTK_PACK_END));
    gtk_window_controls_set_decoration_layout(GTK_WINDOW_CONTROLS(controls),":minimize,maximize,close");
    W head=add(main,style(box(10),"head"));
    title=add(head,clipped(label("","title"),defaults::titleChars));total=add(head,label("","dim"));
    add(head,box(),true);
    search=add(head,gtk_search_entry_new());g_object_set(search,"placeholder-text","검색",nullptr);
    gtk_widget_set_size_request(search,defaults::searchWidth,-1);
    gtk_search_entry_set_search_delay(GTK_SEARCH_ENTRY(search),defaults::searchMs);
    g_signal_connect(search,"search-changed",G_CALLBACK(+[](W,void*p){
        ((Window*)p)->applySearch();
    }),this);
    g_signal_connect(search,"activate",G_CALLBACK(+[](W,void*p){
        auto s=(Window*)p;
        s->applySearch();
        if(!g_list_model_get_n_items(G_LIST_MODEL(s->sel)))return;
        gtk_widget_grab_focus(s->view);
        gtk_selection_model_select_item(GTK_SELECTION_MODEL(s->sel),0,true);
        s->reveal(0);
    }),this);
    add(head,btn("folder-new-symbolic","새 폴더  Ctrl+Shift+N",[this]{prompt(New);}));
    sortControls(head,main);
    W segment=add(head,style(box(1),"segment"));
    gridBtn=add(segment,btn("view-grid-symbolic","아이콘  Ctrl+1",[this]{changeView(ViewMode::Grid);}));
    listBtn=add(segment,btn("view-list-symbolic","목록  Ctrl+2",[this]{changeView(ViewMode::List);}));
    compactBtn=add(segment,btn("format-justify-fill-symbolic","작은 목록  Ctrl+3",[this]{changeView(ViewMode::Compact);}));
    W overlay=add(main,gtk_overlay_new());gtk_widget_set_vexpand(overlay,true);
    views=gtk_stack_new();gtk_stack_set_hhomogeneous(GTK_STACK(views),false);
    gtk_stack_set_vhomogeneous(GTK_STACK(views),false);gtk_overlay_set_child(GTK_OVERLAY(overlay),views);
    empty=box(12,true);
    emptyIcon=add(empty,style(gtk_image_new(),"dim"));
    gtk_image_set_pixel_size(GTK_IMAGE(emptyIcon),defaults::emptyIconSize);
    emptyText=add(empty,label("","empty-title"));
    gtk_label_set_wrap(GTK_LABEL(emptyText),true);
    gtk_label_set_wrap_mode(GTK_LABEL(emptyText),PANGO_WRAP_WORD_CHAR);
    gtk_label_set_max_width_chars(GTK_LABEL(emptyText),40);
    gtk_label_set_justify(GTK_LABEL(emptyText),GTK_JUSTIFY_CENTER);
    emptyAction=add(empty,style(btn("","", [this]{
        gtk_widget_grab_focus(view);
        if(!loadError.empty())load(false);
        else if(!query.empty())gtk_editable_set_text(GTK_EDITABLE(search),"");
        else prompt(New);
    },"새 폴더"),"active"));
    gtk_widget_set_halign(emptyAction,GTK_ALIGN_CENTER);
    gtk_widget_set_tooltip_text(emptyAction,nullptr);
    notice=clipped(label("","notice"),defaults::noticeChars);
    for(auto w:{empty,notice}){
        gtk_overlay_add_overlay(GTK_OVERLAY(overlay),w);gtk_widget_set_halign(w,GTK_ALIGN_CENTER);
        gtk_widget_set_valign(w,w==empty?GTK_ALIGN_CENTER:GTK_ALIGN_END);gtk_widget_set_visible(w,false);
        if(w==notice)gtk_widget_set_can_target(w,false);
    }
    W bottom=add(main,style(box(8),"foot"));spin=add(bottom,gtk_spinner_new());
    foot=add(bottom,clipped(label("","dim"),defaults::footChars),true);
    g_signal_connect(sel,"selection-changed",G_CALLBACK(+[](GtkSelectionModel*,guint,guint,void*p){((Window*)p)->status();}),this);
    auto mouse=gtk_gesture_click_new();
    gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(mouse),0);
    gtk_event_controller_set_propagation_phase(GTK_EVENT_CONTROLLER(mouse),GTK_PHASE_CAPTURE);
    g_signal_connect(mouse,"released",G_CALLBACK(+[](GtkGestureClick*g,int,double,double,void*p){
        auto button=gtk_gesture_single_get_current_button(GTK_GESTURE_SINGLE(g));
        if(button==8||button==9){
            ((Window*)p)->travel(button==8?-1:1);
        }
    }),this);
    gtk_widget_add_controller(win,GTK_EVENT_CONTROLLER(mouse));
    auto keys=gtk_event_controller_key_new();
    gtk_event_controller_set_propagation_phase(keys,GTK_PHASE_CAPTURE);
    g_signal_connect(keys,"key-pressed",G_CALLBACK(+[](GtkEventControllerKey*,guint k,guint,GdkModifierType mods,void*p)->gboolean{
        return ((Window*)p)->key(k,mods);
    }),this);
    gtk_widget_add_controller(win,keys);
    g_signal_connect(win,"notify::is-active",G_CALLBACK(+[](GtkWindow *window,GParamSpec*,void*p){
        if(gtk_window_is_active(window))((Window*)p)->applyPendingView();
    }),this);
    g_signal_connect(win,"map",G_CALLBACK(+[](W,void*p){
        auto s=(Window*)p;if(s->visible())s->applyPendingView();
    }),this);
    g_signal_connect(win,"realize",G_CALLBACK(+[](W w,void*p){
        auto s=(Window*)p;s->unwatchSurface();
        auto surface=gtk_native_get_surface(GTK_NATIVE(w));
        if(surface)s->surfaceState=g_signal_connect(surface,"notify::state",G_CALLBACK(+[](GdkSurface*,GParamSpec*,void*p){
            auto s=(Window*)p;if(s->visible())s->applyPendingView();
        }),p);
    }),this);
    g_signal_connect(win,"unrealize",G_CALLBACK(+[](W,void*p){auto s=(Window*)p;s->closeMenu();s->unwatchSurface();}),this);
}
} // namespace rove
