#pragma once
#include <cfgmgr32.h>
extern "C" {
#include <hidsdi.h>
}
#include <strsafe.h>

#include <initializer_list>
#include <array>
#include "devices.h"

struct Reading {
    Model model=Automatic;
    int level=-1, x=0, y=0, hz=0;
    const Profile* profile=nullptr;
    DWORD detected=0;
    bool readOnly()const{return bluetooth || (profile && byId(profile->id)!=profile);}
    bool powered()const{return profile && profile->link==Cable;}
    bool online()const{return level>=0 || x || hz;}
    bool wired=false, charging=false, bluetooth=false, verified=false;
    wchar_t path[512]={};
    bool matches(const Reading& other) const {
        return model==other.model && x==other.x && y==other.y && !_wcsicmp(path,other.path);
    }
    const wchar_t* mode() const {return bluetooth?L"Bluetooth":wired?tr(L"USB 有线",L"USB wired"):tr(L"2.4G 无线",L"2.4 GHz");}
    const wchar_t* status() const {
        if(powered() && online())return tr(L"USB 供电",L"USB power");
        if(level<0 && online())return tr(L"暂无电量",L"Battery unavailable");
        if(level<0) return model?tr(L"等待唤醒",L"Asleep"):tr(L"未连接",L"Disconnected");
        if(level==100)return tr(L"已充满",L"Full charge");
        if(charging)return tr(L"充电中",L"Charging");
        return wired?tr(L"有线供电",L"USB power"):tr(L"电池供电",L"On battery");
    }
};
#include "bluetooth.h"
struct Request {
    Model priority=Automatic;
    bool scan=false,details=true;
    int target=0,rate=0;
    Reading before;
};
struct Report {
    BYTE data[91]{};
    BYTE checksum() const {
        BYTE v=0;
        for(int i=3;i<=88;i++)v^=data[i];
        return v;
    }
    bool transmit(HANDLE device,BYTE tid,BYTE group,BYTE code,BYTE length){
        data[2]=tid;
        data[6]=length;
        data[7]=group;
        data[8]=code;
        data[89]=checksum();
        if(!HidD_SetFeature(device,data,91))return false;
        for(int t=0;t<3;t++){
            Sleep(t?28:12);
            ZeroMemory(data,sizeof(data));
            if(!HidD_GetFeature(device,data,sizeof(data)))return false;
            if(data[2]!=tid || data[7]!=group || data[8]!=code || data[89]!=checksum())continue;
            if(data[1]==2 && (data[6]==length || (code==0xc0 && data[6]==2)))return true;
            if(data[1]>=3)return false;
        }
        return false;
    }
    bool get(HANDLE h,const Profile& p,BYTE group,BYTE code){
        ZeroMemory(data,sizeof(data));
        if(group==7 && (code==0x80 || code==0x84))return transmit(h,specs[p.model].transaction,7,code,2);
        if(group==4 && code==0x85)return transmit(h,specs[p.model].transaction,4,code,7);
        return false;
    }
};

inline void readDpi(HANDLE h,Reading& r){
    Report packet;
    r.x=r.y=0;
    if(!limitOf(r.model) || !packet.get(h,*r.profile,4,0x85))return;
    int x=packet.data[10]*256+packet.data[11],y=packet.data[12]*256+packet.data[13];
    if(x>=100 && y>=100 && x<=limitOf(r.model) && y<=limitOf(r.model)){
        r.x=x;
        r.y=y;
    }
}

inline int readRate(HANDLE h,const Profile& profile){
    Report reply;
    const bool extended=profile.type!=Standard;
    BYTE tid=extended?31:specs[profile.model].transaction;
    if(!reply.transmit(h,tid,0,extended?0xc0:0x85,1))return 0;
    int divisor=reply.data[extended?10:9];
    for(int rate:rateOptions)
        if(profile.offers(rate) && rate*divisor==(extended?8000:1000))return rate;
    return 0;
}
inline bool changeRate(HANDLE h,const Profile& profile,int rate){
    if(byId(profile.id)!=&profile || !profile.offers(rate))return false;
    Report packet;
    if(profile.type==Standard){
        packet.data[9]=BYTE(1000/rate);
        return packet.transmit(h,specs[profile.model].transaction,0,5,1);
    }
    // Extended models have a two-message sequence; always verify the live value afterward.
    packet.data[10]=BYTE(8000/rate);
    if(!packet.transmit(h,31,0,0x40,2))return false;
    Report stored;
    stored.data[9]=1;
    stored.data[10]=BYTE(8000/rate);
    return stored.transmit(h,profile.type==ExtendedFF?255:31,0,0x40,2);
}
inline bool changeDpi(HANDLE h,const Profile& profile,int value){
    if(byId(profile.id)!=&profile || value<100 || value>limitOf(profile.model))return false;
    Report packet;
    // Set the active sensitivity only. Do not rewrite the DPI stage table.
    packet.data[9]=0;
    packet.data[10]=packet.data[12]=BYTE(value>>8);
    packet.data[11]=packet.data[13]=BYTE(value);
    return packet.transmit(h,specs[profile.model].transaction,4,5,7);
}

// 00B3 is shared with other Razer families. Require a single identified active mouse.
inline const Profile* sharedProfile(const Profile* source){
    static const auto variants=[](){
        std::array<Profile,_countof(profiles)> copy{};
        for(size_t i=0;i<copy.size();++i){
            copy[i]=profiles[i];
            copy[i].type=ExtendedFF;
        }
        return copy;
    }();
    return &variants[source-profiles];
}
inline const Profile* resolveReceiver(HANDLE h){
    Report packet;
    if(!packet.transmit(h,31,0,0xbf,0x31))return nullptr;
    int slots=packet.data[9];
    if(slots<1 || slots>16)return nullptr;
    const Profile* found=nullptr;
    for(int i=0;i<slots;i++){
        auto b=packet.data+10+i*3;
        if(!b[0])continue;
        if(found || b[0]!=1)return nullptr;
        wchar_t id[5];
        StringCchPrintfW(id,5,L"%02x%02x",unsigned(b[1]),unsigned(b[2]));
        auto p=byId(id);
        if(!p || p->wired() || specs[p->model].transaction!=31)return nullptr;
        found=p;
    }
    return found;
}

// Accessed only by the HID worker. Cache paths, never keep a USB handle open between reads.
class MouseReader {
    struct Device {
        const Profile* info;
        wchar_t path[512];
        bool shared;
    } devices[16]{};
    DWORD detected=0;
    int count=0;
    ULONGLONG scanned=0,bleTime=0;
    Reading ble;
    void enumerate(){
        GUID guid;
        HidD_GetHidGuid(&guid);
        count=0;
        detected=0;
        for(int retry=0;retry<3;retry++){
            ULONG length=0;
            if(CM_Get_Device_Interface_List_SizeW(&length,&guid,nullptr,0)!=CR_SUCCESS || !length)return;
            auto list=(wchar_t*)HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,(length+1)*sizeof(wchar_t));
            if(!list)return;
            auto error=CM_Get_Device_Interface_ListW(&guid,nullptr,list,length,0);
            if(error==CR_SUCCESS){
                constexpr wchar_t prefix[]=LR"(\\?\hid#vid_1532&pid_)";
                for(auto s=list;*s && count<16;s+=wcslen(s)+1){
                    if(_wcsnicmp(s,prefix,_countof(prefix)-1))continue;
                    auto pid=s+_countof(prefix)-1;
                    if(wcslen(pid)<5 || (pid[4]!=L'#' && _wcsnicmp(pid+4,L"&mi_00",6)))continue;
                    wchar_t id[5]={pid[0],pid[1],pid[2],pid[3],0};
                    const Profile* profile=byId(id);
                    auto& item=devices[count];
                    item.shared=!_wcsicmp(id,L"00b3");
                    if(item.shared){
                        HANDLE h=CreateFileW(s,0,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,0,nullptr);
                        if(h==INVALID_HANDLE_VALUE)continue;
                        const Profile* paired=compatible(h)?resolveReceiver(h):nullptr;
                        CloseHandle(h);
                        if(!paired)continue;
                        profile=sharedProfile(paired);
                    }
                    if(!profile)continue;
                    if(FAILED(StringCchCopyW(devices[count].path,512,s)))continue;
                    devices[count++].info=profile;
                    detected|=1u<<profile->model;
                }
                scanned=GetTickCount64();
            }
            HeapFree(GetProcessHeap(),0,list);
            if(error!=CR_BUFFER_SMALL)break;
        }
    }
    static bool compatible(HANDLE h){
        PHIDP_PREPARSED_DATA ptr=nullptr;
        if(!HidD_GetPreparsedData(h,&ptr))return false;
        HIDP_CAPS caps{};
        auto result=HidP_GetCaps(ptr,&caps);
        HidD_FreePreparsedData(ptr);
        return result==HIDP_STATUS_SUCCESS && caps.UsagePage==1 && caps.Usage==2 && caps.FeatureReportByteLength==91;
    }
#ifdef FANG_TEST
public:
#endif
    static bool exchange(HANDLE h,const Request& job,Reading& r){
        r.verified=false;
        Report packet;
        auto& profile=*r.profile;
        if(profile.link!=Cable){
            if(packet.get(h,profile,7,0x80)){
                r.level=(packet.data[10]*100+127)/255;
                r.charging=profile.link!=Cell && r.level<100 && packet.get(h,profile,7,0x84) && packet.data[10]==1;
            }else if(!r.wired)return false;
        }
        if(!job.details && !job.target && !job.rate && r.level>=0 && job.before.x && job.before.hz &&
            job.before.profile==r.profile && !_wcsicmp(job.before.path,r.path)){
            r.x=job.before.x; r.y=job.before.y; r.hz=job.before.hz;
            return true;
        }
        readDpi(h,r);
        r.hz=readRate(h,profile);
        if(!r.online())return false;
        if(!job.target && !job.rate)return true;
        if(r.readOnly() || r.profile!=job.before.profile || !r.matches(job.before) || r.hz!=job.before.hz || (job.target && job.rate))return true;
        if(job.rate){
            if(!r.hz || !profile.offers(job.rate) || r.hz==job.rate)return true;
            changeRate(h,profile,job.rate);
        }else{
            if(!r.x || job.target<100 || job.target>limitOf(r.model))return true;
            if(job.target==r.x && job.target==r.y)return true;
            changeDpi(h,profile,job.target);
        }
        for(int retry=0;retry<3;retry++){
            Sleep(retry?95:45);
            if(job.rate){
                r.hz=readRate(h,profile);
                if(job.rate==r.hz){r.verified=true;break;}
            }else{
                readDpi(h,r);
                if(job.target==r.x && job.target==r.y){r.verified=true;break;}
            }
        }
        return true;
    }
public:
    Reading poll(const Request& job){
        if(!job.target && !job.rate && (!bleTime || job.scan || GetTickCount64()-bleTime>20000)){
            ble=Ble::find();
            bleTime=GetTickCount64();
        }
        if(job.scan || !scanned || GetTickCount64()-scanned>60000 || !count)enumerate();
        Reading fallback;
        fallback.detected=detected|ble.detected;
        for(int pass=0;pass<(job.priority?2:1);pass++){
            for(bool wired:{true,false})
            for(int i=0;i<count;i++){
                auto& d=devices[i];
                if(job.priority && (d.info->model==job.priority)!=(pass==0))continue;
                Reading r;
                r.model=d.info->model;
                if(d.info->wired()!=wired)continue;
                if((job.target || job.rate) && _wcsicmp(job.before.path,d.path))continue;
                r.profile=d.info;
                r.detected=fallback.detected;
                r.wired=wired;
                StringCchCopyW(r.path,512,d.path);
                if(!fallback.model)fallback=r;
                HANDLE h=CreateFileW(d.path,0,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,0,nullptr);
                if(h==INVALID_HANDLE_VALUE){scanned=0;continue;}
                // Reopening a cached path must never skip the usage/report
                // size check, including the pairing query on a shared dongle.
                bool valid=compatible(h);
                if(valid && d.shared){
                    const Profile* actual=resolveReceiver(h);
                    valid=actual && actual->model==r.model;
                }
                if(!valid)scanned=0;
                bool success=valid && exchange(h,job,r);
                CloseHandle(h);
                if(success)return r;
            }
            if(ble.model && !job.rate && !job.target && (!job.priority || (ble.model==job.priority)==(pass==0))){
                Reading radio=ble;
                radio.detected=fallback.detected;
                return radio;
            }
        }
        scanned=0;
        return fallback;
    }
};

