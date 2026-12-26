#pragma once
constexpr int width=384,height=514;
enum Page { Main, Preferences, Devices };
enum Action {
    None, Choose, Settings, Back, Refresh, Minimum, Maximum, Apply, Undo,
    White, Compact, Login, ExitApp, EditDpi, Language, LowBattery, ApplyRate, PickRate, Next, Previous,
    FirstPreset=30, FirstRate=40, AutoMouse=60
};
constexpr int presets[]={400,800,1600,3200,6400};
struct Control { Box area; int action; };
struct Panel {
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
        controls[count++]={r,id};
        return hover==id || focus==id;
    }
    void button(Canvas& c,Box r,int id,const wchar_t* caption,bool enabled=true,bool selected=false){
        bool hot=enabled && control(r,id);
        bool apply=(id==Apply || id==ApplyRate) && enabled;
        ARGB fill=apply?(hot?0xffa4f6d8:mint):selected?active:hot?0xff333a42:plane;
        c.box(r.x,r.y,r.w,r.h,8,fill,focus==id?bright:selected?0xff477d6a:0);
        c.text(caption,r,14,!enabled?0xff77818c:apply?bg:selected?mint:bright,1,true,id>=FirstPreset);
    }
    void foot(Canvas& c){
        c.stroke(22,460,362,460,lineColor,1);
        wchar_t label[128];
        if(*message)StringCchCopyW(label,128,message);
        else if(!data.online())StringCchCopyW(label,128,data.model?tr(L"移动鼠标唤醒设备",L"Move the mouse to wake"):tr(L"请连接鼠标或接收器",L"Connect a mouse or receiver"));
        else if(data.bluetooth)StringCchCopyW(label,128,tr(L"蓝牙仅显示电量",L"Bluetooth · battery only"));
        else if(data.readOnly())StringCchCopyW(label,128,tr(L"\u5171\u4eab\u63a5\u6536\u5668\u4ec5\u652f\u6301\u8bfb\u53d6",L"Shared receiver: read only"));
        else if(!limitOf(data.model))StringCchCopyW(label,128,tr(L"此型号仅支持调节回报率",L"Polling rate only for this model"));
        else if(!data.x)StringCchCopyW(label,128,tr(L"暂时无法读取 DPI",L"DPI unavailable"));
        else if(!valid() && data.x==data.y)StringCchPrintfW(label,128,tr(L"请输入 100 到 %d 之间的整数",L"Enter a number from 100 to %d"),limitOf(data.model));
        else StringCchPrintfW(label,128,tr(L"%02d:%02d:%02d  更新",L"Updated  %02d:%02d:%02d"),time.wHour,time.wMinute,time.wSecond);
        c.text(label,{23,462,300,48},12,error?warning:secondary);
        if(control({323,468,40,36},Refresh))c.box(326,470,34,32,8,plane);
        c.refresh(343,486,hover==Refresh?mint:bright);
    }
    void overview(Canvas& c){
        auto& d=data;
        bool over=control({14,9,294,38},Choose);
        c.text(d.model?nameOf(d.model):L"FangTray",{22,9,276,38},17,over?mint:bright,0,true,true);
        c.arrow(303,30,0,secondary);
        if(control({324,10,38,38},Settings))c.box(326,12,34,34,9,plane);
        c.gear(343,29,bright);
        ARGB accent=d.level<0?faint:d.level<=15 && !d.charging?warning:mint;
        c.mouse(d,accent);
        c.circle(27,80,3.5f,accent);
        c.text(d.model?d.mode():tr(L"等待连接",L"Waiting"),{39,66,162,26},13,secondary);
        wchar_t label[80];
        if(d.level<0 && d.hz){
            StringCchPrintfW(label,80,L"%d Hz",d.hz);
            c.text(label,{20,86,180,75},37,bright,0,true,true);
        }else{
            if(d.level<0)StringCchCopyW(label,80,L"—");
            else StringCchPrintfW(label,80,L"%d",d.level);
            c.text(label,{19,79,156,81},58,bright,0,true,true);
            if(d.level>=0)c.text(L"%",{d.level<10?55:d.level<100?87:110,110,53,38},23,secondary,0,false,true);
        }
        if(d.charging)c.lightning(24,167,accent);
        c.text(d.status(),{d.charging?41:23,159,160,30},14,accent);
        c.stroke(22,207,362,207,lineColor,1);
        c.text(tr(L"灵敏度",L"Sensitivity"),{22,215,100,32},14,bright,0,true);
        if(d.x==0)StringCchCopyW(label,80,L"— DPI");
        else if(d.x==d.y)StringCchPrintfW(label,80,tr(L"当前 %d DPI",L"Current %d DPI"),d.x);
        else StringCchPrintfW(label,80,L"X %d   Y %d",d.x,d.y);
        c.text(label,{105,214,257,34},13,secondary,2);
        for(int i=0;i<5;i++){
            StringCchPrintfW(label,80,L"%d",presets[i]);
            button(c,{22+i*69,253,63,34},FirstPreset+i,label,editable() && presets[i]<=limitOf(d.model),d.x && candidate==presets[i]);
        }
        bool plus=editable() && candidate<limitOf(d.model);
        bool minus=editable() && candidate>100;
        c.box(22,298,218,36,8,plane,edit && GetFocus()==edit?mint:lineColor);
        if(minus && control({22,298,38,36},Minimum))c.box(25,301,32,30,6,lineColor);
        if(plus && control({201,298,39,36},Maximum))c.box(204,301,32,30,6,lineColor);
        c.stroke(36,316,46,316,minus?bright:faint);
        c.stroke(215,316,225,316,plus?bright:faint);
        c.stroke(220,311,220,321,plus?bright:faint);
        c.stroke(60,307,60,325,lineColor,1);
        c.stroke(201,307,201,325,lineColor,1);
        c.text(L"DPI",{155,298,39,36},12,secondary,0,true,true);
        if(!edit || !editable()){
            if(editable())StringCchPrintfW(label,80,L"%d",candidate);
            else StringCchCopyW(label,80,L"—");
            c.text(label,{63,298,88,36},16,bright,1,true,true);
        }
        if(undo && !dirty() && editable())button(c,{250,298,112,36},Undo,tr(L"填入上次",L"Previous"));
        else button(c,{250,298,112,36},Apply,writing && !writingRate?tr(L"核对中…",L"Checking…"):tr(L"应用",L"Apply"),canApply());
        c.stroke(22,349,362,349,lineColor,1);
        c.text(tr(L"回报率",L"Polling rate"),{22,355,120,30},14,bright,0,true);
        if(d.hz)StringCchPrintfW(label,80,tr(L"当前 %d Hz",L"Current %d Hz"),d.hz);
        else StringCchCopyW(label,80,tr(L"暂不可用",L"Unavailable"));
        c.text(label,{145,355,216,30},13,secondary,2);
        if(d.hz && d.profile){
            int countRates=d.profile->maxHz()==8000?6:3;
            for(int i=0;i<countRates;i++){
                StringCchPrintfW(label,80,L"%d",rateOptions[i]);
                int step=countRates==6?58:116;
                button(c,{22+i*step,388,step-8,31},FirstRate+i,label,!data.readOnly() && !writing,rate==rateOptions[i]);
            }
            if(rate){
                StringCchPrintfW(label,80,tr(L"报告间隔  %g ms",L"Interval  %g ms"),1000.0/rate);
                c.text(label,{23,422,203,34},12,secondary);
            }
            button(c,{250,425,112,29},ApplyRate,writing && writingRate?tr(L"核对中…",L"Checking…"):tr(L"应用回报率",L"Apply rate"),canRate());
        }else c.text(d.bluetooth?tr(L"使用 USB 或接收器调节",L"Connect by USB or receiver to adjust"):tr(L"请检查连接或唤醒鼠标",L"Check the connection or wake the mouse"),
            {22,386,344,53},13,faint);
        foot(c);
    }
    void row(Canvas& c,int y,int action,const wchar_t* label,const wchar_t* hint=nullptr,int mark=-1){
        bool hot=control({14,y,356,44},action);
        if(hot)c.box(14,y,356,44,9,plane);
        c.text(label,{25,y,296,44},14,action==ExitApp?0xffffa79c:bright);
        if(hint)c.text(hint,{138,y,191,44},12,secondary,2);
        if(mark<0){
            if(action!=ExitApp && action!=Refresh)c.arrow(345,y+22,1,secondary);
            if(action==Refresh)c.refresh(344,y+22,secondary);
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
    void options(Canvas& c){
        bool hot=control({12,9,45,42},Back);
        c.arrow(31,30,-1,hot?mint:bright);
        c.text(page==Devices?tr(L"显示鼠标",L"Mouse"):tr(L"设置",L"Settings"),{53,9,255,41},17,bright,0,true);
        c.stroke(22,58,362,58,lineColor,1);
        if(page==Devices){
            row(c,68,AutoMouse,tr(L"自动切换",L"Automatic"),nullptr,preference==Automatic);
            int y=113, index=0;
            for(int m=1;m<ModelCount;m++){
                if(!(data.detected&(1u<<m)) && m!=preference && m!=data.model)continue;
                if(index>=offset && index<offset+5){
                    row(c,y,AutoMouse+m,nameOf(Model(m)),nullptr,int(preference)==m);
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
        row(c,64,EditDpi,tr(L"调节 DPI",L"Sensitivity"),hint);
        if(data.hz)StringCchPrintfW(hint,72,L"%d Hz",data.hz);else hint[0]=0;
        row(c,107,PickRate,tr(L"调节回报率",L"Polling rate"),hint);
        row(c,150,Choose,tr(L"显示鼠标",L"Mouse"),preference?nameOf(preference):tr(L"自动切换",L"Automatic"));
        row(c,193,Refresh,tr(L"立即刷新",L"Refresh"));
        c.stroke(22,241,362,241,lineColor,1);
        row(c,246,White,tr(L"白色线条",L"White tray icon"),nullptr,white);
        row(c,288,Compact,tr(L"紧凑显示",L"Compact icon"),nullptr,compact);
        row(c,330,LowBattery,tr(L"低电量提醒  ·  15%",L"Low battery alert  ·  15%"),nullptr,alert);
        row(c,372,Login,tr(L"登录时自动启动",L"Launch at sign-in"),nullptr,login);
        row(c,414,Language,tr(L"界面语言",L"Language"),english?L"English":L"简体中文");
        c.stroke(22,460,362,460,lineColor,1);
        row(c,464,ExitApp,tr(L"退出插件",L"Quit FangTray"),L"FangTray 3.0");
    }
    void draw(Graphics& g){
        g.Clear(Color(bg));
        Canvas c(g,scale);
        count=0;
        if(page==Main)overview(c);else options(c);
        if(focus && focus<FirstPreset && focus!=Apply)
            for(int i=0;i<count;i++)if(controls[i].action==focus){
                auto b=controls[i].area;
                c.box(b.x+1,b.y+1,b.w-2,b.h-2,7,0,mint);
            }
    }
};
