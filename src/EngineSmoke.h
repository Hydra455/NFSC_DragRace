#pragma once
#include <atomic>
#include <cwchar>

namespace engine_smoke {
constexpr std::uintptr_t PoolRva=0x699720;
using UpdateFunction=void(__thiscall*)(void*,const void*,float);
using PacketFunction=void(__thiscall*)(void*,void*);
UpdateFunction originalUpdate{};
PacketFunction originalPacket{},originalBasePacket{};
using DestroyFunction=void(__thiscall*)(void*);
DestroyFunction originalDestroy{};
struct OwnedEmitter { void* node{}; };
std::array<OwnedEmitter,64> ownedEmitters{};
std::atomic<std::int32_t> retiringLaunch{-1};

bool Retiring() {
    return retiringLaunch.load()==Load(loading::launchSerial);
}

void ForgetEmitter(void* node) {
    for (auto& entry:ownedEmitters)
        if (entry.node==node) entry={};
}

void __fastcall DestroyHook(void* node,void*) {
    ForgetEmitter(node);
    originalDestroy(node);
}

void BeginResults() {
    retiringLaunch=Load(loading::launchSerial);
    using namespace native_drag_hud;
    using Free=void(__thiscall*)(void*,void*,unsigned,int);
    for (auto& entry:ownedEmitters) {
        auto node=entry.node;
        if (!node) continue;
        entry={};
        auto next=Field<void*>(node,0);
        auto previous=Field<void*>(node,sizeof(void*));
        Field<void*>(previous,0)=next;
        Field<void*>(next,sizeof(void*))=previous;
        originalDestroy(node);
        Native<Free>(0x609E80)(reinterpret_cast<void*>(gBase+PoolRva),node,0x60,0);
    }
}
enum class AnchorSource : unsigned { None, Existing, Marker, Position, Wheels, NoRenderInfo, InvalidWheels, AllocationFailed };
enum class Stage : unsigned { Waiting, NoWorld, NoStep, NoAsset, NoAnchor, CreateFailed, Running };
struct SmokeDiagnostics {
    std::atomic<unsigned> basePackets{},derivedPackets{},localPackets{},blownPackets{};
    std::atomic<unsigned> renderCalls{},blownRenders{},anchors{},effects{},effectKey{},fxEnabled{};
    std::atomic<Stage> stage{Stage::Waiting};
    std::atomic<AnchorSource> anchorSource{AnchorSource::None};
} diagnostics;

const wchar_t* DiagnosticLabel() {
    static bool enabled{},pressed{};
    const bool down=(GetAsyncKeyState(VK_F10)&0x8000)!=0;
    if (down && !pressed) enabled=!enabled;
    pressed=down;
    if (!enabled) return nullptr;
    constexpr const wchar_t* stages[]={L"WAITING FOR BLOWN PACKET",L"NO WORLD MATRIX",L"NO SIMULATION STEP",
        L"NO EFFECT LINK",L"NO ENGINE ANCHOR",L"PARTICLE CREATION FAILED",L"EMITTER RUNNING"};
    static wchar_t label[256];
    std::swprintf(label,std::size(label),
        L"SMOKE V9: %ls\nP%u D%u L%u B%u R%u F%u\nK%08X A%u E%u FX%u H%u",
        stages[static_cast<unsigned>(diagnostics.stage.load())],
        diagnostics.basePackets.load(),diagnostics.derivedPackets.load(),diagnostics.localPackets.load(),
        diagnostics.blownPackets.load(),diagnostics.renderCalls.load(),diagnostics.blownRenders.load(),
        diagnostics.effectKey.load(),diagnostics.anchors.load(),diagnostics.effects.load(),
        diagnostics.fxEnabled.load(),static_cast<unsigned>(diagnostics.anchorSource.load()));
    return label;
}
thread_local void* activeAttributes{};
thread_local std::array<unsigned,3> fallbackLink{};

const void* Attribute(void* instance,unsigned key,unsigned index,const void* value) {
    if (instance!=activeAttributes || !activeAttributes || key!=0xD9CCA9A3 || index!=0 ||
        (value && static_cast<const unsigned*>(value)[1])) return value;
    using StringKey=unsigned(__cdecl*)(const char*);
    using FindCollection=void*(__cdecl*)(unsigned,unsigned);
    const auto effect=native_drag_hud::Native<StringKey>(0x4639D0)("fxcar_engineblow1");
    if (!native_drag_hud::Native<FindCollection>(0x465930)(0xABA86E60,effect)) return value;
    fallbackLink={0xABA86E60,effect,0};
    return fallbackLink.data();
}

bool DragEvent() {
    using namespace native_drag_hud;
    auto status=*reinterpret_cast<void**>(gBase+RaceStatusRva);
    return status && loading::IsAuthoredDrag(Field<void*>(status,RaceParametersOffset));
}

void ApplyFailureFlag(void* behavior,void* packet) {
    if (!behavior || !packet || Retiring() || !DragEvent()) return;
    using namespace native_drag_hud;
    auto simable=Field<void*>(behavior,0x2C);
    if (!simable || simable!=LocalPlayerSimable()) return;
    ++diagnostics.localPackets;
    const bool sequence=(failureLaunch==Load(loading::launchSerial) &&
        failureGeneration==Load(gLatchCount) && (engineFailure.Active() || engineFailure.Completed()));
    if (ReadSnapshot().blown || sequence) {
        Field<std::uint8_t>(packet,0xB6)=1;
        ++diagnostics.blownPackets;
    }
}

void __fastcall BasePacketHook(void* behavior,void*,void* packet) {
    ++diagnostics.basePackets;
    originalBasePacket(behavior,packet);
    ApplyFailureFlag(behavior,packet);
}

void __fastcall PacketHook(void* behavior,void*,void* packet) {
    ++diagnostics.derivedPackets;
    originalPacket(behavior,packet);
    ApplyFailureFlag(behavior,packet);
}

void EnsureEmitter(void* connection) {
    using namespace native_drag_hud;
    if (Retiring()) return;
    auto head=static_cast<std::uint8_t*>(connection)+0x194;
    if (Field<void*>(head,0)!=head) { diagnostics.anchorSource=AnchorSource::Existing;return; }
    auto info=Field<void*>(connection,0x40);
    if (!info) { diagnostics.anchorSource=AnchorSource::NoRenderInfo;return; }
    auto positions=static_cast<std::uint8_t*>(info)+0x4F0;
    auto source=Field<void*>(positions,0);
    const bool hasSource=source && source!=positions;
    alignas(16) std::array<float,16> matrix{};
    matrix[0]=matrix[5]=matrix[10]=matrix[15]=1.0f;
    AnchorSource anchorSource=AnchorSource::Wheels;
    if (hasSource) {
        if (auto marker=Field<void*>(source,0x10)) {
            std::memcpy(matrix.data(),static_cast<std::uint8_t*>(marker)+0x10,sizeof(matrix));
            anchorSource=AnchorSource::Marker;
        } else {
            anchorSource=AnchorSource::Position;
            matrix[12]=Field<float>(source,4);
            matrix[13]=Field<float>(source,8);
            matrix[14]=Field<float>(source,12);
        }
    } else {
        for (unsigned axis=0;axis<3;++axis) {
            const float first=Field<float>(connection,0x90+axis*4);
            const float second=Field<float>(connection,0xA0+axis*4);
            if (!std::isfinite(first) || !std::isfinite(second) ||
                std::abs(first)>30.0f || std::abs(second)>30.0f) {
                diagnostics.anchorSource=AnchorSource::InvalidWheels;
                return;
            }
            matrix[12+axis]=(first+second)*0.5f;
        }
        matrix[14]+=(Field<float>(connection,0x94)-Field<float>(connection,0xA4))*0.2f;
    }
    auto available=std::find_if(ownedEmitters.begin(),ownedEmitters.end(),
        [](const OwnedEmitter& entry) { return !entry.node; });
    if (available==ownedEmitters.end()) { diagnostics.anchorSource=AnchorSource::AllocationFailed;return; }
    using Allocate=void*(__thiscall*)(void*,unsigned,int);
    using Construct=void*(__thiscall*)(void*,const float*);
    auto node=Native<Allocate>(0x60BA70)(reinterpret_cast<void*>(gBase+PoolRva),0x60,0);
    if (!node) { diagnostics.anchorSource=AnchorSource::AllocationFailed;return; }
    Native<Construct>(0x7BF160)(node,matrix.data());
    auto previous=Field<void*>(head,sizeof(void*));
    Field<void*>(node,0)=head;
    Field<void*>(node,sizeof(void*))=previous;
    Field<void*>(previous,0)=node;
    Field<void*>(head,sizeof(void*))=node;
    available->node=node;
    diagnostics.anchorSource=anchorSource;
}

void UpdateFailedEngine(void* connection,float step) {
    using namespace native_drag_hud;
    auto world=Field<const void*>(connection,0x110);
    diagnostics.anchors=0;diagnostics.effects=0;diagnostics.effectKey=0;
    diagnostics.fxEnabled=*reinterpret_cast<const std::uint8_t*>(gBase+0x66B8C4)!=0;
    if (!world) { diagnostics.stage=Stage::NoWorld;return; }
    if (!std::isfinite(step) || step<=0.0f) { diagnostics.stage=Stage::NoStep;return; }
    using Lookup=const void*(__thiscall*)(void*,unsigned,unsigned);
    auto attributes=static_cast<std::uint8_t*>(connection)+0x14;
    const auto link=Attribute(attributes,0xD9CCA9A3,0,
        Native<Lookup>(0x463A80)(attributes,0xD9CCA9A3,0));
    const auto key=link ? static_cast<const unsigned*>(link)[1] : 0;
    diagnostics.effectKey=key;
    if (!key) { diagnostics.stage=Stage::NoAsset;return; }
    auto head=static_cast<std::uint8_t*>(connection)+0x194;
    using EffectUpdate=void(__thiscall*)(void*,const void*,unsigned,float,float,const void*);
    diagnostics.stage=Stage::NoAnchor;
    for (auto node=Field<void*>(head,0);node && node!=head;node=Field<void*>(node,0)) {
        ++diagnostics.anchors;
        auto effect=Field<void*>(node,0x50);
        if (!effect || Field<unsigned>(node,0x54)!=key || !(Field<unsigned>(effect,0x18)&0x10)) {
            if (!effect) Field<unsigned>(node,0x54)=0;
            Native<EffectUpdate>(0x7BF2A0)(node,world,key,step,1.0f,Field<const void*>(connection,0x34));
            effect=Field<void*>(node,0x50);
        }
        if (effect) {
            ++diagnostics.effects;
        }
    }
    if (diagnostics.anchors.load())
        diagnostics.stage=diagnostics.effects.load() ? Stage::Running : Stage::CreateFailed;
}

void __fastcall UpdateHook(void* connection,void*,const void* packet,float step) {
    ++diagnostics.renderCalls;
    if (!connection || !packet || Retiring() || !static_cast<const std::uint8_t*>(packet)[0xB6] || !DragEvent()) {
        originalUpdate(connection,packet,step);
        return;
    }
    ++diagnostics.blownRenders;
    EnsureEmitter(connection);
    struct Context {
        void* previous;
        explicit Context(void* value):previous(activeAttributes) { activeAttributes=value; }
        ~Context() { activeAttributes=previous; }
    } context(static_cast<std::uint8_t*>(connection)+0x14);
    originalUpdate(connection,packet,step);
    if (!Retiring()) UpdateFailedEngine(connection,step);
}
}
