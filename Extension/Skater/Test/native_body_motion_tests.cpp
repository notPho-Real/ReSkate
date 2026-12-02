#include "Extension/Skater/native_body_motion.h"
#include "Engine/Game/Skater/body_motion.h"
#include <limits>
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
void rebase_checks() {
    using namespace dingosdk::body_motion;
    const Limits limits{.05f,.00001f,.3f,.25f};
    const Sample source{{2,5,7},{3,4,5},.02f,7};
    const Sample current{{2.12f,5.1528f,7.2f},{3.02f,3.64f,5.01f},.02f,9};
    const std::array<float,3> requested{5,6,4};
    const auto actual=rebase(source,current,requested,9,limits);
    check(bool(actual),"bounded native motion delta refused");
    for(unsigned i=0;i<3;++i)
        check(std::abs(actual.velocity[i]-std::array{5.02f,5.64f,4.01f}[i])<.000001f,
            "requested delta lost native gravity or articulated motion");
    for(unsigned fault=0;fault<4;++fault) {
        auto changed=current;
        if(fault==0)changed.step=10;
        if(fault==1)changed.seconds=.021f;
        if(fault==2)changed.velocity[0]+=1;
        if(fault==3)changed.position[0]+=1;
        const auto refused=rebase(source,changed,requested,9,limits);
        check(!refused && refused.status==std::array{RebaseStatus::age,RebaseStatus::cadence,
            RebaseStatus::velocity,RebaseStatus::position}[fault],"native rebase rejection priority changed");
        check(refused.velocity==std::array<float,3>{},"rejected motion leaked a target");
    }
    Sample zero{{},{},.025f,1};
    auto next=zero;next.step=3;
    check(bool(rebase(zero,next,{},0,limits)),"inclusive physical age boundary changed");
    next.step=4;check(rebase(zero,next,{},0,limits).status==RebaseStatus::age,"stale motion accepted");
    next=zero;next.velocity[0]=.3f;
    check(bool(rebase(zero,next,{},0,limits)),"inclusive velocity boundary changed");
    next.velocity[0]=std::nextafter(.3f,1.f);
    check(rebase(zero,next,{},0,limits).status==RebaseStatus::velocity,"velocity discontinuity hidden");
    next=zero;next.position[0]=.25f;
    check(bool(rebase(zero,next,{},0,limits)),"inclusive position boundary changed");
    next.position[0]=std::nextafter(.25f,1.f);
    check(rebase(zero,next,{},0,limits).status==RebaseStatus::position,"position discontinuity hidden");
    zero.seconds=1;next=zero;next.seconds=1.25f;
    const Limits exact{0,.25f,0,0};
    check(bool(rebase(zero,next,{},0,exact)),"caller cadence tolerance ignored");
    next.seconds=std::nextafter(1.25f,2.f);
    check(rebase(zero,next,{},0,exact).status==RebaseStatus::cadence,"cadence discontinuity hidden");
    for(float bad:{std::numeric_limits<float>::quiet_NaN(),
                   std::numeric_limits<float>::infinity(),-std::numeric_limits<float>::infinity()}) {
        for(unsigned field=0;field<19;++field) {
            auto before=source,after=current;auto target=requested;auto bound=limits;float gravity=9;
            if(field<3)before.position[field]=bad;
            else if(field<6)before.velocity[field-3]=bad;
            else if(field<9)after.position[field-6]=bad;
            else if(field<12)after.velocity[field-9]=bad;
            else if(field<15)target[field-12]=bad;
            else if(field==15)before.seconds=bad;
            else if(field==16)after.seconds=bad;
            else if(field==17)gravity=bad;
            else bound.elapsed=bad;
            check(rebase(before,after,target,gravity,bound).status==RebaseStatus::invalid,
                "nonfinite motion input admitted");
        }
    }
    next=current;next.step=source.step-1;
    check(rebase(source,next,requested,9,limits).status==RebaseStatus::invalid,"backward original step admitted");
    for(unsigned field=0;field<4;++field) {
        auto bound=limits;
        if(field==0)bound.elapsed=-1;
        if(field==1)bound.cadence=-1;
        if(field==2)bound.velocity=-1;
        if(field==3)bound.position=-1;
        check(rebase(source,current,requested,9,bound).status==RebaseStatus::invalid,"invalid caller tolerance admitted");
    }
}
}
int main() {
    rebase_checks();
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
    std::cout << checks << " native body motion checks passed\n";
}
