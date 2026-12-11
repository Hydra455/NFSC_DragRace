#pragma once
#include <atomic>
#include <cstdint>
#include <cwchar>
#include <iterator>
#include <type_traits>

namespace menu_input_diagnostic {
std::atomic<bool> stop{};
struct Snapshot {
    std::uintptr_t feng{},core{},array{},input{},actions{};
    int enabled{-1},slot{-1},screens{-1};
    unsigned frames{},renders{},races{},repairs{};
    bool pending{};
};

struct Hotkey {
    bool held{};
    bool Poll(bool focused,bool down) {
        if (!focused) { held=false;return false; }
        const bool show=down && !held;
        held=down;
        return show;
    }
};

template<class Reader>
Snapshot ReadState(Reader read) {
    Snapshot state;
    const auto value=[&](std::uintptr_t address,auto& destination) {
        using Value=std::remove_reference_t<decltype(destination)>;
        Value candidate{};
        if (address && read(address,candidate)) destination=candidate;
    };
    value(gBase+result_input::FengRva,state.feng);
    if (state.feng) value(state.feng,state.core);
    value(gBase+result_input::InputArrayRva,state.array);
    if (state.array) value(state.array,state.input);
    if (state.input) {
        value(state.input+0x26C,state.enabled);
        value(state.input+0x268,state.slot);
        value(state.input+0x270,state.actions);
    }
    state.pending=result_input::recoveryPending.load();
    state.frames=result_input::frameServices.load();
    state.renders=result_input::renderServices.load();
    state.races=result_input::raceServices.load();
    state.repairs=result_input::repairs.load();
    state.screens=result_input::lastScreenCount.load();
    return state;
}

#if defined(_WIN32)
template<class T>
bool ReadValue(std::uintptr_t address,T& value) {
    SIZE_T bytes{};
    return ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<const void*>(address),&value,sizeof(value),&bytes) && bytes==sizeof(value);
}

void Show(HWND owner) {
    const auto state=ReadState([](std::uintptr_t address,auto& value) { return ReadValue(address,value); });
    wchar_t text[1024]{};
    std::swprintf(text,std::size(text),
        L"Drag V9 menu input - independent diagnostic\n\nPending: %u  Native enables: %u\nCallbacks: wrapper %u  UI render %u  race %u\nLast interactive count: %d\nInput enabled: %d  Player slot: %d\nArray: %08X  Controller: %08X\nAction map: %08X\nFrontend: %08X  Core: %08X\n\n-1 means missing, unreadable or not sampled.\nThese values are a snapshot. No file was written.",
        state.pending ? 1u : 0u,state.repairs,state.frames,state.renders,state.races,state.screens,
        state.enabled,state.slot,static_cast<unsigned>(state.array),static_cast<unsigned>(state.input),
        static_cast<unsigned>(state.actions),static_cast<unsigned>(state.feng),static_cast<unsigned>(state.core));
    MessageBoxW(owner,text,L"NFSC_DragRace V9 - menu input",MB_OK|MB_ICONINFORMATION|MB_SETFOREGROUND);
}

void Run() {
    Hotkey key;
    while (!stop.load()) {
        const auto window=GetForegroundWindow();
        DWORD process{};
        if (window) GetWindowThreadProcessId(window,&process);
        const bool focused=process==GetCurrentProcessId();
        bool down=false;
        if (focused) {
            down=(GetAsyncKeyState(VK_F11)&0x8000)!=0;
            down=down || ((GetAsyncKeyState(VK_CONTROL)&0x8000)!=0 &&
                (GetAsyncKeyState(VK_SHIFT)&0x8000)!=0 && (GetAsyncKeyState('I')&0x8000)!=0);
        }
        if (key.Poll(focused,down)) Show(window);
        Sleep(50);
    }
}
#endif
}
