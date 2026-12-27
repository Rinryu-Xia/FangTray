#pragma once
#include <gdiplus.h>
#include <cmath>
using namespace Gdiplus;
constexpr ARGB bg=0xff101419, plane=0xff1c232b, lineColor=0xff29333c, bright=0xfff3f6fa,
    secondary=0xffbdc7d3, faint=0xffa6b1be, mint=0xff79efc8, active=0xff193931, warning=0xffffb57f;
struct Box {
    int x,y,w,h;
    bool hit(int a,int b)const{return a>=x && b>=y && a<x+w && b<y+h;}
};
void roundRect(GraphicsPath& p,float x,float y,float w,float h,float r){
    float d=r*2;
    p.AddArc(x,y,d,d,180.f,90.f);
    p.AddArc(x+w-d,y,d,d,270.f,90.f);
    p.AddArc(x+w-d,y+h-d,d,d,0.f,90.f);
    p.AddArc(x,y+h-d,d,d,90.f,90.f);
    p.CloseFigure();
}
// Fixed-size UI-thread font pool, explicitly cleared before GDI+ shuts down.
struct FontPool {
    Font* display[3]{};
    Font* number(int size){
        const int i=size==61?0:size==36?1:2;
        if(!display[i]){
            display[i]=new Font(i==2?L"Segoe UI":L"Segoe UI Semibold",float(size),FontStyleRegular,UnitPixel);
            created++;
        }
        return display[i];
    }
    struct Entry {int style=0,size=0;HFONT font=nullptr;} slots[24]{};
    int count=0,created=0;
    HFONT get(int size,bool heavy,bool latin){
        int key=int(latin)*2+int(heavy);
        for(int i=0;i<count;i++)if(slots[i].size==size && slots[i].style==key)return slots[i].font;
        const int n=count<24?count++:23;
        if(slots[n].font)DeleteObject(slots[n].font);
        slots[n]={key,size,CreateFontW(-size,0,0,0,heavy?(latin?FW_SEMIBOLD:FW_BOLD):FW_NORMAL,
            FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_TT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,
            DEFAULT_PITCH,latin?L"Segoe UI":L"Microsoft YaHei UI")};
        created++;
        return slots[n].font;
    }
    void clear(){
        for(auto& f:display){delete f;f=nullptr;}
        for(auto& slot:slots){if(slot.font)DeleteObject(slot.font);slot={};}
        count=0;
    }
};
inline FontPool fonts;
enum class Glyph {Aim,Wave,Mouse,Palette,Grid,Spark,Battery,Power,Globe,Radio,Usb,Bluetooth,Clock,Check,Close};
struct Canvas {
    Graphics& g;
    float density;
    Canvas(Graphics& graphics,float scale):g(graphics),density(scale){
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
        g.SetPixelOffsetMode(PixelOffsetModeHalf);
        g.ScaleTransform(scale,scale);
    }
    void box(float x,float y,float w,float h,float r,ARGB fill,ARGB edge=0){
        GraphicsPath p;
        roundRect(p,x,y,w,h,r);
        if(fill){SolidBrush b(fill);g.FillPath(&b,&p);}
        if(edge){Pen pen(edge,1);g.DrawPath(&pen,&p);}
    }
    void circle(float x,float y,float radius,ARGB fill){
        SolidBrush b(fill);
        g.FillEllipse(&b,x-radius,y-radius,2*radius,2*radius);
    }
    void stroke(float x,float y,float a,float b,ARGB c,float thickness=1.4f){
        Pen pen(c,thickness);
        pen.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
        g.DrawLine(&pen,x,y,a,b);
    }
    void text(const wchar_t* value,Box rect,float size,ARGB color,int align=0,bool heavy=false,bool latin=false){
        if(latin && (size==61 || size==36 || size==24)){
            auto* font=fonts.number(int(size));
            if(!font)return;
            StringFormat format(StringFormat::GenericTypographic());
            format.SetFormatFlags(StringFormatFlagsNoWrap);
            format.SetLineAlignment(StringAlignmentCenter);
            SolidBrush brush(color);
            g.DrawString(value,-1,font,RectF(rect.x,rect.y,rect.w,rect.h),&format,&brush);
            return;
        }
        // Draw into the opaque DIB at integer device coordinates. Never scale
        // already-rasterized text, including on fractional-DPI monitors.
        const auto px=[&](float n){return int(n*density+.5f);};
        HFONT font=fonts.get(px(max(13.f,size)),heavy,latin || english);
        if(!font)return;
        HDC dc=g.GetHDC();
        if(!dc)return;
        int saved=SaveDC(dc);
        if(saved){
            SelectObject(dc,font);
            SetBkMode(dc,TRANSPARENT);
            SetTextColor(dc,RGB((color>>16)&255,(color>>8)&255,color&255));
            RECT r{px(rect.x),px(rect.y),px(rect.x+rect.w),px(rect.y+rect.h)};
            UINT flags=DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX|DT_END_ELLIPSIS;
            DrawTextW(dc,value,-1,&r,flags|(align==1?DT_CENTER:align==2?DT_RIGHT:DT_LEFT));
            RestoreDC(dc,saved);
        }
        g.ReleaseHDC(dc);
    }
    void arrow(float x,float y,int direction,ARGB color){
        if(direction==0){
            stroke(x-4,y-2,x,y+2,color);
            stroke(x,y+2,x+4,y-2,color);
        }else{
            stroke(x-direction*2,y-4,x+direction*2,y,color);
            stroke(x+direction*2,y,x-direction*2,y+4,color);
        }
    }
    void refresh(float x,float y,ARGB c){
        Pen p(c,1.5f);
        g.DrawArc(&p,x-6,y-6,12.f,12.f,10.f,301.f);
        stroke(x+5,y-7,x+5,y-3,c);
        stroke(x+1,y-3,x+5,y-3,c);
    }
    void gear(float x,float y,ARGB c){
        Pen p(c,1.45f);
        g.DrawEllipse(&p,x-3,y-3,6.f,6.f);
        GraphicsPath path;
        for(int i=0;i<32;i++){
            float a=i*.19634954f+.09817477f;
            float r=(i%4==0 || i%4==3)?9:7;
            PointF q(x+cosf(a)*r,y+sinf(a)*r);
            if(i) {PointF last;path.GetLastPoint(&last);path.AddLine(last,q);}
            else path.AddLine(q,q);
        }
        path.CloseFigure();
        p.SetLineJoin(LineJoinRound);
        g.DrawPath(&p,&path);
    }
    void lightning(float x,float y,ARGB c){
        PointF points[]={{x+7,y},{x,y+8},{x+4,y+8},{x+3,y+14},{x+10,y+5},{x+6,y+5}};
        SolidBrush b(c);
        g.FillPolygon(&b,points,6);
    }
    void glyph(Glyph id,float x,float y,ARGB ink){
        auto saved=g.Save();
        g.TranslateTransform(x,y);
        Pen pen(ink,1.45f);
        pen.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
        auto line=[&](float a,float b,float u,float v){g.DrawLine(&pen,a,b,u,v);};
        auto ring=[&](float r){g.DrawEllipse(&pen,-r,-r,r*2,r*2);};
        switch(id){
        case Glyph::Aim:
            ring(6);circle(0,0,1.7f,ink);
            line(-8,0,-5,0);line(5,0,8,0);line(0,-8,0,-5);line(0,5,0,8);
            break;
        case Glyph::Wave:{
            PointF pts[]={{-8,0},{-5,0},{-3,-6},{1,6},{4,-2},{5,0},{8,0}};
            pen.SetLineJoin(LineJoinRound);g.DrawLines(&pen,pts,7);break;
        }
        case Glyph::Mouse:
            box(-5.3f,-7.7f,10.6f,15.4f,5,0,ink);line(0,-4.8f,0,-2);break;
        case Glyph::Palette:
            ring(7);g.DrawArc(&pen,-4,-4,8,8,90,180);line(0,-6.5f,0,6.5f);break;
        case Glyph::Grid:
            for(int a:{-7,1})for(int b:{-7,1})box(a,b,6,6,1.5f,0,ink);
            break;
        case Glyph::Spark:{
            PointF pts[]={{0,-7},{1.8f,-1.8f},{7,0},{1.8f,1.8f},{0,7},{-1.8f,1.8f},{-7,0},{-1.8f,-1.8f}};
            pen.SetLineJoin(LineJoinRound);g.DrawPolygon(&pen,pts,8);line(5,-7,5,-4);line(3.5f,-5.5f,6.5f,-5.5f);break;
        }
        case Glyph::Battery:
            box(-8,-4.5f,14,9,2,0,ink);line(8,-1.5f,8,1.5f);box(-6,-2.5f,3,5,.8f,ink);break;
        case Glyph::Power:
            g.DrawArc(&pen,-6,-6,12,12,-55,290);line(0,-8,0,0);break;
        case Glyph::Globe:
            ring(7);g.DrawEllipse(&pen,-3,-7,6,14);line(-7,0,7,0);break;
        case Glyph::Radio:
            for(float r:{6.f,10.f})g.DrawArc(&pen,-r,5-r,r*2,r*2,223.f,94.f);
            circle(0,4.5f,1.7f,ink);break;
        case Glyph::Usb:
            line(-3,-7,-3,-4);line(3,-7,3,-4);box(-5,-4,10,7,2,0,ink);line(0,3,0,7);break;
        case Glyph::Bluetooth:{
            PointF pts[]={{-5,-4},{4,4},{0,8},{0,-8},{4,-4},{-5,4}};
            g.DrawLines(&pen,pts,6);break;
        }
        case Glyph::Clock:
            ring(6.4f);line(0,-3.3f,0,0);line(0,0,3,1.5f);break;
        case Glyph::Check:line(-5,0,-1,4);line(-1,4,6,-4);break;
        case Glyph::Close:line(-4,-4,4,4);line(-4,4,4,-4);break;
        }
        g.Restore(saved);
    }
    // The active arc always uses device data. The separate charging orbit
    // is composited from the bitmap by PanelRenderer.
    void mouse(const Reading& s,ARGB accent){
        auto saved=g.Save();
        g.TranslateTransform(282,128);
        g.ScaleTransform(.875f,.875f);
        for(int i=18;i>0;i--)circle(0,0,20+i*3.2f,(accent&0xffffff)|0x04000000);
        for(int i=0;i<=56;i++){
            float a=(130+i*5)*.0174532925f;
            float r=i%4==0?76:73;
            stroke(cosf(a)*70,sinf(a)*70,cosf(a)*r,sinf(a)*r,
                i%4==0?0xff73948e:0xff45615f,1);
        }
        Pen arc(0xff344949,3.3f);
        arc.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
        g.DrawArc(&arc,-64,-64,128,128,130,280);
        if(s.level>0){
            const float sweep=2.8f*s.level;
            const float angle=(130+sweep)*.0174532925f;
            float tx=64*cosf(angle),ty=64*sinf(angle);
            arc.SetColor((accent&0xffffff)|0x18000000);
            arc.SetWidth(7.f);
            g.DrawArc(&arc,-64.f,-64.f,128.f,128.f,130.f,sweep);
            arc.SetColor(accent);arc.SetWidth(3.3f);
            g.DrawArc(&arc,-64.f,-64.f,128.f,128.f,130.f,sweep);
            circle(tx,ty,5,(accent&0xffffff)|0x44000000);
            circle(tx,ty,3,accent);circle(tx,ty,1.7f,bright);
        }
        g.RotateTransform(18);
        bool ergonomic=s.model==DeathAdder || s.model>=DAElite;
        float left=ergonomic?-29.f:-25.f;
        GraphicsPath shell;
        shell.AddBezier(-2.f,-51.f,-19.f,-51.f,left,-47.f,left,-20.f);
        if(ergonomic){
            shell.AddBezier(left,-20.f,-26.f,5.f,-32.f,23.f,-22.f,39.f);
            shell.AddBezier(-22,39,-13,54,17,51,25,34);
            shell.AddBezier(25,34,31,18,21,2,26,-20);
        }else{
            shell.AddBezier(left,-20.f,-24.f,4.f,-31.f,18.f,-23.f,36.f);
            shell.AddBezier(-23,36,-16,54,16,54,23,36);
            shell.AddBezier(23,36,31,18,24,4,26,-20);
        }
        shell.AddBezier(26,-20,29,-47,18,-51,-2,-51);
        shell.CloseFigure();
        auto dark=g.Save();
        g.TranslateTransform(4,5);
        for(int i=10;i>0;i-=2){
            Pen shadow(0x24000000,float(i));
            g.DrawPath(&shadow,&shell);
        }
        g.Restore(dark);
        LinearGradientBrush body(PointF(-32,-8),PointF(35,5),Color(0xff1c2025),Color(0xff13151a));
        Color stops[]={Color(0xff20232a),Color(0xff626b75),Color(0xff353c45),Color(0xff191e24),Color(0xff090e13)};
        float offsets[]={0,.16f,.55f,.92f,1};
        body.SetInterpolationColors(stops,offsets,5);
        g.FillPath(&body,&shell);
        auto clip=g.Save();
        g.SetClip(&shell);
        LinearGradientBrush keys(PointF(-18,-63),PointF(10,0),Color(0xff8b96a1),Color(0xff242b32));
        g.FillRectangle(&keys,-29,-55,58,43);
        stroke(-29,-11,29,-11,0x41788388,.65f);
        stroke(-29,-12,29,-12,0xff0c0f13,1.1f);
        stroke(0,-52,0,-13,0xff101217,1.3f);
        box(-6,-42,12,29,5,0xff15181d,0xff5b6067);
        box(-3.7f,-39,7.4f,16,3.4f,0xff30343a,0xff080b10);
        for(int k=-37;k<=-25;k+=2)stroke(-2,k,2,k,0xff72767b,.65f);
        stroke(-18,-49,-22,-21,0x51ffffff,.7f);
        stroke(-21,2,-23,25,0x4a959fad,.8f);
        Pen bevel(0x46ffffff,.65f);
        g.DrawArc(&bevel,-22,-43,36,25,205,64);
        g.Restore(clip);
        LinearGradientBrush edge(PointF(-27,-41),PointF(20,45),Color(0xdaaebbc8),Color(0x46283238));
        Pen rim(&edge,1);
        g.DrawPath(&rim,&shell);
        for(int i=0;i<2;i++)box(left+.5f,-14+i*13,3.2f,11,1.5f,0xff171b21,0xff545962);
        g.Restore(saved);
    }
};

enum IconStyle { SystemInk, Soft, Crisp, Pixel, Capsule, StyleCount };
inline const wchar_t* styleName(IconStyle style){
    switch(style){
    case SystemInk:return tr(L"系统",L"System");
    case Soft:return tr(L"A   圆润",L"A   Soft");
    case Crisp:return tr(L"B   清晰",L"B   Crisp");
    case Pixel:return tr(L"C   像素",L"C   Pixel");
    default:return tr(L"D   高对比",L"D   Contrast");
    }
}

// Hand-fitted 5 x 7 numerals. Round both cell edges to device pixels so
// adjacent cells never produce a transparent seam on fractional scales.
void pixelNumber(Graphics& g,int number,float x,float y,float w,float h,ARGB ink,float scale){
    static constexpr BYTE rows[10][7]={
        {14,17,17,17,17,17,14},{2,6,2,2,2,2,7},{14,17,1,2,4,8,31},
        {30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},
        {14,16,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},{14,17,17,15,1,1,14}
    };
    const int digits=number==100?3:number<10?1:2;
    int logical=digits==3?15:digits*6-1;
    float step=min(w/logical,h/7);
    x+=(w-logical*step)*.5f;
    y+=(h-step*7)*.5f;
    auto px=[=](float a){return roundf(a*scale)/scale;};
    auto state=g.Save();
    g.SetSmoothingMode(SmoothingModeNone);
    SolidBrush b(ink);
    int left=0;
    for(int n=0;n<digits;n++){
        int digit=number/(digits-n==3?100:digits-n==2?10:1)%10;
        const int cut=digits==3 && n==0?2:0;
        for(int row=0;row<7;row++)for(int col=cut;col<5;col++){
            if(!(rows[digit][row]&(16>>col)))continue;
            float a=x+(left+col-cut)*step,t=y+row*step;
            g.FillRectangle(&b,px(a),px(t),px(a+step)-px(a),px(t+step)-px(t));
        }
        left+=6-cut;
    }
    g.Restore(state);
}

// Condensed numerals with a full-height stem and open counters. All digits
// share one physical baseline. The '1' in 100 has its own narrower advance.
void crispNumber(Graphics& g,int number,float x,float y,float w,float h,ARGB ink,float scale,bool systemInk){
    int count=number==100?3:number<10?1:2;
    float advance=count==3?5.f:count==2?6.f:6.5f;
    float total=advance*count+(count-1)-(count==3?2:0);
    float sx=min(1.15f,w/total);
    auto px=[=](float a){return roundf(a*scale)/scale;};
    float left=x+(w-total*sx)*.5f;
    for(int i=0;i<count;i++){
        int d=number/(count-i==3?100:count-i==2?10:1)%10;
        float span=(advance-(count==3 && !i?2:0))*sx;
        float weight=systemInk?max(1.f,roundf(scale))/scale:min(h*.18f,count==3?1.55f:1.7f);
        float l=px(left)+weight/2,r=px(left+span)-weight/2,t=px(y)+weight/2,b=px(y+h)-weight/2;
        float cx=(l+r)/2,cy=(t+b)/2;
        if(systemInk)cy=px(cy-weight*.5f)+weight*.5f;
        GraphicsPath shape;
        if(!d)roundRect(shape,l,t,r-l,b-t,(r-l)*.49f);
        if(d==1){
            if(count==3){shape.AddLine(l,t+1,r,t);shape.AddLine(r,t,r,b);}
            else{float stem=systemInk?px(cx-.5f*weight)+weight*.5f:cx+.4f;
                shape.AddLine(l+.6f,t+1.6f,stem,t);shape.AddLine(stem,t,stem,b);
                shape.StartFigure();shape.AddLine(l+.35f,b,r-.35f,b);}
        }
        if(d==2){
            shape.AddBezier(l,t+1.3f,l+.7f,t-.9f,r,t-.7f,r,t+1.5f);
            shape.AddBezier(r,t+1.5f,r,cy,cx,cy+.8f,l,b);
            shape.AddLine(l,b,r,b);
        }
        if(d==3){
            shape.AddBezier(l,t+.55f,r-.6f,t-1.f,r+2.f,cy-.6f,cx-.35f,cy);
            shape.AddBezier(cx-.35f,cy,r+2.4f,cy+.1f,r+.1f,b+1.f,l,b-.45f);
        }
        if(d==4){
            float rx=systemInk?r-1.f/scale:r-.7f;
            shape.AddLine(rx,b,rx,t);shape.AddLine(rx,t,l,cy+1.25f);shape.AddLine(l,cy+1.25f,r+.3f,cy+1.25f);
        }
        if(d==5){
            float offset=systemInk?0.f:.35f;
            shape.AddLine(r,t,l+offset,t);shape.AddLine(l+offset,t,l,cy-.65f);
            shape.AddBezier(l,cy-.65f,r+1.5f,cy-2.f,r+1.5f,b+1.6f,l,b-.35f);
        }
        GraphicsState rotation=0;
        if(d==6 || d==9){
            if(d==9){rotation=g.Save();g.TranslateTransform(cx,cy);g.RotateTransform(180);g.TranslateTransform(-cx,-cy);}
            shape.AddBezier(r-.4f,t,l+.75f,t-.4f,l,t+2.f,l,cy+1.f);
            shape.AddBezier(l,cy+1.f,l,b+.8f,r,b+.8f,r,cy+1.6f);
            shape.AddBezier(r,cy+1.6f,r,cy-1.3f,l+.5f,cy-1.1f,l,cy+1.f);
        }
        if(d==7){shape.AddLine(l,t,r,t);shape.AddLine(r,t,l+.85f,b);}
        if(d==8){
            shape.AddEllipse(l+.15f,t,r-l-.3f,cy-t-.1f);
            shape.StartFigure();shape.AddEllipse(l,cy,r-l,b-cy);
        }
        Pen pen(ink,weight);
        pen.SetLineJoin(LineJoinRound);
        pen.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
        g.DrawPath(&pen,&shape);
        if(d==9)g.Restore(rotation);
        left+=span+sx;
    }
}

// Render in logical units on a premultiplied DIB. No opposite-color edge.
void trayArt(Graphics& g,int pixels,bool wide,bool white,const Reading& s,IconStyle style=SystemInk){
    auto state=g.Save();
    const float scale=pixels/16.f;
    Canvas a(g,scale);
    ARGB ink=white?0xffffffff:0xff000000;
    const bool charge=s.charging;
    const bool plate=style==Capsule;
    const bool native=style==SystemInk;
    auto px=[=](float value){return roundf(value*scale)/scale;};
    const float pad=plate?1.f:0.f;
    if(plate){
        a.box(0,0,wide?32:16,16,wide?5:3,white?0xfff4f7fa:0xff101820);
        ink=white?0xff101820:0xfff4f7fa;
    }
    float x=0,w=0,y=0,h=0;
    float thickness=native?max(1.f,roundf(scale))/scale:style==Soft?1.3f:style==Pixel?1.55f:1.65f;
    const bool three=s.level==100;
    const bool single=s.level<10;
    float mw=wide?(charge?8.f:10.f):9.f;
    float mx=wide?(single?3.f:charge?.5f:1.f)+pad:pad+.3f;
    float my=wide?pad+.4f:pad+.2f;
    float mh=wide?16-2*my:14-2*pad;
    if(!wide){
        x=three?1.f:single?7.f:plate?2.f:3.f;
        w=16-x-pad;
        y=7;h=9-pad;
        if(three && plate){x=1;w=14;}
    }else{
        x=mx+mw+(charge?1.5f:2.f);
        w=(charge?25.f:31.f)-x-pad;
        if(single)w=8;
        y=2.5f;h=11;
    }
    if(native){
        // At 100% the tray uses one fully opaque pixel for a straight stem.
        // Snap the outside of the mouse and the baseline, not its centre.
        mx=px(wide?(charge?0.f:single?3.f:1.f):0.f);
        my=0;
        mw=px(wide?(charge?9.f:11.f):9.f);
        mh=px(wide?16.f:14.f);
        if(wide){
            x=mx+mw+px(2);
            w=(charge?px(25):px(32))-x;
            if(single)w=px(8);
            y=px(2);h=px(14)-y;
        }
    }
    auto m=g.Save();
    if(!wide)g.ExcludeClip(RectF(native && three?1.55f:x-.65f,y-.75f,18,12));
    GraphicsPath mouse;
    roundRect(mouse,mx+thickness*.5f,my+thickness*.5f,mw-thickness,mh-thickness,(mw-thickness)*.49f);
    Pen outline(ink,thickness);
    g.DrawPath(&outline,&mouse);
    if(native){
        SolidBrush wheel(ink);
        g.FillRectangle(&wheel,px(mx+(mw-thickness)/2),px(wide?3:2),thickness,px(3));
    }else a.stroke(mx+mw/2,my+3.1f,mx+mw/2,my+(wide?5.5f:4.65f),ink,thickness);
    g.Restore(m);
    if(s.powered() && s.online()){
        float center=x+w/2;
        a.stroke(center-2,y+.7f,center-2,y+3,ink,1.45f);
        a.stroke(center+2,y+.7f,center+2,y+3,ink,1.45f);
        a.box(center-3.5f,y+2.8f,7,3.2f,1,ink);
        a.stroke(center,y+5,center,y+h-.65f,ink,1.55f);
    }else if(s.level<0)a.stroke(x+1,y+h/2,x+w-1,y+h/2,ink,1.6f);
    else if(style==Pixel)pixelNumber(g,s.level,x,y,w,h,ink,scale);
    else if(style!=Soft)crispNumber(g,s.level,x,y,w,h,ink,scale,native);
    else{
        wchar_t n[8];
        StringCchPrintfW(n,8,L"%d",s.level);
        FontFamily family(L"Segoe UI Semibold");
        GraphicsPath path;
        path.AddString(n,-1,&family,FontStyleRegular,32,PointF(0,0),StringFormat::GenericTypographic());
        RectF bounds;path.GetBounds(&bounds);
        if(bounds.Height>0 && bounds.Width>0){
            float sx=fminf(w/bounds.Width,h/bounds.Height),sy=h/bounds.Height;
            Matrix transform(sx,0,0,sy,x+(w-bounds.Width*sx)/2-bounds.X*sx,y-bounds.Y*sy);
            path.Transform(&transform);
            SolidBrush brush(ink);
            g.FillPath(&brush,&path);
        }else crispNumber(g,s.level,x,y,w,h,ink,scale,native);
    }
    if(charge){
        g.TranslateTransform(wide?(single?22.f:26.1f)-pad:10.5f-pad*.5f,wide?2.4f:.1f+pad);
        g.ScaleTransform(wide?.56f:.50f,wide?.8f:plate?.36f:.435f);
        if(native){
            PointF bolt[]={{7.8f,0},{.8f,7.7f},{4.6f,7.7f},{2.8f,14},{9.5f,5.6f},{5.8f,5.6f}};
            SolidBrush b(ink);g.FillPolygon(&b,bolt,6);
        }else a.lightning(0,0,ink);
    }
    g.Restore(state);
}
