#include <array>
#include <cassert>
#include <cstdint>
#include <cstring>
#include <vector>
#include <atomic>
#include <cwchar>
#include <iterator>
#include <string>
#define __thiscall
#define __fastcall
#define __cdecl
std::vector<std::uint8_t> memory(0x700010);
std::uintptr_t gBase=reinterpret_cast<std::uintptr_t>(memory.data()+4);
#include "../src/ResultsInputGuard.h"
unsigned frameCalls{},enableCalls{},countCalls{};
int screenCount{};
bool enabled{},replaceInputDuringCount{};
void* expectedCore=reinterpret_cast<void*>(44);
void* expectedInput=reinterpret_cast<void*>(123);
void Frame(void*) { ++frameCalls; }
int Count(void* core,int priority) {
    assert(core==expectedCore && priority==100);++countCalls;
    if (replaceInputDuringCount) *reinterpret_cast<void**>(gBase+result_input::InputArrayRva)=nullptr;
    return screenCount;
}
bool Enabled(void* object) { assert(object==expectedInput);return enabled; }
void Enable(void* object,bool value) { assert(object==expectedInput && value);enabled=value;++enableCalls; }
int main() {
    auto slot=reinterpret_cast<void**>(gBase+result_input::InputArrayRva);
    std::array<void*,1> input{};
    assert(!result_input::NFSCDragInputReady());
    *slot=input.data();assert(!result_input::NFSCDragInputReady());
    input[0]=reinterpret_cast<void*>(123);assert(result_input::NFSCDragInputReady());
    unsigned pops{},tailCalls{};
    auto queuePass=[&](bool destroyInput,bool createInput) {
        ++pops;
        if (destroyInput) *slot=nullptr;
        if (createInput) *slot=input.data();
        if (result_input::NFSCDragInputReady()) ++tailCalls;
    };
    queuePass(false,false);assert(pops==1 && tailCalls==1);
    queuePass(true,false);assert(pops==2 && tailCalls==1);
    queuePass(false,false);assert(pops==3 && tailCalls==1);
    queuePass(false,true);assert(pops==4 && tailCalls==2);
    input[0]=nullptr;queuePass(false,false);assert(pops==5 && tailCalls==2);
    result_input::originalFrame=&Frame;
    result_input::countScreens=&Count;
    result_input::isEnabled=&Enabled;
    result_input::setEnabled=&Enable;
    std::array<void*,1> feng{expectedCore};
    *reinterpret_cast<void**>(gBase+result_input::FengRva)=feng.data();
    input[0]=expectedInput;
    screenCount=1;
    result_input::FrameHook(feng.data(),nullptr);
    assert(frameCalls==1 && enableCalls==0 && countCalls==0 && !enabled);
    result_input::ArmRecovery();*slot=nullptr;
    result_input::FrameHook(feng.data(),nullptr);
    assert(result_input::recoveryPending.load() && enableCalls==0 && countCalls==0);
    *slot=input.data();input[0]=nullptr;
    result_input::FrameHook(feng.data(),nullptr);
    assert(result_input::recoveryPending.load() && enableCalls==0);
    input[0]=expectedInput;screenCount=0;
    result_input::FrameHook(feng.data(),nullptr);
    assert(result_input::recoveryPending.load() && enableCalls==0);
    screenCount=1;
    result_input::FrameHook(feng.data(),nullptr);
    assert(!result_input::recoveryPending.load() && enabled && enableCalls==1 && result_input::repairs.load()==1);
    enabled=false;
    result_input::FrameHook(feng.data(),nullptr);
    assert(!enabled && enableCalls==1);
    result_input::ArmRecovery();enabled=true;
    result_input::FrameHook(feng.data(),nullptr);
    assert(!result_input::recoveryPending.load() && enableCalls==1);
    result_input::ArmRecovery();result_input::CancelRecovery();enabled=false;
    result_input::FrameHook(feng.data(),nullptr);
    assert(enableCalls==1 && !enabled);
    result_input::ArmRecovery();replaceInputDuringCount=true;
    result_input::FrameHook(feng.data(),nullptr);
    assert(result_input::recoveryPending.load() && enableCalls==1 && !enabled);
    replaceInputDuringCount=false;*slot=input.data();
    *reinterpret_cast<void**>(gBase+result_input::FengRva)=nullptr;
    result_input::FrameHook(feng.data(),nullptr);
    assert(result_input::recoveryPending.load() && enableCalls==1);
    *reinterpret_cast<void**>(gBase+result_input::FengRva)=feng.data();
    result_input::FrameHook(feng.data(),nullptr);
    assert(!result_input::recoveryPending.load() && enableCalls==2 && enabled);

    enabled=false;result_input::ArmRecovery();
    const auto oldFrames=frameCalls,oldEnables=enableCalls;
    result_input::ServiceUiRender();
    assert(frameCalls==oldFrames && enableCalls==oldEnables+1 && enabled);
    enabled=false;result_input::ArmRecovery();
    result_input::ServiceRaceUpdate();
    assert(frameCalls==oldFrames && enableCalls==oldEnables+2 && enabled);
    enabled=false;result_input::ArmRecovery();
    const auto ownedEpoch=result_input::ownerEpoch;
    result_input::ownerEpoch=0;
    result_input::ServiceUiRender();
    assert(!enabled && result_input::recoveryPending.load());
    result_input::ownerEpoch=ownedEpoch;
    result_input::ServiceUiRender();assert(enabled);
}
