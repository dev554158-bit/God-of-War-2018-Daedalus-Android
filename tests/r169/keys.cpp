// SPDX-License-Identifier: GPL-2.0-or-later
#include "gow169_key.h"
#include <cassert>
#include <unordered_map>
enum class Field : unsigned { Zero, One, Alpha, Other };
struct Blend {
    Field alpha_src_factor:5, alpha_dst_factor:5, alpha_func:3;
    unsigned separate_alpha_blend:1, enable:1;
    bool operator==(const Blend&) const = default;
};
struct Mask { unsigned raw; bool operator==(const Mask&) const = default; };
struct Key {
    unsigned num_color_attachments, stage, writes;
    Mask cb_shader_mask;
    std::array<Blend,8> blend_controls;
    bool operator==(const Key&) const = default;
};
// Force every hint and map key into the same bucket.
template<> struct std::hash<Key> {
    size_t operator()(const Key&) const {return 0;}
};
int main(){
    unsigned aliases=0;
    for(unsigned slot=0;slot<8;++slot) for(unsigned enabled:{0u,1u})
    for(unsigned separate:{0u,1u}) {
        std::unordered_map<Key,unsigned> map;
        Gow169::Hints<Key> hints;
        Key key{};
        key.num_color_attachments=slot+1;
        key.cb_shader_mask.raw=~0u;
        auto& b=key.blend_controls[slot];
        b.enable=enabled;
        b.separate_alpha_blend=separate;
        b.alpha_func=Field::Other;
        assert(hints.Find(map,key,true,aliases)==map.end());
        map[key]=23;
        for(unsigned m=0;m<16;++m) {
            auto other=key;
            other.cb_shader_mask.raw^=m<<(4*slot);
            auto hit=hints.Find(map,other,false,aliases);
            assert((hit==map.end())==bool(enabled && (m&8)));
            other.blend_controls[slot].alpha_func=Field::One;
            hit=hints.Find(map,other,false,aliases);
            assert((hit==map.end())==bool(separate || (enabled && (m&8))));
            other.writes=1;
            assert(hints.Find(map,other,false,aliases)==map.end());
            other.writes=0;
            other.stage=1;
            assert(hints.Find(map,other,false,aliases)==map.end());
        }
        map.clear();
        assert(hints.Find(map,key,false,aliases)==map.end());
    }
    assert(aliases>0);
}
