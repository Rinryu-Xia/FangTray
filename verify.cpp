#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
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
static BYTE paired=0xc3, slots=1;
static BYTE checkByte(){
    BYTE n=0;
    for(int i=3;i<89;i++)n^=frame[i];
    return n;
}
static bool sendFake(HANDLE h,void* data,ULONG len){
    assert(!h && len==91);
    memcpy(frame,data,91);
    assert(frame[89]==checkByte());
    if(frame[8]==5 || frame[8]==0x40){
        ++writes;
        divisor=frame[frame[8]==5?9:10];
    }
    return true;
}
static bool receiveFake(HANDLE h,void* data,ULONG len){
    assert(!h && len==91);
    frame[1]=2;
    if(frame[8]==0xbf){
        frame[9]=slots;
        frame[10]=frame[13]=1;
        frame[12]=frame[15]=paired;
    }
    if(frame[8]==0xc0)frame[10]=BYTE(divisor);
    if(frame[8]==0x85)frame[9]=BYTE(divisor);
    frame[89]=checkByte()^BYTE(corrupt);
    memcpy(data,frame,91);
    return true;
}
#define HidD_SetFeature sendFake
#define HidD_GetFeature receiveFake
#define PREVIEW
#define wWinMain previewMain
#include "main.cpp"
#undef wWinMain
#define wWinMain appMain
#include "runtime.h"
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
int wmain(){
    protocolTests();
    SetProcessDPIAware();
    GdiplusStartupInput input;
    ULONG_PTR token;
    GdiplusStartup(&token,&input,nullptr);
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
    return 0;
}
