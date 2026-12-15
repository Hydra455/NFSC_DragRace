#pragma once
#include "CustomHudPolicy.h"
#include <atomic>
#include <mutex>

namespace custom_hud_compat {
using FeaturesFunction=std::uint64_t(__thiscall*)(void*,int);
FeaturesFunction originalFeatures{},nativeFeatures{};
volatile bool* enabledFlag{};
drag::CustomHudSuspension suspension;
ULONGLONG nextProbe{};
bool installed{};
std::atomic_flag serviceBusy=ATOMIC_FLAG_INIT;
std::mutex applyMutex;

bool DragActive() {
    if (*reinterpret_cast<const int*>(gBase+0x699BBC)!=6) return false;
    auto status=*reinterpret_cast<void**>(gBase+RaceStatusRva);
    if (!status || !ReadableMemory(static_cast<std::uint8_t*>(status)+RaceParametersOffset,sizeof(void*)))
        return false;
    auto parameters=native_drag_hud::Field<void*>(status,RaceParametersOffset);
    return parameters && loading::IsAuthoredDrag(parameters);
}

void Apply(bool drag) {
    std::lock_guard<std::mutex> lock(applyMutex);
    if (enabledFlag) *enabledFlag=suspension.Apply(*enabledFlag,drag);
}

std::uint64_t __fastcall FeaturesHook(void* hud,void*,int mode) {
    const bool drag=DragActive();
    Apply(drag);
    if (drag) return nativeFeatures(hud,mode);
    return originalFeatures(hud,mode);
}

bool InModule(HMODULE module,std::uintptr_t address,std::size_t bytes) {
    auto base=reinterpret_cast<std::uintptr_t>(module);
    auto dos=reinterpret_cast<const IMAGE_DOS_HEADER*>(module);
    if (!ReadableMemory(dos,sizeof(*dos)) || dos->e_magic!=IMAGE_DOS_SIGNATURE ||
        dos->e_lfanew<static_cast<LONG>(sizeof(*dos)) || dos->e_lfanew>0x100000) return false;
    auto nt=reinterpret_cast<const IMAGE_NT_HEADERS32*>(base+dos->e_lfanew);
    if (!ReadableMemory(nt,sizeof(*nt)) || nt->Signature!=IMAGE_NT_SIGNATURE ||
        nt->OptionalHeader.Magic!=IMAGE_NT_OPTIONAL_HDR32_MAGIC) return false;
    const auto size=nt->OptionalHeader.SizeOfImage;
    return address>=base && address-base<=size && bytes<=size-(address-base) &&
        ReadableMemory(reinterpret_cast<const void*>(address),bytes);
}

void TryInstall() {
    auto call=reinterpret_cast<const std::uint8_t*>(gBase+0x1E6F7B);
    if (!ReadableMemory(call,5) || call[0]!=0xE8) return;
    std::int32_t displacement{};
    std::memcpy(&displacement,call+1,4);
    auto target=reinterpret_cast<std::uintptr_t>(call+5)+displacement;
    HMODULE module{};
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
        GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,reinterpret_cast<LPCWSTR>(target),&module) ||
        module==GetModuleHandleW(nullptr) || module==gModule ||
        !InModule(module,target,35) || !ExecutableMemory(reinterpret_cast<void*>(target))) return;
    const auto probe=drag::CustomHudProbe::Read(reinterpret_cast<const std::uint8_t*>(target),35);
    if (probe.nativeFeatures!=gBase+0x1DC4B0 || !InModule(module,probe.enabledFlag,1) ||
        !ExecutableMemory(reinterpret_cast<void*>(gBase+0x1DC4B0))) return;
    MEMORY_BASIC_INFORMATION memory{};
    if (!VirtualQuery(reinterpret_cast<const void*>(probe.enabledFlag),&memory,sizeof(memory)) ||
        memory.AllocationBase!=module || (memory.Protect & PAGE_GUARD)) return;
    const auto protection=memory.Protect & 0xFF;
    if (protection!=PAGE_READWRITE && protection!=PAGE_WRITECOPY &&
        protection!=PAGE_EXECUTE_READWRITE && protection!=PAGE_EXECUTE_WRITECOPY) return;
    try {
        CreateRuntimeHook(target-gBase,reinterpret_cast<LPVOID>(&FeaturesHook),originalFeatures);
    } catch (const std::exception&) { return; }
    enabledFlag=reinterpret_cast<volatile bool*>(probe.enabledFlag);
    nativeFeatures=reinterpret_cast<FeaturesFunction>(gBase+0x1DC4B0);
    if (MH_EnableHook(reinterpret_cast<void*>(target))!=MH_OK) {
        MH_RemoveHook(reinterpret_cast<void*>(target));
        gOwnedHooks.pop_back();
        enabledFlag=nullptr;
        originalFeatures=nativeFeatures=nullptr;
        return;
    }
    installed=true;
}

void Service() {
    if (!gHookEnabled || serviceBusy.test_and_set(std::memory_order_acquire)) return;
    struct ReleaseService {
        ~ReleaseService() { serviceBusy.clear(std::memory_order_release); }
    } releaseService;
    if (!installed) {
        const auto now=GetTickCount64();
        if (now<nextProbe) return;
        nextProbe=now+1000;
        TryInstall();
    }
    Apply(DragActive());
}

void __fastcall FrameHook(void* feng,void*) {
    result_input::FrameHook(feng,nullptr);
    Service();
}
}
