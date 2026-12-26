#pragma once
constexpr UINT callback=WM_APP+7;
struct Surface {
    HDC memory=CreateCompatibleDC(nullptr);
    HBITMAP bitmap=nullptr;
    HGDIOBJ old=nullptr;
    BYTE* pixels=nullptr;
    Surface(int w,int h){
        BITMAPINFO info{};
        info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth=w;
        info.bmiHeader.biHeight=-h;
        info.bmiHeader.biPlanes=1;
        info.bmiHeader.biBitCount=32;
        bitmap=CreateDIBSection(memory,&info,DIB_RGB_COLORS,(void**)&pixels,nullptr,0);
        if(bitmap)old=SelectObject(memory,bitmap);
    }
    ~Surface(){
        if(old)SelectObject(memory,old);
        if(bitmap)DeleteObject(bitmap);
        DeleteDC(memory);
    }
};

struct Tray {
    NOTIFYICONDATAW icon{};
    RECT last{};
    HWND strip=nullptr;
    bool added=false,wide=false;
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
    bool locate(RECT& slot){
        NOTIFYICONIDENTIFIER id{sizeof(id),icon.hWnd,1,{}};
        if(Shell_NotifyIconGetRect(&id,&slot)!=S_OK)return false;
        int w=slot.right-slot.left,h=slot.bottom-slot.top;
        if(w<26 || h<20 || w>180 || h>300)return false;
        HWND bar=FindWindowW(L"Shell_TrayWnd",nullptr);
        RECT bounds;
        if(!bar || !GetWindowRect(bar,&bounds) || slot.left<bounds.left || slot.top<bounds.top ||
            slot.bottom>bounds.bottom || slot.right>bounds.right)return false;
        POINT test{slot.left+w/2,slot.top+2};
        return MonitorFromPoint(test,MONITOR_DEFAULTTONULL) && GetAncestor(WindowFromPoint(test),GA_ROOT)==bar;
    }
    bool place(RECT slot,const Panel& panel,bool changed){
        if(wide && !changed && EqualRect(&slot,&last))return true;
        int h=min(int(slot.right-slot.left)/2,int(slot.bottom-slot.top)-4);
        SIZE size{h*2,h};
        POINT dest{(slot.left+slot.right-size.cx)/2,(slot.top+slot.bottom-size.cy)/2},origin{};
        Surface dib(size.cx,h);
        if(!dib.pixels)return false;
        {
            Bitmap b(size.cx,h,size.cx*4,PixelFormat32bppPARGB,dib.pixels);
            Graphics g(&b);
            g.Clear(Color(0u));
            trayArt(g,h,true,panel.white,panel.data);
        }
        BLENDFUNCTION blend{AC_SRC_OVER,0,255,AC_SRC_ALPHA};
        if(!UpdateLayeredWindow(strip,nullptr,&dest,&size,dib.memory,&origin,0,&blend,ULW_ALPHA))return false;
        last=slot;
        return SetWindowPos(strip,HWND_TOPMOST,dest.x,dest.y,size.cx,h,SWP_NOACTIVATE|SWP_SHOWWINDOW);
    }
    void update(const Panel& panel,bool force=false){
        const Reading& s=panel.data;
        int px=GetSystemMetrics(SM_CXSMICON);
        bool powered=s.powered() && s.online();
        bool changed=powered!=priorPower || priorLevel!=s.level || priorWhite!=panel.white || priorCharge!=s.charging || px!=priorSize;
        RECT slot;
        bool useStrip=added && strip && !panel.compact && locate(slot) && place(slot,panel,changed);
        if(!useStrip && wide)ShowWindow(strip,SW_HIDE);
        if(!added || useStrip!=wide || changed){
            wide=useStrip;
            Bitmap pic(px,px,PixelFormat32bppPARGB);
            {
                Graphics g(&pic);
                g.Clear(Color(0u));
                if(!wide)trayArt(g,px,false,panel.white,s);
            }
            HICON next=nullptr;
            if(pic.GetHICON(&next)!=Ok || !next)return;
            if(icon.hIcon)DestroyIcon(icon.hIcon);
            icon.hIcon=next;
            priorPower=powered;priorLevel=s.level;priorWhite=panel.white;priorCharge=s.charging;priorSize=px;
        }else if(!force)return;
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
        added=Shell_NotifyIconW(added?NIM_MODIFY:NIM_ADD,&icon);
        if(!added)added=Shell_NotifyIconW(NIM_MODIFY,&icon);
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
