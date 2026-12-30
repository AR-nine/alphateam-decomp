#pragma once
#include <filesystem>
#include <string>
namespace hal {
// Empty output means no previous save. Report I/O errors separately.
bool readProfile(const std::filesystem::path&,std::string&);
bool writeProfile(const std::filesystem::path&,const std::string&);
}
