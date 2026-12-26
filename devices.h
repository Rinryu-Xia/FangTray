#pragma once
// IDs 1 and 2 are also the preference values used in the original tray utility.
enum Model {
    Automatic, Viper, DeathAdder, ViperOriginal, Ultimate, Mini, EightK, MiniSE,
    V2Pro, V3Hyper, V3Pro, V4Pro, DAElite, DAEssential, DAV2, DAV2Pro, DAV2Mini,
    DAV2X, DAV2Lite, DAV3, DAV3Hyper, DAV4Pro, DAChroma, DA2000, DA3500, DA2013, DA1800, ModelCount
};
struct Spec {
    const wchar_t* name;
    int maxDpi;
    BYTE transaction;
};
constexpr Spec specs[]={
    {L"Razer",0,0},
    {L"Viper V3 Pro SE",35000,31}, {L"DeathAdder V3 Pro",30000,31},
    {L"Viper",16000,255}, {L"Viper Ultimate",20000,255},
    {L"Viper Mini",8500,255}, {L"Viper 8KHz",20000,255},
    {L"Viper Mini Signature Edition",30000,31},
    {L"Viper V2 Pro",30000,31}, {L"Viper V3 HyperSpeed",30000,31},
    {L"Viper V3 Pro",35000,31}, {L"Viper V4 Pro",50000,31},
    {L"DeathAdder Elite",16000,63}, {L"DeathAdder Essential",6400,255},
    {L"DeathAdder V2",20000,63}, {L"DeathAdder V2 Pro",20000,63},
    {L"DeathAdder V2 Mini",8500,63}, {L"DeathAdder V2 X HyperSpeed",14000,31},
    {L"DeathAdder V2 Lite",8500,31}, {L"DeathAdder V3",30000,31},
    {L"DeathAdder V3 HyperSpeed",26000,31}, {L"DeathAdder V4 Pro",45000,31},
    {L"DeathAdder Chroma",10000,255}, {L"DeathAdder 2000",2000,255},
    {L"DeathAdder 3500",3500,255},
    // Earlier byte-scaled DPI encoding is not supported. Rate control only.
    {L"DeathAdder 2013",0,255}, {L"DeathAdder 1800",0,255}
};
static_assert(_countof(specs)==ModelCount);
enum Link { Cable, ChargingCable, Radio, Cell };
enum RateType { Standard, Extended, ExtendedFF, Extended1K };
struct Profile {
    const wchar_t* id;
    Model model;
    Link link;
    RateType type=Standard;
    bool wired() const {return link==Cable || link==ChargingCable;}
    int maxHz() const {return type==Standard || type==Extended1K?1000:8000;}
    bool offers(int rate) const {
        return rate==125 || rate==500 || rate==1000 ||
            (maxHz()==8000 && (rate==2000 || rate==4000 || rate==8000));
    }
};
constexpr Profile profiles[]={
    {L"00de",Viper,ChargingCable}, {L"00df",Viper,Radio},
    {L"00c2",DeathAdder,ChargingCable}, {L"00c3",DeathAdder,Radio,ExtendedFF},
    {L"00b6",DeathAdder,ChargingCable}, {L"00b7",DeathAdder,Radio},
    {L"0078",ViperOriginal,Cable}, {L"007a",Ultimate,ChargingCable}, {L"007b",Ultimate,Radio},
    {L"008a",Mini,Cable}, {L"0091",EightK,Cable,ExtendedFF},
    {L"009e",MiniSE,ChargingCable,Extended1K}, {L"009f",MiniSE,Radio,Extended},
    {L"00a5",V2Pro,ChargingCable}, {L"00a6",V2Pro,Radio},
    {L"00b8",V3Hyper,Cell}, {L"00c0",V3Pro,ChargingCable}, {L"00c1",V3Pro,Radio,Extended},
    {L"00e5",V4Pro,ChargingCable,Extended}, {L"00e6",V4Pro,Radio,Extended},
    {L"005c",DAElite,Cable}, {L"006e",DAEssential,Cable}, {L"0071",DAEssential,Cable},
    {L"0098",DAEssential,Cable}, {L"0084",DAV2,Cable},
    {L"007c",DAV2Pro,ChargingCable}, {L"007d",DAV2Pro,Radio},
    {L"008c",DAV2Mini,Cable}, {L"009c",DAV2X,Cell}, {L"00a1",DAV2Lite,Cable},
    {L"00b2",DAV3,Cable,Extended}, {L"00c4",DAV3Hyper,ChargingCable}, {L"00c5",DAV3Hyper,Radio},
    {L"00be",DAV4Pro,ChargingCable,Extended}, {L"00bf",DAV4Pro,Radio,Extended},
    {L"0043",DAChroma,Cable}, {L"004f",DA2000,Cable}, {L"005f",DA2000,Cable}, {L"0054",DA3500,Cable},
    {L"0037",DA2013,Cable}, {L"0038",DA1800,Cable}
};
inline const Profile* byId(const wchar_t* id){
    for(auto& p:profiles)if(!_wcsicmp(id,p.id))return &p;
    return nullptr;
}
constexpr int rateOptions[]={125,500,1000,2000,4000,8000};
inline const wchar_t* nameOf(Model m){return specs[m].name;}
inline int limitOf(Model m){return specs[m].maxDpi;}

inline bool english=false;
inline const wchar_t* tr(const wchar_t* cn,const wchar_t* en){return english?en:cn;}
