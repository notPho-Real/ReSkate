#include "Extension/Skater/native_body_motion.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <type_traits>
#include <vector>

namespace {
unsigned checks{};
void check(bool value,const char* message) {
    ++checks;
    if(!value){std::cerr << message << '\n';std::exit(1);}
}
struct Refused {};
struct Row {
    std::uintptr_t address{};
    std::array<float,3> vector{};
    std::uint32_t flags{};
    bool scalar{};
    bool operator==(const Row&) const = default;
};
}
int main() {
    namespace native=dingosdk::game::build::v20260929::skater_state;
    std::array<std::uintptr_t,32> parts{};
    std::array<std::array<float,3>,32> velocities{},spins{};
    std::array<std::uint32_t,32> flags{};
    for(std::size_t i=0;i<parts.size();++i) {
        parts[i]=0x1000+i*0x200;
        velocities[i]={static_cast<float>(i),-2.f,3.f};
        spins[i]={4.f,static_cast<float>(i),-6.f};
        flags[i]=0x41000001u|((i%2)?native::body_pending_spin:native::body_pending_linear);
    }
    for(bool linear:{false,true})for(bool angular:{false,true}) {
        std::vector<Row> expected;
        for(std::size_t i=0;i<parts.size();++i) {
            if(linear)expected.push_back({parts[i]+native::body_velocity_offset,velocities[i],0,false});
            if(angular)expected.push_back({parts[i]+native::body_spin_offset,spins[i],0,false});
            expected.push_back({parts[i]+native::body_pending_flags_offset,{},
                flags[i]|(linear?native::body_pending_linear:0u)|(angular?native::body_pending_spin:0u),true});
        }
        const auto writes_per_body=1u+static_cast<unsigned>(linear)+static_cast<unsigned>(angular);
        // Refuse each possible vector/flag copy. Later bodies and completion
        // notifications must never imply that a partial native write succeeded.
        for(std::size_t fail=0;fail<=expected.size();++fail) {
            std::vector<Row> written;
            unsigned completed{};
            bool refused{};
            const auto write=[&](std::uintptr_t address,const auto& value) {
                if(written.size()==fail)throw Refused{};
                Row row;row.address=address;
                if constexpr(std::is_same_v<std::decay_t<decltype(value)>,std::uint32_t>) {
                    row.scalar=true;row.flags=value;
                } else row.vector=value;
                written.push_back(row);
            };
            try {
                dingosdk::native_body_motion::publish(parts,velocities,spins,flags,linear,angular,write,[&] {
                    check(written.size()==(completed+1u)*writes_per_body,"completion precedes vector/flag verification");
                    ++completed;
                });
            } catch(const Refused&) {refused=true;}
            check(refused==(fail<expected.size()),"write failure must propagate to native owner");
            check(written.size()==fail,"publication continued after failed native copy");
            check(completed==fail/writes_per_body,"partial body reported complete");
            check(std::equal(written.begin(),written.end(),expected.begin()),
                "native write order, selected vector or pending flags changed");
        }
    }
    std::cout << checks << " native body publication checks passed\n";
}
