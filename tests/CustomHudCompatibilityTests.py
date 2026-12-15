from pathlib import Path
import struct
import subprocess
import tempfile
import sys

root=Path(__file__).resolve().parents[1]
assert len(sys.argv)>1,'Pass one or more original CustomHud.asi reference files; these are not redistributed.'

hud=(root/'src/NativeDragHud.h').read_text()
update_prefix=hud.split('void __fastcall UpdateHook(',1)[1].split('struct HudScope',1)[0].split('{',1)[1]
render_prefix=hud.split('void __fastcall BeginRenderHook(',1)[1].split('originalBeginRender',1)[0].split('{',1)[1]
assert 'custom_hud_compat::Service();' in update_prefix
assert 'custom_hud_compat::Service();' in render_prefix
harness=r'''
#include <cassert>
#include <cstdint>
#include <cstring>
#include <vector>
#include <fstream>
#include <stdexcept>
#include <sys/mman.h>
#include "CustomHudPolicy.h"
#define __thiscall
#define __fastcall
using LPCWSTR=const wchar_t*;
constexpr unsigned GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS=4,GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT=2;
using LONG=std::int32_t;using ULONGLONG=std::uint64_t;using HMODULE=void*;using LPVOID=void*;
constexpr unsigned IMAGE_DOS_SIGNATURE=0x5A4D,IMAGE_NT_SIGNATURE=0x4550,IMAGE_NT_OPTIONAL_HDR32_MAGIC=0x10B;
constexpr unsigned PAGE_GUARD=0x100,PAGE_READWRITE=4,PAGE_WRITECOPY=8,PAGE_EXECUTE_READWRITE=0x40,PAGE_EXECUTE_WRITECOPY=0x80;
struct IMAGE_DOS_HEADER{std::uint16_t e_magic;char padding[58];LONG e_lfanew;};
struct IMAGE_NT_HEADERS32{unsigned Signature;char file[20];struct{std::uint16_t Magic;char rest[54];unsigned SizeOfImage;}OptionalHeader;};
struct MEMORY_BASIC_INFORMATION{void* AllocationBase;unsigned Protect;};
std::uintptr_t gBase=0x400000;constexpr std::uintptr_t RaceStatusRva=0x698284,RaceParametersOffset=0x6A1C;
std::uintptr_t modBase=0x10000000;std::size_t modSize{};bool modulePresent{},gHookEnabled{},enableOK=true,createOK=true,writable=true;
ULONGLONG clockNow=10000;std::vector<void*> gOwnedHooks;int creates{},enables{},removes{},frames{};
HMODULE gModule=reinterpret_cast<void*>(0x20000000);
void* GetModuleHandleW(const wchar_t* name){assert(!name);return reinterpret_cast<void*>(gBase);}
bool GetModuleHandleExW(unsigned flags,LPCWSTR address,HMODULE* out){assert(flags==6);auto a=reinterpret_cast<std::uintptr_t>(address);if(!modulePresent || a<modBase || a>=modBase+modSize)return false;*out=reinterpret_cast<void*>(modBase);return true;}
ULONGLONG GetTickCount64(){return clockNow;}
bool ReadableMemory(const void* p,std::size_t n){auto a=reinterpret_cast<std::uintptr_t>(p);return (a>=gBase && a+n<=gBase+0x700000)||(a>=modBase && a+n<=modBase+modSize);}
bool ExecutableMemory(const void* p){return ReadableMemory(p,1);}
std::size_t VirtualQuery(const void*,MEMORY_BASIC_INFORMATION* m,std::size_t){m->AllocationBase=reinterpret_cast<void*>(modBase);m->Protect=writable?PAGE_READWRITE:2;return sizeof(*m);}
constexpr int MH_OK=0;
int MH_EnableHook(void*){++enables;return enableOK?MH_OK:1;}
int MH_RemoveHook(void*){++removes;return MH_OK;}
namespace native_drag_hud{template<class T>T& Field(void* p,std::size_t o){return *reinterpret_cast<T*>(static_cast<std::uint8_t*>(p)+o);}}
namespace loading{bool IsAuthoredDrag(void* p){return p==reinterpret_cast<void*>(123);}}
namespace result_input{void FrameHook(void*,void*){++frames;}}
std::uint64_t OriginalCustom(void*,int);
template<class T>void CreateRuntimeHook(std::uintptr_t rva,LPVOID,T& original){if(!createOK)throw std::runtime_error("mock create failure");++creates;gOwnedHooks.push_back(reinterpret_cast<void*>(gBase+rva));original=reinterpret_cast<T>(&OriginalCustom);}
#include "CustomHudCompatibility.h"
int nativeCalls{},customCalls{};bool currentFeature=true;
std::uint64_t OriginalCustom(void*,int mode){++customCalls;*custom_hud_compat::enabledFlag=currentFeature;return 0x1234567800000000ULL | (static_cast<unsigned>(mode)&0xFFFBF7FD);}
std::uint64_t NativeFeatures(void*,int mode){++nativeCalls;return 0x8765432100000000ULL | static_cast<unsigned>(mode);}
void ActualUpdatePrefix(){UPDATE_PREFIX}
void ActualRenderPrefix(){RENDER_PREFIX}
int main(int argc,char** argv){
 assert(argc==4);modSize=std::stoul(argv[2],nullptr,16);auto target=modBase+std::stoul(argv[3],nullptr,16);
 auto game=mmap(reinterpret_cast<void*>(gBase),0x700000,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED_NOREPLACE,-1,0);assert(game==reinterpret_cast<void*>(gBase));
 auto mod=mmap(reinterpret_cast<void*>(modBase),modSize,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED_NOREPLACE,-1,0);assert(mod==reinterpret_cast<void*>(modBase));
 std::ifstream in(argv[1],std::ios::binary);in.read(static_cast<char*>(mod),modSize);assert(in.gcount()==static_cast<std::streamsize>(modSize));
 auto call=reinterpret_cast<std::uint8_t*>(gBase+0x1E6F7B);call[0]=0xE8;auto displacement=static_cast<std::int32_t>(target-reinterpret_cast<std::uintptr_t>(call+5));std::memcpy(call+1,&displacement,4);
 const auto probe=drag::CustomHudProbe::Read(reinterpret_cast<std::uint8_t*>(target),35);assert(probe.nativeFeatures==gBase+0x1DC4B0 && probe.enabledFlag>=modBase);
 auto flag=reinterpret_cast<bool*>(static_cast<std::uintptr_t>(probe.enabledFlag));*flag=true;
 custom_hud_compat::Service();assert(creates==0);gHookEnabled=true;
 custom_hud_compat::Service();assert(creates==0);modulePresent=true;clockNow+=1001;
 auto saved=*reinterpret_cast<std::uint8_t*>(target);*reinterpret_cast<std::uint8_t*>(target)=0x90;
 custom_hud_compat::Service();assert(creates==0 && *flag);*reinterpret_cast<std::uint8_t*>(target)=saved;
 clockNow+=1001;writable=false;custom_hud_compat::Service();assert(creates==0);writable=true;
 clockNow+=1001;createOK=false;custom_hud_compat::Service();assert(creates==0 && gOwnedHooks.empty());createOK=true;
 clockNow+=1001;enableOK=false;custom_hud_compat::Service();assert(!custom_hud_compat::installed && gOwnedHooks.empty() && removes==1);enableOK=true;
 clockNow+=1001;assert(frames==0);ActualUpdatePrefix();assert(custom_hud_compat::installed && gOwnedHooks.size()==1 && gOwnedHooks[0]==reinterpret_cast<void*>(target));
 custom_hud_compat::nativeFeatures=&NativeFeatures;
 auto status=reinterpret_cast<void*>(gBase+0x500000);*reinterpret_cast<void**>(gBase+RaceStatusRva)=status;
 auto params=reinterpret_cast<void**>(static_cast<std::uint8_t*>(status)+RaceParametersOffset);*params=reinterpret_cast<void*>(123);
 auto gameState=reinterpret_cast<int*>(gBase+0x699BBC);*gameState=6;
 ActualUpdatePrefix();assert(!*flag && frames==0);
 assert(custom_hud_compat::FeaturesHook(nullptr,nullptr,0x40002)==0x8765432100040002ULL && !*flag && nativeCalls==1 && customCalls==0);
 for(int i=0;i<120;++i){ActualUpdatePrefix();ActualRenderPrefix();}assert(frames==0);
 assert(!*flag);
 *params=nullptr;custom_hud_compat::Service();assert(*flag);
 currentFeature=false;assert(custom_hud_compat::FeaturesHook(nullptr,nullptr,0x40002)==0x1234567800000000ULL && !*flag && customCalls==1);
 custom_hud_compat::Service();assert(!*flag);
 *params=reinterpret_cast<void*>(123);custom_hud_compat::Service();assert(!*flag);*gameState=3;custom_hud_compat::Service();assert(!*flag);
 *flag=true;*gameState=6;custom_hud_compat::FrameHook(nullptr,nullptr);assert(frames==1 && !*flag);
 *gameState=3;custom_hud_compat::FrameHook(nullptr,nullptr);assert(frames==2 && *flag);
 drag::CustomHudSuspension policy;assert(!policy.Apply(false,true));assert(!policy.Apply(false,false));
 assert(!policy.Apply(true,true));assert(!policy.Apply(false,true));assert(policy.Apply(false,false));
 munmap(game,0x700000);munmap(mod,modSize);
}
'''
with tempfile.TemporaryDirectory() as temp:
    temp=Path(temp);cpp=temp/'bridge.cpp';exe=temp/'bridge';cpp.write_text(harness.replace('UPDATE_PREFIX',update_prefix).replace('RENDER_PREFIX',render_prefix))
    subprocess.run(['g++','-std=c++17','-pthread','-Wall','-Wextra','-Werror','-I'+str(root/'src'),str(cpp),'-o',str(exe)],check=True)
    for arg in sys.argv[1:]:
        data=Path(arg).read_bytes();u16=lambda p:struct.unpack_from('<H',data,p)[0];u32=lambda p:struct.unpack_from('<I',data,p)[0]
        pe=u32(0x3c);opt=pe+24;assert u32(opt+28)==0x10000000
        size=u32(opt+56);image=bytearray(size);headers=u32(opt+60);image[:headers]=data[:headers]
        section=opt+u16(pe+20)
        for i in range(u16(pe+6)):
            h=section+i*40;v=u32(h+12);raw=u32(h+20);length=u32(h+16);image[v:v+length]=data[raw:raw+length]
        code=bytes.fromhex('558becff7508b8b0c45d00ffd08bc8d1e980e10125fdf7fbff880d')
        target=image.find(code);assert target>=0 and image.find(code,target+1)<0
        fixture=temp/'module.bin';fixture.write_bytes(image)
        subprocess.run([str(exe),str(fixture),f'{size:x}',f'{target:x}'],check=True)
        print('PASS:',Path(arg).name,'original module layout: optional detection, late load, unknown-code rejection, write protection, hook creation/enable rollback, zero frontend callbacks, drag suspension from HUD update/render, 64-bit HUD bits, restored custom behavior, abort/menu exit, original frame chain')
