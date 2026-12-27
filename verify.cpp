#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define _WIN32_WINNT 0x0A00
#include <windows.h>
extern "C" {
#include <hidsdi.h>
}
#include <cassert>
// All feature reports are intercepted in the test binary. No physical HID calls.
static BYTE frame[91]{};
static int writes=0, divisor=1;
static bool corrupt=false;
static bool noResponse=false, dropReadback=false, reject=false, failAck=false;
static int sensitivity=800,featureCount=0;
static BYTE paired=0xc3, slots=1;
static BYTE checkByte(){
    BYTE n=0;
    for(int i=3;i<89;i++)n^=frame[i];
    return n;
}
static bool sendFake(HANDLE h,void* data,ULONG len){
    assert(!h && len==91);
    memcpy(frame,data,91);
    featureCount++;
    assert(frame[89]==checkByte());
    if(frame[8]==5 || frame[8]==0x40){
        ++writes;
        if(frame[7]==4)sensitivity=frame[10]*256+frame[11];
        else divisor=frame[frame[8]==5?9:10];
    }
    return true;
}
static bool receiveFake(HANDLE h,void* data,ULONG len){
    assert(!h && len==91);
    if(noResponse || (dropReadback && writes && (frame[8]&128)))return false;
    frame[1]=reject || (failAck && !(frame[8]&128))?3:2;
    if(frame[8]==0xbf){
        frame[9]=slots;
        frame[10]=frame[13]=1;
        frame[12]=frame[15]=paired;
    }
    if(frame[8]==0xc0)frame[10]=BYTE(divisor);
    if(frame[7]==7 && frame[8]==0x80)frame[10]=218;
    if(frame[8]==0x85 && frame[7]==4){
        frame[10]=frame[12]=BYTE(sensitivity>>8);
        frame[11]=frame[13]=BYTE(sensitivity);
    }else if(frame[8]==0x85)frame[9]=BYTE(divisor);
    frame[89]=checkByte()^BYTE(corrupt);
    memcpy(data,frame,91);
    return true;
}
#define HidD_SetFeature sendFake
#define HidD_GetFeature receiveFake
#define PREVIEW
#define FANG_TEST
#define wWinMain previewMain
#include "main.cpp"
#undef wWinMain
// Isolate Explorer calls so tests can drive the full tray update path.
static HWND mockBar;
static RECT mockSlot;
static bool slotBusy,slotCovered,failDib;
static RECT screen={-10000,-11032,-8080,-9952},foregroundRect{};
// Drive the production classifier, including its DWM and maximize paths.
// Keep the window visible and offscreen, independent of the user's desktop.
static HWND foreground;
static RECT dwmFrame{};
static bool noFocus,zoomed,cloaked;
static HRESULT fakeDwm(HWND,DWORD attr,void* data,DWORD){
    if(attr==DWMWA_CLOAKED){*static_cast<DWORD*>(data)=cloaked;return S_OK;}
    if(attr!=DWMWA_EXTENDED_FRAME_BOUNDS || IsRectEmpty(&dwmFrame))return E_FAIL;
    *static_cast<RECT*>(data)=dwmFrame;
    return S_OK;
}
#define GetForegroundWindow() (noFocus?nullptr:foreground)
#define GetMonitorInfoW(m,info) (((info)->rcMonitor=screen),TRUE)
#define GetWindowRect(w,r) ((*(r)=foregroundRect),TRUE)
#define IsZoomed(w) zoomed
#define DwmGetWindowAttribute fakeDwm
#include "fullscreen.h"
#undef DwmGetWindowAttribute
#undef IsZoomed
#undef GetWindowRect
#undef GetMonitorInfoW
#undef GetForegroundWindow
static ULONGLONG mockNow=1000;
static int shellChanges,uploads,hides,locates;
static HRESULT mockGetRect(const NOTIFYICONIDENTIFIER*,RECT* out){
    ++locates;
    if(slotBusy)return E_FAIL;
    *out=mockSlot;
    return S_OK;
}
static BOOL mockShell(DWORD,NOTIFYICONDATAW*){++shellChanges;return TRUE;}
static BOOL countUpload(HWND w,HDC dc,POINT* pos,SIZE* size,HDC src,POINT* org,COLORREF key,BLENDFUNCTION* b,DWORD flags){
    ++uploads;
    return UpdateLayeredWindow(w,dc,pos,size,src,org,key,b,flags);
}
static BOOL countShow(HWND w,int mode){
    if(mode==SW_HIDE)++hides;
    return ShowWindow(w,mode);
}
#define GetTickCount64() mockNow
#define ShowWindow countShow
#define Shell_NotifyIconGetRect mockGetRect
#define Shell_NotifyIconW mockShell
#define FindWindowW(a,b) mockBar
#define MonitorFromPoint(a,b) true
#define WindowFromPoint(a) (slotCovered?nullptr:mockBar)
#define UpdateLayeredWindow countUpload
#define CreateDIBSection(...) (failDib?nullptr:CreateDIBSection(__VA_ARGS__))
#include "tray.h"
#undef CreateDIBSection
#undef GetTickCount64
#undef ShowWindow
#undef Shell_NotifyIconGetRect
#undef Shell_NotifyIconW
#undef FindWindowW
#undef MonitorFromPoint
#undef WindowFromPoint
#undef UpdateLayeredWindow
static HANDLE entered=nullptr,proceed=nullptr;
struct MockReader {
    Reading poll(const Request& request){
        assert(!request.rate && !request.target);
        SetEvent(entered);
        WaitForSingleObject(proceed,2000);
        return request.before;
    }
};
#define MouseReader MockReader
#define wWinMain appMain
#include "runtime.h"
#undef MouseReader
#undef wWinMain
#include <cassert>
void protocolTests(){
    static_assert(_countof(profiles)==41 && ModelCount==27);
    int seen[ModelCount]{};
    int cases=0;
    for(auto& p:profiles){
        ++seen[p.model];
        assert(byId(p.id)==&p && wcslen(p.id)==4 && (limitOf(p.model)>=100 || p.model==DA2013 || p.model==DA1800));
        for(int rate:rateOptions){
            writes=0;
            bool expected=rate<=p.maxHz();
            assert(changeRate(nullptr,p,rate)==expected);
            if(!expected){assert(writes==0);continue;}
            ++cases;
            bool basic=p.type==Standard;
            assert(writes==(basic?1:2));
            assert(frame[8]==(basic?5:0x40) && frame[7]==0);
            assert(frame[2]==(basic?specs[p.model].transaction:p.type==ExtendedFF?255:31));
            assert(divisor*rate==(basic?1000:8000));
            assert(readRate(nullptr,p)==rate);
        }
        writes=0;
        if(limitOf(p.model)){
            assert(changeDpi(nullptr,p,800) && frame[7]==4 && frame[8]==5 && frame[9]==0);
            assert(frame[10]==3 && frame[11]==32 && frame[12]==3 && frame[13]==32);
            writes=0;
        }else assert(!changeDpi(nullptr,p,800) && !writes);
        assert(!changeRate(nullptr,p,250) && !changeRate(nullptr,p,0));
        assert(!changeDpi(nullptr,p,99) && !changeDpi(nullptr,p,limitOf(p.model)+1) && !writes);
    }
    for(int i=1;i<ModelCount;i++)assert(seen[i]);
    assert(!byId(L"00b3") && !byId(L"abcd"));
    assert(Ble::match(L"Razer DeathAdder V2 Pro (BT)")==DAV2Pro && !Ble::match(L"Other"));
    assert(resolveReceiver(nullptr)==byId(L"00C3"));
    for(auto invalid:{0,2,17}){
        slots=BYTE(invalid);
        assert(!resolveReceiver(nullptr));
    }
    slots=1;
    for(auto invalid:{0,0xde,0x7b,0xff}){
        paired=BYTE(invalid);
        assert(!resolveReceiver(nullptr));
    }
    assert(!writes);
    divisor=3;
    assert(!readRate(nullptr,*byId(L"00DF")));
    divisor=1;
    corrupt=true;
    assert(!readRate(nullptr,*byId(L"00c3")));
    corrupt=false;
    printf("%d simulated rate round trips across %zu profiles, bounds and invalid replies OK.\n",cases,_countof(profiles));
}
// Two offscreen windows reproduce Explorer changing z-order. No system
// taskbar manipulation, notifications, preference writes or live HID traffic.
void trayTests(){
    HWND bar=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,L"STATIC",L"",WS_POPUP,
        -10000,-10000,320,48,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    const UINT flags=SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE|SWP_SHOWWINDOW;
    assert(bar && SetWindowPos(bar,HWND_TOPMOST,0,0,0,0,flags));
    RECT slot{-9980,-10000,-9948,-9952};
    Panel test;
    test.data.level=82;
    Tray sample;
    sample.init(nullptr);
    assert(!sample.strip && sample.ensureStrip());
    for(bool white:{true,false}){
        test.white=white;
        sample.wide=sample.place(slot,test,true,bar);
        assert(sample.wide && sample.aboveBar(bar));
        assert(SetWindowPos(bar,HWND_TOPMOST,0,0,0,0,flags));
        assert(!sample.aboveBar(bar));
        assert(sample.place(slot,test,false,bar) && sample.aboveBar(bar));
        ShowWindow(sample.strip,SW_HIDE);
        assert(sample.place(slot,test,false,bar) && IsWindowVisible(sample.strip));
        assert(SetWindowPos(sample.strip,nullptr,-9000,-9000,0,0,SWP_NOZORDER|SWP_NOSIZE|SWP_NOACTIVATE));
        assert(sample.place(slot,test,false,bar));
        RECT actual{};
        assert(GetWindowRect(sample.strip,&actual) && actual.left==slot.left);
    }
    DestroyWindow(sample.strip);
    mockBar=bar;
    mockSlot=slot;
    for(bool white:{false,true}){
        Tray active;
        active.init(nullptr);
        test.white=white;
        active.update(test);
        active.update(test);
        assert(active.wide);
        shellChanges=uploads=hides=0;
        for(int i=0;i<100;i++){
            assert(SetWindowPos(bar,HWND_TOPMOST,0,0,0,0,flags));
            active.update(test);
            assert(active.wide && active.aboveBar(bar));
            slotBusy=true;
            mockNow+=800;
            active.update(test);
            assert(active.wide && IsWindowVisible(active.strip));
            mockNow+=70;
            slotBusy=false;
            active.update(test);
            assert(active.wide && active.aboveBar(bar));
        }
        printf("%s: 100 transitions, shell changes=%d, layered uploads=%d, hides=%d.\n",
               white?"white":"black",shellChanges,uploads,hides);
        assert(!shellChanges && !uploads && !hides);
        // A foreground surface can cover a valid slot well beyond the
        // 180 ms geometry retry window. It must not provoke an icon swap.
        slotCovered=true;
        for(int k=0;k<40;k++){
            mockNow+=80;
            active.update(test);
            assert(active.wide && IsWindowVisible(active.strip));
        }
        slotCovered=false;
        active.update(test);
        assert(!shellChanges && !uploads && !hides);
        // A longer failure must still select a visible native icon.
        slotBusy=true;
        active.update(test);
        mockNow+=179;
        active.update(test);
        assert(active.wide && IsWindowVisible(active.strip));
        mockNow++;
        active.update(test);
        assert(!active.wide && !IsWindowVisible(active.strip) && shellChanges==1);
        slotBusy=false;
        active.update(test);
        assert(active.wide && IsWindowVisible(active.strip));
        test.compact=true;
        const HWND previous=active.strip;
        failDib=true;
        active.update(test);
        assert(!active.wide && !active.strip && !IsWindow(previous) && active.nativePending);
        failDib=false;
        active.update(test);
        assert(!active.nativePending && active.added && !active.strip);
        const auto savedIcon=active.icon.hIcon;
        int probes=locates,notifies=shellChanges,initialUploads=uploads;
        for(int frameNumber=0;frameNumber<500;frameNumber++)active.update(test);
        assert(!active.wide && active.added && active.icon.hIcon==savedIcon);
        assert(probes==locates && notifies==shellChanges && initialUploads==uploads);
        test.style=Pixel;
        active.update(test);
        active.update(test);
        assert(active.added && !active.wide && shellChanges==notifies+1 && locates==probes);
        active.added=false;
        active.update(test,true);
        assert(active.added && !active.wide && shellChanges==notifies+2);
        test.compact=false;
        active.update(test);
        assert(active.wide);
        notifies=shellChanges;
        initialUploads=uploads;
        test.style=SystemInk;
        active.update(test);
        active.update(test);
        assert(uploads==initialUploads+1 && shellChanges==notifies);
        puts("Compact: 500 stable checks without lookup or replacement. Style and restart OK.");
        mockSlot.left+=40;mockSlot.right+=40;
        int previousUploads=uploads;
        active.update(test);
        assert(active.wide && uploads==previousUploads);
        mockSlot=slot;
        // Repeated long failures degrade to a stable native icon, then recover.
        mockNow+=9000;
        for(int fail=0;fail<3;fail++){
            slotBusy=true;
            active.update(test);
            mockNow+=200;
            active.update(test);
            slotBusy=false;
            active.update(test);
        }
        assert(!active.wide && active.added);
        mockNow+=15001;
        active.update(test);
        assert(active.wide && active.added);
        active.added=false;
        active.update(test,true);
        active.update(test);
        assert(active.added && active.wide);
        auto oldIcon=active.icon.hIcon;
        test.data.level--;
        active.update(test,true);
        assert(active.icon.hIcon==oldIcon && active.wide);
        active.close();
    }
    foreground=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,L"STATIC",L"",
        WS_POPUP,-10000,-11032,1920,1080,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    assert(foreground);
    foregroundRect=screen;
    assert(!fullscreenOnBar(bar,false)); // Invisible.
    ShowWindow(foreground,SW_SHOWNOACTIVATE);
    assert(fullscreenOnBar(bar,false)); // No DWM frame available.
    dwmFrame=screen;
    dwmFrame.bottom-=48;
    assert(!fullscreenOnBar(bar,false)); // Invisible resize borders.
    dwmFrame=screen;cloaked=true;
    assert(!fullscreenOnBar(bar,false));
    cloaked=false;zoomed=true;
    SetWindowLongPtrW(foreground,GWL_STYLE,WS_VISIBLE|WS_OVERLAPPEDWINDOW);
    assert(SetWindowPos(foreground,nullptr,0,0,0,0,flags|SWP_NOZORDER|SWP_FRAMECHANGED));
    assert(!fullscreenOnBar(bar,false)); // Maximized with caption and auto-hide.
    SetWindowLongPtrW(foreground,GWL_STYLE,WS_VISIBLE|WS_POPUP);
    assert(fullscreenOnBar(bar,false)); // Maximized borderless.
    zoomed=false;dwmFrame={};foregroundRect={};
    tray.init(host);
    slotCovered=true;
    tray.update(ui);
    tray.update(ui);
    assert(tray.added && !tray.wide && !tray.strip);
    slotCovered=false;
    tray.update(ui);
    assert(tray.wide && IsWindowVisible(tray.strip));
    // Simulate a full screen on a different monitor, a maximized
    // work area and the one-pixel gap left by auto-hide.
    foregroundRect=screen;
    OffsetRect(&foregroundRect,1920,0);
    SendMessageW(host,foregroundChanged,0,0);
    assert(tray.wide && !tray.fullscreen);
    foregroundRect=screen;
    for(int gap:{48,1}){
        foregroundRect.bottom=screen.bottom-gap;
        SendMessageW(host,WM_TIMER,layoutTimer,0);
        assert(tray.wide && !tray.fullscreen);
    }
    slotBusy=true;
    tray.update(ui);
    assert(tray.retryUntil);
    slotCovered=true;
    foregroundRect=screen;
    const int lookups=locates,paints=uploads;
    failDib=true;
    SendMessageW(host,foregroundChanged,0,0);
    assert(tray.fullscreen && tray.nativePending && tray.added && !tray.wide);
    assert(!tray.retryUntil && !IsWindowVisible(tray.strip));
    failDib=false;
    slotBusy=false;
    SendMessageW(host,WM_TIMER,retryLayout,0);
    assert(!tray.nativePending && !tray.wide && tray.added);
    noFocus=true;
    SendMessageW(host,WM_TIMER,settleTimer,0);
    assert(tray.fullscreen);
    noFocus=false;
    for(int i=0;i<40;i++){
        mockNow+=80;
        if(i==5)tray.added=false;
        if(i==9){ui.data.level=41;tray.update(ui,true);}
        SendMessageW(host,WM_TIMER,layoutTimer,0);
        assert(!tray.wide && !IsWindowVisible(tray.strip) && tray.added);
    }
    assert(lookups==locates && paints==uploads && tray.priorLevel==41 && !ui.compact);
    ui.data.level=-1;
    SendMessageW(host,foregroundChanged,0,0);
    assert(!IsWindowVisible(tray.strip) && tray.added && !tray.wide);
    slotCovered=false;
    foregroundRect={};
    SendMessageW(host,WM_TIMER,settleTimer,0);
    assert(tray.wide && IsWindowVisible(tray.strip));
    foregroundRect=screen;
    SendMessageW(host,WM_TIMER,layoutTimer,0); // F11, no focus event.
    assert(!tray.wide && tray.added && !IsWindowVisible(tray.strip));
    foregroundRect={};
    SendMessageW(host,foregroundChanged,0,0); // Alt+Tab.
    assert(tray.wide && IsWindowVisible(tray.strip));
    puts("DWM, cloak, maximized, auto-hide and covered cold start OK.");
    puts("Fullscreen entry, DIB failure, refresh, restart, other display, settle and Alt+Tab OK.");
    tray.close();
    assert(!tray.added && !tray.strip && !tray.icon.hIcon);
    test.compact=true;
    Tray compact;
    compact.init(nullptr);
    compact.update(test);
    assert(compact.added && !compact.strip);
    for(int i=0;i<100;++i){
        test.compact=false;
        compact.update(test);
        assert(compact.wide && IsWindowVisible(compact.strip));
        test.compact=true;
        compact.update(test);
        assert(!compact.wide && !compact.strip && compact.added);
    }
    compact.close();
    DestroyWindow(foreground);foreground=nullptr;
    DestroyWindow(bar);
    int cases=0;
    for(IconStyle style:{SystemInk,Soft,Crisp,Pixel,Capsule})
    for(bool white:{false,true})for(bool wide:{false,true})for(int h:{16,20,24,32})for(bool charging:{false,true}){
        int w=wide?2*h:h;
        Surface dib(w,h);
        assert(dib.pixels);
        test.data.charging=charging;
        Bitmap image(w,h,w*4,PixelFormat32bppPARGB,dib.pixels);
        for(int battery=-1;battery<=100;battery++){
            test.data.level=battery;
            {
                Graphics g(&image);
                g.Clear(Color(0u));
                trayArt(g,h,wide,white,test.data,style);
            }
            int solid=0,clear=0;
            for(int i=0;i<w*h;i++){
                BYTE* p=dib.pixels+4*i;
                assert(p[0]<=p[3] && p[1]<=p[3] && p[2]<=p[3]);
                if(style!=Capsule){
                    // Transparent styles are single-ink. Check every pixel,
                    // including antialiasing around the wheel and digits.
                    int expected=white?p[3]:0;
                    assert(abs(p[0]-expected)<=1 && abs(p[1]-expected)<=1 && abs(p[2]-expected)<=1);
                }
                solid+=p[3]>190;
                clear+=p[3]==0;
            }
            assert(solid>=8 && clear);
            if(style==SystemInk && h==16 && battery==100 && !charging){
                // Match one opaque taskbar stem. Its neighbours are clear.
                int column=wide?17:3;
                auto alpha=[&](int x){return dib.pixels[4*((wide?8:11)*w+x)+3];};
                assert(alpha(column)==255 && !alpha(column-1) && !alpha(column+1));
            }
            cases++;
        }
        HICON handle=nullptr;
        assert(image.GetHICON(&handle)==Ok && handle);
        DestroyIcon(handle);
    }
    printf("Tray recovery, 3.2s overlay, both colors and %d icon renders OK.\n",cases);
}
void deviceSafetyTests(){
    Reading mouse;
    mouse.model=DeathAdder;mouse.profile=byId(L"00c3");
    mouse.x=mouse.y=800;mouse.hz=1000;mouse.level=85;
    StringCchCopyW(mouse.path,512,L"mock-a");
    auto attempt=[&](Reading before,Reading current,int dpi,int rate){
        Request r;
        r.before=before;r.target=dpi;r.rate=rate;
        divisor=8;sensitivity=800;writes=0;
        MouseReader::exchange(nullptr,r,current);
        return current.verified;
    };
    for(auto flag:{&noResponse,&reject,&corrupt}){
        *flag=true;
        assert(!attempt(mouse,mouse,0,500) && !writes);
        *flag=false;
    }
    Reading other=mouse;
    StringCchCopyW(other.path,512,L"mock-b");
    assert(!attempt(mouse,other,1600,0) && !writes);
    other=mouse;other.hz=500;
    assert(!attempt(other,mouse,1600,0) && !writes);
    other=mouse;other.x=900;
    assert(!attempt(other,mouse,0,500) && !writes);
    assert(!attempt(mouse,mouse,1600,500) && !writes);
    assert(!attempt(mouse,mouse,0,1000) && !writes);
    other=mouse;other.bluetooth=true;
    assert(!attempt(other,other,0,500) && !writes);
    other=mouse;other.profile=sharedProfile(mouse.profile);
    assert(!attempt(other,other,1600,0) && !writes);
    assert(!changeRate(nullptr,*other.profile,500) && !changeDpi(nullptr,*other.profile,800) && !writes);
    dropReadback=true;
    assert(!attempt(mouse,mouse,0,500) && writes==2);
    assert(!attempt(mouse,mouse,1600,0) && writes==1);
    dropReadback=false;
    assert(attempt(mouse,mouse,1600,0) && writes==1);
    failAck=true;
    assert(attempt(mouse,mouse,0,500) && writes==1);
    failAck=false;
    puts("Mock timeout, rejection, stale identity, read-only, failed readback and live verification OK.");
}
void cacheTests(){
    OpenRead cache;
    Request r{};
    Reading device;
    device.model=DeathAdder;
    device.x=device.y=800;device.hz=1000;
    device.profile=byId(L"00c3");device.level=82;
    assert(cache.plan(device,100)==OpenRead::Rescan);
    r.scan=r.details=true;
    cache.record(r,device,true,100);
    assert(cache.plan(device,2099)==OpenRead::Reuse);
    assert(cache.plan(device,2100)==OpenRead::Read);
    r.scan=r.details=false;
    cache.record(r,device,false,2101);
    assert(cache.plan(device,2102)==OpenRead::Read);
    r.details=true;
    cache.record(r,device,false,15000);
    assert(cache.plan(device,15099)==OpenRead::Reuse);
    assert(cache.plan(device,15100)==OpenRead::Rescan);
    cache.record(r,device,true,15101);
    assert(cache.plan(device,15102)==OpenRead::Rescan);
    r.scan=true;
    cache.record(r,device,false,15102);
    auto bad=device;bad.level=-1;
    assert(cache.plan(bad,15103)==OpenRead::Rescan);
    bad=device;bad.hz=0;
    assert(cache.plan(bad,15103)==OpenRead::Rescan);
    bad=device;bad.bluetooth=true;
    assert(cache.plan(bad,15103)==OpenRead::Rescan);
    bad=device;bad.profile=sharedProfile(device.profile);
    assert(cache.plan(bad,15103)==OpenRead::Rescan);
    r.rate=500;
    cache.record(r,device,false,15103);
    assert(cache.plan(device,15104)==OpenRead::Rescan);
    puts("Rapid reopen: read/scan deadlines, write, identity, missing and read-only results OK.");
}
void styleTests(){
    for(bool en:{false,true})for(bool white:{false,true})for(int dpi:{96,120,144,192}){
        english=en;
        Panel p;
        p.scale=dpi/96.f;p.white=white;p.page=Appearance;
        int w=int(width*p.scale+.5f),h=int(height*p.scale+.5f);
        PanelRenderer cached;
        Surface reference(w,h);
        assert(cached.prepare(p,w,h));
        const auto first=cached.builds;
        for(int i=1;i<=StyleCount;i++){
            p.style=IconStyle(i%StyleCount);
            cached.dirty=true;
            assert(cached.prepare(p,w,h) && cached.builds==first);
            assert(p.hit(30,110+60*(i%StyleCount))==FirstStyle+i%StyleCount);
            Panel independent=p;
            {Graphics g(reference.memory);independent.draw(g);}
            GdiFlush();
            if(memcmp(reference.pixels,cached.base.pixels,size_t(w)*h*4)){
                for(int n=0;n<w*h;n++)if(memcmp(reference.pixels+n*4,cached.base.pixels+n*4,4)){
                    fprintf(stderr,"Style diff dpi=%d language=%d white=%d style=%d x=%d y=%d\n",dpi,en,white,i,n%w,n/w);
                    break;
                }
                assert(false);
            }
        }
        p.white=!white;cached.dirty=true;
        assert(cached.prepare(p,w,h) && cached.builds==first+1);
        p.focus=FirstStyle;cached.dirty=true;
        assert(cached.prepare(p,w,h) && cached.builds==first+2);
        p.focus=None;p.page=Preferences;cached.dirty=true;
        assert(cached.prepare(p,w,h) && cached.builds==first+3);
    }
    english=false;
    fonts.clear();
    puts("80 incremental style updates match full rendering, 4 scales, both colors/locales.");
}
void animationTests(){
    Reading r=ui.data;
    r.charging=true;
    r.wired=true;
    r.level=0;
    Motion m;
    m.sync(1000,true,true,r);
    for(int i=0;i<4;i++)assert(m.sample(1000+600*i).orbit==.25f*i && r.level==0);
    m.sync(1600,true,true,r);assert(m.sample(1600).orbit==.25f);
    m.sync(1900,false,true,r);assert(!m.sample(1900).active());
    m.sync(3000,true,true,r);assert(m.sample(3000).orbit==0);
    m.sync(4000,true,false,r);assert(!m.sample(4000).active());
    for(int level:{-1,100}){
        r.level=level;m.sync(4100,true,true,r);assert(!m.sample(4100).active());
    }
    r.level=85;
    for(auto flag:{&m.system,&m.enabled}){
        *flag=false;m.sync(4200,true,true,r);assert(!m.sample(4200).active());*flag=true;
    }
    m.sync(4400,true,true,Reading{});assert(!m.sample(4400).active());
    m.hovered=4500;assert(m.sample(4501).active() && !m.sample(4635).active());
    m.confirmed=4800;assert(m.sample(4801).active() && !m.sample(5025).active());
    unsigned uploadsBefore=uploads;
    int baseline=featureCount;
    for(UINT dpi:{96,120,144,192}){
        scaleUI(dpi);
        assert(ui.scale==dpi/96.f);
        RECT pos{};GetWindowRect(ui.edit,&pos);
        assert(pos.right-pos.left==px(87) && pos.bottom-pos.top==px(23));
        Surface frameOut(px(width),px(height));
        ui.data=r;
        renderer.dirty=true;
        assert(renderer.prepare(ui,px(width),px(height)));
        // Compare every pixel before and after a charging cycle, including
        // the stationary bolt. Repeating a phase must not accumulate opacity.
        Surface pristine(px(width),px(height));
        GdiFlush();
        const size_t bytes=size_t(px(width))*px(height)*4;
        memcpy(pristine.pixels,renderer.base.pixels,bytes);
        int n=ui.count;
        int creations=fonts.created;
        auto drawCount=renderer.builds;
        m.sync(6000,true,true,r);
        for(int i=0;i<50;i++){
            RECT clip{px(25),px(54),px(360),px(202)};
            assert(renderer.prepare(ui,px(width),px(height)));
            renderer.present(frameOut.memory,clip,ui,m.sample(6000+33*i));
        }
        assert(n==ui.count && ui.hit(40,269)==FirstPreset && renderer.builds==drawCount);
        assert(fonts.created==creations);
        assert(renderer.charge.used>100 && !renderer.band.pixels);
        for(int k=0;k<64;k++)for(int j=renderer.charge.sector[k];j<renderer.charge.sector[k+1];j++)
            assert(renderer.charge.samples[j].phase>>10==k);
        for(int deg=0;deg<360;deg++){
            float a=deg/360.f;
            Box clip=ChargeLayer::bounds(a);
            int visited=0,expected=0;
            renderer.charge.arc(WORD(int(a*65536)),[&](const auto& item,int tail){
                assert(tail>=0 && tail<5400 && tail==WORD(int(a*65536)-item.phase));
                ++visited;
            });
            for(int i=0;i<renderer.charge.used;i++){
                const auto& sample=renderer.charge.samples[i];
                if(WORD(int(a*65536.f)-sample.phase)>=5400)continue;
                ++expected;
                int x=sample.index%px(width),y=sample.index/px(width);
                assert(clip.hit(int((x+.5f)/ui.scale),int((y+.5f)/ui.scale)));
            }
            assert(visited==expected && visited>0);
        }
        RECT whole{0,0,px(width),px(height)};
        auto phase=m.sample(6830);
        renderer.present(frameOut.memory,whole,ui,phase);
        GdiFlush();
        assert(memcmp(pristine.pixels,frameOut.pixels,bytes)!=0);
        renderer.charge.apply(renderer.base,ui.scale,m.sample(7212));
        // Restore the first phase in the source DIB while preserving a
        // copy of that phase for the byte comparison.
        GdiFlush();
        assert(memcmp(frameOut.pixels,pristine.pixels,bytes)!=0);
        renderer.charge.apply(renderer.base,ui.scale,phase);
        assert(!memcmp(frameOut.pixels,renderer.base.pixels,bytes));
        renderer.present(frameOut.memory,whole,ui,{});
        GdiFlush();
        assert(!renderer.charge.samples && !memcmp(pristine.pixels,renderer.base.pixels,bytes));
        auto heroes=renderer.heroes;
        renderer.dirty=true;ui.count=0;
        assert(renderer.prepare(ui,px(width),px(height)));
        assert(renderer.builds==drawCount && ui.count==n && ui.hit(40,269)==FirstPreset);
        auto point=MAKELPARAM(px(40),px(269));
        SendMessageW(host,WM_MOUSEMOVE,0,point);
        assert(!renderer.dirty && ui.hover==FirstPreset);
        renderer.present(frameOut.memory,whole,ui,{});
        GdiFlush();
        assert(memcmp(frameOut.pixels,renderer.base.pixels,bytes)!=0);
        SendMessageW(host,WM_MOUSELEAVE,0,0);
        renderer.present(frameOut.memory,whole,ui,{});
        GdiFlush();
        assert(!renderer.dirty && !memcmp(frameOut.pixels,renderer.base.pixels,bytes));
        activate(FirstPreset);
        assert(renderer.prepare(ui,px(width),px(height)) && renderer.heroes==heroes);
        assert(ui.hit(348,231)==ResetDpi);
        activate(ResetDpi);
        ui.data.level=84;renderer.dirty=true;
        assert(renderer.prepare(ui,px(width),px(height)) && renderer.heroes==heroes+1);
        ui.data=r;
    }
    scaleUI(96);
    ui.motion.system=ui.motion.enabled=true;
    syncMotion(true);assert(animationMs>0);
    page(Preferences);assert(!animationMs);
    page(Main);assert(animationMs>0);
    ShowWindow(host,SW_HIDE);
    tickMotion();assert(!animationMs);
    SendMessageW(host,WM_TIMER,releaseTimer,0);
    assert(!renderer.base.pixels && !renderer.band.pixels && !fonts.count);
    assert(uploadsBefore==unsigned(uploads) && baseline==featureCount);
    puts("Pixel restoration, repeatable orbit, cached controls, hover damage and hero invalidation OK.");
    puts("4 DPI sizes, 200 local frames, 0 additional font builds, 0 HID reports, timer shutdown OK.");
    auto cycle=[](){
        openPanel(Main);
        UpdateWindow(host);
        page(Preferences);UpdateWindow(host);
        page(Main);UpdateWindow(host);
        ShowWindow(host,SW_HIDE);
        assert(!animationMs);
    };
    cycle();
    auto proc=GetCurrentProcess();
    DWORD gdi=GetGuiResources(proc,GR_GDIOBJECTS),user=GetGuiResources(proc,GR_USEROBJECTS);
    DWORD handles=0,after=0;
    GetProcessHandleCount(proc,&handles);
    for(int i=0;i<100;i++)cycle();
    GetProcessHandleCount(proc,&after);
    printf("100 panel cycles: GDI %lu -> %lu, USER %lu -> %lu, handles %lu -> %lu.\n",gdi,
       GetGuiResources(proc,GR_GDIOBJECTS),user,GetGuiResources(proc,GR_USEROBJECTS),handles,after);
    assert(GetGuiResources(proc,GR_GDIOBJECTS)<=gdi+1 && GetGuiResources(proc,GR_USEROBJECTS)<=user+1 && after<=handles+2);
}
void shutdownTest(){
    entered=CreateEventW(nullptr,TRUE,FALSE,nullptr);
    proceed=CreateEventW(nullptr,TRUE,FALSE,nullptr);
    wake=CreateEventW(nullptr,FALSE,FALSE,nullptr);
    worker=CreateThread(nullptr,0,inspectMouse,nullptr,0,nullptr);
    assert(entered && proceed && wake && worker);
    busy=rescan=false;
    poll(true);
    assert(WaitForSingleObject(entered,2000)==WAIT_OBJECT_0);
    requestStop();
    SetEvent(proceed);
    joinWorker();
    assert(!worker && !wake && !channel.ready);
    CloseHandle(entered);CloseHandle(proceed);
    puts("Shutdown during pending poll OK.");
}
int wmain(){
    protocolTests();
    deviceSafetyTests();
    SetProcessDPIAware();
    GdiplusStartupInput input;
    ULONG_PTR token;
    GdiplusStartup(&token,&input,nullptr);
    cacheTests();styleTests();
    WNDCLASSW cls{};
    cls.hInstance=GetModuleHandleW(nullptr);
    cls.lpszClassName=L"RenderTest";
    cls.lpfnWndProc=dispatch;
    RegisterClassW(&cls);
    host=CreateWindowExW(WS_EX_TOOLWINDOW,cls.lpszClassName,L"Render",WS_POPUP|WS_CLIPCHILDREN,
        -10000,-10000,width,height,nullptr,nullptr,cls.hInstance,nullptr);
    trayTests();
    ui.data.model=DeathAdder;
    ui.data.x=ui.data.y=800;
    ui.data.level=99;
    ui.data.profile=byId(L"00c3");
    ui.data.detected=(1u<<Viper)|(1u<<DeathAdder);
    ui.data.hz=1000;
    StringCchCopyW(ui.data.path,512,L"one");
    Reading other=ui.data;
    StringCchCopyW(other.path,512,L"two");
    assert(!ui.data.matches(other));
    other=ui.data;other.model=Viper;
    assert(!ui.data.matches(other));
    busy=true;
    openPanel(Main);
    SetWindowPos(host,HWND_BOTTOM,-10000,-10000,0,0,SWP_NOSIZE|SWP_NOACTIVATE);
    UpdateWindow(host);
    assert(!ui.canApply() && ui.candidate==800);
    assert(ui.hit(40,269)==FirstPreset);
    auto n=renderer.footers;
    repaint();UpdateWindow(host);
    assert(renderer.footers==n);
    ui.time.wSecond=1;
    repaint();UpdateWindow(host);
    assert(renderer.footers==n+1);
    ui.notify(L"Test");
    repaint();UpdateWindow(host);
    assert(renderer.footers==n+2);
    ui.notify(L"");
    repaint();UpdateWindow(host);
    assert(renderer.footers==n+3);
    ui.data.profile=sharedProfile(byId(L"00c3"));
    ui.rate=500;
    assert(!ui.canRate() && !ui.editable());
    activate(FirstRate);
    assert(ui.rate==500);
    ui.data.profile=byId(L"00c3");
    ui.rate=1000;
    assert(!ui.canRate());
    assert(ui.hit(108,402)==FirstRate+1);
    SendMessageW(host,WM_LBUTTONUP,0,MAKELPARAM(px(108),px(402)));
    assert(ui.rate==1000);
    activate(FirstRate+1);
    assert(ui.canRate() && ui.rate==500 && job.rate==0);
    ui.writing=true;
    assert(!ui.canRate() && !ui.canApply());
    ui.writing=false;
    activate(FirstRate+2);
    assert(!ui.canRate());
    activate(FirstPreset+2);
    assert(ui.candidate==1600 && ui.canApply() && !job.target);
    for(auto invalid:{L"30001",L" 800",L"+800",L"800x",L"0000000800",L"999999999",L"99"}){
        SetWindowTextW(ui.edit,invalid);
        assert(!ui.canApply() && ui.error && *ui.message);
        SendMessageW(ui.edit,WM_KEYDOWN,VK_RETURN,0);
        assert(!job.target && !ui.writing);
    }
    ui.focus=FirstPreset;
    SendMessageW(host,WM_KEYDOWN,VK_SPACE,1L<<30);
    assert(ui.candidate==99);
    ui.focus=None;
    SetWindowTextW(ui.edit,L"1234");
    assert(ui.canApply() && !ui.error && ui.candidate==1234);
    rescan=false;
    SendMessageW(ui.edit,WM_KEYDOWN,VK_RETURN,1L<<30);
    assert(!rescan && !job.target);
    SendMessageW(ui.edit,WM_KEYDOWN,VK_UP,0);
    assert(ui.candidate==1284);
    SendMessageW(ui.edit,WM_KEYDOWN,VK_DOWN,0);
    assert(ui.candidate==1234);
    puts("DPI pasted text, bounds, keyboard steps and repeat suppression OK.");
    activate(Maximum);
    assert(ui.candidate==1284);
    activate(Settings);
    UpdateWindow(host);
    assert(ui.hit(75,80)==EditDpi);
    assert(ui.hit(75,198)==PickStyle);
    activate(PickStyle);UpdateWindow(host);
    assert(ui.page==Appearance && ui.hit(40,408)==White && ui.hit(40,445)==Compact);
    for(int i=0;i<StyleCount;i++)assert(ui.hit(180,110+60*i)==FirstStyle+i);
    navigate(VK_ESCAPE);UpdateWindow(host);
    assert(ui.page==Preferences && ui.hit(343,29)==Refresh);
    activate(Choose);
    UpdateWindow(host);
    assert(ui.hit(90,184)==AutoMouse+DeathAdder);
    activate(Back);
    fill(800);
    UpdateWindow(host);
    assert(!job.target);
    ui.focus=FirstPreset;
    navigate(VK_LEFT);
    assert(ui.focus==FirstPreset+4 && ui.candidate==6400 && !job.target);
    navigate(VK_RIGHT);assert(ui.candidate==400);
    ui.focus=FirstRate;
    navigate(VK_RIGHT);UpdateWindow(host);
    assert(ui.rate==500 && ui.hit(348,370)==ResetRate && !job.rate);
    activate(ResetDpi);assert(ui.candidate==800 && ui.rate==500);
    activate(ResetRate);assert(ui.rate==1000 && !ui.canApply() && !ui.canRate());
    fill(100);UpdateWindow(host);
    assert(ui.hit(100,312)==Input && ui.hit(42,315)==None);
    // A second unit of the exact same model must not inherit any edits.
    ui.rate=500;ui.undo=1600;ui.down=pressed=Apply;ui.focus=Apply;
    result=ui.data;
    StringCchCopyW(result.path,512,L"replacement");
    job={};rescan=false;
    received();
    assert(!ui.undo && ui.candidate==800 && ui.rate==1000 && !ui.focus && !pressed && !ui.down);
    assert(!job.rate && !job.target);
    busy=true;
    puts("Independent resets, keyboard presets, minimum DPI and same-model replacement OK.");
    UpdateWindow(host);
    {
    CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
    Surface surf(width,height);
    {Graphics g(surf.memory);ui.draw(g);}
    RECT r; GetWindowRect(ui.edit,&r);MapWindowPoints(nullptr,host,(POINT*)&r,2);
    SetViewportOrgEx(surf.memory,r.left,r.top,nullptr);
    SendMessageW(ui.edit,WM_PRINTCLIENT,(WPARAM)surf.memory,PRF_CLIENT);
    SetViewportOrgEx(surf.memory,0,0,nullptr);
    Bitmap pic(width,height,width*4,PixelFormat32bppRGB,surf.pixels);
    pic.Save(L"demo.png",&png,nullptr);
    DWORD before=GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS);
    for(int i=0;i<100;i++){
        Graphics g(surf.memory);
        ui.page=Page(i%3);ui.draw(g);
    }
    DWORD after=GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS);
    assert(after<=before+1);
    printf("100 panel repaints: GDI %lu -> %lu. DPI, presets, stale device and navigation checks OK.\n",before,after);
    }
    animationTests();
    shutdownTest();
    DestroyWindow(host);
    DeleteObject(inputFont);
    DeleteObject(editBrush);
    releaseGraphics();
    GdiplusShutdown(token);
    return 0;
}
