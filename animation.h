#pragma once
#include <cmath>

struct MotionFrame {
    float orbit=0,pulse=0,hover=0,confirm=0;
    bool charging=false;
    bool active()const{return charging || hover>0 || confirm>0;}
};
struct Motion {
    bool enabled=true,system=true,visible=false,charging=false,eco=false;
    ULONGLONG start=0,hovered=0,confirmed=0;
    bool allowed()const{return enabled && system && visible;}
    void sync(ULONGLONG now,bool show,bool main,const Reading& s){
        visible=show;
        bool play=allowed() && main && s.online() && s.charging && !s.powered() &&
             !s.bluetooth && s.level>=0 && s.level<100;
        if(play && !charging)start=now;
        charging=play;
        if(!allowed() || !main)hovered=confirmed=0;
    }
    // Time-based phases stay stable across delayed messages and sensor reads.
    MotionFrame sample(ULONGLONG now)const{
        MotionFrame f;
        if(!allowed())return f;
        if(charging){
            f.charging=true;
            auto elapsed=now-start;
            f.orbit=float(elapsed%2400)/2400.f;
            f.pulse=.5f-.5f*cosf(float(elapsed%1800)*6.2831853f/1800.f);
        }
        if(hovered && now-hovered<135)f.hover=1.f-float(now-hovered)/135;
        if(confirmed && now-confirmed<225)f.confirm=1.f-float(now-confirmed)/225;
        return f;
    }
};
