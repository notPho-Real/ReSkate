#pragma once
#include "Engine/Game/Build/20260929/skater_state.h"
#include <cstddef>

namespace dingosdk::native_body_motion {
// Private publication shared by the native motion and trajectory callers.
// The caller must stage and revalidate the whole owned snapshot in its native
// execution scope first. This helper grants no phase, owner or input authority.
// Write must verify its copy or throw. Publish pending flags after the selected
// vectors, then report that body complete. A failure propagates immediately;
// earlier completed bodies are not an atomic rollback or a whole-batch receipt.
template<class Parts,class Vectors,class Flags,class Write,class Completed>
void publish(const Parts& parts,const Vectors& velocities,const Vectors& spins,
        const Flags& flags,bool linear,bool angular,Write write,Completed completed) {
    namespace addr = game::build::v20260929;
    for(std::size_t i=0;i<parts.size();++i) {
        if(linear)write(parts[i]+addr::skater_state::body_velocity_offset,velocities[i]);
        if(angular)write(parts[i]+addr::skater_state::body_spin_offset,spins[i]);
        write(parts[i]+addr::skater_state::body_pending_flags_offset,
            flags[i]|(linear?addr::skater_state::body_pending_linear:0u)|
                (angular?addr::skater_state::body_pending_spin:0u));
        completed();
    }
}
}
