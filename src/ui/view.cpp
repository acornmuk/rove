#include "window.hpp"
#include "files/preferences.hpp"
#include "files/clipboard.hpp"
#include "files/transfer.hpp"
#include "defaults.hpp"
#include "ui/icons.hpp"

namespace rove {
using namespace std;

template<ViewMode mode>
void Window::setup(GtkSignalListItemFactory*,GtkListItem *item,void*p){
    auto s=(Window*)p;
    constexpr bool grid=mode==ViewMode::Grid;
    constexpr bool compact=mode==ViewMode::Compact;
    constexpr int iconSize=grid?62:(compact?18:29);
    W b=style(box(grid?5:12,grid),grid?"tile":(compact?"compact":"line"));
    W icon=add(b,style(gtk_drawing_area_new(),"folder-icon"));
    gtk_widget_set_size_request(icon,iconSize,iconSize);
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(icon),drawIcon,b,nullptr);
    W text=add(b,clipped(label(""),grid?13:80),true);
    if(grid){
        gtk_label_set_xalign(GTK_LABEL(text),.5);
        gtk_widget_set_size_request(b,112,101);
    }else{
        gtk_widget_set_size_request(add(b,label("","dim")),defaults::dateWidth,-1);
        gtk_widget_set_size_request(add(b,label("","dim")),defaults::sizeWidth,-1);
    }
    gtk_list_item_set_child(item,b);
    g_object_set_data(G_OBJECT(b),"row",item);
    auto drag=gtk_drag_source_new();gtk_drag_source_set_actions(drag,GDK_ACTION_COPY);
    g_signal_connect(drag,"prepare",G_CALLBACK(+[](GtkDragSource*source,double,double,void*p)->GdkContentProvider*{
        auto s=(Window*)p;auto b=gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(source));
        auto item=(GtkListItem*)g_object_get_data(G_OBJECT(b),"row");
        if(!gtk_list_item_get_selected(item))gtk_selection_model_select_item(GTK_SELECTION_MODEL(s->sel),gtk_list_item_get_position(item),true);
        auto files=s->selected();return files.empty()?nullptr:provider(files);
    }),s);
    gtk_widget_add_controller(b,GTK_EVENT_CONTROLLER(drag));
}
void Window::bind(GtkSignalListItemFactory*,GtkListItem*item,void*){
    auto a=entry(gtk_list_item_get_item(item));W b=gtk_list_item_get_child(item);
    g_object_set_data(G_OBJECT(b),"item",a);
    W icon=gtk_widget_get_first_child(b);gtk_widget_queue_draw(icon);
    W text=gtk_widget_get_next_sibling(icon);set(text,a->text);gtk_widget_set_tooltip_text(b,a->text.c_str());
    if(auto date=gtk_widget_get_next_sibling(text)){
        set(date,a->date);set(gtk_widget_get_next_sibling(date),a->dir?"—":sizeText(a->size));
    }
}
GtkListItem* Window::hit(W view,double x,double y){
    for(W w=gtk_widget_pick(view,x,y,GTK_PICK_DEFAULT);w&&w!=view;w=gtk_widget_get_parent(w))
        if(auto item=g_object_get_data(G_OBJECT(w),"row"))return (GtkListItem*)item;
    return nullptr;
}
guint Window::firstSelected(){
    auto bits=gtk_selection_model_get_selection(GTK_SELECTION_MODEL(sel));
    guint index=gtk_bitset_get_minimum(bits);
    gtk_bitset_unref(bits);
    return index;
}
void Window::reveal(guint index){
    if(index==GTK_INVALID_LIST_POSITION)return;
    gtk_grid_view_scroll_to(GTK_GRID_VIEW(view),index,GTK_LIST_SCROLL_FOCUS,nullptr);
}
void Window::changeView(ViewMode mode){
    if(view&&viewMode==mode){gtk_widget_grab_focus(view);return;}
    rememberView(path,mode);
    buildView(mode);
    auto scope=viewScope(path);
    for(auto node=gtk_application_get_windows(app);node;node=node->next){
        auto instance=static_cast<shared_ptr<Window>*>(g_object_get_data(G_OBJECT(node->data),"instance"));
        if(!instance)continue;
        auto& other=**instance;
        if(other.viewMode!=mode&&viewScope(other.path)==scope)other.buildView(mode,false);
    }
}
void Window::buildView(ViewMode mode,bool focus){
    closeMenu();viewMode=mode;
    auto stack=GTK_STACK(views);
    auto name=mode==ViewMode::Grid?"grid":(mode==ViewMode::List?"list":"compact");
    pane=gtk_stack_get_child_by_name(stack,name);
    if(!pane){
        pane=scroll(createView(mode));
        gtk_stack_add_named(stack,pane,name);
    }
    view=gtk_scrolled_window_get_child(GTK_SCROLLED_WINDOW(pane));
    active(gridBtn,mode==ViewMode::Grid);active(listBtn,mode==ViewMode::List);active(compactBtn,mode==ViewMode::Compact);
    gtk_widget_set_visible(columns,mode!=ViewMode::Grid);
    gtk_stack_set_visible_child(stack,pane);
    gtk_grid_view_set_model(GTK_GRID_VIEW(view),GTK_SELECTION_MODEL(sel));
    if(focus)gtk_widget_grab_focus(view);
    reveal(firstSelected());
}

W Window::createView(ViewMode mode){
    auto factory=gtk_signal_list_item_factory_new();
    auto init=mode==ViewMode::Grid?setup<ViewMode::Grid>:(mode==ViewMode::List?setup<ViewMode::List>:setup<ViewMode::Compact>);
    g_signal_connect(factory,"setup",G_CALLBACK(init),this);
    g_signal_connect(factory,"bind",G_CALLBACK(bind),nullptr);
    g_signal_connect(factory,"unbind",G_CALLBACK(+[](GtkSignalListItemFactory*,GtkListItem*item,void*){
        g_object_set_data(G_OBJECT(gtk_list_item_get_child(item)),"item",nullptr);
    }),nullptr);
    W widget=gtk_grid_view_new(nullptr,factory);
    if(mode==ViewMode::Compact)style(widget,"compact-view");
    gtk_grid_view_set_max_columns(GTK_GRID_VIEW(widget),mode==ViewMode::Grid?defaults::gridColumns:1);
    gtk_grid_view_set_enable_rubberband(GTK_GRID_VIEW(widget),true);
    g_signal_connect(widget,"activate",G_CALLBACK(+[](W,guint i,void*p){((Window*)p)->open(i);}),this);
    auto right=gtk_gesture_click_new();gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(right),3);
    gtk_event_controller_set_propagation_phase(GTK_EVENT_CONTROLLER(right),GTK_PHASE_CAPTURE);
    g_signal_connect(right,"pressed",G_CALLBACK(+[](GtkGestureClick*,int,double x,double y,void*p){
        auto s=(Window*)p;auto item=hit(s->view,x,y);
        if(!item)gtk_selection_model_unselect_all(GTK_SELECTION_MODEL(s->sel));
        else if(!gtk_list_item_get_selected(item))gtk_selection_model_select_item(GTK_SELECTION_MODEL(s->sel),gtk_list_item_get_position(item),true);
        s->menu(s->view,x,y);
    }),this);
    gtk_widget_add_controller(widget,GTK_EVENT_CONTROLLER(right));
    auto drop=gtk_drop_target_new(GDK_TYPE_FILE_LIST,GDK_ACTION_COPY);
    g_signal_connect(drop,"drop",G_CALLBACK(+[](GtkDropTarget*,const GValue*v,double x,double y,void*p)->gboolean{
        auto s=(Window*)p;auto files=unpack((GdkFileList*)g_value_get_boxed(v));
        if(files.empty()||s->busy)return false;
        auto dir=s->path;
        if(auto item=hit(s->view,x,y)){
            auto a=entry(gtk_list_item_get_item(item));if(a->dir)dir=s->full(a);
        }
        s->work([=]{for(auto &f:files)transfer(f,fs::path(dir)/base(f),false);});return true;
    }),this);
    gtk_widget_add_controller(widget,GTK_EVENT_CONTROLLER(drop));
    return widget;
}
} // namespace rove
