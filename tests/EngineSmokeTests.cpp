#include <array>
#include <cassert>
#include <cstdint>
#include <cstring>
#include <cmath>
#include <limits>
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
constexpr int VK_F10=0x79;
short diagnosticKey{};
short GetAsyncKeyState(int key) { assert(key==VK_F10);return diagnosticKey; }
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
std::array<unsigned,3> configured{};
std::array<std::uint8_t,0x80> particle{};
std::array<float,16> world{};
std::array<float,4> velocity{};
void* effectPointer{};
unsigned effectUpdates{},effectCreates{},destructions{},frees{};
bool emitterFreed{};
bool failCreation{};
enum class RenderMode { Skip, Stop, Native, OtherDamage };
RenderMode renderMode=RenderMode::Skip;
namespace native_drag_hud {
int failureLaunch=1,failureGeneration=1;
drag::RaceFailure engineFailure;
template<class T>T& Field(void* p,std::size_t at) {
    if constexpr (std::is_same_v<T,void*>)
        if (p==emitter.data() && at==0x50) return effectPointer;
    return *reinterpret_cast<T*>(static_cast<std::uint8_t*>(p)+at);
}
void* LocalPlayerSimable() { return simable.data(); }
bool assetAvailable=true;
unsigned allocations{},constructions{};
bool allocationAvailable=true;
constexpr unsigned InputArrayRva=0x697814;
constexpr std::uint32_t InputSentinel=0x13572468;
void* Allocate(void* pool,unsigned bytes,int flags) {
    assert(bytes==0x60 && flags==0);
    const auto offset=reinterpret_cast<std::uintptr_t>(pool)-gBase;
    assert(offset+0x100<=memory.size());
    std::fill_n(memory.begin()+offset,0x100,0);
    assert(Field<std::uint32_t>(memory.data(),InputArrayRva)==InputSentinel);
    assert(pool==reinterpret_cast<void*>(gBase+(0xA99720-0x400000)));
    ++allocations;return allocationAvailable ? emitter.data():nullptr;
}
void* Construct(void* node,const float* matrix) {
    assert(node==emitter.data());
    std::memcpy(static_cast<std::uint8_t*>(node)+0x10,matrix,64);
    effectPointer=nullptr;Field<unsigned>(node,0x54)=0;emitterFreed=false;
    ++constructions;return node;
}
void Destroy(void* node) {
    assert(node==emitter.data() && !emitterFreed);
    effectPointer=nullptr;Field<unsigned>(node,0x54)=0;
    ++destructions;
}
void Free(void* pool,void* node,unsigned bytes,int flags) {
    assert(pool==reinterpret_cast<void*>(gBase+(0xA99720-0x400000)));
    assert(node==emitter.data() && bytes==0x60 && flags==0 && !effectPointer && !emitterFreed);
    assert(destructions==frees+1);
    emitterFreed=true;++frees;
}
unsigned EffectKey(const char* name) { assert(std::string(name)=="fxcar_engineblow1");return 0xABCD; }
void* Find(unsigned type,unsigned key) {
    assert(type==0xABA86E60 && key==0xABCD);
    return assetAvailable ? reinterpret_cast<void*>(1) : nullptr;
}
const void* Lookup(void* attributes,unsigned key,unsigned index) {
    assert(attributes==connection.data()+0x14 && key==0xD9CCA9A3 && index==0);
    return configured.data();
}
void EffectUpdate(void* node,const void* transform,unsigned key,float step,float scale,const void* inheritedVelocity) {
    assert(!emitterFreed);
    assert(node==emitter.data() && transform==world.data() && inheritedVelocity==velocity.data());
    assert(key==0xABCD && step==0.02f && scale==1.0f);
    ++effectUpdates;
    if (Field<unsigned>(node,0x54)!=key) {
        ++effectCreates;
        Field<unsigned>(node,0x54)=key;
        effectPointer=failCreation ? nullptr : particle.data();
    }
    if (effectPointer) Field<unsigned>(effectPointer,0x18)|=0x10;
}
template<class T>T Native(std::uintptr_t address) {
    if constexpr (std::is_same_v<T,unsigned(*)(const char*)>) { assert(address==0x4639D0);return &EffectKey; }
    else if constexpr (std::is_same_v<T,void*(__thiscall*)(void*,unsigned,int)>) { assert(address==0x60BA70);return &Allocate; }
    else if constexpr (std::is_same_v<T,void*(__thiscall*)(void*,const float*)>) { assert(address==0x7BF160);return &Construct; }
    else if constexpr (std::is_same_v<T,const void*(__thiscall*)(void*,unsigned,unsigned)>) { assert(address==0x463A80);return &Lookup; }
    else if constexpr (std::is_same_v<T,void(__thiscall*)(void*,const void*,unsigned,float,float,const void*)>) { assert(address==0x7BF2A0);return &EffectUpdate; }
    else if constexpr (std::is_same_v<T,void(__thiscall*)(void*,void*,unsigned,int)>) { assert(address==0x609E80);return &Free; }
    else { assert(address==0x465930);return &Find; }
}
}
#include "../src/EngineSmoke.h"
void NativeClear() {
    using namespace native_drag_hud;
    auto head=connection.data()+0x194;
    for (auto node=Field<void*>(head,0);node && node!=head;node=Field<void*>(head,0)) {
        auto next=Field<void*>(node,0),previous=Field<void*>(node,sizeof(void*));
        Field<void*>(previous,0)=next;Field<void*>(next,sizeof(void*))=previous;
        engine_smoke::DestroyHook(node,nullptr);
        Free(reinterpret_cast<void*>(gBase+(0xA99720-0x400000)),node,0x60,0);
    }
}
std::array<std::uint8_t,0xF0> packet{};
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
    using namespace native_drag_hud;
    if (renderMode==RenderMode::Stop && effectPointer) Field<unsigned>(effectPointer,0x18)&=~0x10u;
    if (renderMode==RenderMode::OtherDamage) {
        effectPointer=particle.data();Field<unsigned>(emitter.data(),0x54)=0xDEAD;
        Field<unsigned>(effectPointer,0x18)|=0x10;
    }
    if (renderMode==RenderMode::Native)
        EffectUpdate(emitter.data(),world.data(),0xABCD,step,1.0f,velocity.data());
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
    Field<std::uint32_t>(memory.data(),InputArrayRva)=InputSentinel;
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
    engine_smoke::originalDestroy=reinterpret_cast<engine_smoke::DestroyFunction>(&Destroy);
    engine_smoke::originalUpdate=reinterpret_cast<engine_smoke::UpdateFunction>(&Original);
    engine_smoke::originalPacket=reinterpret_cast<engine_smoke::PacketFunction>(&PacketOriginal);
    engine_smoke::originalBasePacket=reinterpret_cast<engine_smoke::PacketFunction>(&PacketOriginal);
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
    throws=false;
    Field<const void*>(connection.data(),0x110)=world.data();
    Field<const void*>(connection.data(),0x34)=velocity.data();
    update();
    assert(effectUpdates==1 && effectCreates==1 && effectPointer==particle.data());
    update();assert(effectUpdates==1);
    renderMode=RenderMode::Stop;
    update();assert(effectUpdates==2 && effectCreates==1);
    renderMode=RenderMode::Native;
    update();assert(effectUpdates==3 && effectCreates==1);
    renderMode=RenderMode::OtherDamage;
    update();assert(effectUpdates==4 && effectCreates==2);
    renderMode=RenderMode::Skip;
    effectPointer=nullptr;failCreation=true;
    update();assert(effectUpdates==5 && effectCreates==3 && !effectPointer);
    update();assert(effectUpdates==6 && effectCreates==4 && !effectPointer);
    failCreation=false;
    update();assert(effectUpdates==7 && effectCreates==5 && effectPointer);
    effectPointer=nullptr;assetAvailable=false;
    update();assert(effectUpdates==7);
    assetAvailable=true;
    snapshot.blown=false;
    update();assert(effectUpdates==7);
    snapshot.blown=true;
    Field<void*>(status.data(),RaceParametersOffset)=nullptr;
    update();assert(effectUpdates==7);
    Field<void*>(status.data(),RaceParametersOffset)=reinterpret_cast<void*>(123);
    Field<const void*>(connection.data(),0x110)=nullptr;
    update();assert(effectUpdates==7);
    using engine_smoke::diagnostics;
    packet[0xB6]=0;
    const auto bases=diagnostics.basePackets.load(),derived=diagnostics.derivedPackets.load();
    engine_smoke::BasePacketHook(behavior.data(),nullptr,packet.data());
    assert(packet[0xB6]==1 && diagnostics.basePackets.load()==bases+1);
    assert(diagnostics.derivedPackets.load()==derived);
    assert(diagnostics.blownRenders.load()>0 && diagnostics.renderCalls.load()>diagnostics.blownRenders.load());
    assert(diagnostics.stage.load()==engine_smoke::Stage::NoWorld);
    assert(!engine_smoke::DiagnosticLabel());
    diagnosticKey=static_cast<short>(0x8000);
    assert(std::wstring(engine_smoke::DiagnosticLabel()).find(L"SMOKE V9: NO WORLD MATRIX")!=std::wstring::npos);
    assert(engine_smoke::DiagnosticLabel());
    diagnosticKey=0;assert(engine_smoke::DiagnosticLabel());
    diagnosticKey=static_cast<short>(0x8000);assert(!engine_smoke::DiagnosticLabel());
    NativeClear();
    Field<void*>(head,0)=head;Field<void*>(head,sizeof(void*))=head;
    Field<void*>(positionHead,0)=positionHead;
    const std::array<float,3> left{1.35f,0.8f,-0.25f},right{1.35f,-0.8f,-0.25f};
    for (unsigned axis=0;axis<3;++axis) {
        Field<float>(connection.data(),0x90+axis*4)=left[axis];
        Field<float>(connection.data(),0xA0+axis*4)=right[axis];
    }
    const auto beforeFallback=allocations;
    engine_smoke::EnsureEmitter(connection.data());
    assert(allocations==beforeFallback+1);
    assert(Field<float>(emitter.data(),0x40)==1.35f && Field<float>(emitter.data(),0x44)==0.0f);
    assert(std::abs(Field<float>(emitter.data(),0x48)-0.07f)<0.0001f);
    assert(diagnostics.anchorSource.load()==engine_smoke::AnchorSource::Wheels);
    assert(Field<void*>(head,0)==emitter.data() && Field<void*>(emitter.data(),0)==head);
    assert(Field<void*>(head,sizeof(void*))==emitter.data() && Field<void*>(emitter.data(),sizeof(void*))==head);
    Field<const void*>(connection.data(),0x110)=world.data();
    effectPointer=nullptr;
    update();
    assert(diagnostics.anchors.load()==1 && diagnostics.effects.load()==1);
    assert(diagnostics.stage.load()==engine_smoke::Stage::Running && effectUpdates==8);
    NativeClear();
    Field<void*>(head,0)=head;Field<void*>(head,sizeof(void*))=head;
    allocationAvailable=false;
    engine_smoke::EnsureEmitter(connection.data());
    assert(diagnostics.anchorSource.load()==engine_smoke::AnchorSource::AllocationFailed);
    allocationAvailable=true;
    Field<float>(connection.data(),0xA0)=std::numeric_limits<float>::quiet_NaN();
    const auto beforeInvalid=allocations;
    engine_smoke::EnsureEmitter(connection.data());
    assert(allocations==beforeInvalid && Field<void*>(head,0)==head);
    assert(diagnostics.anchorSource.load()==engine_smoke::AnchorSource::InvalidWheels);
    Field<void*>(connection.data(),0x40)=nullptr;
    engine_smoke::EnsureEmitter(connection.data());
    assert(allocations==beforeInvalid && diagnostics.anchorSource.load()==engine_smoke::AnchorSource::NoRenderInfo);
    Field<void*>(connection.data(),0x40)=carInfo.data();
    Field<float>(connection.data(),0xA0)=right[0];
    update();
    assert(diagnostics.anchors.load()==1 && diagnostics.effects.load()==1);
    const auto atResultsDestroy=destructions,atResultsFree=frees,atResultsUpdates=effectUpdates;
    engine_smoke::BeginResults();
    assert(engine_smoke::Retiring());
    assert(destructions==atResultsDestroy+1 && frees==atResultsFree+1 && emitterFreed);
    assert(Field<void*>(head,0)==head && Field<void*>(head,sizeof(void*))==head);
    assert(std::none_of(engine_smoke::ownedEmitters.begin(),engine_smoke::ownedEmitters.end(),
        [](const auto& entry) { return entry.node!=nullptr; }));
    engine_smoke::BeginResults();NativeClear();
    assert(destructions==atResultsDestroy+1 && frees==atResultsFree+1);
    update();
    assert(packet[0xB6]==0 && effectUpdates==atResultsUpdates && emitterFreed);
    packet[0xB6]=1;
    engine_smoke::UpdateHook(connection.data(),nullptr,packet.data(),0.02f);
    assert(effectUpdates==atResultsUpdates && emitterFreed);
    ++gLatchCount;
    assert(engine_smoke::Retiring());
    ++loading::launchSerial;
    assert(!engine_smoke::Retiring());
    update();
    assert(!emitterFreed && effectUpdates==atResultsUpdates+1);
    NativeClear();
    const auto afterNativeDestroy=destructions,afterNativeFree=frees;
    engine_smoke::BeginResults();
    assert(destructions==afterNativeDestroy && frees==afterNativeFree);
    std::array<std::uint8_t,0x60> foreign{};
    Field<void*>(head,0)=foreign.data();Field<void*>(head,sizeof(void*))=foreign.data();
    Field<void*>(foreign.data(),0)=head;Field<void*>(foreign.data(),sizeof(void*))=head;
    engine_smoke::BeginResults();
    assert(Field<void*>(head,0)==foreign.data() && destructions==afterNativeDestroy && frees==afterNativeFree);

}
