#pragma once
#include "common.hpp"

namespace rove {
enum class PropertyKind { File, Directory, Symlink, Multiple, Missing };
struct PropertyField { string label,value; };
struct PropertySection { string title; vector<PropertyField> fields; };
struct FolderStats {
    uint64_t bytes=0,files=0,dirs=0;
    bool complete=false;
    uint64_t unreadable=0;
};
// path만 원본 바이트이고 나머지 문자열은 화면에 바로 표시할 수 있는 UTF-8이다.
struct FileProperties {
    PropertyKind kind=PropertyKind::Missing;
    string title,path,location;
    string mimeType,mimeDescription,iconName; // 유효한 심볼릭 링크의 mimeType은 대상 파일의 형식이다.
    string sizeSummary,modifiedText,accessedText;
    string owner,group,permissionsText;
    string symlinkTarget;
    bool brokenLink=false;
    bool hidden=false,needsTreeMeasure=false,hasExecutableToggle=false,executable=false,canChangeMode=false;
    uint64_t itemCount=0;
    vector<PropertySection> details;
};
string grouped(uint64_t value);
string byteSummary(uint64_t bytes);
FileProperties inspectBase(const Paths &targets);
vector<PropertySection> inspectDetails(const string &path,const string &mimeType,GCancellable *cancel);
// 단일 폴더는 자신을 dirs에서 제외하고, 여러 항목은 선택한 폴더도 센다.
FolderStats measureTree(const Paths &targets,GCancellable *cancel,const std::function<void(const FolderStats&)> &onProgress);
bool setExecutable(const string &path,bool enable,string &permissionsOut,string &errorOut);
} // namespace rove
