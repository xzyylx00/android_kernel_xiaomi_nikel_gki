#pragma once

#include <string>

namespace android::base {

std::string GetProperty(const std::string& key, const std::string& default_value);

}  // namespace android::base
