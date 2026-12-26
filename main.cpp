#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <windowsx.h>
#include <objidl.h>
#include <shellapi.h>
#include <commctrl.h>
#include <dwmapi.h>
#include <algorithm>
using std::max;
using std::min;
#include "mouse.h"
#include "paint.h"
#include "panel.h"

#ifdef PREVIEW
int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR,int){
    english=wcsstr(GetCommandLineW(),L"--english")!=nullptr;
    GdiplusStartupInput input;
    ULONG_PTR token;
    GdiplusStartup(&token,&input,nullptr);
    {
        CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
        Bitmap out((width*2+54)*2,(height+36)*2);
        {Graphics g(&out);g.Clear(Color(0xff090b0f));}
        for(int i=0;i<2;i++){
            Panel panel;
            panel.scale=2;
            panel.data.model=DeathAdder;
            panel.data.level=85;
            panel.data.profile=byId(L"00c3");
            panel.data.hz=1000;
            panel.rate= i==0?500:1000;
            panel.data.x=panel.data.y=800;
            panel.candidate=800;
            if(i==1)panel.page=Preferences;
            panel.login=true;
            GetLocalTime(&panel.time);
            Bitmap pic(width*2,height*2);
            {Graphics g(&pic);panel.draw(g);}
            Graphics g(&out);
            int x=36+i*(width+18)*2;
            GraphicsPath clip;
            roundRect(clip,x,36,width*2,height*2,20);
            g.SetClip(&clip);
            g.DrawImage(&pic,x,36);
        }
        out.Save(L"preview.png",&png,nullptr);
    }
    GdiplusShutdown(token);
    return 0;
}
#else
#include "runtime.h"
#endif

