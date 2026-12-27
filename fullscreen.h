#pragma once

// PMv2 screen coordinates, including negative origins. A one-pixel reveal
// edge is not fullscreen. Never substitute rcWork for the physical monitor.
inline bool coversDisplay(const RECT& bounds,const RECT& display){
    return bounds.left<=display.left && bounds.top<=display.top &&
           bounds.right>=display.right && bounds.bottom>=display.bottom;
}
inline bool fullscreenOnBar(HWND anchor,bool previous){
    HWND window=GetForegroundWindow();
    if(!window || !anchor)return previous; // Focus or Explorer is in transition.
    if(window==anchor || !IsWindowVisible(window) || IsIconic(window) ||
       window==GetDesktopWindow() || window==GetShellWindow())return false;
    MONITORINFO monitor{sizeof(monitor)};
    if(!GetMonitorInfoW(MonitorFromWindow(anchor,MONITOR_DEFAULTTONEAREST),&monitor))return previous;
    RECT outer{};
    if(!GetWindowRect(window,&outer))return previous;
    if(!coversDisplay(outer,monitor.rcMonitor))return false;

    // GetWindowRect includes invisible resize borders on maximized windows.
    RECT frame{};
    if(SUCCEEDED(DwmGetWindowAttribute(window,DWMWA_EXTENDED_FRAME_BOUNDS,&frame,sizeof(frame))) &&
       !IsRectEmpty(&frame) && !coversDisplay(frame,monitor.rcMonitor))return false;
    DWORD cloaked=0;
    if(SUCCEEDED(DwmGetWindowAttribute(window,DWMWA_CLOAKED,&cloaked,sizeof(cloaked))) && cloaked)return false;
    wchar_t name[32]{};
    GetClassNameW(window,name,_countof(name));
    if(!wcscmp(name,L"WorkerW") || !wcscmp(name,L"Progman") ||
       !wcscmp(name,L"Shell_TrayWnd") || !wcscmp(name,L"Shell_SecondaryTrayWnd"))return false;

    // With auto-hide a maximized app can occupy the entire work area. Its
    // caption is outside the client; a borderless game has no such inset.
    if(IsZoomed(window) && (GetWindowLongPtrW(window,GWL_STYLE)&(WS_CAPTION|WS_THICKFRAME))){
        RECT client{};
        POINT origin{};
        if(!GetClientRect(window,&client) || !ClientToScreen(window,&origin))return false;
        OffsetRect(&client,origin.x,origin.y);
        return coversDisplay(client,monitor.rcMonitor);
    }
    return true;
}
