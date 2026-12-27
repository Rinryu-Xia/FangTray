#pragma once
constexpr int width=384,height=514;
enum Page { Main, Preferences, Devices, Appearance };
enum Action {
    None, Choose, Settings, Back, Refresh, Minimum, Maximum, Apply, Undo,
    White, Compact, Login, ExitApp, EditDpi, Language, LowBattery, ApplyRate, PickRate, Next, Previous,
    Animations, ResetDpi, ResetRate, Input, PickStyle, FirstStyle=25, FirstPreset=30, FirstRate=40, AutoMouse=60
};
constexpr int presets[]={400,800,1600,3200,6400};
struct Control { Box area; int action; };
struct Panel {
    IconStyle style=SystemInk;
    Motion motion;
    int down=None;
    bool refreshing=false;
    Reading data;
    Model preference=Automatic;
    Page page=Main;
    bool white=true,compact=false,login=false,writing=false;
    bool alert=false,writingRate=false;
    int rate=0,offset=0;
    int candidate=0,undo=0,hover=None,focus=None;
    int count=0;
    Control controls[24];
    SYSTEMTIME time{};
    wchar_t message[120]{};
    bool error=false;
    float scale=1;
    HWND edit=nullptr;
    bool dirty()const{return candidate!=data.x || candidate!=data.y;}
    bool valid()const{return data.x && candidate>=100 && candidate<=limitOf(data.model);}
    bool editable()const{return !data.readOnly() && !writing && data.x;}
    bool canRate()const{
        return !data.readOnly() && !writing && data.hz && data.profile && rate!=data.hz && data.profile->offers(rate);
    }
    bool canApply()const{return editable() && valid() && dirty();}
    void notify(const wchar_t* text,bool failed=false){
        StringCchCopyW(message,120,text);
        error=failed;
    }
    int hit(int x,int y) const {
        for(int i=0;i<count;i++)if(controls[i].area.hit(x,y))return controls[i].action;
        return None;
    }
    bool control(Box r,int id){
        if(count>=int(_countof(controls)))return false;
        controls[count++]={r,id};
        return focus==id;
    }
    void button(Canvas& c,Box r,int id,const wchar_t* caption,bool enabled=true,bool selected=false){
        bool hot=enabled && control(r,id);
        bool apply=(id==Apply || id==ApplyRate) && enabled;
        ARGB fill=apply?(hot?0xffa4f6d8:mint):selected?active:hot?0xff313c46:plane;
        c.box(r.x,r.y,r.w,r.h,8,fill,focus==id?bright:selected?0xff488b78:0);
        c.text(caption,r,14,!enabled?0xff909da9:apply?bg:selected?mint:bright,1,true,id>=FirstPreset);
    }
    void foot(Canvas& c,bool registerHit=true){
        c.stroke(22,460,362,460,lineColor,1);
        wchar_t label[128];
        if(refreshing && !writing)StringCchCopyW(label,128,tr(L"正在读取设备…",L"Reading device…"));
        else if(*message)StringCchCopyW(label,128,message);
        else if(!data.online())StringCchCopyW(label,128,data.model?tr(L"移动鼠标唤醒设备",L"Move the mouse to wake"):tr(L"请连接鼠标或接收器",L"Connect a mouse or receiver"));
        else if(data.bluetooth)StringCchCopyW(label,128,tr(L"蓝牙仅显示电量",L"Bluetooth · battery only"));
        else if(data.readOnly())StringCchCopyW(label,128,tr(L"\u5171\u4eab\u63a5\u6536\u5668\u4ec5\u652f\u6301\u8bfb\u53d6",L"Shared receiver: read only"));
        else if(!limitOf(data.model))StringCchCopyW(label,128,tr(L"此型号仅支持调节回报率",L"Polling rate only for this model"));
        else if(!data.x)StringCchCopyW(label,128,tr(L"暂时无法读取 DPI",L"DPI unavailable"));
        else if(!valid() && data.x==data.y)StringCchPrintfW(label,128,tr(L"请输入 100 到 %d 之间的整数",L"Enter a number from 100 to %d"),limitOf(data.model));
        else StringCchPrintfW(label,128,tr(L"%02d:%02d:%02d  更新",L"Updated  %02d:%02d:%02d"),time.wHour,time.wMinute,time.wSecond);
        if(!error && !*message && data.online() && !refreshing)c.glyph(Glyph::Clock,29,486,secondary);
        else c.circle(29,486,3,error?warning:data.online()?mint:faint);
        c.text(label,{46,462,276,48},13,error?warning:secondary);
        if(registerHit)control({323,468,40,36},Refresh);
        c.refresh(343,486,bright);
    }
    void segment(Canvas& c,int y,int h,int id,int i,int n,int value,bool enabled,bool selected){
        int x=22+i*340/n,w=22+(i+1)*340/n-x;
        Box r{x,y,w,h};
        if(enabled)control(r,id);
        if(selected)c.box(x+2,y+2,w-4,h-4,7,active,0xff488e7b);
        wchar_t label[16];
        StringCchPrintfW(label,16,L"%d",value);
        c.text(label,r,14,selected?mint:enabled?bright:faint,1,true,true);
    }
    void pending(Canvas& c,int y,int action){
        if(writing)return;
        control({334,y-14,28,28},action);
        c.glyph(Glyph::Close,348,y,secondary);
    }
    void current(Canvas& c,int y){
        c.glyph(Glyph::Check,english?270:278,y,mint);
        c.text(tr(L"已生效",L"Current"),{english?284:291,y-15,75,30},13,secondary);
    }
    void overview(Canvas& c,bool reuseHero){
        auto& d=data;
        bool over=control({14,9,298,38},Choose);
        c.glyph(Glyph::Mouse,28,29,mint);
        c.text(d.model?nameOf(d.model):L"FangTray",{46,9,247,38},d.model && wcslen(nameOf(d.model))>24?15:17,over?mint:bright,0,true,true);
        c.arrow(301,30,0,secondary);
        control({324,10,38,38},Settings);
        c.gear(343,29,bright);
        wchar_t label[80];
        if(!reuseHero){
            ARGB accent=d.level<0?(d.online()?mint:faint):d.level<=15 && !d.charging?warning:mint;
            GraphicsPath mask;
            roundRect(mask,14,53,356,150,16);
            LinearGradientBrush tint(PointF(15,54),PointF(365,197),Color(0xff1e262f),
                Color(!d.online()?0xff1b2229:accent==warning?0xff322620:0xff112d2b));
            c.g.FillPath(&tint,&mask);
            auto state=c.g.Save();
            c.g.SetClip(&mask);
            Pen contour((accent&0xffffff)|0x11000000,0.85f);
            for(float r=82;r<=131;r+=9)c.g.DrawEllipse(&contour,282-r,128-r,r*2,r*2);
            c.mouse(d,accent);
            c.g.Restore(state);
            Pen edge(0x19ffffff,1.f);
            c.g.DrawPath(&edge,&mask);
            c.glyph(!d.model?Glyph::Mouse:d.bluetooth?Glyph::Bluetooth:d.wired?Glyph::Usb:Glyph::Radio,37,80,secondary);
            c.text(d.model?d.mode():tr(L"等待连接",L"Waiting"),{54,66,154,27},14,secondary);
            if(d.level<0 && d.hz){
                StringCchPrintfW(label,80,L"%d Hz",d.hz);
                c.text(label,{30,86,174,75},36,bright,0,true,true);
            }else{
                if(d.level<0)StringCchCopyW(label,80,L"—");
                else StringCchPrintfW(label,80,L"%d",d.level);
                c.text(label,{28,78,128,88},61,bright,0,true,true);
                if(d.level>=0)c.text(L"%",{d.level<10?68:d.level<100?102:137,110,50,41},24,secondary,0,false,true);
            }
            if(d.charging)c.lightning(32,165,accent);
            else if(d.level>=0){
                c.box(30,167.5f,14,9,2,0,accent);
                c.stroke(46,170.5f,46,173.5f,accent);
                if(d.level>0)c.box(32,169.5f,max(1.f,d.level*.1f),5,.5f,accent);
            }else c.glyph(d.powered()?Glyph::Usb:Glyph::Mouse,38,172,accent);
            c.text(d.status(),{54,157,160,30},14,accent);
        }
        c.glyph(Glyph::Aim,29,231,mint);
        c.text(tr(L"灵敏度",L"Sensitivity"),{47,215,100,32},15,bright,0,true);
        const bool dpiPending=editable() && dirty() && (d.x==d.y || candidate);
        const bool ratePending=canRate();
        if(d.x==0)StringCchCopyW(label,80,L"— DPI");
        else if(d.x==d.y && valid() && dirty())StringCchPrintfW(label,80,L"%d  →  %d DPI",d.x,candidate);
        else if(d.x==d.y)StringCchPrintfW(label,80,L"%d DPI",d.x);
        else StringCchPrintfW(label,80,L"X %d   Y %d",d.x,d.y);
        c.text(label,{140,214,dpiPending?188:222,34},14,dpiPending?mint:secondary,2,false,true);
        if(dpiPending)pending(c,231,ResetDpi);
        if(!d.x){
            c.box(22,250,340,84,10,plane);
            c.glyph(Glyph::Mouse,192,273,secondary);
            auto hint=!d.online()?tr(L"连接或唤醒鼠标后即可查看",L"Connect or wake your mouse"):
                d.bluetooth?tr(L"蓝牙连接仅显示电量",L"Only battery level is available over Bluetooth"):
                !limitOf(d.model)?tr(L"此型号仅支持回报率调节",L"This model supports polling rate only"):
                tr(L"暂时无法读取 DPI，请刷新",L"Refresh to check DPI again");
            c.text(hint,{25,284,334,35},14,secondary,1);
        }else{
            c.box(22,250,340,38,9,plane);
            for(int i=0;i<5;i++)
                segment(c,250,38,FirstPreset+i,i,5,presets[i],editable() && presets[i]<=limitOf(d.model),d.x && candidate==presets[i]);
            bool plus=editable() && candidate<limitOf(d.model);
            bool minus=editable() && candidate>100;
            c.box(22,298,218,36,8,plane,edit && GetFocus()==edit?mint:lineColor);
            if(minus)control({22,298,38,36},Minimum);
            if(editable())control({64,305,87,23},Input);
            if(plus)control({201,298,39,36},Maximum);
            c.stroke(36,316,46,316,minus?bright:faint);
            c.stroke(215,316,225,316,plus?bright:faint);
            c.stroke(220,311,220,321,plus?bright:faint);
            c.stroke(60,307,60,325,lineColor,1);
            c.stroke(201,307,201,325,lineColor,1);
            c.text(L"DPI",{155,298,39,36},13,secondary,0,true,true);
            if(!edit || !editable()){
                if(candidate && d.x)StringCchPrintfW(label,80,L"%d",candidate);
                else StringCchCopyW(label,80,L"—");
                c.text(label,{63,298,88,36},16,bright,1,true,true);
            }
            if(undo && !dirty() && editable())button(c,{250,298,112,36},Undo,tr(L"填入上次",L"Previous"));
            else if((editable() || (writing && writingRate)) && !dirty())current(c,316);
            else if(editable() || writing)
                button(c,{250,298,112,36},Apply,writing && !writingRate?tr(L"核对中…",L"Checking…"):tr(L"应用 DPI",L"Apply DPI"),canApply());
            else c.text(d.readOnly()?tr(L"只读",L"Read only"):tr(L"不可调节",L"Unavailable"),{250,298,112,36},13,faint,1);
        }
        c.stroke(22,349,362,349,lineColor,1);
        c.glyph(Glyph::Wave,29,370,mint);
        c.text(tr(L"回报率",L"Polling rate"),{47,355,120,30},15,bright,0,true);
        if(d.hz && rate && rate!=d.hz)StringCchPrintfW(label,80,L"%d  →  %d Hz",d.hz,rate);
        else if(d.hz)StringCchPrintfW(label,80,L"%d Hz",d.hz);
        else StringCchCopyW(label,80,tr(L"暂不可用",L"Unavailable"));
        c.text(label,{150,355,ratePending?178:212,30},14,ratePending?mint:secondary,2,false,d.hz!=0);
        if(ratePending)pending(c,370,ResetRate);
        if(d.hz && d.profile){
            int countRates=d.profile->maxHz()==8000?6:3;
            c.box(22,386,340,35,9,plane);
            for(int i=0;i<countRates;i++)
                segment(c,386,35,FirstRate+i,i,countRates,rateOptions[i],!data.readOnly() && !writing,rate==rateOptions[i]);
            if(rate){
                StringCchPrintfW(label,80,tr(L"报告间隔  %g ms",L"Interval  %g ms"),1000.0/rate);
                c.text(label,{23,423,203,34},13,secondary);
            }
            if(canRate() || (writing && writingRate))
                button(c,{250,425,112,29},ApplyRate,writing?tr(L"核对中…",L"Checking…"):tr(L"应用回报率",L"Apply rate"),canRate());
            else if(!writing && !d.readOnly())current(c,440);
        }else c.text(d.bluetooth?tr(L"使用 USB 或接收器调节",L"Connect by USB or receiver to adjust"):tr(L"请检查连接或唤醒鼠标",L"Check the connection or wake the mouse"),
            {22,386,344,53},13,faint);
        foot(c);
    }
    void row(Canvas& c,int y,int action,const wchar_t* label,const wchar_t* hint=nullptr,int mark=-1){
        int h=page==Devices?44:38;
        control({14,y,356,h},action);
        if(page==Devices && mark)c.box(14,y,356,h,10,active);
        y+=(h-44)/2;
        auto ink=action==ExitApp?0xffffa097:page==Devices && mark?mint:bright;
        if(action==Refresh)c.refresh(34,y+22,secondary);
        else c.glyph(action==EditDpi?Glyph::Aim:action==PickRate?Glyph::Wave:action==PickStyle?Glyph::Spark:action==White?Glyph::Palette:
            action==Compact?Glyph::Grid:action==Animations?Glyph::Spark:action==LowBattery?Glyph::Battery:
            action==Login||action==ExitApp?Glyph::Power:action==Language?Glyph::Globe:Glyph::Mouse,
            34,y+22,action==ExitApp || page==Devices?ink:secondary);
        c.text(label,{53,y,hint?116:257,44},14,ink);
        if(hint)c.text(hint,{170,y,159,44},13,secondary,2);
        if(mark<0){
            if(action!=ExitApp)c.arrow(345,y+22,1,secondary);
        }else if(action>=AutoMouse){
            if(mark){
                c.stroke(335,y+22,340,y+27,mint,2);
                c.stroke(340,y+27,349,y+17,mint,2);
            }
        }else{
            c.box(313,y+12,36,20,10,mark?mint:0xff48515c);
            c.circle(mark?339:323,y+22,7,mark?bg:bright);
        }
    }
    void styleRow(Canvas& c,int i,bool preview){
        int y=85+i*60;
        bool selected=style==IconStyle(i);
        auto layer=c.g.Save();
        if(preview)control({14,y,356,54},FirstStyle+i);
        else{
            // Keep the already rasterized samples. Leave room to repaint
            // the rounded preview card's antialiased outer corners.
            c.g.ExcludeClip(RectF(158.f,y+12.f,144.f,30.f));
            SolidBrush clear(bg);
            c.g.FillRectangle(&clear,12,y-2,360,58);
        }
        c.box(14,y,356,54,11,selected?active:plane,selected?0xff468976:0);
        c.text(styleName(IconStyle(i)),{29,y,117,54},15,selected?mint:bright,0,true);
        c.box(151,y+5,168,44,8,white?0xff101519:0xffebeff2);
        if(preview)for(int j=0;j<3;j++){
            auto saved=c.g.Save();
            c.g.TranslateTransform(160.f+57*j,y+15.f);
            Reading sample;
            sample.level=j==1?85:100;
            sample.charging=j==1;
            trayArt(c.g,24,j!=2,white,sample,IconStyle(i));
            c.g.Restore(saved);
        }
        if(selected)c.glyph(Glyph::Check,343,y+27,mint);
        c.g.Restore(layer);
    }
    void styles(Canvas& c){
        c.text(tr(L"点选后立即在任务栏生效",L"Select to update your taskbar"),{23,54,338,29},13,secondary);
        for(int i=0;i<StyleCount;i++)styleRow(c,i,true);
        row(c,389,White,tr(L"白色线条",L"White tray icon"),nullptr,white);
        row(c,427,Compact,tr(L"紧凑显示",L"Compact icon"),nullptr,compact);
        c.stroke(22,468,362,468,lineColor,1);
        c.text(tr(L"深色任务栏建议选白色，浅色任务栏选黑色。",L"Use white on dark taskbars and black on light."),{22,471,342,36},13,secondary);
    }
    void options(Canvas& c){
        bool hot=control({12,9,45,42},Back);
        c.arrow(31,30,-1,hot?mint:bright);
        c.text(page==Appearance?tr(L"托盘样式",L"Tray style"):page==Devices?tr(L"显示鼠标",L"Mouse"):tr(L"设置",L"Settings"),{53,9,255,41},17,bright,0,true);
        if(page==Appearance){styles(c);return;}
        if(page==Devices)c.stroke(22,58,362,58,lineColor,1);
        if(page==Devices){
            if(data.online()){
                c.circle(269,30,3,mint);
                c.text(tr(L"当前连接",L"Connected"),{281,10,84,40},13,secondary);
            }
            row(c,68,AutoMouse,tr(L"自动切换",L"Automatic"),nullptr,preference==Automatic);
            int y=113, index=0;
            for(int m=1;m<ModelCount;m++){
                if(!(data.detected&(1u<<m)) && m!=preference && m!=data.model)continue;
                if(index>=offset && index<offset+5){
                    row(c,y,AutoMouse+m,nameOf(Model(m)),nullptr,int(preference)==m);
                    if(m==data.model && data.online())c.circle(317,y+22,3,mint);
                    y+=45;
                }
                index++;
            }
            if(index>5){
                button(c,{24,350,110,32},Previous,tr(L"上一页",L"Previous"),offset>0);
                button(c,{249,350,110,32},Next,tr(L"下一页",L"Next"),offset+5<index);
            }
            c.text(tr(L"所选鼠标离线时自动切换到其他在线设备。",L"Falls back to an available mouse when offline."),
                   {23,400,346,32},12,secondary);
            foot(c);
            return;
        }
        wchar_t hint[72]=L"";
        if(data.x)StringCchPrintfW(hint,72,L"%d DPI",data.x);
        c.box(14,65,356,152,12,0xff1a2129);
        c.box(14,225,356,228,12,0xff1a2129);
        for(int pos:{103,141,179,263,301,339,377,415})c.stroke(53,pos,352,pos,lineColor,1);
        row(c,65,EditDpi,tr(L"调节 DPI",L"Sensitivity"),hint);
        if(data.hz)StringCchPrintfW(hint,72,L"%d Hz",data.hz);else hint[0]=0;
        row(c,103,PickRate,tr(L"调节回报率",L"Polling rate"),hint);
        row(c,141,Choose,tr(L"显示鼠标",L"Mouse"),preference?nameOf(preference):tr(L"自动切换",L"Automatic"));
        row(c,179,PickStyle,tr(L"托盘样式",L"Tray style"),styleName(style));
        control({323,11,40,36},Refresh);
        c.refresh(343,29,secondary);
        row(c,225,White,tr(L"白色线条",L"White tray icon"),nullptr,white);
        row(c,263,Compact,tr(L"紧凑显示",L"Compact icon"),nullptr,compact);
        row(c,301,Animations,motion.system?tr(L"界面动效",L"Animations"):tr(L"动效 · 系统已关闭",L"Motion off in Windows"),nullptr,motion.enabled && motion.system);
        row(c,339,LowBattery,tr(L"低电量提醒  ·  15%",L"Low battery alert  ·  15%"),nullptr,alert);
        row(c,377,Login,tr(L"登录时自动启动",L"Launch at sign-in"),nullptr,login);
        row(c,415,Language,tr(L"界面语言",L"Language"),english?L"English":L"简体中文");
        c.stroke(22,460,362,460,lineColor,1);
        row(c,467,ExitApp,tr(L"退出插件",L"Quit FangTray"),L"FangTray " FT_WIDE(FT_VERSION));
    }
    void effects(Canvas& c,const MotionFrame& frame)const{
        if(frame.confirm>0)c.circle(29,486,4+6*(1-frame.confirm),Color(BYTE(110*frame.confirm),110,244,195).GetValue());
        for(int i=0;i<count;i++){
            auto r=controls[i].area;
            int id=controls[i].action;
            if(id==Input || (hover!=id && down!=id))continue;
            BYTE alpha=down==id?42:BYTE(18+18*frame.hover);
            c.box(r.x+1,r.y+1,r.w-2,r.h-2,7,Color(alpha,180,255,235).GetValue());
        }
    }
    void draw(Graphics& g,bool reuseHero=false){
        auto transform=g.Save();
        if(!reuseHero)g.Clear(Color(bg));
        Canvas c(g,scale);
        if(reuseHero){
            SolidBrush clear(bg);
            g.FillRectangle(&clear,0,0,width,51);
            g.FillRectangle(&clear,0,205,width,height-205);
        }
        count=0;
        if(page==Main)overview(c,reuseHero);else options(c);
        if(focus && focus!=Input && focus!=Apply)
            for(int i=0;i<count;i++)if(controls[i].action==focus){
                auto b=controls[i].area;
                c.box(b.x+1,b.y+1,b.w-2,b.h-2,7,0,mint);
            }
        g.Restore(transform);
    }
};
