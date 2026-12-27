// Local offscreen benchmark. The test harness intercepts Shell and HID calls.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define _WIN32_WINNT 0x0A00
#include <windows.h>
static UINT systemDpi(){return GetDpiForSystem();}
static UINT testDpi=96;
#define GetDpiForSystem() testDpi
#define wmain testEntry
#define BENCHMARK_UI
#include "verify.cpp"
#undef wmain
#include <psapi.h>
#include <vector>
#include <cstdio>
namespace Bench {
int polls=0,layouts=0,frames=0,cycles=0,scans=0;
LARGE_INTEGER hz;
std::vector<double> durations;
int mode;
struct Snapshot {
    ULONGLONG ms,cpu;
    double privateMB,working;
    DWORD gdi,user,handles;
};
Snapshot sample(){
    HANDLE h=GetCurrentProcess();
    FILETIME a,b,k,u;
    PROCESS_MEMORY_COUNTERS_EX mem{};
    DWORD count=0;
    assert(GetProcessTimes(h,&a,&b,&k,&u) && GetProcessHandleCount(h,&count));
    assert(GetProcessMemoryInfo(h,(PROCESS_MEMORY_COUNTERS*)&mem,sizeof(mem)));
    auto ticks=[](FILETIME f){return (ULONGLONG(f.dwHighDateTime)<<32)|f.dwLowDateTime;};
    return {GetTickCount64(),ticks(k)+ticks(u),mem.PrivateUsage/1048576.,mem.WorkingSetSize/1048576.,
        GetGuiResources(h,GR_GDIOBJECTS),GetGuiResources(h,GR_USEROBJECTS),count};
}
void finishPoll(){
    if(!busy)return;
    assert(!job.target && !job.rate);
    polls++;
    if(job.scan)scans++;
    result=ui.data;
    received();
}
LRESULT CALLBACK route(HWND w,UINT m,WPARAM wp,LPARAM lp){
    if(m==WM_PAINT){
        LARGE_INTEGER start,end;
        QueryPerformanceCounter(&start);
        auto r=dispatch(w,m,wp,lp);
        GdiFlush();
        QueryPerformanceCounter(&end);
        durations.push_back(1000.*(end.QuadPart-start.QuadPart)/hz.QuadPart);
        return r;
    }
    if(m==WM_TIMER){
        if(wp==layoutTimer)layouts++;
        if(wp==6)frames++;
        if(wp==92){
            // Change the preview and mock tray without writing preferences.
            ui.style=IconStyle((int(ui.style)+1)%StyleCount);
            tray.update(ui,true);
            repaint();
            cycles++;
            return 0;
        }
        if(wp==91){
            if(IsWindowVisible(w))ShowWindow(w,SW_HIDE);
            else{openPanel(Main);cycles++;finishPoll();}
            return 0;
        }
    }
    if(m==WM_DEVICECHANGE || m==WM_POWERBROADCAST)return 0;
    auto r=dispatch(w,m,wp,lp);
    if(m==WM_TIMER && wp==pollTimer)finishPoll();
    return r;
}
void pump(int ms){
    auto until=GetTickCount64()+ms;
    MSG msg;
    for(;;){
        while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){
            TranslateMessage(&msg); DispatchMessageW(&msg);
        }
        auto now=GetTickCount64();
        if(now>=until)return;
        MsgWaitForMultipleObjectsEx(0,nullptr,DWORD(until-now),QS_ALLINPUT,MWMO_INPUTAVAILABLE);
    }
}
}
int wmain(int argc,wchar_t** argv){
    using namespace Bench;
    if(argc!=4 && argc!=5)return 2;
    if(argc==5)testDpi=UINT(_wtoi(argv[4]));
    if(testDpi<96 || testDpi>288)return 2;
    mode=_wtoi(argv[1]);
    int rounds=_wtoi(argv[2]),secs=_wtoi(argv[3]);
    if(mode<0 || mode>7 || rounds<1 || rounds>100 || secs<1 || secs>3600)return 2;
    SetProcessDPIAware();
    ULONG_PTR token;
    GdiplusStartupInput in;
    assert(GdiplusStartup(&token,&in,nullptr)==Ok);
    QueryPerformanceFrequency(&hz);
    durations.reserve(22000);
    WNDCLASSW cls{};
    cls.hInstance=GetModuleHandleW(nullptr);cls.lpszClassName=L"FangBench";cls.lpfnWndProc=route;
    assert(RegisterClassW(&cls));
    host=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,cls.lpszClassName,L"",WS_POPUP|WS_CLIPCHILDREN,
          -10000,-10000,width,height,nullptr,nullptr,cls.hInstance,nullptr);
    assert(host);
    // Simulate a visible primary bar using a separate window wholly offscreen.
    mockBar=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,L"STATIC",L"",WS_POPUP,
        -11000,-11000,320,48,nullptr,nullptr,cls.hInstance,nullptr);
    mockSlot={-10980,-11000,-10948,-10952};
    SetWindowPos(mockBar,HWND_BOTTOM,0,0,0,0,SWP_NOACTIVATE|SWP_NOMOVE|SWP_NOSIZE|SWP_SHOWWINDOW);
    tray.init(host);
    wake=CreateEventW(nullptr,FALSE,FALSE,nullptr);
    if(mode!=1){
        ui.data.model=DeathAdder;ui.data.level=85;ui.data.x=ui.data.y=800;
        ui.data.hz=1000;ui.data.charging=ui.data.wired=mode==3;
        ui.data.profile=byId(mode==3?L"00c2":L"00c3");
    }
    ui.compact=mode==7;
    if(mode>=2 && mode!=7)openPanel(mode==4?Preferences:mode==6?Appearance:Main);else poll(true);
    finishPoll();
    if(!ui.compact)SetTimer(host,layoutTimer,800,nullptr);
    if(mode==6)SetTimer(host,92,250,nullptr);
    if(mode==5)SetTimer(host,91,300,nullptr);
    printf("systemDpi=%u scale=%.2f mode=%d\n",systemDpi(),ui.scale,mode);
    fflush(stdout);
    for(int i=0;i<rounds;i++){
        pump(secs>=60?30000:5000);
        polls=layouts=frames=cycles=scans=0;durations.clear();
        auto a=sample();
        for(int j=0;j<secs;j+=60){
            pump(min(60,secs-j)*1000);
            auto t=sample();
            printf("sample %d %.3f %.3f %lu %lu %lu\n",min(j+60,secs),t.privateMB,t.working,t.gdi,t.user,t.handles);
            fflush(stdout);
        }
        auto b=sample();
        std::sort(durations.begin(),durations.end());
        auto percentile=[](double p){return durations.empty()?0:durations[size_t(ceil(p*durations.size()))-1];};
        printf("data %d %llu %.5f %.3f %.3f %lu %lu %lu %zu %.4f %.4f %d %d %d %d %d\n",i,b.ms-a.ms,
              (b.cpu-a.cpu)*.01/(b.ms-a.ms),b.privateMB,b.working,b.gdi,b.user,b.handles,durations.size(),
              percentile(.5),percentile(.95),polls,layouts,frames,cycles,scans);
        fflush(stdout);
    }
    ShowWindow(host,SW_HIDE);
    tray.close();DestroyWindow(mockBar);DestroyWindow(host);
    CloseHandle(wake);
    if(inputFont)DeleteObject(inputFont);
    if(editBrush)DeleteObject(editBrush);
#ifdef FT_VERSION
    releaseGraphics();
#endif
    GdiplusShutdown(token);
    return 0;
}
