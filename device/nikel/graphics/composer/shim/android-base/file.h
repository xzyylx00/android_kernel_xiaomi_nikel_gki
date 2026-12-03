#pragma once

#include <fstream>
#include <sstream>
#include <string>

namespace android::base {

inline bool ReadFileToString(const std::string& path, std::string* content) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream) return false;
    std::ostringstream buffer;
    buffer << stream.rdbuf();
    *content = buffer.str();
    return true;
}

inline bool WriteStringToFile(const std::string& content, const std::string& path) {
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    if (!stream) return false;
    stream.write(content.data(), static_cast<std::streamsize>(content.size()));
    return stream.good();
}

}  // namespace android::base
