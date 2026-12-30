#include "ui/widgets.hpp"

namespace rove {
static const char *baseCss=R"(
window.rove {background:#fff;color:#202e45;font-family:"Inter","Noto Sans CJK KR",sans-serif;font-size:10.5pt;}
.rove button {border:0;box-shadow:none;border-radius:8px;padding:6px 8px;min-width:20px;min-height:22px;}
.rove button.flat {background:transparent;color:inherit;}
.rove button.flat:hover {background:alpha(#7895bf,.14);}
.rove button.active, .rove button.active:hover {color:#165adb;background:#deebff;}
.rail {background:#f3f6fb;border-right:1px solid #e5eaf2;padding:0 13px 12px;}
.rail button {padding:7px 12px;}
.disk {padding:14px 22px;border-bottom:1px solid #e8edf5;}
.disk image {color:#2975df;}
.diskname {font-weight:700;}
.rail image {color:#5074ad;}
.brand {font-weight:800;font-size:16pt;letter-spacing:-1px;padding:15px 10px 10px;}
.section {font-weight:700;font-size:9pt;color:#72819a;margin:18px 12px 5px;}
.rove-toolbar {padding:9px 8px 9px 16px;border-bottom:1px solid #ebeff5;}
.head {padding:18px 24px 16px;}
.title {font-size:19pt;font-weight:800;letter-spacing:-.6px;}
.dim {color:#738199;font-size:9.5pt;}
.segment {background:#f2f5fa;border-radius:10px;padding:3px;}
.segment button.active {background:white;box-shadow:0 1px 3px alpha(black,.12);}
.rove entry {border:1px solid #dee5ef;background:#f7f9fc;color:inherit;border-radius:10px;padding:4px 10px;box-shadow:none;}
.rove entry:focus-within {border-color:#6ea1f9;}
.rove gridview {background:transparent;color:inherit;padding:0 16px;}
.rove gridview child {border-radius:10px;padding:0;margin:2px;}
.rove gridview child:hover {background:alpha(#7895bf,.1);}
.rove gridview child:selected {background:#e1edff;color:#124eae;}
.tile {padding:10px 5px 6px;font-size:10pt;}
.line {padding:6px 14px;}
.compact {padding:2px 14px;font-size:9.5pt;}
.compact .dim {font-size:9pt;}
.rove gridview.compact-view child {border-radius:6px;margin:1px 2px;}
.columns {padding:3px 32px;background:#f8fafe;}
.rove .columns button {padding:3px 0;font-size:9.5pt;font-weight:600;}
.rove .columns button.active {background:transparent;color:#165adb;}
.folder-icon {color:#60baff;}
.empty-title {font-weight:600;font-size:12pt;}
.foot {border-top:1px solid #e8edf5;padding:9px 23px;}
.notice {background:#243450;color:white;border-radius:12px;padding:9px 16px;margin:16px;}
.prop-body {padding:18px;}
.prop-head {padding:2px 6px 6px;}
.prop-title {font-size:13pt;font-weight:700;}
.prop-card {background:#f7f9fc;border:1px solid #e5eaf2;border-radius:12px;padding:12px 14px;}
.prop-section {font-weight:700;font-size:9.5pt;color:#165adb;margin-bottom:2px;}
.prop-key {color:#738199;font-size:9.5pt;}
.prop-val {font-size:10pt;}
.prop-error {color:#c62f3b;font-size:9.5pt;}
)";
static const char *darkCss=R"(
@define-color rove_bg #24273A;
@define-color rove_fg #CAD3F5;
@define-color rove_accent #C6A0F6;
@define-color rove_panel #1E2030;
@define-color rove_surface #363A4F;
@define-color rove_line #494D64;
@define-color rove_muted #B8C0E0;

window.rove, .rove headerbar {background:@rove_bg;color:@rove_fg;}
.rail, .segment, .columns {background:@rove_panel;}
.rail, .rove-toolbar, .disk, .foot {border-color:@rove_line;}
.rail image, .disk image, .rove spinner {color:@rove_accent;}
.section, .dim {color:@rove_muted;}
.folder-icon {color:@rove_accent;}
.rove button.flat, .rove windowcontrols button {color:@rove_fg;background:transparent;}
.rove button.flat:hover, .rove windowcontrols button:hover {background:@rove_line;color:white;}
.rove button:disabled {color:#939AB7;opacity:1;}
.rove button.active, .rove button.suggested-action, .rove selection {
    background:@rove_accent;color:@rove_bg;
}
.rove button.active:hover, .rove button.suggested-action:hover {background:#D8BFFF;color:@rove_bg;}
.rail button.active image, .rail button.active .dim {color:@rove_bg;}
.rove .columns button.active {background:transparent;color:@rove_accent;}
.rove button.destructive-action {background:#ED8796;color:@rove_bg;}
.rove button.destructive-action:hover {background:#EE99A0;}
.rove button:focus-visible, .rove gridview child:focus-visible {
    outline:2px solid @rove_accent;outline-offset:-2px;
}
.rove entry {background:@rove_panel;color:@rove_fg;border-color:#6E738D;caret-color:@rove_accent;}
.rove entry:focus-within {border-color:@rove_accent;outline-color:@rove_accent;box-shadow:none;}
.rove entry placeholder, .rove entry image {color:@rove_muted;opacity:1;}
.rove entry text placeholder {color:@rove_muted;opacity:1;}
.rove button:disabled image {color:#939AB7;opacity:1;}
.rove gridview child:hover {background:@rove_surface;}
.rove gridview child:selected {
    background:#494064;color:#F4EDFF;box-shadow:inset 0 0 0 1px @rove_accent;
}
.rove gridview child:selected .dim {color:@rove_fg;}
.rove popover contents, .rove popover arrow {background:@rove_surface;color:@rove_fg;border-color:@rove_line;}
.rove popover separator {background:#6E738D;}
.notice {background:@rove_fg;color:@rove_bg;}
.prop-card {background:@rove_panel;border-color:@rove_line;}
.prop-section {color:@rove_accent;}
.prop-key {color:@rove_muted;}
.prop-val {color:@rove_fg;}
.prop-error {color:#ED8796;}
.prop-card switch:checked {background:@rove_accent;}
)";
static void applyTheme(GSettings *settings,const char*,GtkCssProvider *provider){
    bool dark=take(g_settings_get_string(settings,"color-scheme"))=="prefer-dark";
    g_object_set(gtk_settings_get_default(),"gtk-application-prefer-dark-theme",dark,nullptr);
    string css=baseCss;
    if(dark)css+=darkCss;
    gtk_css_provider_load_from_string(provider,css.c_str());
}
void installTheme(){
    auto settings=g_settings_new("org.gnome.desktop.interface");
    g_object_set_data_full(G_OBJECT(app),"rove-theme-settings",settings,g_object_unref);
    auto provider=gtk_css_provider_new();
    applyTheme(settings,nullptr,provider);
    g_signal_connect_object(settings,"changed::color-scheme",G_CALLBACK(applyTheme),provider,G_CONNECT_DEFAULT);
    gtk_style_context_add_provider_for_display(gdk_display_get_default(),GTK_STYLE_PROVIDER(provider),GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(provider);
}
} // namespace rove
