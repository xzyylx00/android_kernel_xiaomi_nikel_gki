#pragma once

#include <sstream>
#include <string>
#include <vector>

namespace android::base {

inline std::vector<std::string> Split(const std::string& s, const std::string& delimiters) {
    std::vector<std::string> out;
    std::string::size_type start = 0;
    while (start <= s.size()) {
        auto end = s.find_first_of(delimiters, start);
        if (end == std::string::npos) {
            out.push_back(s.substr(start));
            break;
        }
        out.push_back(s.substr(start, end - start));
        start = end + 1;
    }
    return out;
}

}  // namespace android::base
