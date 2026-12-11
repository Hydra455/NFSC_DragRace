#pragma once
#include <cstdint>
#include <atomic>
#include <cwchar>
#include <iterator>

namespace result_input {
constexpr unsigned InputArrayRva=0x697814;
constexpr unsigned QueueTailRva=0x184128;
constexpr unsigned QueueExitRva=0x184158;
constexpr unsigned FengRva=0x697A78;
constexpr unsigned FrameRva=0x172280;
constexpr unsigned CountScreensRva=0x1EC010;
constexpr unsigned IsEnabledRva=0x278960;
constexpr unsigned SetEnabledRva=0x294A50;
using FrameFunction=void(__thiscall*)(void*);
using CountFunction=int(__thiscall*)(void*,int);
using EnabledFunction=bool(__thiscall*)(void*);
using SetEnabledFunction=void(__thiscall*)(void*,bool);
FrameFunction originalFrame{};
CountFunction countScreens{};
EnabledFunction isEnabled{};
SetEnabledFunction setEnabled{};
std::atomic<bool> recoveryPending{};
std::atomic<unsigned> repairs{},frameServices{},renderServices{},raceServices{},recoveryEpoch{};
std::atomic<int> lastScreenCount{-1};
thread_local unsigned ownerEpoch{};

bool OwnsRecovery() { return ownerEpoch && ownerEpoch==recoveryEpoch.load(); }

void ArmRecovery() { ownerEpoch=++recoveryEpoch;lastScreenCount=-1;recoveryPending=true; }
void CancelRecovery() { recoveryPending=false;++recoveryEpoch; }

void* InputObject() {
    auto array=*reinterpret_cast<void* const*>(gBase+InputArrayRva);
    return array ? *static_cast<void* const*>(array) : nullptr;
}

void RecoverMenuInput(void* feng) {
    if (!recoveryPending.load() || !OwnsRecovery() || !feng || !countScreens || !isEnabled || !setEnabled ||
        *reinterpret_cast<void* const*>(gBase+FengRva)!=feng) return;
    auto input=InputObject();
    auto core=*static_cast<void* const*>(feng);
    if (!input || !core) return;
    const int screens=countScreens(core,100);
    lastScreenCount=screens;
    if (screens<=0 || InputObject()!=input) return;
    recoveryPending=false;
    if (!isEnabled(input)) {
        setEnabled(input,true);
        ++repairs;
    }
}

void FrameHookService(void* feng) {
    ++frameServices;
    RecoverMenuInput(feng);
}

void __fastcall FrameHook(void* feng,void*) {
    originalFrame(feng);
    FrameHookService(feng);
}

void ServiceUiRender() {
    ++renderServices;
    if (recoveryPending.load() && OwnsRecovery())
        RecoverMenuInput(*reinterpret_cast<void* const*>(gBase+FengRva));
}

void ServiceRaceUpdate() {
    ++raceServices;
    if (recoveryPending.load() && OwnsRecovery())
        RecoverMenuInput(*reinterpret_cast<void* const*>(gBase+FengRva));
}

extern "C" {
void* NFSCDragInputOriginalTail{};
void* NFSCDragInputTailExit{};
#if defined(_MSC_VER)
__declspec(noinline)
#else
__attribute__((noinline))
#endif
bool __cdecl NFSCDragInputReady() {
    auto array=*reinterpret_cast<void* const*>(gBase+InputArrayRva);
    return array && *static_cast<void* const*>(array);
}
}

#if defined(_MSC_VER)
__declspec(naked) void QueueTailHook() {
    __asm {
        pushfd
        pushad
        call NFSCDragInputReady
        test al, al
        jz withoutInput
        popad
        popfd
        jmp dword ptr [NFSCDragInputOriginalTail]
    withoutInput:
        popad
        popfd
        jmp dword ptr [NFSCDragInputTailExit]
    }
}
#elif defined(__i386__)
__attribute__((naked)) void QueueTailHook() {
    __asm__ volatile(
        "pushfl\n\t"
        "pushal\n\t"
        "call _NFSCDragInputReady\n\t"
        "testb %al, %al\n\t"
        "jz 1f\n\t"
        "popal\n\t"
        "popfl\n\t"
        "jmp *_NFSCDragInputOriginalTail\n"
        "1: popal\n\t"
        "popfl\n\t"
        "jmp *_NFSCDragInputTailExit");
}
#endif
}
