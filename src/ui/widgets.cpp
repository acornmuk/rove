#include "ui/widgets.hpp"

namespace rove {
using namespace std;
void post(Fn f){
    g_idle_add_full(G_PRIORITY_DEFAULT_IDLE,[](void *p)->gboolean{(*static_cast<Fn*>(p))();return false;},
        new Fn(move(f)),[](void *p){delete static_cast<Fn*>(p);});
}
W style(W w,const char *c){gtk_widget_add_css_class(w,c);return w;}
W box(int spacing,bool vertical){return gtk_box_new(vertical?GTK_ORIENTATION_VERTICAL:GTK_ORIENTATION_HORIZONTAL,spacing);}
W add(W b,W w,bool grow){
    gtk_box_append(GTK_BOX(b),w);
    if(grow)gtk_widget_set_hexpand(w,true);
    return w;
}
W label(string s,const char *cls){
    W w=style(gtk_label_new(s.c_str()),cls);
    gtk_label_set_xalign(GTK_LABEL(w),0);
    return w;
}
void set(W w,string s){gtk_label_set_text(GTK_LABEL(w),s.c_str());}
W clipped(W w,int max){
    gtk_label_set_ellipsize(GTK_LABEL(w),PANGO_ELLIPSIZE_MIDDLE);
    gtk_label_set_max_width_chars(GTK_LABEL(w),max);return w;
}
W btn(string icon,string tip,Fn f,string title){
    W w=style(gtk_button_new(),"flat");
    if(title.empty()) gtk_button_set_icon_name(GTK_BUTTON(w),icon.c_str());
    else{
        W row=box(10);
        if(!icon.empty())add(row,gtk_image_new_from_icon_name(icon.c_str()));
        gtk_widget_set_halign(row,GTK_ALIGN_START);add(row,clipped(label(title),15));
        gtk_button_set_child(GTK_BUTTON(w),row);
    }
    gtk_widget_set_tooltip_text(w,tip.c_str());
    g_signal_connect_data(w,"clicked",G_CALLBACK(+[](GtkButton*,void*p){Fn action=*static_cast<Fn*>(p);action();}),
        new Fn(move(f)),[](void*p,GClosure*){delete static_cast<Fn*>(p);},G_CONNECT_DEFAULT);
    return w;
}
void active(W w,bool on){
    if(on)gtk_widget_add_css_class(w,"active");else gtk_widget_remove_css_class(w,"active");
}
void clearBox(W b){while(W w=gtk_widget_get_first_child(b))gtk_box_remove(GTK_BOX(b),w);}
W scroll(W child){
    W w=gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(w),GTK_POLICY_NEVER,GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(w),child);gtk_widget_set_vexpand(w,true);return w;
}
} // namespace rove
