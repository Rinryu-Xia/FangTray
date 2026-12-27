#pragma once
// Store only pixels under the advancing charging arc. Each phase is blended
// from the original opaque DIB, so dropped frames cannot leave a trail.
struct ChargeLayer {
    struct Sample {unsigned index;DWORD original;WORD phase;BYTE opacity;};
    Sample* samples=nullptr;
    int used=0;
    // Each active arc spans about 5.3 of these 64 equal sectors.
    int sector[65]{};
    static constexpr int tailLength=5400;
    float previous=-1,previousPulse=-1;
    // Half the tail spans 0.259 radians. A 23-unit radius covers both
    // antialiased edges, including the head and the 0/360 degree seam.
    static Box bounds(float phase){
        float a=phase*6.2831853f-1.8297f;
        return {int(282+69*cosf(a))-23,int(128+69*sinf(a))-23,47,47};
    }
    static Box damage(float last,float next){
        Box a=bounds(last),b=bounds(next);
        int x=min(a.x,b.x),y=min(a.y,b.y);
        return {x,y,max(a.x,b.x)+a.w-x,max(a.y,b.y)+a.h-y};
    }
    void release(){
        if(samples)HeapFree(GetProcessHeap(),0,samples);
        samples=nullptr;used=0;previous=-1;
    }
    ~ChargeLayer(){release();}
    void build(Surface& dst,float scale){
        // The outer ring has radius 69 and total width 4.5 logical pixels.
        const int capacity=int(2450*scale*scale+512);
        samples=static_cast<Sample*>(HeapAlloc(GetProcessHeap(),0,sizeof(Sample)*capacity));
        if(!samples)return;
        DWORD* pixels=reinterpret_cast<DWORD*>(dst.pixels);
        for(int y=int(56*scale);y<min(dst.h,int(201*scale));y++){
            float dy=(y+.5f)/scale-128.f;
            for(int x=int(210*scale);x<min(dst.w,int(355*scale));x++){
                float dx=(x+.5f)/scale-282.f;
                float d2=dx*dx+dy*dy;
                if(d2<4455 || d2>5077)continue;
                float distance=fabsf(sqrtf(d2)-69.f);
                float weight=max(0.f,1.f-distance*.45f);
                if(!weight || used>=capacity)continue;
                unsigned index=y*dst.w+x;
                WORD phase=WORD(int(atan2f(dy,dx)*10430.378f)+16384);
                samples[used++]={index,pixels[index],phase,BYTE(weight*255)};
            }
        }
        // Group in place once per charge level/scale, without a second DIB.
        std::fill_n(sector,65,0);
        for(int i=0;i<used;i++)++sector[1+(samples[i].phase>>10)];
        int next[64];
        for(int k=0;k<64;k++){
            next[k]=sector[k];
            sector[k+1]+=sector[k];
        }
        for(int k=0;k<64;k++){
            while(next[k]<sector[k+1]){
                auto& s=samples[next[k]];
                int dest=s.phase>>10;
                if(dest==k)++next[k];
                else std::swap(s,samples[next[dest]++]);
            }
        }
    }
    template<class Visit> void arc(WORD angle,Visit visit)const{
        int first=WORD(angle-tailLength+1)>>10;
        int last=angle>>10;
        for(int k=first;;k=(k+1)&63){
            for(int i=sector[k];i<sector[k+1];i++){
                const auto& s=samples[i];
                int tail=WORD(angle-s.phase);
                if(tail<tailLength)visit(s,tail);
            }
            if(k==last)break;
        }
    }
    void apply(Surface& dst,float scale,const MotionFrame& f){
        if(!f.charging && !samples)return;
        if(f.charging && previous==f.orbit && previousPulse==f.pulse)return;
        GdiFlush();
        if(!samples)build(dst,scale);
        if(!samples)return;
        DWORD* pixels=reinterpret_cast<DWORD*>(dst.pixels);
        const WORD angle=WORD(int(f.orbit*65536.f));
        if(previous>=0){
            arc(WORD(int(previous*65536.f)),[&](const Sample& s,int){
                if(!f.charging || WORD(angle-s.phase)>=tailLength)pixels[s.index]=s.original;
            });
        }
        if(!f.charging){release();return;}
        const int head=360+int(f.pulse*280);
        arc(angle,[&](const Sample& s,int tail){
            DWORD old=s.original;
            int alpha=s.opacity*(tailLength-tail)/tailLength;
            DWORD tint=tail<head?0xf0fff9:0x5cf8cc;
            constexpr DWORD rb=0xff00ff,g=0xff00;
            DWORD blendRB=((old&rb)*(256-alpha)+(tint&rb)*alpha)>>8;
            DWORD blendG=((old&g)*(256-alpha)+(tint&g)*alpha)>>8;
            pixels[s.index]=(old&0xff000000)|(blendRB&rb)|(blendG&g);
        });
        previous=f.orbit;previousPulse=f.pulse;
    }
};
// A small cache key covers every value used by the battery illustration.
// Hover, selection and the edit caret do not affect it.
struct HeroKey {
    Model model;
    int level,hz;
    bool wired,charging,bluetooth,powered,online,en;
    explicit HeroKey(const Reading& d={}):model(d.model),level(d.level),hz(d.hz),
        wired(d.wired),charging(d.charging),bluetooth(d.bluetooth),powered(d.powered()),online(d.online()),en(english){}
    bool same(const HeroKey& k)const{
        return model==k.model && level==k.level && hz==k.hz && wired==k.wired &&
            charging==k.charging && bluetooth==k.bluetooth && powered==k.powered && online==k.online && en==k.en;
    }
};
struct BodyKey {
    int x,y,rate,candidate,undo,focus;
    bool editing,writing,writingRate,readOnly;
    const Profile* profile;
    explicit BodyKey(const Panel& p):x(p.data.x),y(p.data.y),rate(p.rate),candidate(p.candidate),
        undo(p.undo),focus(p.focus),editing(p.edit && GetFocus()==p.edit),writing(p.writing),
        writingRate(p.writingRate),readOnly(p.data.readOnly()),profile(p.data.profile){}
    bool same(const BodyKey& k)const{
        return x==k.x && y==k.y && rate==k.rate && candidate==k.candidate && undo==k.undo &&
            focus==k.focus && editing==k.editing && writing==k.writing && writingRate==k.writingRate &&
            readOnly==k.readOnly && profile==k.profile;
    }
};
struct PanelRenderer {
    Surface base,band;
    ChargeLayer charge;
    HeroKey hero;
    BodyKey body{Panel{}};
    Control saved[24]{};
    int savedCount=0;
    float heroScale=0,styleScale=0;
    IconStyle lastStyle=SystemInk;
    bool lastWhite=true,lastCompact=false,lastEnglish=false;
    bool dirty=true,footer=false;
    // A cached main body already covers the other fields used by foot().
    // Do not redraw an unchanged time after a rapid reopen.
    static int plainTime(const Panel& p){
        if(p.refreshing || p.error || *p.message)return -1;
        return p.time.wHour*3600+p.time.wMinute*60+p.time.wSecond;
    }
    int drawnTime=-1;
    unsigned builds=0,patches=0,footers=0,heroes=0;
    void release(){
        charge.release();base.release();band.release();fonts.clear();
        dirty=true;footer=false;heroScale=styleScale=0;
    }
    bool prepare(Panel& p,int w,int h){
        if(base.w!=w || base.h!=h){dirty=true;heroScale=styleScale=0;charge.release();}
        if(!base.ensure(w,h))return false;
        if(dirty && p.page==Appearance && styleScale==p.scale && p.count &&
                !p.focus && lastWhite==p.white && lastCompact==p.compact && lastEnglish==english){
            if(lastStyle!=p.style){
                Graphics g(base.memory);
                Canvas c(g,p.scale);
                p.styleRow(c,lastStyle,false);
                p.styleRow(c,p.style,false);
                lastStyle=p.style;
                ++patches;
            }
            dirty=footer=false;
        }
        if(dirty){
            styleScale=p.page==Appearance && !p.focus?p.scale:0;
            if(styleScale){
                lastStyle=p.style;lastWhite=p.white;lastCompact=p.compact;lastEnglish=english;
            }
            HeroKey next(p.data);
            bool keep=p.page==Main && heroScale==p.scale && hero.same(next);
            if(!keep){charge.release();if(p.page==Main)++heroes;}
            hero=next;
            heroScale=p.page==Main?p.scale:0;
            const BodyKey nextBody(p);
            if(keep && body.same(nextBody)){
                p.count=savedCount;
                std::copy_n(saved,savedCount,p.controls);
                footer=drawnTime<0 || drawnTime!=plainTime(p);
            }else{
                Graphics g(base.memory);
                p.draw(g,keep);
                if(p.page==Main){
                    static_assert(_countof(saved)==_countof(p.controls));
                    drawnTime=plainTime(p);
                    body=nextBody;savedCount=p.count;
                    std::copy_n(p.controls,p.count,saved);
                }
                footer=false;
                ++builds;
            }
            dirty=false;
        }
        if(footer){
            Graphics g(base.memory);
            Canvas c(g,p.scale);
            SolidBrush clear(bg);
            g.FillRectangle(&clear,0,459,width,height-459);
            p.foot(c,false);
            if(p.focus==Refresh)c.box(324,469,38,34,7,0,mint);
            drawnTime=plainTime(p);
            footer=false;
            ++footers;
        }
        return true;
    }
    void present(HDC dc,RECT damage,Panel& p,const MotionFrame& frame){
        const int x=damage.left,w=damage.right-x;
        if(w<1 || damage.bottom<=damage.top)return;
        charge.apply(base,p.scale,frame);
        const int stride=int(50*p.scale+.5f);
        // Skip scratch allocation and GDI+ entirely for charging-only frames.
        auto hasEffect=[&](int top,int bottom){
            if(frame.confirm>0 && top<499*p.scale && bottom>473*p.scale)return true;
            if(!p.hover && !p.down)return false;
            for(int i=0;i<p.count;i++){
                auto id=p.controls[i].action;
                if(id==Input || (id!=p.hover && id!=p.down))continue;
                Box b=p.controls[i].area;
                if(top<(b.y+b.h)*p.scale && bottom>b.y*p.scale &&
                    x<(b.x+b.w)*p.scale && damage.right>b.x*p.scale)return true;
            }
            return false;
        };
        if(!hasEffect(damage.top,damage.bottom) || !band.ensure(base.w,stride)){
            BitBlt(dc,x,damage.top,w,damage.bottom-damage.top,base.memory,x,damage.top,SRCCOPY);
            return;
        }
        for(int y=damage.top;y<damage.bottom;y+=stride){
            int h=min(stride,int(damage.bottom-y));
            if(!hasEffect(y,y+h)){
                BitBlt(dc,x,y,w,h,base.memory,x,y,SRCCOPY);
                continue;
            }
            BitBlt(band.memory,x,0,w,h,base.memory,x,y,SRCCOPY);
            {
                Graphics g(band.memory);
                g.TranslateTransform(0.f,float(-y));
                Canvas c(g,p.scale);
                p.effects(c,frame);
            }
            BitBlt(dc,x,y,w,h,band.memory,x,0,SRCCOPY);
            ++patches;
        }
    }
};
inline PanelRenderer renderer;
inline void releaseGraphics(){renderer.release();}
