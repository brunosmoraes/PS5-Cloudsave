#pragma once

#include <optional>
#include <string>

namespace cs {
// A value with no characters denotes idle. An uncertain transition or a
// service error must never be interpreted as permission to copy a live save.
std::optional<std::string> runningTitle();
int lastAppId() noexcept;
std::string displayName(const std::string &hex);
}
