#pragma once
#include <cwchar>
#include <cstdint>
#include <iterator>

namespace result_watch {
enum class Phase : LONG { Idle, Queued, SmokeCleanup, RacerFailure, StopTimer, StopRacing, HudRelease, Camera, Results, Returned };
volatile LONG phase{},armed{},reported{};
DWORD started{},thread{};
PVOID handler{};

void Mark(Phase value) { InterlockedExchange(&phase,static_cast<LONG>(value)); }
void Disarm() { InterlockedExchange(&armed,0); }

LONG CALLBACK Exception(EXCEPTION_POINTERS* pointers) {
    if (!pointers || !pointers->ExceptionRecord || !pointers->ContextRecord ||
        !InterlockedCompareExchange(&armed,0,0) || thread!=GetCurrentThreadId() ||
        GetTickCount()-started>10000) return EXCEPTION_CONTINUE_SEARCH;
    const auto record=pointers->ExceptionRecord;
    if (record->ExceptionCode!=EXCEPTION_ACCESS_VIOLATION && record->ExceptionCode!=EXCEPTION_ILLEGAL_INSTRUCTION &&
        record->ExceptionCode!=EXCEPTION_INT_DIVIDE_BY_ZERO && record->ExceptionCode!=EXCEPTION_IN_PAGE_ERROR)
        return EXCEPTION_CONTINUE_SEARCH;
    if (InterlockedCompareExchange(&reported,1,0)) return EXCEPTION_CONTINUE_SEARCH;
    constexpr const wchar_t* names[]={L"idle",L"queued after HUD update",L"smoke cleanup",L"racer failure",
        L"stop timer",L"stop racing",L"HUD release",L"race-over camera",L"native results",L"after native results returned"};
    const auto current=InterlockedCompareExchange(&phase,0,0);
    HMODULE module{};
    wchar_t path[MAX_PATH]{};
    if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        reinterpret_cast<LPCWSTR>(record->ExceptionAddress),&module))
        GetModuleFileNameW(module,path,MAX_PATH);
    path[MAX_PATH-1]=L'\0';
    auto name=path;
    for (auto cursor=path;*cursor;++cursor) if (*cursor==L'\\' || *cursor==L'/') name=cursor+1;
    const auto address=reinterpret_cast<std::uintptr_t>(record->ExceptionAddress);
    const auto relative=module ? address-reinterpret_cast<std::uintptr_t>(module) : address;
    const auto accessed=record->NumberParameters>1 ? record->ExceptionInformation[1] : 0;
    const auto operation=record->NumberParameters ? record->ExceptionInformation[0] : 0;
    wchar_t message[1024]{};
    std::swprintf(message,std::size(message),
        L"Drag smoke V9: exception during the results transition.\n\nPhase: %ls\nCode: %08X\nModule: %ls\nOffset: %08X\nAddress: %08X\nAccess: %u at %08X\nEAX %08X  ECX %08X  EDX %08X\n\nPlease capture this dialog. No log was written.\nThis report does not attempt to recover from the exception.",
        current>=0 && current<static_cast<LONG>(std::size(names)) ? names[current] : L"unknown",
        static_cast<unsigned>(record->ExceptionCode),*name ? name : L"unmapped or generated code",
        static_cast<unsigned>(relative),static_cast<unsigned>(address),static_cast<unsigned>(operation),
        static_cast<unsigned>(accessed),static_cast<unsigned>(pointers->ContextRecord->Eax),
        static_cast<unsigned>(pointers->ContextRecord->Ecx),static_cast<unsigned>(pointers->ContextRecord->Edx));
    MessageBoxW(nullptr,message,L"NFSC_DragRace - results exception",MB_OK|MB_ICONERROR|MB_TASKMODAL|MB_SETFOREGROUND);
    return EXCEPTION_CONTINUE_SEARCH;
}

void Arm() {
    if (!handler) handler=AddVectoredExceptionHandler(0,&Exception);
    thread=GetCurrentThreadId();started=GetTickCount();
    InterlockedExchange(&reported,0);
    Mark(Phase::Queued);
    InterlockedExchange(&armed,1);
}
}
