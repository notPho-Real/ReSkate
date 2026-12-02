#pragma once
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace dingosdk::body_motion {
// Rebase a copied velocity delta across original physics observations. The
// caller supplies its tolerances and retains every owner, input, clearance and
// native-phase check; a value result grants none of those authorities.
struct Sample {
    std::array<float,3> position{},velocity{};
    float seconds{};
    std::uint64_t step{};
};
struct Limits {
    float elapsed{},cadence{},velocity{},position{};
};
enum class RebaseStatus { ready,invalid,age,cadence,velocity,position };
struct Rebased {
    RebaseStatus status{RebaseStatus::invalid};
    std::array<float,3> velocity{};
    explicit operator bool() const noexcept {return status==RebaseStatus::ready;}
};
inline Rebased rebase(const Sample& source,const Sample& current,
        const std::array<float,3>& requested,float gravity,Limits limits) noexcept {
    const auto finite=[](const auto& values) {
        for(float value:values)if(!std::isfinite(value))return false;
        return true;
    };
    const auto distance=[](const auto& a,const auto& b) {
        const float x=a[0]-b[0],y=a[1]-b[1],z=a[2]-b[2];
        return std::sqrt(x*x+y*y+z*z);
    };
    if(!finite(source.position) || !finite(source.velocity) || !finite(current.position) ||
       !finite(current.velocity) || !finite(requested) || !std::isfinite(source.seconds) ||
       !std::isfinite(current.seconds) || source.seconds<=0 || current.seconds<=0 ||
       current.step<source.step || !std::isfinite(gravity) || gravity<0 ||
       !std::isfinite(limits.elapsed) || !std::isfinite(limits.cadence) ||
       !std::isfinite(limits.velocity) || !std::isfinite(limits.position) ||
       limits.elapsed<0 || limits.cadence<0 || limits.velocity<0 || limits.position<0)return {};
    const float elapsed=static_cast<float>(current.step-source.step)*source.seconds;
    if(!std::isfinite(elapsed) || elapsed>limits.elapsed)return {RebaseStatus::age,{}};
    if(std::abs(current.seconds-source.seconds)>limits.cadence)return {RebaseStatus::cadence,{}};
    auto expected=source.velocity;expected[1]-=gravity*elapsed;
    if(distance(current.velocity,expected)>limits.velocity)return {RebaseStatus::velocity,{}};
    auto position=source.position;
    for(std::size_t i=0;i<3;++i)position[i]+=source.velocity[i]*elapsed;
    position[1]-=.5f*gravity*elapsed*elapsed;
    if(distance(current.position,position)>limits.position)return {RebaseStatus::position,{}};
    Rebased result{RebaseStatus::ready,{}};
    for(std::size_t i=0;i<3;++i)result.velocity[i]=current.velocity[i]+(requested[i]-source.velocity[i]);
    if(!finite(result.velocity))return {};
    return result;
}
// A copied-body staging operation, not a native write or action admission.
// The caller supplies the root's selected vertical/axial rate and horizontal
// delta. The same delta reaches every body, retaining articulated relative
// motion. The native owner must validate the original batch before committing.
struct Request {
    bool vertical{},angular{},horizontal{};
    float velocity_y{},spin_y{},delta_x{},delta_z{};
};
// Validate every resulting component before changing any copied body.
// A false result leaves both arrays intact. The physical up basis and existing
// finite/range limits are shared with the accepted native motion caller.
template<std::size_t N>
bool stage(const Request& output,std::array<std::array<float,3>,N>& velocities,
        std::array<std::array<float,3>,N>& spins,const std::array<float,3>& up={0,1,0}) noexcept {
    static_assert(N > 0);
    if (!output.vertical && !output.angular && !output.horizontal) return false;
    const float dy = output.vertical ? output.velocity_y - velocities[0][1] : 0;
    const float dx = output.horizontal ? output.delta_x : 0;
    const float dz = output.horizontal ? output.delta_z : 0;
    const float length = std::hypot(up[0], up[1], up[2]);
    if (!std::isfinite(length) || length < .5f || length > 1.5f) return false;
    const std::array<float, 3> axis{up[0]/length, up[1]/length, up[2]/length};
    const float current = spins[0][0]*axis[0] + spins[0][1]*axis[1] + spins[0][2]*axis[2];
    const float ds = output.angular ? output.spin_y-current : 0;
    for (std::size_t i = 0; i < N; ++i) {
        for (unsigned component = 0; component < 3; ++component) {
            const float v = velocities[i][component] + (component == 1 ? dy : component == 0 ? dx : dz);
            const float s = spins[i][component] + ds * up[component] / length;
            if (!std::isfinite(v) || !std::isfinite(s) || std::abs(v) >= 1000 || std::abs(s) >= 1000) return false;
        }
    }
    for (std::size_t i = 0; i < N; ++i) {
        velocities[i][0] += dx; velocities[i][1] += dy; velocities[i][2] += dz;
        for (unsigned component = 0; component < 3; ++component) spins[i][component] += ds*axis[component];
    }
    return true;
}
}
