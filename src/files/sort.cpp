#include "files/sort.hpp"
#include "files/catalog.hpp"
#include <algorithm>

namespace rove {
static auto compare(const Entry& a,const Entry& b,Sort field){
    switch(field){
        case Sort::Modified:return a.modifiedUsec<=>b.modifiedUsec;
        case Sort::Size:return a.dir?std::strong_ordering::equal:a.size<=>b.size;
        case Sort::Extension:return a.dir?std::strong_ordering::equal:a.ext<=>b.ext;
        case Sort::Name:break;
    }
    return a.key<=>b.key;
}

void sortRows(vector<gpointer>& rows,Order order,bool downloads){
    const bool foldersFirst=!(downloads&&order.field==Sort::Modified);
    struct Row {gpointer object;const Entry* item;};
    vector<Row> index;
    index.reserve(rows.size());
    for(auto row:rows)index.push_back({row,entry(row)});
    std::sort(index.begin(),index.end(),[order,foldersFirst](Row l,Row r){
        auto& a=*l.item;
        auto& b=*r.item;
        if(foldersFirst&&a.dir!=b.dir)return a.dir;
        auto result=compare(a,b,order.field);
        if(result!=0)return order.descending?result>0:result<0;
        if(a.key!=b.key)return a.key<b.key;
        return a.name<b.name;
    });
    std::transform(index.begin(),index.end(),rows.begin(),[](Row r){return r.object;});
}
}
