#include "hal/host.hpp"
#include <filesystem>
#include <fstream>
#include <map>
#include <vector>
#include <stdexcept>
namespace hal {
namespace fs=std::filesystem;
static std::string key(std::string path) {
    for(auto& c:path) {
        if(c=='\\') c='/';
        if(c>='A' && c<='Z') c+=32;
    }
    return path;
}
class Disk final: public Storage {
    std::map<std::string,fs::path> paths;
    std::map<std::string,std::vector<uint8_t>> cache;
public:
    explicit Disk(const fs::path& root){
        for(const auto& item:fs::recursive_directory_iterator(root)){
            if(item.is_symlink() || !item.is_regular_file()) continue;
            auto name=key(item.path().lexically_relative(root).generic_string());
            if(!paths.emplace(name,item.path()).second)
                throw std::runtime_error("Ambiguous file "+name);
        }
    }
    Bytes read(const char* path) override {
        auto it=paths.find(key(path));
        if(it==paths.end()) return {};
        auto& bytes=cache[it->first];
        if(bytes.empty()){
            auto len=fs::file_size(it->second);
            if(len==0 || len>536870912) return {};
            std::ifstream input(it->second,std::ios::binary);
            std::vector<uint8_t> data(len);
            if(!input.read(reinterpret_cast<char*>(data.data()),len)) return {};
            bytes.swap(data);
        }
        return {bytes.data(),uint32_t(bytes.size())};
    }
};
std::unique_ptr<Storage> mount(const char* root){
    return std::make_unique<Disk>(fs::u8path(root));
}
}
