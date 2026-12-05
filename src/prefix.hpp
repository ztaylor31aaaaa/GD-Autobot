// Prefix header - must be included before any other headers to fix MSVC <numeric> issue
// This is force-included via /FI"prefix.hpp" in CMakeLists.txt
// Define NOMINMAX before any Windows headers to prevent min/max macros
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef NOGDI
#define NOGDI
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

// Standard library headers MUST come first to avoid Windows macro pollution
#include <memory>
#include <algorithm>
#include <functional>
#include <type_traits>
#include <numeric>
#include <vector>
#include <string>
#include <chrono>
#include <cmath>
#include <limits>
#include <cstdint>
#include <utility>
#include <atomic>
#include <mutex>
#include <ranges>
#include <iterator>
#include <concepts>
#include <initializer_list>
#include <tuple>
#include <queue>
#include <deque>
#include <random>

// Undefine Windows macros that conflict with standard library
// DO NOT undefine _MSC_VER, _WIN32_WINNT, WINVER, _WIN32_IE, _HAS_CXX17, _HAS_CXX20
// as they are needed by system headers and the Geode SDK
#undef min
#undef max
#undef near
#undef far
#undef ERROR
#undef GetMessage
#undef CreateWindow
#undef RGB
#undef RGBA
#undef small
#undef large
#undef DELETE
#undef IN
#undef OUT
#undef THIS_FILE
#undef interface
#undef _MASK
#undef MASK
#undef _Mask