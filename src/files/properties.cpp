#include "files/properties.hpp"
#include "defaults.hpp"
#include <gdk-pixbuf/gdk-pixbuf.h>
#include <algorithm>
#include <array>
#include <cerrno>
#include <cstdlib>
#include <mutex>
#include <numeric>
#include <optional>
#include <set>
#include <string_view>
#include <dirent.h>
#include <elf.h>
#include <fcntl.h>
#include <linux/magic.h>
#include <sys/stat.h>
#include <sys/statfs.h>
#include <unistd.h>
#ifdef ROVE_HAVE_LIBAV
extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/avutil.h>
}
#endif

namespace rove {
using namespace std;

namespace {
constexpr mode_t executeBits=S_IXUSR|S_IXGRP|S_IXOTH,readBits=S_IRUSR|S_IRGRP|S_IROTH,modeBits=07777;

template<auto release> struct Release {
    template<class T> void operator()(T *p) const {release(p);}
};
using Info=unique_ptr<GFileInfo,Release<g_object_unref>>;
using KeyFile=unique_ptr<GKeyFile,Release<g_key_file_unref>>;
using Dir=unique_ptr<DIR,Release<closedir>>;

struct Descriptor {
    int fd;
    explicit Descriptor(int fd):fd(fd){}
    Descriptor(const Descriptor&)=delete;
    Descriptor& operator=(const Descriptor&)=delete;
    ~Descriptor(){if(fd>=0)close(fd);}
};

string trimmed(string path){
    while(path.size()>1&&path.back()=='/')path.pop_back();
    return path;
}
string systemError(int code){return g_strerror(code);}
string timeText(time_t seconds){
    tm local{};
    if(!localtime_r(&seconds,&local))return {};
    char text[64]{};
    strftime(text,sizeof text,defaults::dateFormat,&local);
    return text;
}
string permissions(mode_t mode){
    constexpr string_view letters="rwxrwxrwx";
    string text(letters);
    for(size_t i=0;i<text.size();++i)if(!(mode&(S_IRUSR>>i)))text[i]='-';
    auto special=[&](mode_t bit,size_t at,char on,char off){if(mode&bit)text[at]=text[at]=='x'?on:off;};
    special(S_ISUID,2,'s','S');special(S_ISGID,5,'s','S');special(S_ISVTX,8,'t','T');
    char octal[16];
    snprintf(octal,sizeof octal," (%04o)",unsigned(mode&modeBits));
    return text+octal;
}
Info query(const string &path,const char *attributes,GFileQueryInfoFlags flags){
    return Info(g_file_query_info(file(path).get(),attributes,flags,nullptr,nullptr));
}
string attribute(const Info &info,const char *name){
    auto value=info?g_file_info_get_attribute_as_string(info.get(),name):nullptr;
    return take(value);
}
void describeType(FileProperties &p,string mime){
    p.mimeType=mime.empty()?"application/octet-stream":move(mime);
    p.mimeDescription=take(g_content_type_get_description(p.mimeType.c_str()));
    p.iconName=p.kind==PropertyKind::Directory?"folder":take(g_content_type_get_generic_icon_name(p.mimeType.c_str()));
}
void describeLink(FileProperties &p,const Info &info){
    auto target=info?g_file_info_get_attribute_byte_string(info.get(),G_FILE_ATTRIBUTE_STANDARD_SYMLINK_TARGET):nullptr;
    if(target)p.symlinkTarget=display(target);
    struct stat st{};
    p.brokenLink=stat(p.path.c_str(),&st)!=0&&(errno==ENOENT||errno==ENOTDIR||errno==ELOOP);
    if(p.brokenLink){
        describeType(p,"inode/symlink");
        p.mimeDescription="심볼릭 링크";
        return;
    }
    // 링크 이름의 확장자가 아니라 실제 대상의 이름과 내용으로 형식을 정한다.
    unique_ptr<char,Release<free>> real(realpath(p.path.c_str(),nullptr));
    auto resolved=query(real?real.get():p.path,G_FILE_ATTRIBUTE_STANDARD_CONTENT_TYPE,G_FILE_QUERY_INFO_NONE);
    describeType(p,attribute(resolved,G_FILE_ATTRIBUTE_STANDARD_CONTENT_TYPE));
    if(S_ISDIR(st.st_mode))p.iconName="folder";
    p.mimeDescription="심볼릭 링크 ("+p.mimeDescription+")";
}
FileProperties inspectMultiple(const Paths &targets){
    FileProperties p;
    p.kind=PropertyKind::Multiple;
    p.itemCount=targets.size();
    p.title=grouped(targets.size())+"개 항목";
    p.mimeDescription="여러 항목";
    p.iconName="folder";
    p.needsTreeMeasure=true;
    auto parent=fs::path(trimmed(targets.front())).parent_path();
    bool same=ranges::all_of(targets,[&](auto &path){return fs::path(trimmed(path)).parent_path()==parent;});
    p.location=same?display(parent):"여러 위치";
    return p;
}

bool isA(const string &mime,const char *type){return g_content_type_is_a(mime.c_str(),type);}
bool isText(const string &mime){
    constexpr const char *types[]={"text/plain","application/json","application/xml","application/javascript",
        "application/x-shellscript","application/toml","application/yaml","application/x-yaml","application/sql"};
    return mime.starts_with("text/")||ranges::any_of(types,[&](auto type){return isA(mime,type);});
}
ssize_t readSome(int fd,void *buffer,size_t size){
    ssize_t count;
    do count=read(fd,buffer,size);while(count<0&&errno==EINTR);
    return count;
}

optional<PropertySection> inspectImage(const string &path){
    int width=0,height=0;
    auto format=gdk_pixbuf_get_file_info(path.c_str(),&width,&height);
    if(!format||width<=0||height<=0)return {};
    int divisor=gcd(width,height);
    auto name=take(gdk_pixbuf_format_get_name(format));
    ranges::transform(name,name.begin(),g_ascii_toupper);
    return PropertySection{"이미지",{
        {"해상도",to_string(width)+" × "+to_string(height)+" px"},
        {"화면비",to_string(width/divisor)+":"+to_string(height/divisor)},
        {"형식",name}
    }};
}

#ifdef ROVE_HAVE_LIBAV
struct CloseFormat {void operator()(AVFormatContext *context) const {avformat_close_input(&context);}};
using Format=unique_ptr<AVFormatContext,CloseFormat>;

Format openVideo(const string &path,GCancellable *cancel){
    auto context=avformat_alloc_context();
    if(!context)return {};
    context->interrupt_callback={[](void *p)->int{return g_cancellable_is_cancelled((GCancellable*)p);},cancel};
    context->probesize=defaults::videoProbeBytes;
    context->max_analyze_duration=defaults::videoAnalyzeUsec;
    // 재생목록 형식으로 위장한 파일이 네트워크 주소를 열지 못하게 한다.
    context->protocol_whitelist=av_strdup("file");
    // 실패하면 avformat_open_input이 context를 해제하고 nullptr로 바꾼다.
    if(!context->protocol_whitelist||avformat_open_input(&context,("file:"+path).c_str(),nullptr,nullptr)<0){
        avformat_close_input(&context);
        return {};
    }
    Format format(context);
    if(avformat_find_stream_info(context,nullptr)<0)return {};
    return format;
}
string durationText(int64_t duration){
    auto seconds=duration/AV_TIME_BASE+(duration%AV_TIME_BASE>=AV_TIME_BASE/2);
    long long hours=seconds/3600,minutes=seconds/60%60,rest=seconds%60;
    char text[48];
    if(hours)snprintf(text,sizeof text,"%02lld:%02lld:%02lld",hours,minutes,rest);
    else snprintf(text,sizeof text,"%02lld:%02lld",minutes,rest);
    return text;
}
string rateText(AVRational rate){
    char text[48];
    snprintf(text,sizeof text,"%.2f",av_q2d(rate));
    string value=text;
    while(value.ends_with('0'))value.pop_back();
    if(!value.empty()&&!g_ascii_isdigit(value.back()))value.pop_back();
    return value+" fps";
}
optional<PropertySection> inspectVideo(const string &path,GCancellable *cancel){
    static once_flag quiet;
    call_once(quiet,[]{av_log_set_level(AV_LOG_QUIET);});
    auto format=openVideo(path,cancel);
    if(!format||g_cancellable_is_cancelled(cancel))return {};
    PropertySection section{"동영상",{}};
    auto stream=[&](AVMediaType type)->AVStream*{
        int index=av_find_best_stream(format.get(),type,-1,-1,nullptr,0);
        return index<0?nullptr:format->streams[index];
    };
    if(auto video=stream(AVMEDIA_TYPE_VIDEO)){
        auto codec=video->codecpar;
        if(codec->width>0&&codec->height>0)
            section.fields.push_back({"해상도",to_string(codec->width)+" × "+to_string(codec->height)});
        if(format->duration>0)section.fields.push_back({"재생 시간",durationText(format->duration)});
        auto rate=av_guess_frame_rate(format.get(),video,nullptr);
        if(rate.num>0&&rate.den>0)section.fields.push_back({"프레임률",rateText(rate)});
        section.fields.push_back({"비디오 코덱",avcodec_get_name(codec->codec_id)});
    }else if(format->duration>0)section.fields.push_back({"재생 시간",durationText(format->duration)});
    if(auto audio=stream(AVMEDIA_TYPE_AUDIO)){
        auto codec=audio->codecpar;
        string text=avcodec_get_name(codec->codec_id);
        if(codec->ch_layout.nb_channels>0)text+=" · "+to_string(codec->ch_layout.nb_channels)+"채널";
        if(codec->sample_rate>0)text+=" · "+grouped(codec->sample_rate)+" Hz";
        section.fields.push_back({"오디오 코덱",text});
    }
    if(format->bit_rate>0)section.fields.push_back({"전체 비트레이트",grouped(format->bit_rate/1000)+" kbps"});
    if(section.fields.empty())return {};
    return section;
}
#endif

struct TextScan {
    uint64_t lf=0,crlf=0,cr=0,bytes=0;
    bool pendingCr=false,utf8=true,bom=false;
    char last=0;
    string partial; // 청크 경계에서 잘린 UTF-8 문자

    void validate(string_view chunk){
        if(!utf8)return;
        string joined;
        if(!partial.empty()){
            joined=partial;joined.append(chunk);partial.clear();chunk=joined;
        }
        const char *end=nullptr;
        if(g_utf8_validate_len(chunk.data(),chunk.size(),&end))return;
        chunk.remove_prefix(end-chunk.data());
        if(g_utf8_get_char_validated(chunk.data(),chunk.size())==gunichar(-2))partial=chunk;
        else utf8=false;
    }
    void feed(string_view chunk){
        constexpr string_view mark="\xEF\xBB\xBF";
        if(!bytes)bom=chunk.starts_with(mark);
        for(char c:chunk){
            if(pendingCr){
                pendingCr=false;
                if(c=='\n'){++crlf;continue;}
                ++cr;
            }
            if(c=='\n')++lf;
            else if(c=='\r')pendingCr=true;
        }
        validate(chunk);
        bytes+=chunk.size();
        last=chunk.back();
    }
    void finish(bool capped,char next){
        if(pendingCr)++(capped&&next=='\n'?crlf:cr);
        if(!capped&&!partial.empty())utf8=false;
    }
    string encoding() const {return !utf8?"UTF-8이 아님":bom?"UTF-8 (BOM)":"UTF-8";}
    string ending() const {
        int kinds=(lf>0)+(crlf>0)+(cr>0);
        return !kinds?"없음":kinds>1?"혼용":lf?"LF":crlf?"CRLF":"CR";
    }
    uint64_t lines() const {return lf+crlf+cr+(bytes&&last!='\n'&&last!='\r');}
};
optional<PropertySection> inspectText(int fd,GCancellable *cancel){
    if(lseek(fd,0,SEEK_SET)<0)return {};
    TextScan scan;
    vector<char> buffer(defaults::textChunkBytes);
    bool capped=false;
    char next=0;
    while(true){
        if(g_cancellable_is_cancelled(cancel))return {};
        auto left=defaults::textInspectLimit-scan.bytes;
        if(!left){
            auto count=readSome(fd,&next,1);
            if(count<0)return {};
            capped=count>0;
            break;
        }
        auto count=readSome(fd,buffer.data(),min<uint64_t>(left,buffer.size()));
        if(count<0)return {};
        if(!count)break;
        string_view chunk(buffer.data(),count);
        if(chunk.find('\0')!=string_view::npos)return {};
        scan.feed(chunk);
    }
    scan.finish(capped,next);
    return PropertySection{"텍스트",{
        {"인코딩",scan.encoding()},
        {"줄 수",grouped(scan.lines())+"줄"+(capped?" 이상":"")},
        {"줄바꿈",scan.ending()}
    }};
}

struct ElfName {unsigned value;const char *name;};
constexpr ElfName elfMachines[]={
    {EM_X86_64,"x86_64"},{EM_AARCH64,"aarch64"},{EM_386,"x86"},{EM_ARM,"ARM"},{EM_RISCV,"RISC-V"},
    {EM_PPC64,"PowerPC64"},{EM_PPC,"PowerPC"},{EM_S390,"s390"},{EM_MIPS,"MIPS"},{EM_LOONGARCH,"LoongArch"}
};
constexpr ElfName elfTypes[]={
    {ET_EXEC,"실행 파일"},{ET_DYN,"공유 라이브러리 / PIE"},{ET_REL,"오브젝트 파일"},{ET_CORE,"코어 파일"}
};
template<size_t size> string elfName(const ElfName (&names)[size],unsigned value){
    auto found=ranges::find(names,value,&ElfName::value);
    return found==end(names)?"알 수 없음 ("+to_string(value)+")":found->name;
}
optional<PropertySection> inspectElf(int fd){
    array<unsigned char,sizeof(Elf64_Ehdr)> header{};
    ssize_t count;
    do count=pread(fd,header.data(),header.size(),0);while(count<0&&errno==EINTR);
    // e_type과 e_machine의 위치는 32비트와 64비트 헤더에서 같다.
    constexpr size_t needed=offsetof(Elf64_Ehdr,e_machine)+sizeof(Elf64_Ehdr::e_machine);
    if(count<ssize_t(needed)||!equal(ELFMAG,ELFMAG+SELFMAG,(const char*)header.data()))return {};
    bool big=header[EI_DATA]==ELFDATA2MSB;
    auto half=[&](size_t at){return unsigned(header[at+!big])<<8|header[at+big];};
    auto machine=elfName(elfMachines,half(offsetof(Elf64_Ehdr,e_machine)));
    if(header[EI_CLASS]==ELFCLASS64)machine+=" (64비트)";
    else if(header[EI_CLASS]==ELFCLASS32)machine+=" (32비트)";
    return PropertySection{"실행 파일",{
        {"유형",elfName(elfTypes,half(offsetof(Elf64_Ehdr,e_type)))},{"아키텍처",machine}
    }};
}

optional<PropertySection> inspectDesktop(const string &path){
    KeyFile entry(g_key_file_new());
    if(!g_key_file_load_from_file(entry.get(),path.c_str(),G_KEY_FILE_NONE,nullptr))return {};
    PropertySection section{"앱 실행기",{}};
    auto field=[&](const char *name,char *text){
        auto value=take(text);
        if(!value.empty())section.fields.push_back({name,move(value)});
    };
    constexpr auto group=G_KEY_FILE_DESKTOP_GROUP;
    auto keys=entry.get();
    field("이름",g_key_file_get_locale_string(keys,group,G_KEY_FILE_DESKTOP_KEY_NAME,nullptr,nullptr));
    field("실행 명령",g_key_file_get_string(keys,group,G_KEY_FILE_DESKTOP_KEY_EXEC,nullptr));
    field("유형",g_key_file_get_string(keys,group,G_KEY_FILE_DESKTOP_KEY_TYPE,nullptr));
    field("설명",g_key_file_get_locale_string(keys,group,G_KEY_FILE_DESKTOP_KEY_COMMENT,nullptr,nullptr));
    if(section.fields.empty())return {};
    return section;
}

// 다른 파일 시스템으로 넘어갈 때 크기가 실제 용량이 아닌 커널 가상 트리를 제외한다.
bool virtualTree(int fd){
    struct statfs st{};
    return fstatfs(fd,&st)==0&&(st.f_type==PROC_SUPER_MAGIC||st.f_type==SYSFS_MAGIC);
}
} // namespace

string grouped(uint64_t value){
    auto text=to_string(value);
    for(int at=int(text.size())-3;at>0;at-=3)text.insert(at,1,',');
    return text;
}
string byteSummary(uint64_t bytes){
    constexpr uint64_t firstUnit=1000; // g_format_size가 kB로 넘어가는 기준
    auto exact=grouped(bytes)+" 바이트";
    return bytes<firstUnit?exact:sizeText(bytes)+" ("+exact+")";
}

FileProperties inspectBase(const Paths &targets){
    if(targets.empty())return {};
    if(targets.size()>1)return inspectMultiple(targets);
    FileProperties p;
    p.itemCount=1;
    p.path=trimmed(targets.front());
    p.title=display(base(p.path));
    p.location=display(fs::path(p.path).parent_path());
    p.iconName="dialog-warning";
    struct stat st{};
    if(lstat(p.path.c_str(),&st)!=0){
        p.mimeDescription=systemError(errno);
        return p;
    }
    bool regular=S_ISREG(st.st_mode);
    p.kind=S_ISLNK(st.st_mode)?PropertyKind::Symlink:S_ISDIR(st.st_mode)?PropertyKind::Directory:PropertyKind::File;
    auto info=query(p.path,"standard::display-name,standard::content-type,standard::is-hidden,standard::symlink-target,owner::user,owner::group",
        G_FILE_QUERY_INFO_NOFOLLOW_SYMLINKS);
    if(auto name=attribute(info,G_FILE_ATTRIBUTE_STANDARD_DISPLAY_NAME);!name.empty())p.title=move(name);
    if(p.kind==PropertyKind::Symlink)describeLink(p,info);
    else describeType(p,attribute(info,G_FILE_ATTRIBUTE_STANDARD_CONTENT_TYPE));
    auto name=base(p.path);
    p.hidden=name.starts_with('.')||name.ends_with('~')||
        (info&&g_file_info_get_attribute_boolean(info.get(),G_FILE_ATTRIBUTE_STANDARD_IS_HIDDEN));
    if(regular||p.kind==PropertyKind::Symlink)p.sizeSummary=byteSummary(st.st_size);
    p.modifiedText=timeText(st.st_mtime);
    p.accessedText=timeText(st.st_atime);
    p.owner=attribute(info,G_FILE_ATTRIBUTE_OWNER_USER);
    if(p.owner.empty())p.owner=to_string(st.st_uid);
    p.group=attribute(info,G_FILE_ATTRIBUTE_OWNER_GROUP);
    if(p.group.empty())p.group=to_string(st.st_gid);
    p.permissionsText=permissions(st.st_mode);
    p.needsTreeMeasure=p.kind==PropertyKind::Directory;
    p.hasExecutableToggle=regular;
    p.executable=regular&&(st.st_mode&executeBits);
    p.canChangeMode=geteuid()==0||geteuid()==st.st_uid;
    return p;
}

vector<PropertySection> inspectDetails(const string &path,const string &mimeType,GCancellable *cancel){
    vector<PropertySection> sections;
    // FIFO나 장치를 열어도 멈추지 않게 하고 일반 파일만 검사한다.
    Descriptor input(open(path.c_str(),O_RDONLY|O_NONBLOCK|O_NOCTTY|O_CLOEXEC));
    struct stat st{};
    if(input.fd<0||fstat(input.fd,&st)!=0||!S_ISREG(st.st_mode))return sections;
    auto append=[&](optional<PropertySection> section){if(section)sections.push_back(move(*section));};
    auto cancelled=[&]{return g_cancellable_is_cancelled(cancel);};
    if(!cancelled())append(inspectElf(input.fd));
    if(!cancelled()&&isA(mimeType,"image/*"))append(inspectImage(path));
#ifdef ROVE_HAVE_LIBAV
    if(!cancelled()&&isA(mimeType,"video/*"))append(inspectVideo(path,cancel));
#endif
    if(!cancelled()&&isA(mimeType,"application/x-desktop")){
        if(st.st_size<=defaults::textInspectLimit)append(inspectDesktop(path));
    }else if(!cancelled()&&isText(mimeType))append(inspectText(input.fd,cancel));
    if(cancelled())sections.clear();
    return sections;
}

FolderStats measureTree(const Paths &targets,GCancellable *cancel,const function<void(const FolderStats&)> &onProgress){
    struct Folder {string path;optional<dev_t> parentDevice;};
    FolderStats stats;
    vector<Folder> pending;
    set<pair<dev_t,ino_t>> links;
    auto reported=g_get_monotonic_time();
    auto count=[&](const struct stat &st){
        ++stats.files;
        if(st.st_nlink<2||links.emplace(st.st_dev,st.st_ino).second)stats.bytes+=st.st_size;
    };
    auto step=[&]{
        if(g_cancellable_is_cancelled(cancel))return false;
        auto now=g_get_monotonic_time();
        if(onProgress&&now-reported>=defaults::propertiesProgressMs*G_TIME_SPAN_MILLISECOND){
            reported=now;onProgress(stats);
        }
        return true;
    };
    auto walk=[&](const Folder &folder){
        int fd=open(folder.path.c_str(),O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);
        struct stat self{};
        if(fd<0||fstat(fd,&self)!=0){
            if(fd>=0)close(fd);
            ++stats.unreadable;return true;
        }
        if(folder.parentDevice&&*folder.parentDevice!=self.st_dev&&virtualTree(fd)){close(fd);return true;}
        Dir dir(fdopendir(fd));
        if(!dir){close(fd);++stats.unreadable;return true;}
        while(true){
            if(!step())return false;
            errno=0;
            auto item=readdir(dir.get());
            if(!item){
                if(errno)++stats.unreadable;
                return true;
            }
            string_view name=item->d_name;
            if(name=="."||name=="..")continue;
            struct stat st{};
            if(fstatat(fd,item->d_name,&st,AT_SYMLINK_NOFOLLOW)!=0)continue;
            if(S_ISDIR(st.st_mode)){
                ++stats.dirs;
                auto path=folder.path;
                if(path.back()!='/')path+='/';
                path+=name;
                pending.push_back({move(path),self.st_dev});
            }else count(st);
        }
    };
    for(auto &target:targets){
        if(!step())return stats;
        auto path=trimmed(target);
        struct stat st{};
        if(lstat(path.c_str(),&st)!=0)continue;
        if(!S_ISDIR(st.st_mode)){count(st);continue;}
        if(targets.size()>1)++stats.dirs;
        pending.push_back({move(path),{}});
        while(!pending.empty()){
            auto folder=move(pending.back());
            pending.pop_back();
            if(!walk(folder))return stats;
        }
    }
    stats.complete=!g_cancellable_is_cancelled(cancel);
    return stats;
}

bool setExecutable(const string &path,bool enable,string &permissionsOut,string &errorOut){
    struct stat st{};
    auto fail=[&](string reason){errorOut="권한을 바꾸지 못했습니다: "+reason;return false;};
    if(stat(path.c_str(),&st)!=0)return fail(systemError(errno));
    if(!S_ISREG(st.st_mode))return fail("일반 파일이 아닙니다");
    mode_t mode=st.st_mode&modeBits;
    if(enable)mode|=((mode&readBits)>>2)|S_IXUSR;
    else mode&=~executeBits;
    if(chmod(path.c_str(),mode)!=0||stat(path.c_str(),&st)!=0)return fail(systemError(errno));
    // 권한을 저장하지 않는 파일 시스템은 chmod가 성공해도 값이 그대로일 수 있다.
    if(bool(st.st_mode&executeBits)!=enable)return fail("이 파일 시스템은 실행 권한 변경을 지원하지 않습니다");
    permissionsOut=permissions(st.st_mode);
    errorOut.clear();
    return true;
}
} // namespace rove
