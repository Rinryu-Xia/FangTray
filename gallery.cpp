// Deterministic synthetic review images. No device access or registry writes.
#define PREVIEW
#define wWinMain unusedPreview
#include "main.cpp"
#undef wWinMain
#include "tray.h"
#include "render.h"
#include <cstdio>
const CLSID pngEncoder={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
Panel demo(int scene,float scale){
    Panel p;
    p.scale=scale;
    p.data.model=DeathAdder;
    p.data.profile=byId(L"00c3");
    p.data.hz=1000;p.rate=1000;
    p.data.x=p.data.y=p.candidate=800;
    p.data.level=85;
    p.data.detected=(1<<DeathAdder)|(1<<Viper);
    p.time.wHour=20;p.time.wMinute=16;p.time.wSecond=8;
    p.login=true;
    if(scene==1 || scene==3 || scene==4){
        p.data.wired=true;p.data.charging=true;p.data.profile=byId(L"00c2");
        p.motion.enabled=scene!=3;
        if(scene==4)p.data.level=0;
    }
    if(scene==0){p.rate=500;p.data.model=V3Pro;p.data.profile=byId(L"00c1");p.data.level=72;}
    if(scene==2)p.page=Preferences;
    if(scene==5)p.data.level=100;
    if(scene==6)p.data.level=9;
    if(scene==7){
        p.data.profile=byId(L"00b2");p.data.model=DAV3;
        p.data.wired=true;p.data.level=-1;p.rate=p.data.hz=8000;
    }
    if(scene==8){
        p.data={};p.data.model=DAV2X;p.data.bluetooth=true;p.data.level=72;
    }
    if(scene==9)p.data={};
    if(scene==10){p.data.level=-1;p.data.model=MiniSE;p.data.profile=byId(L"009f");}
    if(scene==11)p.page=Devices;
    if(scene==12)p.rate=1000;
    p.motion.sync(1000,true,p.page==Main,p.data);
    return p;
}
void montage(const wchar_t* dest,int count,int cols,float s,const int* scenes,bool phases=false){
    int w=int(width*s+.5f),h=int(height*s+.5f),gap=int(16*s);
    Bitmap out(cols*(w+gap)+gap,(count/cols)*(h+gap)+gap);
    {
        Graphics g(&out);g.Clear(Color(0xff080b0f));
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        for(int i=0;i<count;i++){
            int x=gap+(i%cols)*(w+gap),y=gap+(i/cols)*(h+gap);
            Panel p=demo(scenes[i],s);
            Surface tile(w,h);
            renderer.dirty=true;
            if(!renderer.prepare(p,w,h))exit(3);
            renderer.present(tile.memory,RECT{0,0,w,h},p,p.motion.sample(1000+(phases?600*i:600)));
            GdiFlush();
            Bitmap b(w,h,w*4,PixelFormat32bppRGB,tile.pixels);
            g.SetInterpolationMode(InterpolationModeNearestNeighbor);
            auto state=g.Save();
            GraphicsPath clip;
            roundRect(clip,x,y,w,h,13*s);
            g.SetClip(&clip);
            g.DrawImage(&b,x,y,w,h);
            g.Restore(state);
            Pen edge(0xff30383f,1.f);
            g.DrawPath(&edge,&clip);
        }
    }
    if(out.Save(dest,&pngEncoder,nullptr)!=Ok)exit(2);
}
// Use the exact wide and compact paths used by the live tray.
void trayPreview(){
    Bitmap output(536,82,PixelFormat32bppARGB);
    {
        Graphics g(&output);
        g.Clear(Color(0u));
        Canvas canvas(g,1);
        for(int side=0;side<2;side++){
            const bool white=side==0;
            int left=side*274;
            canvas.box(left+1,1,260,80,16,white?0xff171e24:0xffe6ecf0,0xff47505a);
            for(int n=0;n<3;n++){
                int h=32,w=n==2?32:64;
                Surface icon(w,h);
                if(!icon.pixels)exit(3);
                Bitmap pic(w,h,w*4,PixelFormat32bppPARGB,icon.pixels);
                {
                    Graphics ink(&pic);
                    ink.Clear(Color(0u));
                    trayArt(ink,h,n!=2,white,demo(n==1?1:0,1).data);
                }
                if(!white)blackEdge(icon.pixels,w,h);
                g.DrawImage(&pic,left+21+n*92,25,w,h);
                if(n!=2)canvas.stroke(left+99+n*92,26,left+99+n*92,56,white?0xff39444e:0xffbcc6cc,1);
            }
        }
    }
    if(output.Save(L"tray.png",&pngEncoder,nullptr)!=Ok)exit(2);
}
int wmain(int argc,wchar_t**argv){
    GdiplusStartupInput in; ULONG_PTR token;
    if(GdiplusStartup(&token,&in,nullptr)!=Ok)return 1;
    trayPreview();
    int trio[]={0,1,2},stages[]={1,1,1,1},states[]={12,1,2,3,4,5,6,7,8,9,10,11};
    for(int lang=0;lang<2;lang++){
        english=lang!=0;
        wchar_t path[128];
        const wchar_t* locale=english?L"en":L"cn";
        StringCchPrintfW(path,128,L"preview-%ls.png",locale);
        montage(path,3,3,1.25f,trio);
        if(argc==1)continue;
        StringCchPrintfW(path,128,L"phases-%ls.png",locale);
        montage(path,4,4,1,stages,true);
        for(int percent:{100,125,150,200}){
            StringCchPrintfW(path,128,L"states-%ls-%d.png",locale,percent);
            montage(path,12,4,percent/100.f,states);
        }
        // Capture the actual backbuffer compositor, not a crossfade of stills.
        if(!wcscmp(argv[1],L"--video")){
            StringCchPrintfW(path,128,L"motion-%ls.bgra",locale);
            FILE* raw=_wfopen(path,L"wb");
            if(!raw)return 2;
            Panel p=demo(1,1.5f);
            Surface dc(576,772);
            renderer.dirty=true;
            if(!renderer.prepare(p,576,772))return 3;
            for(int frame=0;frame<216;frame++){
                RECT rc=frame?RECT{38,82,538,304}:RECT{0,0,576,772};
                renderer.present(dc.memory,rc,p,p.motion.sample(1000+frame*1000/30));
                GdiFlush();
                if(fwrite(dc.pixels,576*4,772,raw)!=772)return 4;
            }
            fclose(raw);
        }
    }
    releaseGraphics();
    GdiplusShutdown(token);
    return 0;
}
