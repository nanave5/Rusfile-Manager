#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <Xinput.h>
#include <string>
#include <initializer_list>

// Resolve only system DLLs at runtime; no XInput import library or bundled DLL.
class XInputBackend {
    using GetState = DWORD (WINAPI *)(DWORD,XINPUT_STATE*);
    HMODULE module=nullptr;
    GetState getState=nullptr;
    int slot=-1;
public:
    XInputBackend()=default;
    XInputBackend(const XInputBackend&)=delete;
    XInputBackend& operator=(const XInputBackend&)=delete;
    ~XInputBackend(){if(module)FreeLibrary(module);}
    bool load(){
        if(getState)return true;
        wchar_t dir[MAX_PATH+1]={};
        const auto n=GetSystemDirectoryW(dir,MAX_PATH+1);
        if(!n||n>MAX_PATH)return false;
        const std::wstring base(dir,n);
        for(const auto *name:{L"xinput1_4.dll",L"xinput1_3.dll",L"xinput9_1_0.dll"}){
            module=LoadLibraryW((base+L"\\"+name).c_str());
            if(!module)continue;
            getState=reinterpret_cast<GetState>(GetProcAddress(module,"XInputGetState"));
            if(getState)return true;
            FreeLibrary(module);module=nullptr;
        }
        return false;
    }
    bool poll(XINPUT_STATE &state,bool &changed){
        changed=false;if(!getState)return false;
        if(slot>=0&&getState(DWORD(slot),&state)==ERROR_SUCCESS)return true;
        const int old=slot;slot=-1;
        for(DWORD i=0;i<XUSER_MAX_COUNT;++i){
            if(int(i)==old)continue;
            if(getState(i,&state)==ERROR_SUCCESS){slot=int(i);changed=true;return true;}
        }
        changed=old>=0;return false;
    }
};
