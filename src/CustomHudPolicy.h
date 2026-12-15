#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace drag {
struct CustomHudProbe {
    std::uint32_t nativeFeatures{},enabledFlag{};
    static CustomHudProbe Read(const std::uint8_t* code,std::size_t size) {
        constexpr std::array<std::uint8_t,35> expected={
            0x55,0x8B,0xEC,0xFF,0x75,0x08,0xB8,0,0,0,0,0xFF,0xD0,
            0x8B,0xC8,0xD1,0xE9,0x80,0xE1,0x01,0x25,0xFD,0xF7,0xFB,0xFF,
            0x88,0x0D,0,0,0,0,0x5D,0xC2,0x04,0x00};
        if (!code || size<expected.size()) return {};
        for (std::size_t i=0;i<expected.size();++i)
            if (!(i>=7 && i<11) && !(i>=27 && i<31) && code[i]!=expected[i]) return {};
        CustomHudProbe result;
        std::memcpy(&result.nativeFeatures,code+7,4);
        std::memcpy(&result.enabledFlag,code+27,4);
        return result;
    }
};
class CustomHudSuspension {
    bool suspended{},saved{};
public:
    bool Apply(bool current,bool drag) {
        if (drag) {
            if (!suspended) saved=current;
            suspended=true;
            return false;
        }
        if (!suspended) return current;
        suspended=false;
        return saved;
    }
};
}
