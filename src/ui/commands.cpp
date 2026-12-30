#include "window.hpp"
#include "files/clipboard.hpp"
#include <utility>

namespace rove {
using namespace std;

void Window::closeMenu(){
    if(W p=exchange(popup,nullptr))gtk_widget_unparent(p);
}
void Window::menu(W anchor,double x,double y,bool sorting){
    closeMenu();popup=gtk_popover_new();gtk_widget_set_parent(popup,anchor);
    g_signal_connect(popup,"closed",G_CALLBACK(+[](GtkPopover *p,void *data){
        auto s=(Window*)data;if(s->popup==GTK_WIDGET(p))s->closeMenu();
    }),this);
    W b=box(2,true);gtk_popover_set_child(GTK_POPOVER(popup),b);
    if(!sorting){
        GdkRectangle r{int(x),int(y),1,1};gtk_popover_set_pointing_to(GTK_POPOVER(popup),&r);
    }
    auto action=[&](string icon,string text,Fn fn){
        add(b,btn(icon,text,[this,fn]{gtk_popover_popdown(GTK_POPOVER(popup));fn();},text));
    };
    if(sorting){
        sortMenu(b);
    }else{
        auto bits=gtk_selection_model_get_selection(GTK_SELECTION_MODEL(sel));
        auto count=gtk_bitset_get_size(bits);
        gtk_bitset_unref(bits);
        if(count){
            action("edit-copy-symbolic","복사     Ctrl+C",[this]{copy(false);});
            action("edit-cut-symbolic","잘라내기     Ctrl+X",[this]{copy(true);});
            if(count==1)action("document-edit-symbolic","이름 바꾸기     F2",[this]{prompt(Rename);});
            action("user-trash-symbolic","휴지통으로 이동",[this]{prompt(Trash);});
            add(b,gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));
        }
        action("go-jump-symbolic","경로 복사",[this]{
            auto files=selected();
            auto value=files.empty()?display(path):joinPaths(files);
            gdk_clipboard_set_text(gtk_widget_get_clipboard(win),value.c_str());message("경로를 복사했습니다");
        });
        action("edit-paste-symbolic","붙여넣기     Ctrl+V",[this]{paste();});
        action("folder-new-symbolic","새 폴더",[this]{prompt(New);});
        action("view-reveal-symbolic",hidden?"숨김 파일 감추기":"숨김 파일 표시",[this]{toggleHidden();});
        action("view-refresh-symbolic","새로고침     F5",[this]{load(false);});
        add(b,gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));
        action("document-properties-symbolic","속성     Alt+Enter",[this]{showProperties();});
    }
    gtk_popover_popup(GTK_POPOVER(popup));
}
void Window::toggleHidden(){
    hidden=!hidden;gtk_filter_changed(GTK_FILTER(filter),GTK_FILTER_CHANGE_DIFFERENT);status();
}
bool Window::key(guint k,GdkModifierType mods){
    bool ctrl=mods&GDK_CONTROL_MASK,alt=mods&GDK_ALT_MASK;
    k=gdk_keyval_to_lower(k);
    if(ctrl&&k==GDK_KEY_l){location(true);return true;}
    if(ctrl&&k==GDK_KEY_f){location(false);gtk_widget_grab_focus(search);gtk_editable_select_region(GTK_EDITABLE(search),0,-1);return true;}
    if(k==GDK_KEY_Escape){
        if(popup&&gtk_widget_get_visible(popup)){gtk_popover_popdown(GTK_POPOVER(popup));return true;}
        if(!gtk_widget_get_visible(address)){
            if(*gtk_editable_get_text(GTK_EDITABLE(search)))gtk_editable_set_text(GTK_EDITABLE(search),"");
            else gtk_selection_model_unselect_all(GTK_SELECTION_MODEL(sel));
        }
        location(false);return true;
    }
    auto focus=gtk_window_get_focus(GTK_WINDOW(win));
    if(focus&&(gtk_widget_is_ancestor(focus,address)||gtk_widget_is_ancestor(focus,search)))return false;
    if(ctrl){
        switch(k){
            case GDK_KEY_h:toggleHidden();break;
            case GDK_KEY_r:load(false);break;
            case GDK_KEY_1:changeView(ViewMode::Grid);break;
            case GDK_KEY_2:changeView(ViewMode::List);break;
            case GDK_KEY_3:changeView(ViewMode::Compact);break;
            case GDK_KEY_a:gtk_selection_model_select_all(GTK_SELECTION_MODEL(sel));break;
            case GDK_KEY_c:copy(false);break;
            case GDK_KEY_x:copy(true);break;
            case GDK_KEY_v:paste();break;
            case GDK_KEY_d:togglePin();break;
            case GDK_KEY_n:if(mods&GDK_SHIFT_MASK)prompt(New);else create(path);break;
            case GDK_KEY_w:gtk_window_close(GTK_WINDOW(win));break;
            default:return false;
        }
    }else if(alt&&k==GDK_KEY_Left)travel(-1);
    else if(alt&&k==GDK_KEY_Right)travel(1);
    else if((alt&&k==GDK_KEY_Up)||k==GDK_KEY_BackSpace)go(fs::path(path).parent_path());
    else if(alt&&(k==GDK_KEY_Return||k==GDK_KEY_KP_Enter))showProperties();
    else if(k==GDK_KEY_F5)load(false);
    else if(k==GDK_KEY_F2)prompt(Rename);
    else if(k==GDK_KEY_Delete)prompt(Trash);
    else return false;
    return true;
}
} // namespace rove
