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
static bool slotBusy;
static ULONGLONG mockNow=1000;
static int shellChanges,uploads,hides;
static HRESULT mockGetRect(const NOTIFYICONIDENTIFIER*,RECT* out){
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
#define WindowFromPoint(a) mockBar
#define UpdateLayeredWindow countUpload
#include "tray.h"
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
    assert(sample.strip);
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
        active.update(test);
        assert(!active.wide && !IsWindowVisible(active.strip));
        test.compact=false;
        active.update(test);
        assert(active.wide);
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
    DestroyWindow(bar);
    for(bool wide:{false,true})for(int h:{16,20,24,32})for(bool charging:{false,true}){
        int w=wide?2*h:h;
        Surface dib(w,h);
        assert(dib.pixels);
        test.data.charging=charging;
        Bitmap image(w,h,w*4,PixelFormat32bppPARGB,dib.pixels);
        {
            Graphics g(&image);
            g.Clear(Color(0u));
            trayArt(g,h,wide,false,test.data);
        }
        blackEdge(dib.pixels,w,h);
        int black=0,light=0,clear=0;
        for(int i=0;i<w*h;i++){
            BYTE* p=dib.pixels+4*i;
            assert(p[0]==p[1] && p[1]==p[2] && p[2]<=p[3]);
            black+=p[3]-p[0]>120;
            light+=p[0]>60;
            clear+=p[3]==0;
        }
        assert(black && light && clear);
        HICON handle=nullptr;
        assert(image.GetHICON(&handle)==Ok && handle);
        DestroyIcon(handle);
    }
    puts("Tray z-order, hide and move recovery OK for both colors. 16 contrast tests OK.");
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
        for(int deg=0;deg<360;deg++){
            float a=deg/360.f;
            Box clip=ChargeLayer::bounds(a);
            for(int i=0;i<renderer.charge.used;i++){
                const auto& sample=renderer.charge.samples[i];
                if(WORD(int(a*65536.f)-sample.phase)>=5400)continue;
                int x=sample.index%px(width),y=sample.index/px(width);
                assert(clip.hit(int((x+.5f)/ui.scale),int((y+.5f)/ui.scale)));
            }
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
    trayTests();
    WNDCLASSW cls{};
    cls.hInstance=GetModuleHandleW(nullptr);
    cls.lpszClassName=L"RenderTest";
    cls.lpfnWndProc=dispatch;
    RegisterClassW(&cls);
    host=CreateWindowExW(WS_EX_TOOLWINDOW,cls.lpszClassName,L"Render",WS_POPUP|WS_CLIPCHILDREN,
        -10000,-10000,width,height,nullptr,nullptr,cls.hInstance,nullptr);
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
    SetWindowTextW(ui.edit,L"30001");
    assert(!ui.canApply());
    SetWindowTextW(ui.edit,L"1234");
    assert(ui.canApply() && ui.candidate==1234);
    activate(Maximum);
    assert(ui.candidate==1284);
    activate(Settings);
    UpdateWindow(host);
    assert(ui.hit(75,80)==EditDpi);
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
