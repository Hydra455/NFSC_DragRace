#pragma once

namespace engine_smoke {
using UpdateFunction=void(__thiscall*)(void*,const void*,float);
using PacketFunction=void(__thiscall*)(void*,void*);
UpdateFunction originalUpdate{};
PacketFunction originalPacket{};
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

void __fastcall PacketHook(void* behavior,void*,void* packet) {
    originalPacket(behavior,packet);
    if (!behavior || !packet || !DragEvent()) return;
    using namespace native_drag_hud;
    auto simable=Field<void*>(behavior,0x2C);
    if (!simable || simable!=LocalPlayerSimable()) return;
    const bool sequence=(failureLaunch==Load(loading::launchSerial) &&
        failureGeneration==Load(gLatchCount) && (engineFailure.Active() || engineFailure.Completed()));
    if (ReadSnapshot().blown || sequence)
        Field<std::uint8_t>(packet,0xB6)=1;
}

void EnsureEmitter(void* connection) {
    using namespace native_drag_hud;
    auto head=static_cast<std::uint8_t*>(connection)+0x194;
    if (Field<void*>(head,0)!=head) return;
    auto info=Field<void*>(connection,0x40);
    if (!info) return;
    auto positions=static_cast<std::uint8_t*>(info)+0x4F0;
    auto source=Field<void*>(positions,0);
    if (!source || source==positions) return;
    alignas(16) std::array<float,16> matrix{};
    matrix[0]=matrix[5]=matrix[10]=matrix[15]=1.0f;
    if (auto marker=Field<void*>(source,0x10))
        std::memcpy(matrix.data(),static_cast<std::uint8_t*>(marker)+0x10,sizeof(matrix));
    else {
        matrix[12]=Field<float>(source,4);
        matrix[13]=Field<float>(source,8);
        matrix[14]=Field<float>(source,12);
    }
    using Allocate=void*(__thiscall*)(void*,unsigned,int);
    using Construct=void*(__thiscall*)(void*,const float*);
    auto node=Native<Allocate>(0x60BA70)(reinterpret_cast<void*>(gBase+0x697720),0x60,0);
    if (!node) return;
    Native<Construct>(0x7BF160)(node,matrix.data());
    auto previous=Field<void*>(head,sizeof(void*));
    Field<void*>(node,0)=head;
    Field<void*>(node,sizeof(void*))=previous;
    Field<void*>(previous,0)=node;
    Field<void*>(head,sizeof(void*))=node;
}

void __fastcall UpdateHook(void* connection,void*,const void* packet,float step) {
    if (!connection || !packet || !static_cast<const std::uint8_t*>(packet)[0xB6] || !DragEvent()) {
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
}
}
