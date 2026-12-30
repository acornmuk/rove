#include "window.hpp"
#include "files/properties.hpp"
#include "defaults.hpp"
#include <thread>

namespace rove {
using namespace std;

namespace {
struct PropertiesState {
    shared_ptr<GCancellable> cancel{g_cancellable_new(),g_object_unref};
    bool closed=false,executable=false;
    string path;
    W size=nullptr,contents=nullptr,sizeSpin=nullptr,permissions=nullptr,error=nullptr,details=nullptr;
    void close(){closed=true;g_cancellable_cancel(cancel.get());}
};
using Weak=weak_ptr<PropertiesState>;

W wrapped(const string &text,const char *cls){
    W w=label(text,cls);
    gtk_label_set_wrap(GTK_LABEL(w),true);
    gtk_label_set_wrap_mode(GTK_LABEL(w),PANGO_WRAP_WORD_CHAR);
    gtk_label_set_max_width_chars(GTK_LABEL(w),defaults::propertiesValueChars);
    gtk_label_set_selectable(GTK_LABEL(w),true);
    return w;
}
W card(W body,const string &title){
    W w=add(body,style(box(defaults::propertiesRowGap,true),"prop-card"));
    add(w,label(title,"prop-section"));
    return w;
}
W field(W parent,const string &name,const string &value){
    W row=add(parent,box(defaults::propertiesColumnGap));
    W key=add(row,label(name,"prop-key"));
    gtk_label_set_width_chars(GTK_LABEL(key),defaults::propertiesKeyChars);
    gtk_widget_set_valign(key,GTK_ALIGN_START);
    return add(row,wrapped(value,"prop-val"),true);
}
void optionalField(W parent,const string &name,const string &value){
    if(!value.empty())field(parent,name,value);
}

void showStats(PropertiesState &s,const FolderStats &stats){
    set(s.size,byteSummary(stats.bytes));
    auto text="파일 "+grouped(stats.files)+"개, 폴더 "+grouped(stats.dirs)+"개";
    if(stats.unreadable)text+="\n읽지 못한 폴더 "+grouped(stats.unreadable)+"개 제외";
    set(s.contents,text);
    if(!stats.complete)return;
    gtk_spinner_stop(GTK_SPINNER(s.sizeSpin));
    gtk_widget_set_visible(s.sizeSpin,false);
}
void showDetails(PropertiesState &s,const vector<PropertySection> &sections){
    clearBox(s.details);
    gtk_widget_set_visible(s.details,!sections.empty());
    for(auto &section:sections){
        W w=card(s.details,section.title);
        for(auto &item:section.fields)field(w,item.label,item.value);
    }
}
// 위젯은 메인 스레드에서 창이 열려 있을 때만 접근한다.
template<class T> void deliver(const Weak &weak,void (*show)(PropertiesState&,const T&),T data){
    post([weak,show,data=move(data)]{
        if(auto s=weak.lock();s&&!s->closed)show(*s,data);
    });
}
void measure(const shared_ptr<PropertiesState> &s,Paths targets){
    thread([weak=Weak(s),cancel=s->cancel,targets=move(targets)]{
        auto stats=measureTree(targets,cancel.get(),[&](const FolderStats &now){deliver(weak,showStats,now);});
        if(stats.complete)deliver(weak,showStats,stats);
    }).detach();
}
void inspect(const shared_ptr<PropertiesState> &s,string mimeType){
    thread([weak=Weak(s),cancel=s->cancel,path=s->path,mime=move(mimeType)]{
        auto sections=inspectDetails(path,mime,cancel.get());
        if(!g_cancellable_is_cancelled(cancel.get()))deliver(weak,showDetails,move(sections));
    }).detach();
}

void heading(W body,const FileProperties &base){
    W head=add(body,style(box(defaults::propertiesColumnGap),"prop-head"));
    auto theme=gtk_icon_theme_get_for_display(gtk_widget_get_display(body));
    bool known=gtk_icon_theme_has_icon(theme,base.iconName.c_str());
    W icon=add(head,gtk_image_new_from_icon_name(known?base.iconName.c_str():"text-x-generic"));
    gtk_image_set_pixel_size(GTK_IMAGE(icon),defaults::propertiesIconSize);
    W text=add(head,box(0,true),true);
    gtk_widget_set_valign(text,GTK_ALIGN_CENTER);
    add(text,wrapped(base.title,"prop-title"));
    add(text,wrapped(base.mimeDescription,"dim"));
}
void basics(W body,PropertiesState &s,const FileProperties &base){
    W w=card(body,"기본 정보");
    optionalField(w,"위치",base.location);
    auto type=base.mimeDescription;
    if(!base.mimeType.empty())type+="\n"+base.mimeType;
    optionalField(w,"유형",type);
    if(base.kind==PropertyKind::Symlink)
        field(w,"대상",base.symlinkTarget+(base.brokenLink?" (깨진 링크)":""));
    if(base.needsTreeMeasure){
        s.size=field(w,"크기","계산 중…");
        s.sizeSpin=add(gtk_widget_get_parent(s.size),gtk_spinner_new());
        gtk_widget_set_valign(s.sizeSpin,GTK_ALIGN_START);
        gtk_spinner_start(GTK_SPINNER(s.sizeSpin));
        s.contents=field(w,base.kind==PropertyKind::Multiple?"항목":"포함 항목","계산 중…");
    }else optionalField(w,"크기",base.sizeSummary);
    optionalField(w,"수정한 날짜",base.modifiedText);
    optionalField(w,"접근한 날짜",base.accessedText);
    if(base.hidden)field(w,"숨김 파일","예");
}
gboolean toggled(GtkSwitch *toggle,gboolean on,void *data){
    auto &s=*(PropertiesState*)data;
    if(!s.closed&&bool(on)!=s.executable){
        string mode,error;
        if(setExecutable(s.path,on,mode,error)){
            s.executable=on;
            set(s.permissions,mode);
        }
        set(s.error,error);
        gtk_widget_set_visible(s.error,!error.empty());
    }
    // 실패하면 이 호출이 state-set을 다시 일으키지만 값이 같아 위 분기를 건너뛴다.
    gtk_switch_set_active(toggle,s.executable);
    gtk_switch_set_state(toggle,s.executable);
    return true;
}
void permissions(W body,PropertiesState &s,const FileProperties &base){
    W w=card(body,"권한");
    field(w,"소유자",base.owner);
    field(w,"그룹",base.group);
    s.permissions=field(w,"권한",base.permissionsText);
    if(!base.hasExecutableToggle)return;
    s.executable=base.executable;
    W row=add(w,box(defaults::propertiesColumnGap));
    W name=add(row,label("프로그램으로 실행 허용","prop-key"),true);
    W toggle=add(row,gtk_switch_new());
    gtk_widget_set_valign(toggle,GTK_ALIGN_CENTER);
    gtk_accessible_update_relation(GTK_ACCESSIBLE(toggle),GTK_ACCESSIBLE_RELATION_LABELLED_BY,name,nullptr,-1);
    gtk_switch_set_active(GTK_SWITCH(toggle),base.executable);
    gtk_widget_set_sensitive(toggle,base.canChangeMode);
    if(!base.canChangeMode)gtk_widget_set_tooltip_text(row,"파일 소유자만 바꿀 수 있습니다");
    g_signal_connect(toggle,"state-set",G_CALLBACK(toggled),&s);
    s.error=add(w,wrapped("","prop-error"));
    gtk_widget_set_visible(s.error,false);
}
W createDialog(const FileProperties &base,GtkWindow *parent,const shared_ptr<PropertiesState> &s){
    W dialog=style(gtk_window_new(),"rove");
    auto window=GTK_WINDOW(dialog);
    gtk_window_set_title(window,base.title.empty()?"속성":("속성 — "+base.title).c_str());
    gtk_window_set_default_size(window,defaults::propertiesWidth,defaults::propertiesHeight);
    // 부모 창 없이 D-Bus로 열어도 창이 닫힐 때까지 앱을 유지한다.
    gtk_window_set_application(window,app);
    gtk_window_set_transient_for(window,parent);
    gtk_window_set_destroy_with_parent(window,true);
    g_object_set_data_full(G_OBJECT(dialog),"properties",new shared_ptr<PropertiesState>(s),
        [](void *p){delete (shared_ptr<PropertiesState>*)p;});
    g_signal_connect(dialog,"close-request",G_CALLBACK(+[](GtkWindow*,void *p)->gboolean{
        ((PropertiesState*)p)->close();return false;
    }),s.get());
    g_signal_connect(dialog,"destroy",G_CALLBACK(+[](W,void *p){((PropertiesState*)p)->close();}),s.get());
    auto keys=gtk_event_controller_key_new();
    g_signal_connect(keys,"key-pressed",G_CALLBACK(+[](GtkEventControllerKey*,guint k,guint,GdkModifierType,void *p)->gboolean{
        if(k!=GDK_KEY_Escape)return false;
        gtk_window_close(GTK_WINDOW(p));return true;
    }),dialog);
    gtk_widget_add_controller(dialog,keys);
    return dialog;
}
} // namespace

void showPropertiesDialog(Paths targets,GtkWindow *parent,string startupId){
    auto base=inspectBase(targets);
    auto s=make_shared<PropertiesState>();
    s->path=base.path;
    W dialog=createDialog(base,parent,s);
    W body=style(box(defaults::propertiesCardGap,true),"prop-body");
    W view=scroll(body);
    gtk_window_set_child(GTK_WINDOW(dialog),view);
    heading(body,base);
    basics(body,*s,base);
    if(base.kind==PropertyKind::File||base.kind==PropertyKind::Directory)permissions(body,*s,base);
    if(base.needsTreeMeasure)measure(s,move(targets));
    else if(base.kind==PropertyKind::File||(base.kind==PropertyKind::Symlink&&!base.brokenLink)){
        s->details=add(body,box(defaults::propertiesCardGap,true));
        gtk_spinner_start(GTK_SPINNER(add(s->details,gtk_spinner_new())));
        inspect(s,base.mimeType);
    }
    // 첫 선택 가능 라벨이 초점을 받아 전체 선택되는 것을 막는다.
    gtk_widget_set_focusable(view,true);
    gtk_window_set_focus(GTK_WINDOW(dialog),view);
    if(!startupId.empty())gtk_window_set_startup_id(GTK_WINDOW(dialog),startupId.c_str());
    gtk_window_present(GTK_WINDOW(dialog));
}
void Window::showProperties(){
    auto targets=selected();
    if(targets.empty())targets.push_back(path);
    showPropertiesDialog(move(targets),GTK_WINDOW(win));
}
} // namespace rove
