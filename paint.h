#pragma once
#include <gdiplus.h>
#include <cmath>
using namespace Gdiplus;
constexpr ARGB bg=0xff14171c, plane=0xff20252c, lineColor=0xff30363e, bright=0xfff3f6fa,
    secondary=0xffa8b1be, faint=0xff929dab, mint=0xff79e9c0, active=0xff233e38, warning=0xffffb57f;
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
struct Canvas {
    Graphics& g;
    Canvas(Graphics& graphics,float scale):g(graphics){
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
        Font font(latin?(heavy?L"Segoe UI Semibold":L"Segoe UI"):L"Microsoft YaHei UI",size,
            heavy && !latin?FontStyleBold:FontStyleRegular,UnitPixel);
        StringFormat fmt(StringFormat::GenericTypographic());
        fmt.SetFormatFlags(StringFormatFlagsNoWrap|StringFormatFlagsNoClip);
        fmt.SetAlignment((StringAlignment)align);
        fmt.SetLineAlignment(StringAlignmentCenter);
        SolidBrush brush(color);
        g.DrawString(value,-1,&font,RectF(rect.x,rect.y,rect.w,rect.h),&fmt,&brush);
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
    void mouse(const Reading& s,ARGB accent){
        auto saved=g.Save();
        g.TranslateTransform(286,125);
        for(int i=10;i>0;i--){
            circle(0,0,46+i*4,0x037ae5c1);
        }
        for(int i=0;i<60;i++){
            float a=(i-30)*.082f+1.5707963f;
            float r=i%5==0?77:74;
            stroke(cosf(a)*71,sinf(a)*71,cosf(a)*r,sinf(a)*r,0xff51605e,1);
        }
        Pen arc(0xff35413f,2.4f);
        arc.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
        g.DrawArc(&arc,-65,-65,130,130,130,280);
        if(s.level>0){
            arc.SetColor(accent);
            g.DrawArc(&arc,-65.f,-65.f,130.f,130.f,130.f,2.8f*s.level);
        }
        g.RotateTransform(17);
        float left=(s.model==DeathAdder || s.model>=DAElite)?-28.f:-23.f;
        GraphicsPath shell;
        shell.AddBezier(-2.f,-51.f,-25.f,-51.f,-28.f,-46.f,left,-20.f);
        shell.AddBezier(left,-20.f,-19.f,5.f,-30.f,17.f,-24.f,36.f);
        shell.AddBezier(-24,36,-17,56,19,56,25,34);
        shell.AddBezier(25,34,30,17,22,3,25,-20);
        shell.AddBezier(25,-20,28,-46,22,-51,-2,-51);
        shell.CloseFigure();
        for(int i=12;i>0;i--){
            Pen shadow(0x10000000,float(i));
            g.DrawPath(&shadow,&shell);
        }
        LinearGradientBrush body(PointF(-32,-8),PointF(35,5),Color(0xff1c2025),Color(0xff13151a));
        Color stops[]={Color(0xff24292f),Color(0xff515863),Color(0xff393f48),Color(0xff1a1e24),Color(0xff111519)};
        float offsets[]={0,.16f,.55f,.92f,1};
        body.SetInterpolationColors(stops,offsets,5);
        g.FillPath(&body,&shell);
        auto clip=g.Save();
        g.SetClip(&shell);
        LinearGradientBrush keys(PointF(-18,-63),PointF(10,0),Color(0xff676e78),Color(0xff292e36));
        g.FillRectangle(&keys,-29,-55,58,43);
        stroke(-29,-12,29,-12,0xff101217,1.3f);
        stroke(0,-52,0,-13,0xff101217,1.3f);
        box(-6,-42,12,29,5,0xff15181d,0xff5b6067);
        box(-3.7f,-39,7.4f,16,3.4f,0xff30343a,0xff080b10);
        for(int k=-37;k<=-25;k+=2)stroke(-2,k,2,k,0xff72767b,.65f);
        stroke(-18,-49,-22,-21,0x51ffffff,.7f);
        stroke(-21,2,-23,25,0x4a959fad,.8f);
        g.Restore(clip);
        Pen rim(0x95697079,1);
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
