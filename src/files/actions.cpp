#include "window.hpp"
#include "files/transfer.hpp"
#include "defaults.hpp"
#include <thread>

namespace rove {
using namespace std;

void Window::work(Fn task,string target){
    if(busy){message("현재 파일 작업이 끝나면 다시 시도하세요");return;}
    busy=true;status();g_application_hold(G_APPLICATION(app));
    thread([weak=weak_from_this(),task,target]{
        string result="작업을 완료했습니다";
        bool success=true;
        try{task();}catch(const exception &e){result=e.what();success=false;}
        post([weak,result,success,target]{
            if(auto s=weak.lock();s&&!s->closed){
                s->busy=false;
                if(success&&!target.empty()&&fs::path(target).parent_path()==s->path)s->revealPath=target;
                s->message(result);s->load(false);
            }
            g_application_release(G_APPLICATION(app));
        });
    }).detach();
}
void Window::prompt(Op op){
    auto files=op==New?Paths{}:selected();
    int end=-1;
    if(op==Rename&&files.size()==1){
        auto item=g_list_model_get_item(G_LIST_MODEL(sel),firstSelected());
        auto a=entry(item);
        auto dot=a->text.rfind('.');
        if(!a->dir&&dot!=string::npos&&dot>0&&dot+1<a->text.size())
            end=g_utf8_strlen(a->text.c_str(),dot);
        g_object_unref(item);
    }
    if(op==Rename&&files.size()!=1){message("이름을 바꿀 항목 하나를 선택하세요");return;}
    if(op==Trash&&files.empty())return;
    string name=op==New?"새 폴더":op==Rename?"이름 바꾸기":"휴지통으로 이동";
    auto dialog=style(gtk_window_new(),"rove");
    gtk_window_set_title(GTK_WINDOW(dialog),name.c_str());
    gtk_window_set_transient_for(GTK_WINDOW(dialog),GTK_WINDOW(win));
    gtk_window_set_modal(GTK_WINDOW(dialog),true);
    gtk_window_set_destroy_with_parent(GTK_WINDOW(dialog),true);
    gtk_window_set_resizable(GTK_WINDOW(dialog),false);
    W body=box(0,true);
    gtk_window_set_child(GTK_WINDOW(dialog),body);
    W field=op==Trash?label(to_string(files.size())+"개 항목을 휴지통으로 이동할까요?"):gtk_entry_new();
    if(op!=Trash){
        gtk_editable_set_text(GTK_EDITABLE(field),op==New?"새 폴더":display(base(files[0])).c_str());
        gtk_entry_set_activates_default(GTK_ENTRY(field),true);
    }
    gtk_widget_set_size_request(field,defaults::dialogFieldWidth,-1);
    gtk_widget_set_margin_top(field,22);gtk_widget_set_margin_bottom(field,22);
    gtk_widget_set_margin_start(field,22);gtk_widget_set_margin_end(field,22);
    add(body,field);
    auto fn=[this,op,files,field,dir=path,dialog]{
        string value=op==Trash?"":gtk_editable_get_text(GTK_EDITABLE(field));
        if(op!=Trash&&(value.empty()||value=="."||value==".."||value.find('/')!=string::npos)){message("올바른 이름을 입력하세요");return;}
        work([op,files,dir,value]{
            GError *e=nullptr;
            auto dst=fs::path(dir)/value;
            if(op==New)g_file_make_directory(file(dst).get(),nullptr,&e);
            if(op==Rename&&files[0]!=dst)transfer(files[0],dst,true);
            if(op==Trash)for(auto &p:files){g_file_trash(file(p).get(),nullptr,&e);checkError(e);}
            checkError(e);
        },op==Trash?string{}:(fs::path(dir)/value).string());
        gtk_window_destroy(GTK_WINDOW(dialog));
    };
    auto buttons=add(body,box(9));
    gtk_widget_set_halign(buttons,GTK_ALIGN_END);
    gtk_widget_set_margin_end(buttons,22);gtk_widget_set_margin_bottom(buttons,18);
    auto dismiss=add(buttons,btn("","취소",[dialog]{gtk_window_destroy(GTK_WINDOW(dialog));},"취소"));
    auto ok=add(buttons,btn("",name,fn,name));
    gtk_widget_remove_css_class(ok,"flat");
    style(ok,op==Trash?"destructive-action":"suggested-action");
    auto keys=gtk_event_controller_key_new();
    g_signal_connect(keys,"key-pressed",G_CALLBACK(+[](GtkEventControllerKey*,guint k,guint,GdkModifierType,void*p)->gboolean{
        if(k!=GDK_KEY_Escape)return false;
        gtk_window_destroy(GTK_WINDOW(p));return true;
    }),dialog);
    gtk_widget_add_controller(dialog,keys);
    gtk_window_set_default_widget(GTK_WINDOW(dialog),op==Trash?dismiss:ok);
    gtk_window_set_focus(GTK_WINDOW(dialog),op==Trash?dismiss:field);
    gtk_window_present(GTK_WINDOW(dialog));
    if(op!=Trash)gtk_editable_select_region(GTK_EDITABLE(field),0,end);
}
} // namespace rove
