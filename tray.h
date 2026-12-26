#pragma once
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

// Keep black strokes legible over dark/translucent taskbars without sampling
// the desktop. Add white only behind the edge, never a filled background.
inline void blackEdge(BYTE* pixels,int w,int h){
    for(int y=0;y<h;y++)for(int x=0;x<w;x++){
        BYTE* p=pixels+4*(y*w+x);
        int edge=0;
        if(x)edge=max(edge,int(p[-1]));
        if(x+1<w)edge=max(edge,int(p[7]));
        if(y)edge=max(edge,int(p[3-4*w]));
        if(y+1<h)edge=max(edge,int(p[3+4*w]));
        // Black has zero RGB. Use its blue byte as scratch until all alpha reads finish.
        p[0]=BYTE((edge*(255-p[3])*160+32512)/65025);
    }
    for(int i=0;i<w*h;i++){
        BYTE* p=pixels+i*4;
        p[1]=p[2]=p[0];
        p[3]+=p[0];
    }
}

struct Tray {
    NOTIFYICONDATAW icon{};
    HWND strip=nullptr;
    ULONGLONG retryUntil=0,lossWindow=0,cooldown=0;
    int losses=0;
    int renderedHeight=0;
    bool added=false,wide=false,tipPending=false;
    int priorLevel=-2,priorSize=0;
    bool priorPower=false;
    bool priorWhite=false,priorCharge=false;
    void init(HWND host){
        icon.cbSize=sizeof(icon);
        icon.hWnd=host;
        icon.uID=1;
        icon.uFlags=NIF_ICON|NIF_TIP|NIF_MESSAGE;
        icon.uCallbackMessage=callback;
        strip=CreateWindowExW(WS_EX_LAYERED|WS_EX_TRANSPARENT|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,
            L"STATIC",nullptr,WS_POPUP,0,0,1,1,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    }
    enum class Slot { Ready, Uncertain, Outside };
    Slot locate(RECT& slot,HWND& bar){
        NOTIFYICONIDENTIFIER id{sizeof(id),icon.hWnd,1,{}};
        if(Shell_NotifyIconGetRect(&id,&slot)!=S_OK)return Slot::Uncertain;
        int w=slot.right-slot.left,h=slot.bottom-slot.top;
        if(w<26 || h<20 || w>180 || h>300)return Slot::Uncertain;
        bar=FindWindowW(L"Shell_TrayWnd",nullptr);
        RECT bounds;
        if(!bar || !GetWindowRect(bar,&bounds))return Slot::Uncertain;
        if(!IsWindowVisible(bar) || slot.left<bounds.left || slot.top<bounds.top ||
            slot.bottom>bounds.bottom || slot.right>bounds.right)return Slot::Outside;
        POINT test{slot.left+w/2,slot.top+2};
        if(!MonitorFromPoint(test,MONITOR_DEFAULTTONULL))return Slot::Outside;
        HWND hit=GetAncestor(WindowFromPoint(test),GA_ROOT);
        return (hit==bar || hit==strip)?Slot::Ready:Slot::Uncertain;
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
            trayArt(g,h,true,panel.white,panel.data);
        }
        if(!panel.white)blackEdge(dib.pixels,size.cx,h);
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
        bool changed=powered!=priorPower || priorLevel!=s.level || priorWhite!=panel.white || priorCharge!=s.charging || px!=priorSize;
        RECT slot;
        HWND bar=nullptr;
        const auto now=GetTickCount64();
        if(panel.compact || !added){losses=0;cooldown=0;}
        Slot state=added && strip && !panel.compact && now>=cooldown?locate(slot,bar):Slot::Outside;
        bool useStrip=state==Slot::Ready && place(slot,panel,changed,bar);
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
        const bool replaceIcon=!added || useStrip!=wide || (changed && !useStrip) || px!=priorSize;
        if(replaceIcon){
            Surface dib(px,px);
            if(!dib.pixels)return;
            Bitmap pic(px,px,px*4,PixelFormat32bppPARGB,dib.pixels);
            {
                Graphics g(&pic);
                g.Clear(Color(0u));
                if(!useStrip)trayArt(g,px,false,panel.white,s);
            }
            if(!useStrip && !panel.white)blackEdge(dib.pixels,px,px);
            HICON next=nullptr;
            if(pic.GetHICON(&next)!=Ok || !next)return;
            wide=useStrip;
            if(icon.hIcon)DestroyIcon(icon.hIcon);
            icon.hIcon=next;
        }else if(!force && !changed)return;
        priorPower=powered;priorLevel=s.level;priorWhite=panel.white;priorCharge=s.charging;priorSize=px;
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
    }
};
