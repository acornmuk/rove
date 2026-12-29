#include "files/transfer.hpp"
#include <stdexcept>

namespace rove {
using namespace std;
void checkError(GError *e){
    if(e){string msg=e->message;g_error_free(e);throw runtime_error(msg);}
}
static fs::path normal(const fs::path &path){
    auto clean=path.lexically_normal();
    return clean.filename().empty()&&clean.has_relative_path()?clean.parent_path():clean;
}
void transfer(fs::path from,fs::path to,bool cut){
    from=normal(from);to=normal(to);
    auto fromParent=fs::weakly_canonical(from.parent_path()),toParent=fs::weakly_canonical(to.parent_path());
    if(fromParent==toParent&&from.filename()==to.filename())throw runtime_error("같은 위치로 복사하거나 이동할 수 없습니다.");
    auto src=file(from),dst=file(to);
    GError *e=nullptr;
    auto flags=G_FILE_COPY_NOFOLLOW_SYMLINKS;
    auto st=fs::symlink_status(from);
    if(fs::is_directory(st)){
        auto rel=toParent.lexically_relative(fs::canonical(from));
        if(!rel.empty()&&*rel.begin()!="..")throw runtime_error("하위 폴더로 복사하거나 이동할 수 없습니다.");
        if(cut)flags=GFileCopyFlags(flags|G_FILE_COPY_NO_FALLBACK_FOR_MOVE);
        else{
            if(!fs::create_directory(to,from))throw runtime_error("같은 이름의 폴더가 있습니다.");
            for(auto &child:fs::directory_iterator(from))transfer(child.path(),to/child.path().filename(),false);
            return;
        }
    }else if(!fs::is_regular_file(st)&&!fs::is_symlink(st))throw runtime_error("특수 파일은 지원하지 않습니다.");
    if(cut)g_file_move(src.get(),dst.get(),flags,nullptr,nullptr,nullptr,&e);
    else g_file_copy(src.get(),dst.get(),flags,nullptr,nullptr,nullptr,&e);
    checkError(e);
}
} // namespace rove
