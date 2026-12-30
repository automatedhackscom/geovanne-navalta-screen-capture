// Reproduce the app's Windows-headers-before-project-headers include order.
// On Windows use the real SDK headers. On other systems preload standard headers
// before simulating legacy Win32 macros, to exercise the production C++ headers.
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifdef _WIN32
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <shellapi.h>
#include <shlobj.h>
#endif
#include <algorithm>
#include <cassert>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <initializer_list>
#include <iostream>
#include <limits>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#ifndef near
#define near
#endif
#ifndef far
#define far
#endif
#ifndef small
#define small char
#endif
#ifndef interface
#define interface struct
#endif
#ifndef IN
#define IN
#endif
#ifndef OUT
#define OUT
#endif
#ifndef OPTIONAL
#define OPTIONAL
#endif
// Reuse the complete production quality assertions under the macro environment.
// Never undefine SDK macros to make the production header compile.
#include "quality_test.cpp"
