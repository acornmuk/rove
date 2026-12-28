#include "window.hpp"
#include "defaults.hpp"

namespace rove {
struct Choice {
    Sort field;
    const char *label,*ascending,*descending;
    bool descendingFirst;
    int width;
};
static constexpr Choice choices[]={
    {Sort::Name,"이름","가나다순","가나다 역순",false,0},
    {Sort::Modified,"수정한 날짜","오래된 순","최신순",true,defaults::dateWidth},
    {Sort::Size,"크기","작은 순","큰 순",true,defaults::sizeWidth},
    {Sort::Extension,"확장자","가나다순","가나다 역순",false,0}
};

void Window::sortControls(W head,W main){
    sortBtn=add(head,btn("","정렬",[this]{menu(sortBtn,0,0,true);},"정렬"));
    columns=add(main,style(box(12),"columns"));
    for(auto c:choices){
        if(c.field==Sort::Extension)continue;
        W button=add(columns,btn("",string(c.label)+" 정렬",[this,c]{
            chooseOrder({c.field,order.field==c.field?!order.descending:c.descendingFirst});
        },c.label),c.width==0);
        gtk_button_set_label(GTK_BUTTON(button),c.label);
        gtk_label_set_xalign(GTK_LABEL(gtk_button_get_child(GTK_BUTTON(button))),0);
        if(c.width)gtk_widget_set_size_request(button,c.width,-1);
    }
    updateSort();
}

void Window::updateSort(){
    W column=gtk_widget_get_first_child(columns);
    for(auto c:choices){
        bool current=c.field==order.field;
        string title=c.label;
        if(current){
            title+=order.descending?"  ↓":"  ↑";
            gtk_button_set_label(GTK_BUTTON(sortBtn),title.c_str());
            string tip=string(c.label)+" · "+(order.descending?c.descending:c.ascending);
            gtk_widget_set_tooltip_text(sortBtn,tip.c_str());
        }
        if(c.field==Sort::Extension)continue;
        set(gtk_button_get_child(GTK_BUTTON(column)),title);
        active(column,current);
        column=gtk_widget_get_next_sibling(column);
    }
}

void Window::sortMenu(W panel){
    auto option=[&](const char* title,Order next){
        W button=add(panel,btn("object-select-symbolic",title,[this,next]{
            gtk_popover_popdown(GTK_POPOVER(popup));
            chooseOrder(next);
        },title));
        W check=gtk_widget_get_first_child(gtk_button_get_child(GTK_BUTTON(button)));
        gtk_widget_set_opacity(check,next==order?1:0);
    };
    for(auto c:choices)
        option(c.label,c.field==order.field?order:Order{c.field,c.descendingFirst});
    add(panel,gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));
    for(auto c:choices)if(c.field==order.field){
        option(c.ascending,{c.field,false});
        option(c.descending,{c.field,true});
    }
}
}
