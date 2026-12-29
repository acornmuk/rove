#pragma once
#include "common.hpp"
#include <ctime>

namespace rove {
struct Entry{
    string name,text,fold,key,ext,date;
    bool dir,hidden,link;
    int64_t size=0,modifiedUsec=0;
    time_t modifiedSec=0;
    const string& dateText();
};
inline Entry* entry(void* obj){return (Entry*)g_object_get_data(G_OBJECT(obj),"entry");}
struct Catalog {
    vector<gpointer> rows;
    ~Catalog();
};
shared_ptr<Catalog> scan(string path,GCancellable *cancel,string &err);
} // namespace rove
