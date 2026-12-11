#include <array>
#include <cassert>
#include <cstdint>
#include <cstring>
#include <map>
#include <vector>
#include <atomic>
#include <string>
#define __thiscall
#define __fastcall
#define __cdecl
std::vector<std::uint8_t> memory(0x700010);
std::uintptr_t gBase=reinterpret_cast<std::uintptr_t>(memory.data());
#include "../src/ResultsInputGuard.h"
using HWND=void*;
using DWORD=std::uint32_t;
using SIZE_T=std::size_t;
constexpr int VK_F11=0x7A,VK_CONTROL=0x11,VK_SHIFT=0x10;
constexpr unsigned MB_OK=0,MB_ICONINFORMATION=0x40,MB_SETFOREGROUND=0x10000;
namespace menu_input_diagnostic { extern std::atomic<bool> stop; }
unsigned tick{},dialogs{};
std::wstring message;
std::map<std::uintptr_t,std::vector<std::uint8_t>> processValues;
void* GetCurrentProcess() { return reinterpret_cast<void*>(1); }
DWORD GetCurrentProcessId() { return 10; }
HWND GetForegroundWindow() { return reinterpret_cast<void*>(1); }
DWORD GetWindowThreadProcessId(HWND,DWORD* process) { *process=tick==0 ? 20 : 10;return 1; }
short GetAsyncKeyState(int key) {
    const bool down=(key==VK_F11 && (tick==1 || tick==2)) ||
        (tick==4 && (key==VK_CONTROL || key==VK_SHIFT || key=='I'));
    return down ? static_cast<short>(0x8000) : 0;
}
bool ReadProcessMemory(void*,const void* at,void* out,SIZE_T length,SIZE_T* bytes) {
    auto found=processValues.find(reinterpret_cast<std::uintptr_t>(at));
    if (found==processValues.end() || found->second.size()!=length) { *bytes=0;return false; }
    std::memcpy(out,found->second.data(),length);*bytes=length;return true;
}
int MessageBoxW(HWND,const wchar_t* text,const wchar_t*,unsigned) { ++dialogs;message=text;return 0; }
void Sleep(unsigned delay) { assert(delay==50);if (++tick==5) menu_input_diagnostic::stop=true; }
#define _WIN32
#include "../src/MenuInputDiagnostic.h"
int main() {
    menu_input_diagnostic::Hotkey key;
    assert(!key.Poll(true,false));
    assert(key.Poll(true,true));assert(!key.Poll(true,true));
    assert(!key.Poll(true,false));assert(key.Poll(true,true));
    assert(!key.Poll(false,true));assert(key.Poll(true,true));
    std::map<std::uintptr_t,std::vector<std::uint8_t>> values;
    const auto put=[&](std::uintptr_t at,auto data) {
        std::vector<std::uint8_t> bytes(sizeof(data));std::memcpy(bytes.data(),&data,sizeof(data));values[at]=bytes;
    };
    const auto read=[&](std::uintptr_t at,auto& value) {
        auto found=values.find(at);
        if (found==values.end() || found->second.size()!=sizeof(value)) return false;
        std::memcpy(&value,found->second.data(),sizeof(value));return true;
    };
    auto state=menu_input_diagnostic::ReadState(read);
    assert(!state.input && state.enabled==-1 && state.slot==-1);
    put(gBase+result_input::FengRva,std::uintptr_t{0x1000});put(0x1000,std::uintptr_t{0x2000});
    put(gBase+result_input::InputArrayRva,std::uintptr_t{0x3000});put(0x3000,std::uintptr_t{0x4000});
    put(0x426C,int{0});put(0x4268,int{0});put(0x4270,std::uintptr_t{0x5000});
    result_input::recoveryPending=true;result_input::renderServices=123;result_input::lastScreenCount=2;
    state=menu_input_diagnostic::ReadState(read);
    assert(state.feng==0x1000 && state.core==0x2000 && state.array==0x3000 && state.input==0x4000);
    assert(state.actions==0x5000 && state.slot==0 && state.enabled==0 && state.pending);
    assert(state.renders==123 && state.screens==2);
    values.erase(0x426C);values.erase(0x4270);
    state=menu_input_diagnostic::ReadState(read);
    assert(state.enabled==-1 && !state.actions);
    put(gBase+result_input::InputArrayRva,std::uintptr_t{0});
    state=menu_input_diagnostic::ReadState(read);
    assert(!state.input && state.enabled==-1);
    result_input::frameServices=0;result_input::renderServices=0;result_input::raceServices=0;
    result_input::countScreens=nullptr;result_input::isEnabled=nullptr;result_input::setEnabled=nullptr;
    processValues=values;
    menu_input_diagnostic::stop=false;
    menu_input_diagnostic::Run();
    assert(tick==5 && dialogs==2);
    assert(message.find(L"wrapper 0  UI render 0  race 0")!=std::wstring::npos);
    assert(message.find(L"Drag V9")!=std::wstring::npos);

}
