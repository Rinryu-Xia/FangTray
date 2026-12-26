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

// Draw tray art on a premultiplied, completely transparent DIB.
void trayArt(Graphics& g,int pixels,bool wide,bool white,const Reading& s){
    Canvas a(g,pixels/16.f);
    ARGB c=white?0xffffffff:0xff000000;
    bool charge=s.charging;
    int cut=s.level==100?4:s.level<10?8:5;
    float offset=wide?(charge?(s.level<10?3:0):(s.level<10?5:2)):0;
    float w=charge?9:11,h=wide?(charge?14:16):15,y=wide && charge?1:0;
    if(!wide)g.ExcludeClip(Rect(cut,7,16-cut,9));
    a.box(offset+.5f,y+.5f,w-1,h-1,(w-1)/2,0,c);
    a.stroke(offset+w/2,y+h*.21f,offset+w/2,y+h*.38f,c,1);
    g.ResetClip();
    float x=wide?offset+(charge?11:14):cut+1;
    float width=wide?(s.level<10?6:charge?12:14):15-cut;
    float top=wide?3:8, height=wide?10:8;
    if(s.powered() && s.online()){
        float center=x+width/2;
        a.stroke(center-2,top+1,center-2,top+3,c,1);
        a.stroke(center+2,top+1,center+2,top+3,c,1);
        a.box(center-3,top+3,6,3,1,c);
        a.stroke(center,top+6,center,top+height,c,1);
    }else if(s.level<0)a.stroke(x,top+height/2,x+6,top+height/2,c,1);
    else {
        wchar_t n[8];
        StringCchPrintfW(n,8,L"%d",s.level);
        FontFamily family(wide?L"Segoe UI":L"Segoe UI Semibold");
        GraphicsPath path;
        path.AddString(n,-1,&family,FontStyleRegular,32,PointF(0,0),StringFormat::GenericTypographic());
        RectF b;path.GetBounds(&b);
        if(b.Height>0 && b.Width>0){
            float sx=fminf(width/b.Width,height/b.Height),sy=height/b.Height;
            Matrix m(sx,0,0,sy,x+(width-b.Width*sx)/2-b.X*sx,top-b.Y*sy);
            path.Transform(&m);
            SolidBrush brush(c);
            g.FillPath(&brush,&path);
        }
    }
    if(charge){
        auto state=g.Save();
        g.TranslateTransform(wide?25-offset:10.5f,wide?2.3f:.3f);
        g.ScaleTransform(wide?.68f:.52f,wide?.82f:.47f);
        a.lightning(0,0,c);
        g.Restore(state);
    }
}
