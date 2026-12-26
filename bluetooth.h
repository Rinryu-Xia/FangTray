#pragma once
// Read the Windows BLE battery property only for matching, connected containers.
// MinGW-w64 omits devquery.h. Resolve the two optional Win32 APIs at runtime.
namespace Ble {
struct Key { DEVPROPKEY property; ULONG store; PCWSTR locale; };
struct Value { Key key; DEVPROPTYPE type; ULONG length; void* buffer; };
using Query=HRESULT(WINAPI*)(ULONG,PCWSTR,ULONG,ULONG,const Key*,ULONG*,const Value**);
using Release=void(WINAPI*)(ULONG,const Value*);
constexpr DEVPROPKEY friendly={{0xa45c254e,0xdf1c,0x4efd,{0x80,0x20,0x67,0xd1,0x46,0xa8,0x50,0xe0}},14};
constexpr DEVPROPKEY container={{0x8c7ed206,0x3f8a,0x4827,{0xb3,0xab,0xae,0x9e,0x1f,0xae,0xfc,0x6c}},2};
constexpr DEVPROPKEY battery={{0x104ea319,0x6ee2,0x4701,{0xbd,0x47,0x8d,0xdb,0xf4,0x25,0xbb,0xe5}},2};
constexpr Key connected={{{0x78c34fc8,0x104a,0x4aca,{0x9e,0xa4,0x52,0x4d,0x52,0x99,0x6e,0x57}},55},0,nullptr};

inline bool property(DEVINST node,const DEVPROPKEY& key,DEVPROPTYPE expected,void* dst,ULONG size){
    DEVPROPTYPE type=0;
    return CM_Get_DevNode_PropertyW(node,&key,&type,(BYTE*)dst,&size,0)==CR_SUCCESS && type==expected;
}
inline bool online(DEVINST node){
    GUID guid{};
    if(!property(node,container,DEVPROP_TYPE_GUID,&guid,sizeof(guid)))return false;
    auto dll=GetModuleHandleW(L"cfgmgr32.dll");
    auto query=(Query)GetProcAddress(dll,"DevGetObjectProperties");
    auto release=(Release)GetProcAddress(dll,"DevFreeObjectProperties");
    if(!query || !release)return false;
    wchar_t id[40]{};
    if(!StringFromGUID2(guid,id,40))return false;
    const Value* values=nullptr;
    ULONG count=0;
    if(FAILED(query(2,id,0,1,&connected,&count,&values)))return false;
    bool ok=count==1 && values && values->type==DEVPROP_TYPE_BOOLEAN && values->length==1 &&
            values->buffer && *(BYTE*)values->buffer;
    if(values)release(count,values);
    return ok;
}
inline Model match(const wchar_t* name){
    if(!_wcsnicmp(name,L"Razer ",6))name+=6;
    for(Model model:{DAV2Pro,DAV2X}){
        auto n=nameOf(model);
        if(!_wcsnicmp(name,n,wcslen(n))){
            auto tail=name+wcslen(n);
            if(!*tail || !_wcsicmp(tail,L" (Bluetooth)") || !_wcsicmp(tail,L" (BT)"))return model;
        }
    }
    return Automatic;
}
inline Reading find(){
    Reading out;
    ULONG flags=CM_GETIDLIST_FILTER_ENUMERATOR|CM_GETIDLIST_FILTER_PRESENT;
    ULONG n=0;
    if(CM_Get_Device_ID_List_SizeW(&n,L"BTHLE",flags)!=CR_SUCCESS || n<2)return out;
    auto list=(wchar_t*)HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,(n+1)*sizeof(wchar_t));
    if(!list)return out;
    if(CM_Get_Device_ID_ListW(L"BTHLE",list,n,flags)==CR_SUCCESS){
        for(auto id=list;*id;id+=wcslen(id)+1){
            DEVINST node;
            if(CM_Locate_DevNodeW(&node,id,CM_LOCATE_DEVNODE_NORMAL)!=CR_SUCCESS)continue;
            wchar_t name[256]{};
            if(!property(node,friendly,DEVPROP_TYPE_STRING,name,sizeof(name)-sizeof(wchar_t)))continue;
            Model model=match(name);
            BYTE percent=0;
            if(!model || !property(node,battery,DEVPROP_TYPE_BYTE,&percent,1) || percent>100 || !online(node))continue;
            out.model=model;
            out.bluetooth=true;
            out.level=percent;
            out.detected=1u<<model;
            break;
        }
    }
    HeapFree(GetProcessHeap(),0,list);
    return out;
}
}
