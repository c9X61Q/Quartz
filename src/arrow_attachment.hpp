#pragma once
#include <bit>
#include <cstdint>

namespace Arrow {
// pr's watcher slot 9 is a signed byte. The count and its decay timer
// are temporary entity state; pr intentionally omits both from NBT.
inline int attachmentCount(unsigned value) {
    return std::bit_cast<std::int8_t>(std::uint8_t(value));
}
struct Attachments {
    int count=0,timer=0;
    void hit() {count=attachmentCount(count+1);}
    void tick() {
        if(count<=0) return;
        if(timer<=0) timer=20*(30-count);
        if(--timer<=0) --count;
    }
};
}
