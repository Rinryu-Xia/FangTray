#pragma once
#include "fullscreen.h"
constexpr UINT callback=WM_APP+7;
constexpr UINT retryLayout=4;
struct Surface {
    HDC memory=nullptr;
    HBITMAP bitmap=nullptr;
    HGDIOBJ old=nullptr;
    BYTE* pixels=nullptr;
    int w=0,h=0;
    Surface()=default;
    Surface(const Surface&)=delete;
    Surface& operator=(const Surface&)=delete;
    Surface(int cols,int rows){ensure(cols,rows);}
    bool ensure(int cols,int rows){
        if(pixels && w==cols && h==rows)return true;
        release();
        memory=CreateCompatibleDC(nullptr);
        if(!memory || cols<1 || rows<1 || cols>4096 || rows>4096)return false;
        w=cols;h=rows;
        BITMAPINFO info{};
        info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth=w;
        info.bmiHeader.biHeight=-h;
        info.bmiHeader.biPlanes=1;
        info.bmiHeader.biBitCount=32;
        bitmap=CreateDIBSection(memory,&info,DIB_RGB_COLORS,(void**)&pixels,nullptr,0);
        if(bitmap)old=SelectObject(memory,bitmap);
        if(!old || old==HGDI_ERROR){old=nullptr;release();return false;}
        return pixels!=nullptr;
    }
    void release(){
        if(old)SelectObject(memory,old);
        if(bitmap)DeleteObject(bitmap);
        if(memory)DeleteDC(memory);
        memory=nullptr;
        old=nullptr;bitmap=nullptr;pixels=nullptr;w=h=0;
    }
    ~Surface(){release();}
};

struct Tray {
    NOTIFYICONDATAW icon{};
    HWND strip=nullptr;
    ULONGLONG retryUntil=0,lossWindow=0,cooldown=0;
    int losses=0;
    int renderedHeight=0;
    IconStyle priorStyle=StyleCount;
    bool added=false,wide=false,tipPending=false;
    bool fullscreen=false,nativePending=false;
    int priorLevel=-2,priorSize=0;
    bool priorPower=false;
    bool priorWhite=false,priorCharge=false;
    void init(HWND host){
        icon.cbSize=sizeof(icon);
        icon.hWnd=host;
        icon.uID=1;
        icon.uFlags=NIF_ICON|NIF_TIP|NIF_MESSAGE;
        icon.uCallbackMessage=callback;
    }
    bool ensureStrip(){
        if(strip)return true;
        strip=CreateWindowExW(WS_EX_LAYERED|WS_EX_TRANSPARENT|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,
            L"STATIC",nullptr,WS_POPUP,0,0,1,1,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
        return strip!=nullptr;
    }
    enum class Slot { Ready, Covered, Uncertain, Outside };
    Slot locate(RECT& slot,HWND bar){
        NOTIFYICONIDENTIFIER id{sizeof(id),icon.hWnd,1,{}};
        if(Shell_NotifyIconGetRect(&id,&slot)!=S_OK)return Slot::Uncertain;
        int w=slot.right-slot.left,h=slot.bottom-slot.top;
        if(w<26 || h<20 || w>180 || h>300)return Slot::Uncertain;
        RECT bounds;
        if(!bar || !GetWindowRect(bar,&bounds))return Slot::Uncertain;
        if(!IsWindowVisible(bar) || slot.left<bounds.left || slot.top<bounds.top ||
            slot.bottom>bounds.bottom || slot.right>bounds.right)return Slot::Outside;
        POINT test{slot.left+w/2,slot.top+2};
        if(!MonitorFromPoint(test,MONITOR_DEFAULTTONULL))return Slot::Outside;
        HWND hit=GetAncestor(WindowFromPoint(test),GA_ROOT);
        return hit && (hit==bar || hit==strip)?Slot::Ready:Slot::Covered;
    }
    bool aboveBar(HWND bar) const {
        if(!IsWindowVisible(strip) || !(GetWindowLongPtrW(strip,GWL_EXSTYLE)&WS_EX_TOPMOST))return false;
        // Explorer may move ahead of the strip while both remain topmost.
        HWND prev=strip;
        for(int i=0;i<64;i++){
            prev=GetWindow(prev,GW_HWNDPREV);
            if(!prev)return true;
            if(prev==bar || prev==strip)return false;
        }
        return false;
    }
    bool paintStrip(POINT dest,int h,const Panel& panel){
        POINT origin{};
        SIZE size{h*2,h};
        Surface dib(size.cx,h);
        if(!dib.pixels)return false;
        {
            Bitmap b(size.cx,h,size.cx*4,PixelFormat32bppPARGB,dib.pixels);
            Graphics g(&b);
            g.Clear(Color(0u));
            trayArt(g,h,true,panel.white,panel.data,panel.style);
        }
        BLENDFUNCTION blend{AC_SRC_OVER,0,255,AC_SRC_ALPHA};
        return UpdateLayeredWindow(strip,nullptr,&dest,&size,dib.memory,&origin,0,&blend,ULW_ALPHA);
    }
    bool place(RECT slot,const Panel& panel,bool changed,HWND bar){
        const int h=min(int(slot.right-slot.left)/2,int(slot.bottom-slot.top)-4);
        const POINT dest{(slot.left+slot.right-2*h)/2,(slot.top+slot.bottom-h)/2};
        RECT target{dest.x,dest.y,dest.x+2*h,dest.y+h},actual{};
        if(!wide || changed || renderedHeight!=h){
            if(!paintStrip(dest,h,panel))return false;
            renderedHeight=h;
        }
        // Preserve the compositor's current pixels on moves and z-order repairs.
        const bool aligned=GetWindowRect(strip,&actual) && EqualRect(&target,&actual);
        const bool onTop=aboveBar(bar);
        if(aligned && onTop)return true;
        UINT flags=SWP_NOACTIVATE|SWP_NOOWNERZORDER;
        if(aligned)flags|=SWP_NOMOVE|SWP_NOSIZE;
        if(onTop)flags|=SWP_NOZORDER;
        if(!IsWindowVisible(strip))flags|=SWP_SHOWWINDOW;
        return SetWindowPos(strip,HWND_TOPMOST,dest.x,dest.y,2*h,h,flags) &&
            aboveBar(bar) && GetWindowRect(strip,&actual) && EqualRect(&target,&actual);
    }
    bool pending(){
        const auto now=GetTickCount64();
        if(!retryUntil)retryUntil=now+180;
        if(now>=retryUntil)return false;
        if(icon.hWnd)SetTimer(icon.hWnd,retryLayout,UINT(min<ULONGLONG>(45,retryUntil-now)),nullptr);
        return true;
    }
    void update(const Panel& panel,bool force=false){
        const Reading& s=panel.data;
        UINT dpi=GetDpiForWindow(icon.hWnd);
        int px=dpi?GetSystemMetricsForDpi(SM_CXSMICON,dpi):GetSystemMetrics(SM_CXSMICON);
        bool powered=s.powered() && s.online();
        const bool readingChanged=powered!=priorPower || priorLevel!=s.level || priorCharge!=s.charging;
        const bool changed=readingChanged || panel.style!=priorStyle || priorWhite!=panel.white || px!=priorSize;
        RECT slot;
        const auto now=GetTickCount64();
        HWND bar=panel.compact?nullptr:FindWindowW(L"Shell_TrayWnd",nullptr);
        fullscreen=!panel.compact && fullscreenOnBar(bar?bar:strip,fullscreen);
        const bool suppress=panel.compact || fullscreen || !added;
        if(suppress){
            // Hide before any fallible allocation or shell operation. The
            // native placeholder still needs replacing even after a failure.
            if(strip && IsWindowVisible(strip))ShowWindow(strip,SW_HIDE);
            if(panel.compact && strip){DestroyWindow(strip);strip=nullptr;}
            nativePending|=wide;
            wide=false;
            losses=0;cooldown=0;
        }
        Slot state=!suppress && now>=cooldown?locate(slot,bar):Slot::Outside;
        // A menu or capture surface can cover a perfectly valid slot for
        // seconds. Keep the existing pair in place and never raise it over
        // another app. Missing shell geometry still uses the bounded retry.
        if(state==Slot::Covered && wide && IsWindowVisible(strip)){
            RECT actual{};
            const int slotHeight=min(int(slot.right-slot.left)/2,int(slot.bottom-slot.top)-4);
            if(GetWindowRect(strip,&actual) && renderedHeight==slotHeight &&
                abs(slot.left+slot.right-actual.left-actual.right)<=1 &&
                abs(slot.top+slot.bottom-actual.top-actual.bottom)<=1){
                tipPending|=force || readingChanged;
                retryUntil=0;
                return;
            }
        }
        bool useStrip=state==Slot::Ready && ensureStrip() && place(slot,panel,changed,bar);
        // Keep the existing pair intact through a transient Explorer animation.
        // A user-requested compact mode or a real move to overflow is immediate.
        if(wide && !useStrip && state!=Slot::Outside && pending()){
            tipPending|=force;
            return;
        }
        // Avoid oscillation if a custom shell keeps alternately accepting and
        // obscuring the overlay for longer than the normal 180 ms transition.
        if(wide && !useStrip && state!=Slot::Outside){
            if(!losses || now-lossWindow>8000){lossWindow=now;losses=0;}
            if(++losses>=3){cooldown=now+15000;losses=0;}
        }
        force|=tipPending;
        tipPending=false;
        if(retryUntil && icon.hWnd)KillTimer(icon.hWnd,retryLayout);
        retryUntil=0;
        if(!useStrip && !wide && strip && IsWindowVisible(strip))ShowWindow(strip,SW_HIDE);
        const bool replaceIcon=nativePending || !added || useStrip!=wide || (changed && !useStrip) || px!=priorSize;
        if(replaceIcon){
            auto failed=[&](){
                if(useStrip && !wide)ShowWindow(strip,SW_HIDE);
                if(nativePending && added){
                    // A borrowed resource keeps the tray entry accessible
                    // until the next refresh can render a real reading.
                    auto fallback=icon;
                    fallback.uFlags=NIF_ICON;
                    fallback.hIcon=LoadIconW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(1));
                    if(fallback.hIcon)Shell_NotifyIconW(NIM_MODIFY,&fallback);
                }
            };
            Surface dib(px,px);
            if(!dib.pixels){failed();return;}
            Bitmap pic(px,px,px*4,PixelFormat32bppPARGB,dib.pixels);
            {
                Graphics g(&pic);
                g.Clear(Color(0u));
                if(!useStrip)trayArt(g,px,false,panel.white,s,panel.style);
            }
            HICON next=nullptr;
            if(pic.GetHICON(&next)!=Ok || !next){failed();return;}
            nativePending=false;
            wide=useStrip;
            if(icon.hIcon)DestroyIcon(icon.hIcon);
            icon.hIcon=next;
        }
        priorStyle=panel.style;
        priorPower=powered;priorLevel=s.level;priorWhite=panel.white;priorCharge=s.charging;priorSize=px;
        // A style change only affects the wide bitmap. Keep the native
        // placeholder and tooltip untouched unless their contents changed.
        if(!replaceIcon && !force && !readingChanged)return;
        if(s.online()){
            if(s.level<0)StringCchPrintfW(icon.szTip,128,L"%ls\n%ls  ·  %ls",nameOf(s.model),s.mode(),s.status());
            else
            StringCchPrintfW(icon.szTip,128,L"%ls\n%d%%  ·  %ls  ·  %ls",nameOf(s.model),s.level,s.mode(),s.status());
            wchar_t label[50];
            if(s.x){
                if(s.x==s.y)StringCchPrintfW(label,50,L"\n%d DPI",s.x);
                else StringCchPrintfW(label,50,L"\nX %d / Y %d DPI",s.x,s.y);
                StringCchCatW(icon.szTip,128,label);
            }
            if(s.hz){
                StringCchPrintfW(label,50,L"  ·  %d Hz",s.hz);
                StringCchCatW(icon.szTip,128,label);
            }
        }else StringCchPrintfW(icon.szTip,128,L"%ls  ·  %ls",nameOf(s.model),s.status());
        const bool modifying=added;
        auto update=icon;
        if(!replaceIcon)update.uFlags=NIF_TIP;
        added=Shell_NotifyIconW(modifying?NIM_MODIFY:NIM_ADD,&update);
        if(!added)added=Shell_NotifyIconW(modifying?NIM_ADD:NIM_MODIFY,&icon);
        if(!modifying && added && icon.hWnd && !panel.compact)
            SetTimer(icon.hWnd,retryLayout,80,nullptr);
        if(!wide && strip && IsWindowVisible(strip))ShowWindow(strip,SW_HIDE);
        if(!added && wide){ShowWindow(strip,SW_HIDE);wide=false;}
    }
    void lowBattery(const Reading& s){
        NOTIFYICONDATAW balloon=icon;
        balloon.uFlags=NIF_INFO;
        balloon.dwInfoFlags=NIIF_INFO|NIIF_RESPECT_QUIET_TIME;
        StringCchPrintfW(balloon.szInfoTitle,64,L"%ls  ·  %d%%",nameOf(s.model),s.level);
        StringCchCopyW(balloon.szInfo,256,s.profile && s.profile->link==Cell?
            tr(L"鼠标电量较低，请准备更换电池。",L"Battery low. Have a replacement ready."):
            tr(L"鼠标电量较低，请及时充电。",L"Battery low. Connect the charging cable."));
        Shell_NotifyIconW(NIM_MODIFY,&balloon);
    }
    void close(){
        Shell_NotifyIconW(NIM_DELETE,&icon);
        if(icon.hIcon)DestroyIcon(icon.hIcon);
        if(strip)DestroyWindow(strip);
        *this=Tray{};
    }
};
