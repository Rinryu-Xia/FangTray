#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <windowsx.h>
#include <objidl.h>
#include <shellapi.h>
#include <commctrl.h>
#include <dwmapi.h>
#include <algorithm>
using std::max;
using std::min;
#include "mouse.h"
#include "version.h"
#include "animation.h"
#include "paint.h"
#include "panel.h"

#ifndef PREVIEW
#include "runtime.h"
#endif
