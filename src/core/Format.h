#pragma once

#include "Instant.h"

#include <string>

namespace clepsy {

// "1:02:03", "02:03"; with tenths: "02:03.4". Negative values clamp to zero.
std::wstring format_duration(Duration d, bool tenths = false);

} // namespace clepsy
