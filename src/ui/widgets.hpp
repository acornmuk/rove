#pragma once
#include "common.hpp"
#include <gtk/gtk.h>

namespace rove {
using W=GtkWidget*;
inline GtkApplication *app=nullptr;
inline const string home=g_get_home_dir();
void installTheme();
W style(W w,const char *c);
W box(int spacing=0,bool vertical=false);
W add(W b,W w,bool grow=false);
W label(string s,const char *cls="plain");
void set(W w,string s);
W clipped(W w,int max=16);
W btn(string icon,string tip,Fn f,string title="");
void active(W w,bool on);
void clearBox(W b);
W scroll(W child);
} // namespace rove
