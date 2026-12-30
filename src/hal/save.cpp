#include "hal/save.hpp"
#include <fstream>
namespace hal {
namespace fs=std::filesystem;
bool readProfile(const fs::path& path,std::string& text){
    text.clear();
    std::error_code ec;
    if(!fs::exists(path,ec)) return !ec;
    auto n=fs::file_size(path,ec);
    if(ec || !n || n>16384) return false;
    text.resize(n);
    std::ifstream f(path,std::ios::binary);
    return bool(f.read(text.data(),std::streamsize(n)));
}
bool writeProfile(const fs::path& path,const std::string& text){
    if(text.empty() || text.size()>16384 || path.empty()) return false;
    auto tmp=path;tmp+=".tmp";
    std::ofstream f(tmp,std::ios::binary|std::ios::trunc);
    f.write(text.data(),std::streamsize(text.size()));
    f.close();
    if(!f) return false;
    std::error_code ec;
    fs::rename(tmp,path,ec);
    return !ec;
}
}
