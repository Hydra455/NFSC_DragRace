from pathlib import Path
import subprocess
import tempfile
root=Path(__file__).resolve().parents[1]
runtime=(root/'src/Runtime.cpp').read_text();menu=(root/'src/QuickRaceMenu.h').read_text();loading=(root/'src/RaceLoading.h').read_text()
check=runtime[runtime.index('bool ReadableMemory('):runtime.index('void InstallRuntime()')].replace('#include "CustomHudCompatibility.h"','')
patch=menu[menu.index('bool ReplaceWord('):menu.index('\nvoid EnableDragMenu()')]
scope=loading[loading.index('thread_local bool raceStarting'):loading.index('template<class T> bool ReadValue')]
race=runtime[runtime.index('bool ActiveParameters('):runtime.index('bool ScopedPlayer(')]
stub=r'''
#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <stdexcept>
#include <vector>
#define __declspec(x)
#define __fastcall
using DWORD=std::uint32_t;using LONG=std::int32_t;using LPVOID=void*;
constexpr DWORD MEM_COMMIT=0x1000,PAGE_NOACCESS=1,PAGE_READONLY=2,PAGE_READWRITE=4,PAGE_EXECUTE=16,PAGE_EXECUTE_READ=32,PAGE_EXECUTE_READWRITE=64,PAGE_EXECUTE_WRITECOPY=128,PAGE_GUARD=256;
constexpr unsigned IMAGE_DOS_SIGNATURE=0x5A4D,IMAGE_NT_SIGNATURE=0x4550,IMAGE_FILE_MACHINE_I386=0x14C,IMAGE_NT_OPTIONAL_HDR32_MAGIC=0x10B;
struct IMAGE_DOS_HEADER { std::uint16_t e_magic;char rest[58];LONG e_lfanew; };
struct IMAGE_NT_HEADERS32 { unsigned Signature;struct{unsigned Machine;}FileHeader;struct{unsigned Magic,SizeOfImage;}OptionalHeader; };
struct MEMORY_BASIC_INFORMATION {void* BaseAddress;std::size_t RegionSize;DWORD State,Protect;};
std::vector<std::uint8_t> image(0x800000);
std::uintptr_t gBase=reinterpret_cast<std::uintptr_t>(image.data());
constexpr std::uintptr_t RaceStatusRva=0x698284,RaceParametersOffset=0x6A1C;
std::uintptr_t blocked{};DWORD blockedProtection=PAGE_READWRITE;
std::size_t VirtualQuery(const void* p,MEMORY_BASIC_INFORMATION* out,std::size_t) {
 auto n=reinterpret_cast<std::uintptr_t>(p);
 if(n<gBase||n>=gBase+image.size())return 0;
 *out={image.data(),image.size(),MEM_COMMIT,n==blocked?blockedProtection:PAGE_EXECUTE_READ};return sizeof(*out);
}
bool protectSucceeds=true,racePatch=false;
bool VirtualProtect(void* p,std::size_t,DWORD,DWORD* previous) {
 *previous=PAGE_EXECUTE_READ;
 if(racePatch){*static_cast<unsigned*>(p)=777;racePatch=false;}
 return protectSucceeds;
}
LONG InterlockedCompareExchange(volatile LONG* p,LONG value,LONG expected){auto old=*p;if(old==expected)*p=value;return old;}
void Require(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
template<class T>T Load(const T& value){return value;}
void Store(LONG& target,LONG value){target=value;}
LONG InterlockedIncrement(LONG* p){return ++*p;}
struct GateLock{GateLock(){}~GateLock(){}};
struct State{void Reset(){}};
State gMechanics,gLaneAssist,gLaneRequests,gNativeLane,gLane,gBinding;
void* gPlayerEngine{};void* gPlayerInput{};
float gPlayerRpm{},gPlayerRedline{},gPlayerSpeedKph{},gPlayerInductionPsi{};
int gPlayerInductionType{};
int gPlayerGear{};bool gNativeBlown{};unsigned gTickCount{};
LONG gLatched{},gTarget{},gLatchCount{};
namespace drag{bool IsAuthoredDrag(int value,unsigned key){return value==2&&key!=0;}}
int raceType=2;
int NativeType(void*){return raceType;}
unsigned Key(void*){return 42;}
using RaceTypeFunction=int(*)(void*);
RaceTypeFunction gOriginal=&NativeType;
auto gGetKey=&Key;
bool gHookCreated{},gHookEnabled{};
constexpr int MH_OK=0,MH_ERROR_ENABLED=1,MH_ERROR_ALREADY_CREATED=2,MH_ERROR_UNSUPPORTED_FUNCTION=3;
std::map<void*,bool> hooks;
void* creationFailure{};void* enableFailure{};
std::vector<void*> removed;
int MH_CreateHook(void* p,void*,void** trampoline){if(hooks.count(p))return MH_ERROR_ALREADY_CREATED;if(p==creationFailure)return MH_ERROR_UNSUPPORTED_FUNCTION;hooks[p]=false;*trampoline=p;return MH_OK;}
int MH_EnableHook(void* p){if(p==enableFailure)return MH_ERROR_UNSUPPORTED_FUNCTION;hooks.at(p)=true;return MH_OK;}
int MH_DisableHook(void* p){hooks.at(p)=false;return MH_OK;}
int MH_RemoveHook(void* p){removed.push_back(p);hooks.erase(p);return MH_OK;}
const char* MH_StatusToString(int){return "mock";}
'''
main=r'''
int main(){
 auto dos=reinterpret_cast<IMAGE_DOS_HEADER*>(image.data());dos->e_magic=IMAGE_DOS_SIGNATURE;dos->e_lfanew=0x100;
 auto nt=reinterpret_cast<IMAGE_NT_HEADERS32*>(image.data()+0x100);nt->Signature=IMAGE_NT_SIGNATURE;nt->FileHeader.Machine=IMAGE_FILE_MACHINE_I386;nt->OptionalHeader.Magic=IMAGE_NT_OPTIONAL_HDR32_MAGIC;nt->OptionalHeader.SizeOfImage=image.size();
 image[0xA81B0]=0xE9;image[0xA81B1]=0x12;
 image[0x2F1010]=0xC3;image[0x2F101F]=0x7F;
 CheckCode();
 blocked=gBase+0x2F1010;
 try{CheckCode();assert(false);}catch(const std::runtime_error&){}
 blockedProtection=PAGE_EXECUTE_READ|PAGE_GUARD;
 try{CheckCode();assert(false);}catch(const std::runtime_error&){}
 blocked=0;nt->FileHeader.Machine=0x8664;
 try{CheckCode();assert(false);}catch(const std::runtime_error&){}
 nt->FileHeader.Machine=IMAGE_FILE_MACHINE_I386;
 auto word=reinterpret_cast<unsigned*>(image.data()+0x700000);*word=100;
 assert(ReplaceWord(0x700000,100,200)&&*word==200);
 assert(ReplaceWord(0x700000,100,200));
 *word=999;assert(!ReplaceWord(0x700000,100,200)&&*word==999);
 *word=100;racePatch=true;assert(!ReplaceWord(0x700000,100,200)&&*word==777);
 *word=100;protectSucceeds=false;assert(!ReplaceWord(0x700000,100,200)&&*word==100);protectSucceeds=true;
 auto foreign=reinterpret_cast<void*>(gBase+0x700100);hooks[foreign]=false;
 void(*f)(){};
 CreateRuntimeHook(0xA81B0,nullptr,f);CreateRuntimeHook(0x2F1010,nullptr,f);
 EnableRuntimeHooks();assert(!hooks.at(foreign));
 assert(hooks.at(reinterpret_cast<void*>(gBase+0xA81B0)));
 RollbackRuntimeHooks();assert(hooks.size()==1&&!hooks.at(foreign));
 CreateRuntimeHook(0xA81B0,nullptr,f);creationFailure=reinterpret_cast<void*>(gBase+0x2F1010);
 try{CreateRuntimeHook(0x2F1010,nullptr,f);assert(false);}catch(const std::runtime_error&){}
 assert(gOwnedHooks.size()==1);RollbackRuntimeHooks();assert(hooks.size()==1);
 creationFailure=nullptr;CreateRuntimeHook(0xA81B0,nullptr,f);CreateRuntimeHook(0x2F1010,nullptr,f);
 enableFailure=reinterpret_cast<void*>(gBase+0x2F1010);
 try{EnableRuntimeHooks();assert(false);}catch(const std::runtime_error&){}
 RollbackRuntimeHooks();assert(hooks.size()==1&&!hooks.at(foreign));
 auto raceStatus=image.data()+0x1000;
 *reinterpret_cast<void**>(image.data()+RaceStatusRva)=raceStatus;
 *reinterpret_cast<void**>(raceStatus+RaceParametersOffset)=reinterpret_cast<void*>(123);
 gOriginal=&NativeType;
 {loading::RaceStartScope launch;assert(RaceTypeHook(reinterpret_cast<void*>(123),nullptr)==2);assert(gLatched==1&&gLatchCount==1);
 RaceTypeHook(reinterpret_cast<void*>(123),nullptr);assert(gLatchCount==1);}
 RaceTypeHook(reinterpret_cast<void*>(123),nullptr);assert(gLatchCount==1);
 {loading::RaceStartScope retry;RaceTypeHook(reinterpret_cast<void*>(123),nullptr);assert(gLatchCount==2);}
 raceType=1;{loading::RaceStartScope normal;RaceTypeHook(reinterpret_cast<void*>(123),nullptr);assert(!gLatched);}
}
'''
temporary=tempfile.TemporaryDirectory()
source=Path(temporary.name)/'runtime_compatibility.cpp';source.write_text(stub+'\nnamespace loading {\n'+scope+'\n}\n'+race+check+patch+main)
subprocess.run(['g++','-std=c++17','-Wall','-Wextra','-Werror','-O2',str(source),'-o',str(source.with_suffix(''))],check=True)
subprocess.run([str(source.with_suffix('').resolve())],check=True)
print('Modified-code startup, memory rejection, menu patch preservation, hook rollback, chained race launch/retry PASS')
