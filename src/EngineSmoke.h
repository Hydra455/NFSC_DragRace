#pragma once
#include <atomic>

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
    const bool sequence=(failureLaunch==Load(loading::launchSerial) &&
        failureGeneration==Load(gLatchCount) && (engineFailure.Active() || engineFailure.Completed()));
    if (ReadSnapshot().blown || sequence) {
        Field<std::uint8_t>(packet,0xB6)=1;
    }
}

void __fastcall BasePacketHook(void* behavior,void*,void* packet) {
    originalBasePacket(behavior,packet);
    ApplyFailureFlag(behavior,packet);
}

void __fastcall PacketHook(void* behavior,void*,void* packet) {
    originalPacket(behavior,packet);
    ApplyFailureFlag(behavior,packet);
}

void EnsureEmitter(void* connection) {
    using namespace native_drag_hud;
    if (Retiring()) return;
    auto head=static_cast<std::uint8_t*>(connection)+0x194;
    if (Field<void*>(head,0)!=head) return;
    auto info=Field<void*>(connection,0x40);
    if (!info) return;
    auto positions=static_cast<std::uint8_t*>(info)+0x4F0;
    auto source=Field<void*>(positions,0);
    const bool hasSource=source && source!=positions;
    alignas(16) std::array<float,16> matrix{};
    matrix[0]=matrix[5]=matrix[10]=matrix[15]=1.0f;
    if (hasSource) {
        if (auto marker=Field<void*>(source,0x10)) {
            std::memcpy(matrix.data(),static_cast<std::uint8_t*>(marker)+0x10,sizeof(matrix));
        } else {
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
                return;
            }
            matrix[12+axis]=(first+second)*0.5f;
        }
        matrix[14]+=(Field<float>(connection,0x94)-Field<float>(connection,0xA4))*0.2f;
    }
    auto available=std::find_if(ownedEmitters.begin(),ownedEmitters.end(),
        [](const OwnedEmitter& entry) { return !entry.node; });
    if (available==ownedEmitters.end()) return;
    using Allocate=void*(__thiscall*)(void*,unsigned,int);
    using Construct=void*(__thiscall*)(void*,const float*);
    auto node=Native<Allocate>(0x60BA70)(reinterpret_cast<void*>(gBase+PoolRva),0x60,0);
    if (!node) return;
    Native<Construct>(0x7BF160)(node,matrix.data());
    auto previous=Field<void*>(head,sizeof(void*));
    Field<void*>(node,0)=head;
    Field<void*>(node,sizeof(void*))=previous;
    Field<void*>(previous,0)=node;
    Field<void*>(head,sizeof(void*))=node;
    available->node=node;
}

void UpdateFailedEngine(void* connection,float step) {
    using namespace native_drag_hud;
    auto world=Field<const void*>(connection,0x110);
    if (!world) return;
    if (!std::isfinite(step) || step<=0.0f) return;
    using Lookup=const void*(__thiscall*)(void*,unsigned,unsigned);
    auto attributes=static_cast<std::uint8_t*>(connection)+0x14;
    const auto link=Attribute(attributes,0xD9CCA9A3,0,
        Native<Lookup>(0x463A80)(attributes,0xD9CCA9A3,0));
    const auto key=link ? static_cast<const unsigned*>(link)[1] : 0;
    if (!key) return;
    auto head=static_cast<std::uint8_t*>(connection)+0x194;
    using EffectUpdate=void(__thiscall*)(void*,const void*,unsigned,float,float,const void*);
    for (auto node=Field<void*>(head,0);node && node!=head;node=Field<void*>(node,0)) {
        auto effect=Field<void*>(node,0x50);
        if (!effect || Field<unsigned>(node,0x54)!=key || !(Field<unsigned>(effect,0x18)&0x10)) {
            if (!effect) Field<unsigned>(node,0x54)=0;
            Native<EffectUpdate>(0x7BF2A0)(node,world,key,step,1.0f,Field<const void*>(connection,0x34));
        }
    }
}

void __fastcall UpdateHook(void* connection,void*,const void* packet,float step) {
    if (!connection || !packet || Retiring() || !static_cast<const std::uint8_t*>(packet)[0xB6] || !DragEvent()) {
        originalUpdate(connection,packet,step);
        return;
    }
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
