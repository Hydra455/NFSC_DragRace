#include <array>
#include <cassert>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>
#include "../src/RaceFailure.h"
#if !defined(_MSC_VER)
#define __thiscall
#define __fastcall
#define __cdecl
#endif
std::vector<std::uint8_t> memory(0x700000),status(0x7000),simable(32),connection(0x1C0),behavior(0xE0),carInfo(0x600),source(0x20),marker(0x50),emitter(0x60);
std::uintptr_t gBase=reinterpret_cast<std::uintptr_t>(memory.data());
constexpr std::uintptr_t RaceStatusRva=0x698284,RaceParametersOffset=0x6A1C;
int gLatched=1,gLatchCount=1;
template<class T>T Load(const T& value) { return value; }
struct Snapshot { bool blown{}; } snapshot;
Snapshot ReadSnapshot() { return snapshot; }
namespace loading {
int launchSerial=1;
bool IsAuthoredDrag(void* parameters) { return parameters==reinterpret_cast<void*>(123); }
}
namespace native_drag_hud {
int failureLaunch=1,failureGeneration=1;
drag::RaceFailure engineFailure;
template<class T>T& Field(void* p,std::size_t at) { return *reinterpret_cast<T*>(static_cast<std::uint8_t*>(p)+at); }
void* LocalPlayerSimable() { return simable.data(); }
bool assetAvailable=true;
unsigned allocations{},constructions{};
bool allocationAvailable=true;
void* Allocate(void*,unsigned bytes,int flags) { assert(bytes==0x60 && flags==0);++allocations;return allocationAvailable ? emitter.data():nullptr; }
void* Construct(void* node,const float* matrix) { assert(node==emitter.data());std::memcpy(static_cast<std::uint8_t*>(node)+0x10,matrix,64);++constructions;return node; }
unsigned EffectKey(const char* name) { assert(std::string(name)=="fxcar_engineblow1");return 0xABCD; }
void* Find(unsigned type,unsigned key) {
    assert(type==0xABA86E60 && key==0xABCD);
    return assetAvailable ? reinterpret_cast<void*>(1) : nullptr;
}
template<class T>T Native(std::uintptr_t address) {
    if constexpr (std::is_same_v<T,unsigned(*)(const char*)>) { assert(address==0x4639D0);return &EffectKey; }
    else if constexpr (std::is_same_v<T,void*(__thiscall*)(void*,unsigned,int)>) { assert(address==0x60BA70);return &Allocate; }
    else if constexpr (std::is_same_v<T,void*(__thiscall*)(void*,const float*)>) { assert(address==0x7BF160);return &Construct; }
    else { assert(address==0x465930);return &Find; }
}
}
#include "../src/EngineSmoke.h"
std::array<std::uint8_t,0xF0> packet{};
std::array<unsigned,3> configured{};
const void* observedPacket{};
const void* observedLink{};
bool observedSmoke{},throws{};
#if defined(_MSC_VER)
void __fastcall Original(void* render,void*,const void* service,float step) {
#else
void Original(void* render,const void* service,float step) {
#endif
    assert(render==connection.data() && step==0.02f);
    observedPacket=service;
    observedSmoke=static_cast<const std::uint8_t*>(service)[0xB6]!=0;
    for (std::size_t i=0;i<packet.size();++i)
        if (i!=0xB6) assert(static_cast<const std::uint8_t*>(service)[i]==packet[i]);
    observedLink=engine_smoke::Attribute(connection.data()+0x14,0xD9CCA9A3,0,configured.data());
    assert(engine_smoke::Attribute(connection.data()+0x18,0xD9CCA9A3,0,configured.data())==configured.data());
    assert(engine_smoke::Attribute(connection.data()+0x14,0xD9CCA9A3,1,configured.data())==configured.data());
    if (throws) throw std::runtime_error("mock");
}

bool nativeDamage{};
unsigned packetCalls{};
#if defined(_MSC_VER)
void __fastcall PacketOriginal(void* object,void*,void* service) {
#else
void PacketOriginal(void* object,void* service) {
#endif
    assert(object==behavior.data() && service==packet.data());
    static_cast<std::uint8_t*>(service)[0xB6]=nativeDamage ? 1 : 0;
    ++packetCalls;
}
int main() {
    using namespace native_drag_hud;
    Field<void*>(memory.data(),RaceStatusRva)=status.data();
    Field<void*>(status.data(),RaceParametersOffset)=reinterpret_cast<void*>(123);
    Field<unsigned>(simable.data(),8)=777;
    Field<unsigned>(connection.data(),8)=998;
    Field<void*>(behavior.data(),0x2C)=simable.data();
    auto head=connection.data()+0x194;
    Field<void*>(head,0)=head;
    Field<void*>(head,sizeof(void*))=head;
    Field<void*>(connection.data(),0x40)=carInfo.data();
    auto positionHead=carInfo.data()+0x4F0;
    Field<void*>(positionHead,0)=source.data();
    Field<void*>(source.data(),0x10)=marker.data();
    std::array<float,16> transform{};
    transform[0]=transform[5]=transform[10]=transform[15]=1.0f;
    transform[12]=1.5f;transform[13]=0.9f;transform[14]=0.3f;
    std::memcpy(marker.data()+0x10,transform.data(),sizeof(transform));
    engine_smoke::originalUpdate=reinterpret_cast<engine_smoke::UpdateFunction>(&Original);
    engine_smoke::originalPacket=reinterpret_cast<engine_smoke::PacketFunction>(&PacketOriginal);
    for(std::size_t i=0;i<packet.size();++i) packet[i]=static_cast<std::uint8_t>(i);
    packet[0xB6]=0;
    const auto preserved=packet;
    auto update=[] {
        const auto before=packetCalls;
        engine_smoke::PacketHook(behavior.data(),nullptr,packet.data());
        assert(packetCalls==before+1);
        engine_smoke::UpdateHook(connection.data(),nullptr,packet.data(),0.02f);
    };
    update();assert(observedPacket==packet.data() && !observedSmoke && observedLink==configured.data());
    snapshot.blown=true;
    allocationAvailable=false;
    update();assert(observedPacket==packet.data() && observedSmoke && constructions==0);
    allocationAvailable=true;
    update();assert(observedPacket==packet.data() && observedSmoke);
    assert(allocations==2 && constructions==1);
    assert(Field<void*>(head,0)==emitter.data() && Field<void*>(head,sizeof(void*))==emitter.data());
    assert(Field<void*>(emitter.data(),0)==head && Field<void*>(emitter.data(),sizeof(void*))==head);
    assert(std::memcmp(emitter.data()+0x10,transform.data(),sizeof(transform))==0);
    assert(static_cast<const unsigned*>(observedLink)[1]==0xABCD);
    assert(configured[1]==0 && !engine_smoke::activeAttributes);
    auto comparison=packet;comparison[0xB6]=0;assert(comparison==preserved);
    assert(allocations==2);
    configured[1]=4321;
    update();assert(observedLink==configured.data() && configured[1]==4321);
    configured[1]=0;assetAvailable=false;
    update();assert(observedSmoke && observedLink==configured.data());
    assetAvailable=true;
    Field<void*>(behavior.data(),0x2C)=connection.data();
    update();assert(!observedSmoke && observedLink==configured.data());
    nativeDamage=true;
    update();assert(observedSmoke && observedLink!=configured.data());
    nativeDamage=false;
    Field<void*>(behavior.data(),0x2C)=simable.data();
    Field<void*>(status.data(),RaceParametersOffset)=nullptr;
    update();assert(!observedSmoke && observedLink==configured.data());
    Field<void*>(status.data(),RaceParametersOffset)=reinterpret_cast<void*>(123);
    snapshot.blown=false;engineFailure.Start();
    update();assert(observedSmoke);
    ++gLatchCount;
    update();assert(!observedSmoke);
    nativeDamage=true;
    update();assert(observedSmoke && observedLink!=configured.data());
    nativeDamage=false;snapshot.blown=true;throws=true;
    try { update(); assert(false); } catch(const std::runtime_error&) {}
    assert(!engine_smoke::activeAttributes);
    comparison=packet;comparison[0xB6]=0;assert(comparison==preserved);
}
