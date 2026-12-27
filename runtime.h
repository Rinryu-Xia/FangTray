#pragma once
#include "tray.h"
#include "render.h"
#include <dbt.h>
#include <cstdio>
#include <io.h>
constexpr wchar_t prefs[]=L"Software\\ViperBatterySE";
constexpr wchar_t runKey[]=L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr wchar_t runName[]=L"ViperMouseBatterySE";
constexpr UINT completed=WM_APP+9;
constexpr UINT pollTimer=1,layoutTimer=2,deviceTimer=3,settleTimer=5;
constexpr UINT foregroundChanged=WM_APP+10;
constexpr UINT animationTimer=6,releaseTimer=7;
UINT animationMs=0;
ULONGLONG orbitTime=0;
UINT explorerRestart;
Panel ui;
Tray tray;
HWND host;
HWINEVENTHOOK focusHook=nullptr;
bool focusQueued=false;
HFONT inputFont;
HBRUSH editBrush;
bool syncing=false,busy=false,rescan=false,quitting=false;
ULONGLONG dismissed=0,lastDetails=0;
// This cache only influences opening the panel. Explicit scans, device
// notifications and writes never consult it.
struct OpenRead {
    ULONGLONG details=0,scan=0;
    enum Plan { Reuse, Read, Rescan };
    static bool complete(const Reading& d){
        return d.profile && !d.readOnly() && d.hz && (d.x || !limitOf(d.model)) &&
            (d.powered() || d.level>=0);
    }
    void record(const Request& request,const Reading& d,bool changed,ULONGLONG now){
        if(changed || !complete(d) || request.target || request.rate){details=scan=0;}
        if(request.target || request.rate || !complete(d))return;
        if(request.details)details=now;
        if(request.scan)scan=now;
    }
    Plan plan(const Reading& d,ULONGLONG now)const{
        if(!complete(d) || !scan || now-scan>=15000)return Rescan;
        return details && now-details<2000?Reuse:Read;
    }
} openRead;
int pressed=None;
HANDLE wake,worker;
struct OwnedHandle {
    HANDLE value;
    explicit OwnedHandle(HANDLE h):value(h){}
    OwnedHandle(const OwnedHandle&)=delete;
    OwnedHandle& operator=(const OwnedHandle&)=delete;
    ~OwnedHandle(){if(value && value!=INVALID_HANDLE_VALUE)CloseHandle(value);}
};
struct Channel {
    SRWLOCK guard=SRWLOCK_INIT;
    Request request;
    Reading response;
    bool stop=false,ready=false;
    struct Lock {
        SRWLOCK* mutex;
        explicit Lock(SRWLOCK& x):mutex(&x){AcquireSRWLockExclusive(mutex);}
        ~Lock(){ReleaseSRWLockExclusive(mutex);}
    };
} channel;
Request job;
Reading result;
FILE* diagnostics=nullptr;
bool notified[ModelCount]{};

void readMotionPreferences(){
    BOOL allowed=FALSE;
    ui.motion.system=SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&allowed,0) && allowed;
    SYSTEM_POWER_STATUS power{};
    ui.motion.eco=GetSystemPowerStatus(&power) && power.SystemStatusFlag==1;
}
void syncMotion(bool visible){
    auto now=GetTickCount64();
    ui.motion.sync(now,visible,ui.page==Main,ui.data);
    const UINT interval=ui.motion.sample(now).active()?(ui.motion.eco?50:31):0;
    if(interval==animationMs)return;
    if(animationMs)KillTimer(host,animationTimer);
    animationMs=interval && SetTimer(host,animationTimer,interval,nullptr)?interval:0;
}
void tickMotion(){
    if(!animationMs)return;
    bool visible=IsWindowVisible(host) && !IsIconic(host);
    syncMotion(visible);
    if(!visible || ui.page!=Main)return;
    auto damage=[](int x,int y,int w,int h){
        RECT r{LONG(x*ui.scale)-2,LONG(y*ui.scale)-2,LONG((x+w)*ui.scale)+3,LONG((y+h)*ui.scale)+3};
        InvalidateRect(host,&r,FALSE);
    };
    if(ui.motion.charging){
        orbitTime=GetTickCount64();
        const auto phase=ui.motion.sample(orbitTime).orbit;
        const auto last=renderer.charge.previous;
        auto box=ChargeLayer::damage(last<0?phase:last,phase);
        damage(box.x,box.y,box.w,box.h);
    }
    if(ui.motion.hovered){
        for(int i=0;i<ui.count;i++)if(ui.controls[i].action==ui.hover){
            auto r=ui.controls[i].area;
            damage(r.x,r.y,r.w,r.h);
        }
        if(!ui.motion.sample(GetTickCount64()).hover)ui.motion.hovered=0;
    }
    if(ui.motion.confirmed){
        damage(14,473,26,26);
        if(!ui.motion.sample(GetTickCount64()).confirm)ui.motion.confirmed=0;
    }
}

// Out-of-context notification only. No window titles, input or process data.
void CALLBACK foregroundEvent(HWINEVENTHOOK,DWORD,HWND,LONG,LONG,DWORD,DWORD){
    if(!quitting && !ui.compact && !focusQueued)
        focusQueued=PostMessageW(host,foregroundChanged,0,0)!=FALSE;
}
void monitorLayout(){
    if(ui.compact){
        if(focusHook){UnhookWinEvent(focusHook);focusHook=nullptr;}
        for(UINT id:{layoutTimer,settleTimer,retryLayout})KillTimer(host,id);
    }else{
        if(!focusHook)focusHook=SetWinEventHook(EVENT_SYSTEM_FOREGROUND,EVENT_SYSTEM_FOREGROUND,
            nullptr,foregroundEvent,0,0,WINEVENT_OUTOFCONTEXT);
        SetTimer(host,layoutTimer,800,nullptr);
    }
}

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
        Request snapshot;
        {
            Channel::Lock lock(channel.guard);
            if(channel.stop)break;
            snapshot=channel.request;
        }
        auto answer=reader.poll(snapshot);
        Channel::Lock lock(channel.guard);
        if(channel.stop)break;
        channel.response=answer;
        channel.ready=true;
        PostMessageW(host,completed,0,0);
    }
    return 0;
}
void requestStop(){
    Channel::Lock lock(channel.guard);
    channel.stop=true;
    if(wake)SetEvent(wake);
}
void joinWorker(){
    requestStop();
    if(worker){
        while(WaitForSingleObject(worker,250)==WAIT_TIMEOUT)CancelSynchronousIo(worker);
        CloseHandle(worker);worker=nullptr;
    }
    if(wake){CloseHandle(wake);wake=nullptr;}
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
    Channel::Lock lock(channel.guard);
    channel.request=job;
    channel.ready=false;
    SetEvent(wake);
}
void repaint(){
    renderer.dirty=true;
    if(IsWindowVisible(host))InvalidateRect(host,nullptr,FALSE);
}
void damageControl(int id){
    if(!id || id==Input)return;
    for(int i=0;i<ui.count;i++)if(ui.controls[i].action==id){
        Box b=ui.controls[i].area;
        RECT r{LONG(b.x*ui.scale)-1,LONG(b.y*ui.scale)-1,
            LONG((b.x+b.w)*ui.scale)+2,LONG((b.y+b.h)*ui.scale)+2};
        InvalidateRect(host,&r,FALSE);
    }
}
void showEdit(){
    if(!ui.edit)return;
    bool needed=ui.page==Main && ui.editable();
    if(bool(GetWindowLongPtrW(ui.edit,GWL_STYLE)&WS_VISIBLE)!=needed)
        ShowWindow(ui.edit,needed?SW_SHOWNOACTIVATE:SW_HIDE);
}
void fill(int value){
    ui.candidate=value;
    ui.notify(L"");
    if(ui.edit){
        wchar_t text[18]=L"";
        if(value)StringCchPrintfW(text,18,L"%d",value);
        wchar_t current[18]{};
        GetWindowTextW(ui.edit,current,18);
        if(wcscmp(current,text)){
            syncing=true;
            SetWindowTextW(ui.edit,text);
            syncing=false;
        }
    }
    repaint();
}
void received(){
    busy=false;
    ui.refreshing=false;
    bool changed=!result.matches(ui.data);
    bool rateChanged=result.hz!=ui.data.hz || result.profile!=ui.data.profile;
    bool tip=ui.data.bluetooth!=result.bluetooth || rateChanged || changed || result.level!=ui.data.level || result.charging!=ui.data.charging;
    const bool identityChanged=_wcsicmp(ui.data.path,result.path) || result.model!=ui.data.model ||
        result.profile!=ui.data.profile || result.bluetooth!=ui.data.bluetooth;
    if(identityChanged)ui.undo=0;
    const bool listChanged=ui.data.detected!=result.detected;
    openRead.record(job,result,identityChanged || listChanged,GetTickCount64());
    if(listChanged)ui.offset=0;
    if(changed || identityChanged || rateChanged || listChanged){
        if(GetCapture()==host)ReleaseCapture();
        ui.down=pressed=ui.hover=ui.focus=None;
        ui.motion.hovered=0;
    }
    ui.data=result;
    GetLocalTime(&ui.time);
    if(changed || identityChanged || job.target)fill(result.x==result.y?result.x:0);
    if(rateChanged || identityChanged || job.rate)ui.rate=result.hz;
    if(job.rate){
        ui.writing=false;
        if(result.verified && result.hz==job.rate && result.profile==job.before.profile && !_wcsicmp(result.path,job.before.path))
            ui.notify(tr(L"已确认新的回报率",L"Polling rate verified"));
        else ui.notify(tr(L"未确认更改，请核对当前回报率。",L"Check the current polling rate."),true);
    }
    if(job.target){
        ui.writing=false;
        if(result.verified && result.x==job.target && result.y==job.target && result.profile==job.before.profile && !_wcsicmp(result.path,job.before.path)){
            if(job.before.x==job.before.y)ui.undo=job.before.x;
            ui.notify(tr(L"已应用，鼠标读数已确认",L"DPI verified"));
        }else ui.notify(tr(L"请核对设备和当前 DPI。",L"Check the device and DPI."),true);
    }
    showEdit();
    if(tip || !tray.added || tray.nativePending)tray.update(ui,tip);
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
    if((job.target || job.rate) && !ui.error)ui.motion.confirmed=GetTickCount64();
    const bool visible=IsWindowVisible(host);
    syncMotion(visible);
    if(tip || job.target || job.rate || listChanged)repaint();
    else if(visible && (ui.page==Main || ui.page==Devices)){
        renderer.footer=true;
        RECT r{0,LONG(459*ui.scale),LONG(width*ui.scale+1),LONG(height*ui.scale+1)};
        InvalidateRect(host,&r,FALSE);
    }
    SetTimer(host,pollTimer,IsWindowVisible(host) || (ui.data.online() && !ui.data.powered())?5000:12000,nullptr);
    if(rescan){rescan=false;poll(true);}
}
void page(Page dest){
    if(dest==Preferences)startup(false);
    ui.page=dest;
    ui.focus=ui.hover=None;
    ui.count=0;
    ui.down=pressed=None;
    ui.motion.hovered=ui.motion.confirmed=0;
    syncMotion(IsWindowVisible(host));
    SetFocus(host);
    showEdit();
    repaint();
}
void activate(int id){
    if(ui.writing)return;
    if(id>=FirstStyle && id<FirstStyle+StyleCount && ui.page==Appearance){
        const auto next=IconStyle(id-FirstStyle);
        if(ui.style!=next){
            ui.style=next;
            savePref(L"TrayStyle",DWORD(ui.style));
            tray.update(ui);
        }
        repaint();
        return;
    }
    if(id>=AutoMouse && id<AutoMouse+ModelCount){
        ui.preference=Model(id-AutoMouse);
        savePref(L"PreferredModel",ui.preference);
        page(Main);
        poll(true);
        return;
    }
    if(id>=FirstRate && id<FirstRate+6){
        if(!ui.data.readOnly() && ui.data.hz && ui.data.profile && ui.data.profile->offers(rateOptions[id-FirstRate])){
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
    case ResetDpi:fill(ui.data.x==ui.data.y?ui.data.x:0);ui.focus=None;break;
    case ResetRate:ui.rate=ui.data.hz;ui.notify(L"");ui.focus=None;break;
    case Settings:page(Preferences);break;
    case PickStyle:page(Appearance);break;
    case Back:page(ui.page==Appearance?Preferences:Main);break;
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
    case Animations:
        if(ui.motion.system){
            ui.motion.enabled=!ui.motion.enabled;
            savePref(L"Motion",ui.motion.enabled);
            syncMotion(IsWindowVisible(host));
        }
        break;
    case EditDpi:
        page(Main);
        if(ui.editable()){SetFocus(ui.edit);SendMessageW(ui.edit,EM_SETSEL,0,-1);}
        break;
    case Refresh:ui.refreshing=true;page(Main);poll(true);break;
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
        tray.update(ui);
        break;
    case Compact:
        ui.compact=!ui.compact;
        savePref(L"Compact",ui.compact);
        monitorLayout();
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
        else page(ui.page==Appearance?Preferences:Main);
    }else if((key==VK_LEFT || key==VK_RIGHT) && !ui.writing && ui.page==Main){
        const int group=(ui.focus>=FirstRate && ui.focus<FirstRate+6)?FirstRate:
            (ui.focus>=FirstPreset && ui.focus<FirstPreset+5)?FirstPreset:None;
        if(!group)return;
        int n=group==FirstRate?6:5;
        for(int step=1;step<=n;step++){
            const int id=group+(ui.focus-group+(key==VK_RIGHT?step:-step)+n)%n;
            for(int i=0;i<ui.count;i++)if(ui.controls[i].action==id){
                ui.focus=id;activate(id);return;
            }
        }
    }else if(key==VK_TAB && ui.count){
        int step=GetKeyState(VK_SHIFT)<0?-1:1;
        int idx=step==1?-1:0;
        for(int i=0;i<ui.count;i++)if(ui.controls[i].action==(GetFocus()==ui.edit?Input:ui.focus))idx=i;
        SetFocus(host);
        ui.focus=ui.controls[(idx+step+ui.count)%ui.count].action;
        if(ui.focus==Input && ui.editable()){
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
        else if(wp==VK_RETURN){
            if(!(lp&(1L<<30)) && ui.canApply()){
                SetFocus(host);
                activate(Apply);
            }
        }
        else navigate(wp);
        return 0;
    }
    if(m==WM_CHAR && (wp==VK_RETURN || wp==VK_ESCAPE || wp==VK_TAB))return 0;
    if(m==WM_SETFOCUS || m==WM_KILLFOCUS)repaint();
    return DefSubclassProc(w,m,wp,lp);
}
int px(int v){return int(v*ui.scale+.5f);}
void scaleUI(UINT dpi){
    if(dpi<72 || dpi>768)return;
    float scale=dpi/96.f;
    if(ui.scale!=scale){
        ui.scale=scale;
        releaseGraphics();
        ui.count=0;
        ui.down=pressed=None;
    }else if(inputFont)return;
    if(!ui.edit)return;
    HFONT next=CreateFontW(-px(17),0,0,0,FW_SEMIBOLD,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
    if(next){
        SendMessageW(ui.edit,WM_SETFONT,(WPARAM)next,FALSE);
        if(inputFont)DeleteObject(inputFont);
        inputFont=next;
    }
    SetWindowPos(ui.edit,nullptr,px(64),px(305),px(87),px(23),SWP_NOACTIVATE|SWP_NOZORDER);
}
POINT fitPanel(RECT a,int x,int y){
    int pad=px(10);
    return {max(int(a.left),min(x,int(a.right)-px(width)-pad)),
            max(int(a.top),min(y,int(a.bottom)-px(height)-pad))};
}
void openPanel(Page desired){
    if(IsWindowVisible(host) && ui.page==desired){ShowWindow(host,SW_HIDE);return;}
    POINT cursor;
    GetCursorPos(&cursor);
    MONITORINFO mon{sizeof(mon)};
    auto monitor=MonitorFromPoint(cursor,MONITOR_DEFAULTTONEAREST);
    GetMonitorInfoW(monitor,&mon);
    RECT a=mon.rcWork;
    UINT dpi=GetDpiForSystem();
#ifndef PREVIEW
    HWND bar=FindWindowW(L"Shell_TrayWnd",nullptr);
    if(bar && MonitorFromWindow(bar,MONITOR_DEFAULTTONULL)==monitor)dpi=GetDpiForWindow(bar);
    else if(MonitorFromWindow(host,MONITOR_DEFAULTTONULL)==monitor)dpi=GetDpiForWindow(host);
#endif
    scaleUI(dpi);
    int w=px(width),h=px(height),pad=px(10);
    int x=max(int(a.left)+pad,min(int(cursor.x)-w/2,int(a.right)-w-pad));
    int y=cursor.y-h-pad;
    if(y<a.top)y=cursor.y+pad;
    y=max(int(a.top),min(y,int(a.bottom)-h-pad));
    if(!ui.edit){
        ui.edit=CreateWindowExW(0,L"EDIT",L"",WS_CHILD|ES_CENTER|ES_NUMBER|ES_AUTOHSCROLL|WS_TABSTOP,
            px(64),px(305),px(87),px(23),host,(HMENU)101,GetModuleHandleW(nullptr),nullptr);
        if(!editBrush)editBrush=CreateSolidBrush(RGB(28,35,43));
        scaleUI(dpi);
        SendMessageW(ui.edit,EM_SETLIMITTEXT,9,0);
        SetWindowSubclass(ui.edit,editProc,1,0);
    }
    ui.rate=ui.data.hz;
    if(!ui.writing)fill(ui.data.x==ui.data.y?ui.data.x:0);
    page(desired);
#ifdef PREVIEW
    SetWindowPos(host,HWND_BOTTOM,-10000,-10000,w,h,SWP_SHOWWINDOW|SWP_NOACTIVATE);
#else
    const auto origin=fitPanel(a,x,y);
    SetWindowPos(host,HWND_TOPMOST,origin.x,origin.y,w,h,SWP_SHOWWINDOW);
    SetForegroundWindow(host);
    SetFocus(host);
#endif
    repaint();
    syncMotion(true);
    const auto plan=openRead.plan(ui.data,GetTickCount64());
    if(!busy){
        if(plan!=OpenRead::Reuse)poll(plan==OpenRead::Rescan);
    }else if(!job.details && plan!=OpenRead::Reuse)rescan=true;
}
LRESULT CALLBACK dispatch(HWND window,UINT msg,WPARAM wp,LPARAM lp){
    if(explorerRestart && msg==explorerRestart){
        tray.added=false;tray.update(ui,true);poll(true);return 0;
    }
    switch(msg){
    case WM_DPICHANGED:{
        if(!lp || !host)break;
        RECT proposed=*(const RECT*)lp;
        MONITORINFO info{sizeof(info)};
        if(!GetMonitorInfoW(MonitorFromRect(&proposed,MONITOR_DEFAULTTONEAREST),&info))break;
        scaleUI(HIWORD(wp));
        auto pos=fitPanel(info.rcWork,proposed.left,proposed.top);
        SetWindowPos(window,nullptr,pos.x,pos.y,px(width),px(height),SWP_NOZORDER|SWP_NOACTIVATE);
        repaint();
        return 0;
    }
    case WM_SHOWWINDOW:
        if(wp)KillTimer(window,releaseTimer);
        else{
            syncMotion(false);
            SetTimer(window,releaseTimer,950,nullptr);
        }
        break;
    case WM_SETTINGCHANGE:
        readMotionPreferences();
        syncMotion(IsWindowVisible(window));
        repaint();
        return 0;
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
    case foregroundChanged:
        focusQueued=false;
        if(!ui.compact && tray.added){
            tray.update(ui);
            SetTimer(window,settleTimer,80,nullptr);
        }
        return 0;
    case WM_TIMER:
        if(wp==animationTimer){tickMotion();return 0;}
        if(wp==releaseTimer){
            KillTimer(window,releaseTimer);
            if(!IsWindowVisible(window))releaseGraphics();
            return 0;
        }
        if(wp==retryLayout || wp==settleTimer){
            KillTimer(window,wp);
            if(!ui.compact)tray.update(ui);
            return 0;
        }
        if(wp==layoutTimer && !ui.compact)tray.update(ui);
        if(wp==pollTimer)poll();
        if(wp==deviceTimer){KillTimer(window,deviceTimer);poll(true);}
        return 0;
    case WM_DISPLAYCHANGE:
    case WM_THEMECHANGED:
    case WM_DWMCOMPOSITIONCHANGED:
        releaseGraphics();
        repaint();
        if(tray.icon.hWnd)tray.update(ui,true);
        return 0;
    case WM_DEVICECHANGE:
        if(wp==DBT_DEVNODES_CHANGED || wp==DBT_DEVICEREMOVECOMPLETE || wp==DBT_DEVICEARRIVAL){
            openRead={};
            SetTimer(window,deviceTimer,400,nullptr);
        }
        return TRUE;
    case WM_POWERBROADCAST:
        readMotionPreferences();
        syncMotion(IsWindowVisible(window));
        if(wp==PBT_APMRESUMEAUTOMATIC){
            openRead={};
            SetTimer(window,deviceTimer,700,nullptr);
        }
        return TRUE;
    case completed:{
        {
            Channel::Lock lock(channel.guard);
            if(!busy || !channel.ready || channel.stop)return 0;
            result=channel.response;
            channel.ready=false;
        }
        received();return 0;
    }
    case WM_COMMAND:
        if(HIWORD(wp)==EN_CHANGE && !syncing && (HWND)lp==ui.edit){
            wchar_t value[16]{};
            GetWindowTextW(ui.edit,value,16);
            // ES_NUMBER does not validate pasted text. Match the edit's
            // nine-digit limit, even for programmatic WM_SETTEXT.
            int n=0;
            for(int i=0;value[i];++i){
                if(i>=9 || value[i]<L'0' || value[i]>L'9'){n=0;break;}
                n=10*n+int(value[i]-L'0');
            }
            ui.candidate=n;
            ui.notify(L"");
            if(ui.editable() && !ui.valid() && *value){
                wchar_t hint[96];
                StringCchPrintfW(hint,96,tr(L"请输入 100 到 %d 之间的整数",L"Enter a number from 100 to %d"),limitOf(ui.data.model));
                ui.notify(hint,true);
            }
            repaint();
        }
        return 0;
    case WM_CTLCOLOREDIT:
        SetBkColor((HDC)wp,RGB(28,35,43));SetTextColor((HDC)wp,RGB(243,246,250));
        return (LRESULT)editBrush;
    case WM_KEYDOWN:
        if((wp==VK_RETURN || wp==VK_SPACE) && (lp&(1L<<30)))return 0;
        navigate(wp);return 0;
    case WM_MOUSEMOVE:{
        int id=ui.hit(int(GET_X_LPARAM(lp)/ui.scale),int(GET_Y_LPARAM(lp)/ui.scale));
        if(ui.hover!=id){
            damageControl(ui.hover);
            damageControl(id);
            if(ui.focus){ui.focus=None;repaint();}
            ui.hover=id;
            ui.motion.hovered=id?GetTickCount64():0;
            syncMotion(true);
            TRACKMOUSEEVENT track{sizeof(track),TME_LEAVE,window,0};
            TrackMouseEvent(&track);
        }
        SetCursor(LoadCursorW(nullptr,id?IDC_HAND:IDC_ARROW));
        return 0;
    }
    case WM_MOUSELEAVE:
        damageControl(ui.hover);
        ui.hover=None;ui.motion.hovered=0;syncMotion(IsWindowVisible(window));return 0;
    case WM_LBUTTONDOWN:
        pressed=ui.hit(int(GET_X_LPARAM(lp)/ui.scale),int(GET_Y_LPARAM(lp)/ui.scale));
        if(pressed && pressed!=Input){SetCapture(window);ui.down=pressed;damageControl(pressed);}
        else pressed=None;
        return 0;
    case WM_CAPTURECHANGED:damageControl(pressed);ui.down=pressed=None;return 0;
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
        if(renderer.prepare(ui,px(width),px(height))){
            auto frame=ui.motion.sample(GetTickCount64());
            if(frame.charging){
                // Match the timer's damage bounds even if painting is delayed.
                if(orbitTime<ui.motion.start)orbitTime=ui.motion.start;
                auto frozen=ui.motion.sample(orbitTime);
                frame.orbit=frozen.orbit;frame.pulse=frozen.pulse;
            }
            renderer.present(dc,paint.rcPaint,ui,frame);
        }
        EndPaint(window,&paint);
        return 0;
    }
    case WM_CLOSE:
        if(!quitting && !ui.writing){quitting=true;requestStop();DestroyWindow(window);}
        return 0;
    case WM_DESTROY:requestStop();syncMotion(false);PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(window,msg,wp,lp);
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR args,int){
    OwnedHandle singleton(CreateMutexW(nullptr,FALSE,L"Local\\ViperBattery_1532_SE_01"));
    if(!singleton.value || GetLastError()==ERROR_ALREADY_EXISTS)return 0;
    auto setDpi=reinterpret_cast<decltype(&SetProcessDpiAwarenessContext)>(
        GetProcAddress(GetModuleHandleW(L"user32.dll"),"SetProcessDpiAwarenessContext"));
    if(!setDpi || !setDpi(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2))SetProcessDPIAware();
    GdiplusStartupInput input;
    ULONG_PTR token;
    if(GdiplusStartup(&token,&input,nullptr)!=Ok)return 1;
    struct GraphicsSession {
        ULONG_PTR token;
        ~GraphicsSession(){releaseGraphics();GdiplusShutdown(token);}
    } session{token};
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
    ui.motion.enabled=readPref(L"Motion",1)!=0;
    readMotionPreferences();
    ui.alert=readPref(L"LowBattery",0);
    ui.white=readPref(L"White",1)!=0;
    ui.compact=readPref(L"Compact",0)!=0;
    DWORD style=readPref(L"TrayStyle",SystemInk);
    if(style<StyleCount)ui.style=IconStyle(style);
    DWORD preferred=readPref(L"PreferredModel",0);
    if(preferred<ModelCount)ui.preference=Model(preferred);
    wake=CreateEventW(nullptr,FALSE,FALSE,nullptr);
    if(wake)worker=CreateThread(nullptr,0,inspectMouse,nullptr,0,nullptr);
    if(!worker){DestroyWindow(host);joinWorker();return 4;}
    if(!wcscmp(args,L"--check")){
        startup(false);
        HANDLE file=CreateFileW(L"native-check.txt",GENERIC_WRITE,FILE_SHARE_READ,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(file!=INVALID_HANDLE_VALUE){
            int fd=_open_osfhandle(intptr_t(file),0);
            if(fd<0)CloseHandle(file);
            else if(!(diagnostics=_fdopen(fd,"w")))_close(fd);
        }
    }
    explorerRestart=RegisterWindowMessageW(L"TaskbarCreated");
    tray.init(host);
    monitorLayout();
    SetTimer(host,pollTimer,5000,nullptr);
    poll(true);
    MSG msg{};
    while(GetMessageW(&msg,nullptr,0,0)>0){
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    if(focusHook)UnhookWinEvent(focusHook);
    joinWorker();
    tray.close();
    if(diagnostics)fclose(diagnostics);
    if(editBrush)DeleteObject(editBrush);
    if(inputFont)DeleteObject(inputFont);
    return 0;
}
