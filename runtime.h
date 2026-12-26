#pragma once
#include "tray.h"
#include <dbt.h>
#include <cstdio>
#include <io.h>
constexpr wchar_t prefs[]=L"Software\\ViperBatterySE";
constexpr wchar_t runKey[]=L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr wchar_t runName[]=L"ViperMouseBatterySE";
constexpr UINT completed=WM_APP+9;
constexpr UINT pollTimer=1,layoutTimer=2,deviceTimer=3;
UINT explorerRestart;
Panel ui;
Tray tray;
HWND host;
HFONT inputFont;
HBRUSH editBrush;
bool syncing=false,busy=false,rescan=false,quitting=false;
ULONGLONG dismissed=0,lastDetails=0;
int pressed=None;
HANDLE wake,worker;
Request job;
Reading result;
FILE* diagnostics=nullptr;
bool notified[ModelCount]{};

DWORD readPref(const wchar_t* name,DWORD def){
    DWORD v=0,size=sizeof(v);
    return RegGetValueW(HKEY_CURRENT_USER,prefs,name,RRF_RT_REG_DWORD,nullptr,&v,&size)==ERROR_SUCCESS?v:def;
}
void savePref(const wchar_t* name,DWORD value){
    if(RegSetKeyValueW(HKEY_CURRENT_USER,prefs,name,REG_DWORD,&value,sizeof(value)))
        MessageBoxW(host,tr(L"无法保存偏好设置。",L"Could not save preferences."),L"FangTray",MB_OK);
}
void startup(bool toggle){
    wchar_t path[MAX_PATH],cmd[MAX_PATH+4],current[MAX_PATH+4]{};
    DWORD length=GetModuleFileNameW(nullptr,path,MAX_PATH);
    if(!length || length>=MAX_PATH){ui.login=false;return;}
    StringCchPrintfW(cmd,MAX_PATH+4,L"\"%ls\"",path);
    DWORD n=sizeof(current);
    bool on=!RegGetValueW(HKEY_CURRENT_USER,runKey,runName,RRF_RT_REG_SZ,nullptr,current,&n) && !_wcsicmp(current,cmd);
    ui.login=on;
    if(!toggle)return;
    LSTATUS error=on?RegDeleteKeyValueW(HKEY_CURRENT_USER,runKey,runName):
        RegSetKeyValueW(HKEY_CURRENT_USER,runKey,runName,REG_SZ,cmd,DWORD((wcslen(cmd)+1)*sizeof(wchar_t)));
    if(error)MessageBoxW(host,tr(L"无法更改登录启动设置。",L"Could not change launch at sign-in."),L"FangTray",MB_OK);
    startup(false);
}
DWORD WINAPI inspectMouse(void*){
    MouseReader reader;
    while(WaitForSingleObject(wake,INFINITE)==WAIT_OBJECT_0){
        if(job.target<0)break;
        result=reader.poll(job);
        PostMessageW(host,completed,0,0);
    }
    return 0;
}
void poll(bool scan=false,int dpi=0,int rate=0){
    if(quitting)return;
    if(busy){
        rescan|=scan;
        if(dpi || rate)ui.notify(tr(L"正在刷新，请再点一次应用。",L"Refreshing. Please apply again."));
        return;
    }
    busy=true;
    job.before=ui.data;
    job.priority=(dpi || rate)?ui.data.model:ui.preference;
    job.target=dpi;
    job.rate=rate;
    job.scan=scan;
    const auto now=GetTickCount64();
    job.details=scan || dpi || rate || IsWindowVisible(host) || now-lastDetails>=15000;
    if(job.details)lastDetails=now;
    if(dpi || rate){
        ui.writing=true;
        ui.writingRate=rate!=0;
        ui.notify(tr(L"正在核对设置…",L"Checking settings…"));
    }
    SetEvent(wake);
}
void repaint(){
    if(IsWindowVisible(host))InvalidateRect(host,nullptr,FALSE);
}
void showEdit(){
    if(!ui.edit)return;
    ShowWindow(ui.edit,ui.page==Main && ui.editable()?SW_SHOWNOACTIVATE:SW_HIDE);
}
void fill(int value){
    ui.candidate=value;
    ui.notify(L"");
    if(ui.edit){
        wchar_t text[18]=L"";
        if(value)StringCchPrintfW(text,18,L"%d",value);
        syncing=true;
        SetWindowTextW(ui.edit,text);
        syncing=false;
    }
    repaint();
}
void received(){
    busy=false;
    bool changed=!result.matches(ui.data);
    bool rateChanged=result.hz!=ui.data.hz || result.profile!=ui.data.profile;
    bool tip=ui.data.bluetooth!=result.bluetooth || rateChanged || changed || result.level!=ui.data.level || result.charging!=ui.data.charging;
    if(_wcsicmp(ui.data.path,result.path) || result.model!=ui.data.model)ui.undo=0;
    if(ui.data.detected!=result.detected)ui.offset=0;
    ui.data=result;
    GetLocalTime(&ui.time);
    if(changed || job.target)fill(result.x==result.y?result.x:0);
    if(rateChanged || job.rate)ui.rate=result.hz;
    if(job.rate){
        ui.writing=false;
        if(result.hz==job.rate && result.profile==job.before.profile && !_wcsicmp(result.path,job.before.path))
            ui.notify(tr(L"已确认新的回报率",L"Polling rate verified"));
        else ui.notify(tr(L"未确认更改，请核对当前回报率。",L"Check the current polling rate."),true);
    }
    if(job.target){
        ui.writing=false;
        if(result.x==job.target && result.y==job.target && result.profile==job.before.profile && !_wcsicmp(result.path,job.before.path)){
            if(job.before.x==job.before.y)ui.undo=job.before.x;
            ui.notify(tr(L"已应用，鼠标读数已确认",L"DPI verified"));
        }else ui.notify(tr(L"请核对设备和当前 DPI。",L"Check the device and DPI."),true);
    }
    showEdit();
    tray.update(ui,tip);
    if(result.level>=20 || result.charging)notified[result.model]=false;
    if(ui.alert && result.level>=0 && result.level<=15 && !result.charging && !notified[result.model]){
        tray.lowBattery(result);
        notified[result.model]=true;
    }
    if(diagnostics){
        wchar_t note[300];
        StringCchPrintfW(note,300,L"%ls pid=%ls bluetooth=%d level=%d wired=%d charging=%d dpi=%d hz=%d tray=%d wide=%d white=%d login=%d\n",
            nameOf(result.model),result.profile?result.profile->id:L"-",result.bluetooth,result.level,result.wired,result.charging,result.x,result.hz,tray.added,tray.wide,ui.white,ui.login);
        char utf[1024];
        WideCharToMultiByte(CP_UTF8,0,note,-1,utf,sizeof(utf),nullptr,nullptr);
        fputs(utf,diagnostics);fflush(diagnostics);
        static int samples=0;
        if(++samples==8){fclose(diagnostics);diagnostics=nullptr;}
    }
    repaint();
    SetTimer(host,pollTimer,IsWindowVisible(host) || (ui.data.online() && !ui.data.powered())?5000:12000,nullptr);
    if(rescan){rescan=false;poll(true);}
}
void page(Page dest){
    ui.page=dest;
    ui.focus=ui.hover=None;
    ui.count=0;
    SetFocus(host);
    showEdit();
    repaint();
}
void activate(int id){
    if(ui.writing)return;
    if(id>=AutoMouse && id<AutoMouse+ModelCount){
        ui.preference=Model(id-AutoMouse);
        savePref(L"PreferredModel",ui.preference);
        page(Main);
        poll(true);
        return;
    }
    if(id>=FirstRate && id<FirstRate+6){
        if(ui.data.hz && ui.data.profile && ui.data.profile->offers(rateOptions[id-FirstRate])){
            ui.rate=rateOptions[id-FirstRate];
            ui.notify(L"");
            repaint();
        }
        return;
    }
    if(id>=FirstPreset && id<FirstPreset+5){
        if(ui.editable())fill(presets[id-FirstPreset]);
        return;
    }
    switch(id){
    case Settings:page(Preferences);break;
    case Back:page(Main);break;
    case Choose:ui.offset=0;page(Devices);break;
    case Previous:ui.offset=max(0,ui.offset-5);break;
    case Next:ui.offset+=5;break;
    case PickRate:
        page(Main);
        for(int i=0;i<6;i++)if(rateOptions[i]==ui.data.hz)ui.focus=FirstRate+i;
        break;
    case ApplyRate:
        if(ui.canRate())poll(true,0,ui.rate);
        showEdit();
        break;
    case Language:
        english=!english;
        savePref(L"English",english);
        ui.notify(L"");
        tray.update(ui,true);
        break;
    case LowBattery:
        ui.alert=!ui.alert;
        savePref(L"LowBattery",ui.alert);
        break;
    case EditDpi:
        page(Main);
        if(ui.editable()){SetFocus(ui.edit);SendMessageW(ui.edit,EM_SETSEL,0,-1);}
        break;
    case Refresh:page(Main);poll(true);break;
    case Minimum:case Maximum:
        if(ui.editable())fill(max(100,min(limitOf(ui.data.model),ui.candidate+(id==Minimum?-50:50))));
        break;
    case Apply:
        if(ui.canApply())poll(true,ui.candidate);
        showEdit();
        break;
    case Undo:if(ui.undo && ui.editable())fill(ui.undo);break;
    case White:
        ui.white=!ui.white;
        savePref(L"White",ui.white);
        tray.update(ui,true);
        break;
    case Compact:
        ui.compact=!ui.compact;
        savePref(L"Compact",ui.compact);
        if(ui.compact)KillTimer(host,layoutTimer);
        else SetTimer(host,layoutTimer,800,nullptr);
        tray.update(ui,true);
        break;
    case Login:startup(true);break;
    case ExitApp:PostMessageW(host,WM_CLOSE,0,0);break;
    }
    repaint();
}
void navigate(WPARAM key){
    if(key==VK_ESCAPE){
        if(ui.page==Main)ShowWindow(host,SW_HIDE);
        else page(Main);
    }else if(key==VK_TAB && ui.count){
        int step=GetKeyState(VK_SHIFT)<0?-1:1;
        int idx=step==1?-1:0;
        for(int i=0;i<ui.count;i++)if(ui.controls[i].action==ui.focus)idx=i;
        SetFocus(host);
        ui.focus=ui.controls[(idx+step+ui.count)%ui.count].action;
        if(ui.focus==Minimum && ui.editable()){
            SetFocus(ui.edit);
            SendMessageW(ui.edit,EM_SETSEL,0,-1);
        }
        repaint();
    }else if(key==VK_RETURN || key==VK_SPACE){
        if(ui.focus)activate(ui.focus);
        else if(key==VK_RETURN && ui.page==Main && GetFocus()==ui.edit)activate(Apply);
    }
}
LRESULT CALLBACK editProc(HWND w,UINT m,WPARAM wp,LPARAM lp,UINT_PTR,DWORD_PTR){
    if(m==WM_KEYDOWN && (wp==VK_RETURN || wp==VK_ESCAPE || wp==VK_TAB || wp==VK_UP || wp==VK_DOWN)){
        if(wp==VK_UP || wp==VK_DOWN)activate(wp==VK_UP?Maximum:Minimum);
        else if(wp==VK_RETURN){SetFocus(host);activate(Apply);}
        else navigate(wp);
        return 0;
    }
    if(m==WM_CHAR && (wp==VK_RETURN || wp==VK_ESCAPE || wp==VK_TAB))return 0;
    if(m==WM_SETFOCUS || m==WM_KILLFOCUS)repaint();
    return DefSubclassProc(w,m,wp,lp);
}
int px(int v){return int(v*ui.scale+.5f);}
void openPanel(Page desired){
    if(IsWindowVisible(host) && ui.page==desired){ShowWindow(host,SW_HIDE);return;}
    POINT cursor;
    GetCursorPos(&cursor);
    MONITORINFO mon{sizeof(mon)};
    GetMonitorInfoW(MonitorFromPoint(cursor,MONITOR_DEFAULTTONEAREST),&mon);
    RECT a=mon.rcWork;
    ui.scale=GetDpiForSystem()/96.f;
    int w=px(width),h=px(height),pad=px(10);
    int x=max(int(a.left)+pad,min(int(cursor.x)-w/2,int(a.right)-w-pad));
    int y=cursor.y-h-pad;
    if(y<a.top)y=cursor.y+pad;
    y=max(int(a.top),min(y,int(a.bottom)-h-pad));
    if(!ui.edit){
        ui.edit=CreateWindowExW(0,L"EDIT",L"",WS_CHILD|ES_CENTER|ES_NUMBER|ES_AUTOHSCROLL|WS_TABSTOP,
            px(64),px(305),px(87),px(23),host,(HMENU)101,GetModuleHandleW(nullptr),nullptr);
        inputFont=CreateFontW(-px(17),0,0,0,FW_SEMIBOLD,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
        editBrush=CreateSolidBrush(RGB(32,37,44));
        SendMessageW(ui.edit,WM_SETFONT,(WPARAM)inputFont,TRUE);
        SendMessageW(ui.edit,EM_SETLIMITTEXT,9,0);
        SetWindowSubclass(ui.edit,editProc,1,0);
    }
    startup(false);
    ui.rate=ui.data.hz;
    if(!ui.writing)fill(ui.data.x==ui.data.y?ui.data.x:0);
    page(desired);
#ifdef PREVIEW
    SetWindowPos(host,HWND_BOTTOM,-10000,-10000,w,h,SWP_SHOWWINDOW|SWP_NOACTIVATE);
#else
    SetWindowPos(host,HWND_TOPMOST,x,y,w,h,SWP_SHOWWINDOW);
    SetForegroundWindow(host);
    SetFocus(host);
#endif
    repaint();
    poll(true);
}
LRESULT CALLBACK dispatch(HWND window,UINT msg,WPARAM wp,LPARAM lp){
    if(explorerRestart && msg==explorerRestart){
        tray.added=false;tray.update(ui,true);poll(true);return 0;
    }
    switch(msg){
    case callback:
        if(lp==WM_RBUTTONUP || lp==WM_CONTEXTMENU)openPanel(Preferences);
        if(lp==WM_LBUTTONUP && GetTickCount64()-dismissed>180)openPanel(Main);
        return 0;
    case WM_ACTIVATE:
        if(LOWORD(wp)==WA_INACTIVE && IsWindowVisible(window)){
            dismissed=GetTickCount64();
            ShowWindow(window,SW_HIDE);
        }
        return 0;
    case WM_TIMER:
        if(wp==layoutTimer){if(!ui.compact && tray.added)tray.update(ui);}
        if(wp==pollTimer)poll();
        if(wp==deviceTimer){KillTimer(window,deviceTimer);poll(true);}
        return 0;
    case WM_DEVICECHANGE:
        if(wp==DBT_DEVNODES_CHANGED || wp==DBT_DEVICEREMOVECOMPLETE || wp==DBT_DEVICEARRIVAL)
            SetTimer(window,deviceTimer,400,nullptr);
        return TRUE;
    case WM_POWERBROADCAST:
        if(wp==PBT_APMRESUMEAUTOMATIC)SetTimer(window,deviceTimer,700,nullptr);
        return TRUE;
    case completed:received();return 0;
    case WM_COMMAND:
        if(HIWORD(wp)==EN_CHANGE && !syncing && (HWND)lp==ui.edit){
            wchar_t value[16]{};
            GetWindowTextW(ui.edit,value,16);
            wchar_t* end=nullptr;
            int n=wcstol(value,&end,10);
            ui.candidate=(*end || n<0)?0:n;
            ui.notify(L"");
            repaint();
        }
        return 0;
    case WM_CTLCOLOREDIT:
        SetBkColor((HDC)wp,RGB(32,37,44));SetTextColor((HDC)wp,RGB(243,246,250));
        return (LRESULT)editBrush;
    case WM_KEYDOWN:navigate(wp);return 0;
    case WM_MOUSEMOVE:{
        int id=ui.hit(int(GET_X_LPARAM(lp)/ui.scale),int(GET_Y_LPARAM(lp)/ui.scale));
        if(ui.hover!=id){
            ui.hover=id;ui.focus=None;
            TRACKMOUSEEVENT track{sizeof(track),TME_LEAVE,window,0};
            TrackMouseEvent(&track);repaint();
        }
        SetCursor(LoadCursorW(nullptr,id?IDC_HAND:IDC_ARROW));
        return 0;
    }
    case WM_MOUSELEAVE:ui.hover=None;repaint();return 0;
    case WM_LBUTTONDOWN:
        pressed=ui.hit(int(GET_X_LPARAM(lp)/ui.scale),int(GET_Y_LPARAM(lp)/ui.scale));
        if(pressed)SetCapture(window);
        return 0;
    case WM_CAPTURECHANGED:pressed=None;return 0;
    case WM_LBUTTONUP:{
        int id=ui.hit(int(GET_X_LPARAM(lp)/ui.scale),int(GET_Y_LPARAM(lp)/ui.scale));
        bool click=id && id==pressed && GetCapture()==window;
        if(GetCapture()==window)ReleaseCapture();
        if(click){SetFocus(window);ui.focus=None;activate(id);}
        return 0;
    }
    case WM_ERASEBKGND:return 1;
    case WM_PAINT:{
        PAINTSTRUCT paint{};
        HDC dc=BeginPaint(window,&paint);
        Surface dib(px(width),px(height));
        if(dib.pixels){
            {Graphics graphics(dib.memory);ui.draw(graphics);}
            BitBlt(dc,0,0,px(width),px(height),dib.memory,0,0,SRCCOPY);
        }
        EndPaint(window,&paint);
        return 0;
    }
    case WM_CLOSE:
        if(!quitting && !ui.writing){quitting=true;DestroyWindow(window);}
        return 0;
    case WM_DESTROY:PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(window,msg,wp,lp);
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR args,int){
    HANDLE singleton=CreateMutexW(nullptr,TRUE,L"Local\\ViperBattery_1532_SE_01");
    if(!singleton || GetLastError()==ERROR_ALREADY_EXISTS)return 0;
    SetProcessDPIAware();
    GdiplusStartupInput input;
    ULONG_PTR token;
    if(GdiplusStartup(&token,&input,nullptr)!=Ok)return 1;
    WNDCLASSW cls{};
    cls.hInstance=instance;
    cls.lpszClassName=L"ViperBatteryPanel";
    cls.lpfnWndProc=dispatch;
    cls.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    if(!RegisterClassW(&cls))return 2;
    host=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_TOPMOST,cls.lpszClassName,L"FangTray",
        WS_POPUP|WS_CLIPCHILDREN,0,0,width,height,nullptr,nullptr,instance,nullptr);
    if(!host)return 3;
    int rounded=2, dark=1;
    DwmSetWindowAttribute(host,33,&rounded,sizeof(rounded));
    DwmSetWindowAttribute(host,20,&dark,sizeof(dark));
    MARGINS margin{1,1,1,1};
    DwmExtendFrameIntoClientArea(host,&margin);
    english=readPref(L"English",0);
    ui.alert=readPref(L"LowBattery",0);
    ui.white=readPref(L"White",1)!=0;
    ui.compact=readPref(L"Compact",0)!=0;
    DWORD preferred=readPref(L"PreferredModel",0);
    if(preferred<ModelCount)ui.preference=Model(preferred);
    startup(false);
    if(!wcscmp(args,L"--check")){
        HANDLE file=CreateFileW(L"native-check.txt",GENERIC_WRITE,FILE_SHARE_READ,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(file!=INVALID_HANDLE_VALUE){
            int fd=_open_osfhandle(intptr_t(file),0);
            if(fd<0)CloseHandle(file);
            else if(!(diagnostics=_fdopen(fd,"w")))_close(fd);
        }
    }
    explorerRestart=RegisterWindowMessageW(L"TaskbarCreated");
    tray.init(host);
    wake=CreateEventW(nullptr,FALSE,FALSE,nullptr);
    worker=CreateThread(nullptr,0,inspectMouse,nullptr,0,nullptr);
    if(!worker || !wake)return 4;
    if(!ui.compact)SetTimer(host,layoutTimer,800,nullptr);
    SetTimer(host,pollTimer,5000,nullptr);
    poll(true);
    MSG msg{};
    while(GetMessageW(&msg,nullptr,0,0)>0){
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    tray.close();
    if(!busy){job.target=-1;SetEvent(wake);WaitForSingleObject(worker,500);}
    if(diagnostics)fclose(diagnostics);
    if(editBrush)DeleteObject(editBrush);
    if(inputFont)DeleteObject(inputFont);
    GdiplusShutdown(token);
    return 0;
}
