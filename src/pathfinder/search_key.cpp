// Standard library headers MUST come before Geode/Windows headers to avoid macro pollution
#undef min
#undef max

#include <functional>
#include <type_traits>
#include <cstdint>
#include <bit>

#include "search_key.hpp"
#include "state.hpp"

namespace gdautobot {

namespace search_key {

// SearchKey implementation - uses the compact 64-bit representation from header
// All methods are inline in the header, so this file just provides any non-inline implementations if needed

// The generateKey, generateDetailedKey, generateModeKey, keyDistance, keysSimilar, decodeKey
// are all implemented inline in the header for performance

// Hash functions are also inline in the header

// If any non-inline functions are needed in the future, add them here

} // namespace search_key

} // namespace gdautobot