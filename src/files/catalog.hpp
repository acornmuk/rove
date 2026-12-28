#pragma once
#include "common.hpp"

namespace rove {
struct Entry{
    string name,text,fold,key,ext,date;
    bool dir,hidden,link;
    int64_t size,modifiedUsec;
};
inline Entry* entry(void* obj){return (Entry*)g_object_get_data(G_OBJECT(obj),"entry");}
struct Catalog {
    vector<gpointer> rows;
    ~Catalog();
};
shared_ptr<Catalog> scan(string path,GCancellable *cancel,string &err);
} // namespace rove
