#pragma once
#include <cstdint>

namespace dingosdk::input {
enum class ControlSource : std::uint8_t { buttons, stick, pad, triggers, vertical_stick, vertical_pad, direction };
enum class ControlEdge : std::uint8_t { press, release };
struct ControlToken {
    ControlSource source{};
    std::int16_t code{};
    ControlEdge edge{};
    bool operator==(const ControlToken&) const = default;
};
struct PhysicalControls {
    std::uint16_t buttons{};
    std::int16_t x{}, y{};
    std::uint8_t lt{}, rt{};
};
constexpr std::int16_t direction_code(int x,int y) noexcept {
    return static_cast<std::int16_t>(x == 0 && y == 0 ? 0 : 1 + (y + 1) * 3 + x + 1);
}
struct ControlPair {
    bool first{}, second{}, available{};
    std::uint64_t sampled_at{};
};
// Physical pressed-state publication is separate from eight-way event identity.
// A diagonal has one command token but retains its cardinal held components.
struct DigitalState {
    std::uint64_t sampled_at{};
    std::uint16_t buttons{}, stick_buttons{}, pad_buttons{};
    std::uint8_t triggers{};
    std::int16_t direction{};
    bool available{};
    static constexpr bool direction_pressed(std::uint16_t bits,std::int16_t code) noexcept {
        switch(code) {
        case 8:return (bits&1u)!=0; case 2:return (bits&2u)!=0;
        case 4:return (bits&4u)!=0; case 6:return (bits&8u)!=0;
        case 1:case 3:case 7:case 9:
            return direction_code(bits&8u?1:bits&4u?-1:0,bits&2u?-1:bits&1u?1:0)==code;
        default:return false;
        }
    }
    bool pressed(ControlToken token) const noexcept {
        if(!available || token.edge!=ControlEdge::press)return false;
        switch(token.source) {
        case ControlSource::buttons:return token.code>=0 && token.code<16 && (buttons&(std::uint16_t{1}<<static_cast<unsigned>(token.code)));
        case ControlSource::triggers:return token.code>=0 && token.code<2 && (triggers&(1u<<static_cast<unsigned>(token.code)));
        case ControlSource::direction:return direction_pressed(buttons&15u,token.code);
        case ControlSource::stick:return direction_pressed(stick_buttons,token.code);
        case ControlSource::pad:return direction_pressed(pad_buttons,token.code);
        case ControlSource::vertical_stick:return token.code==1?(stick_buttons&1u)!=0:token.code==-1 && (stick_buttons&2u)!=0;
        case ControlSource::vertical_pad:return token.code==1?(pad_buttons&1u)!=0:token.code==-1 && (pad_buttons&2u)!=0;
        }
        return false;
    }
    ControlPair pair(ControlToken first,ControlToken second,bool admitted) const noexcept {
        if(!available || !admitted)return {};
        return {pressed(first),pressed(second),true,sampled_at};
    }
};

// Axis gates are caller policy; this shared conversion owns no control layout,
// native action or gameplay mode. Signed magnitudes preserve asymmetric gates.
struct AxisGates {
    unsigned positive_x{}, negative_x{}, positive_y{}, negative_y{}, trigger{};
    bool valid() const noexcept {
        return positive_x>0 && positive_x<=32767 && negative_x>0 && negative_x<=32768 &&
            positive_y>0 && positive_y<=32767 && negative_y>0 && negative_y<=32768 &&
            trigger>0 && trigger<=255;
    }
};
inline DigitalState normalize_controls(PhysicalControls physical,std::uint64_t sampled_at,
                                      bool available,AxisGates gates) noexcept {
    DigitalState state{};state.sampled_at=sampled_at;state.available=available && gates.valid();
    if(!state.available)return state;
    const auto axis=[](std::int16_t value,unsigned positive,unsigned negative) {
        return value>=static_cast<int>(positive)?1:value<=-static_cast<int>(negative)?-1:0;
    };
    const auto x=axis(physical.x,gates.positive_x,gates.negative_x);
    const auto y=axis(physical.y,gates.positive_y,gates.negative_y);
    state.stick_buttons=static_cast<std::uint16_t>((y>0?1u:y<0?2u:0u)|(x<0?4u:x>0?8u:0u));
    state.pad_buttons=static_cast<std::uint16_t>(physical.buttons&15u);
    const auto directions=state.pad_buttons?state.pad_buttons:state.stick_buttons;
    state.buttons=static_cast<std::uint16_t>((physical.buttons&0xfff0u)|directions);
    state.direction=direction_code(directions&8u?1:directions&4u?-1:0,directions&2u?-1:directions&1u?1:0);
    state.triggers=static_cast<std::uint8_t>((physical.lt>=gates.trigger?1u:0u)|(physical.rt>=gates.trigger?2u:0u));
    return state;
}
}
