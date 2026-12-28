#pragma once
#include <gio/gio.h>
#include <filesystem>
#include <string>
#include <vector>
#include <functional>
#include <memory>

namespace rove {
namespace fs=std::filesystem;
using std::string;
using std::vector;
using std::shared_ptr;
using Paths=vector<string>;
using Fn=std::function<void()>;
inline string take(char *p){string s=p?p:"";g_free(p);return s;}
inline string display(const string &s){return take(g_filename_display_name(s.c_str()));}
inline string lower(const string &s){return take(g_utf8_casefold(s.c_str(),-1));}
inline string base(const string &p){return p=="/"?"/":fs::path(p).filename().string();}
inline string sizeText(uint64_t s){return take(g_format_size(s));}
using File=shared_ptr<GFile>;
inline File file(const string &p){return File(g_file_new_for_path(p.c_str()),g_object_unref);}
void post(Fn f);
} // namespace rove
