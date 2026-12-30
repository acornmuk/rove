#pragma once
#include "ui/widgets.hpp"
#include "files/catalog.hpp"
#include "files/preferences.hpp"
#include "files/sort.hpp"
#include "storage/devices.hpp"

namespace rove {
struct SidebarItem { W button; string dir; bool prefix; };
struct Window:std::enable_shared_from_this<Window>{
    W win,rail,crumbs,back,next,pin,title,search,address,view=nullptr,views,pane,columns,gridBtn,listBtn,compactBtn,foot,total,notice,empty,emptyText,emptyAction,emptyIcon,spin,sortBtn;
    W popup=nullptr,storageWindow=nullptr,storageRows=nullptr;
    GtkMultiSelection *sel=nullptr;
    GListStore *store;
    GtkCustomFilter *filter;
    GFileMonitor *monitor=nullptr;
    GCancellable *cancel=nullptr;
    guint timer=0,refresh=0;
    string path,query,revealPath,loadError;
    Paths history;
    vector<SidebarItem> sidebarItems;
    int cursor=-1;
    Order order;
    shared_ptr<Catalog> catalog;
    void sortControls(W head,W main);
    void updateSort();
    void chooseOrder(Order nextOrder);
    void applyOrder(Order nextOrder);
    void sortMenu(W box);
    enum class Update { Navigate, Refresh, Sort };
    void arrange(Update reason,shared_ptr<Catalog> data={},string error={});
    void showRows(Update reason);
    ViewMode viewMode=ViewMode::Grid;
    std::optional<ViewMode> pendingView;
    gulong surfaceState=0;
    bool downloads=false,hidden=false,loading=false,dirty=false,busy=false,closed=false;
    ~Window();
    void stop();
    void release();
    void message(string s);
    void status();
    void applySearch();
    void reveal(guint index);
    guint firstSelected();
    void schedule();
    void load(bool reset);
    void go(string dir,bool record=true,string reveal={});
    void travel(int delta);
    void location(bool show);
    bool pinned();
    void header();
    void drawStorage();
    void showStorage();
    void updateStorage();
    void watchStorage();
    void unwatchStorage();
    static const vector<Disk>& storageDevices();
    void sidebar();
    void updateSidebar();
    void togglePin();
    string full(Entry *a);
    Paths selected(bool namesOnly=false);
    void open(guint i);
    void work(Fn task,string target={});
    void copy(bool cut);
    void paste();
    enum Op{New,Rename,Trash};
    void prompt(Op op);
    void closeMenu();
    void menu(W anchor,double x,double y,bool sorting=false);
    void showProperties();
    void toggleHidden();
    W createView(ViewMode mode);
    template<ViewMode mode> static void setup(GtkSignalListItemFactory*,GtkListItem *item,void*p);
    static void bind(GtkSignalListItemFactory*,GtkListItem*item,void*);
    static GtkListItem* hit(W view,double x,double y);
    void changeView(ViewMode mode);
    bool visible();
    static Window* instance(gpointer window);
    static void syncViews();
    void applyPendingView();
    void unwatchSurface();
    void buildView(ViewMode mode,bool focus=true);
    bool key(guint k,GdkModifierType mods);
    static void create(string dir,string reveal={},string startupId={});
    void build();
};
void showPropertiesDialog(Paths targets,GtkWindow *parent=nullptr,string startupId={});
} // namespace rove
