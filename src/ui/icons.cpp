#include "ui/icons.hpp"
#include "files/catalog.hpp"
#include <algorithm>
#include <string_view>

namespace rove {
using namespace std;

static constexpr string_view documents[]={"pdf","ppt","pptx"};
static constexpr string_view images[]={"png","gif","jpg","jpeg","webp","svg","heic"};
static constexpr string_view sources[]={"py","cpp","c","h","sh","js","json","rs","html","xlsx","csv"};
static constexpr string_view archives[]={"zip","tar","gz","xz","bz2","7z","rar"};

void drawIcon(GtkDrawingArea*area,cairo_t*c,int w,int h,void*p){
    Entry *a=(Entry*)g_object_get_data(G_OBJECT(p),"item");
    if(!a)return;
    double scale=min(w,h)/64.;
    cairo_translate(c,(w-64*scale)/2,(h-64*scale)/2);cairo_scale(c,scale,scale);
    auto color=[&](int rgb){cairo_set_source_rgb(c,(rgb>>16)/255.,((rgb>>8)&255)/255.,(rgb&255)/255.);};
    auto rect=[&](double x,double y,double width,double height,double r,auto rgb){
        if constexpr(is_same_v<decltype(rgb),GdkRGBA>)gdk_cairo_set_source_rgba(c,&rgb);
        else color(rgb);
        cairo_new_sub_path(c);cairo_arc(c,x+width-r,y+r,r,-G_PI_2,0);
        cairo_arc(c,x+width-r,y+height-r,r,0,G_PI_2);cairo_arc(c,x+r,y+height-r,r,G_PI_2,G_PI);
        cairo_arc(c,x+r,y+r,r,G_PI,3*G_PI_2);cairo_close_path(c);cairo_fill(c);
    };
    if(a->dir){
        GdkRGBA face;
        gtk_widget_get_color(GTK_WIDGET(area),&face);
        auto shade=[face](float factor){
            return GdkRGBA{face.red*factor,face.green*factor,face.blue*factor,face.alpha};
        };
        auto back=shade(.72f);
        rect(3,9,26,18,5,back);rect(3,14,58,42,5,back);rect(7,18,50,22,3,0xf3f7fc);
        rect(2,21,60,35,5,shade(.86f));rect(2,21,60,32,5,face);
    }else{
        string_view ext=a->ext;
        int ink=0x6382ad;
        auto match=[ext](const auto &types){return find(begin(types),end(types),ext)!=end(types);};
        if(match(documents))ink=0xf06754;
        if(match(images))ink=0x9067dc;
        if(match(sources))ink=0x10a487;
        if(match(archives))ink=0xe99c2b;
        rect(11,5,42,55,6,0xdce5f1);rect(12,6,40,52,5,0xf3f7fc);
        rect(19,15,23,3,1,0xc7d3e3);rect(19,22,16,3,1,0xc7d3e3);
        rect(9,31,46,19,4,ink);
        if(ext.empty()||ext.size()>4||!all_of(ext.begin(),ext.end(),[](char k){return g_ascii_isalnum(k);}))ext="FILE";
        char badge[5]{};
        transform(ext.begin(),ext.end(),badge,g_ascii_toupper);
        color(0xffffff);cairo_select_font_face(c,"Sans",CAIRO_FONT_SLANT_NORMAL,CAIRO_FONT_WEIGHT_BOLD);
        cairo_set_font_size(c,12);cairo_text_extents_t te;cairo_text_extents(c,badge,&te);
        cairo_move_to(c,32-te.x_advance/2,45);cairo_show_text(c,badge);
    }
    if(a->link){rect(0,42,21,20,6,0x314566);color(0xffffff);cairo_set_line_width(c,2);
        cairo_move_to(c,6,56);cairo_line_to(c,15,47);cairo_line_to(c,15,54);cairo_move_to(c,15,47);cairo_line_to(c,8,47);cairo_stroke(c);}
}

} // namespace rove
