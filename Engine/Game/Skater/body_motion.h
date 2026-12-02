#pragma once
#include <array>
#include <cmath>
#include <cstddef>

namespace dingosdk::body_motion {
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
