#pragma once
#include "Extension/Trainer/trainer_jump.h"
#include <algorithm>
#include <cmath>

namespace dingosdk::native_trajectory {
struct Prepared {
    std::uintptr_t object{};
    trainer::NativeTrajectoryParameters parameters{};
};
// Private native bridge shared by supported launch and current-flight callers.
// The caller retains physics-phase, local-owner and action authorization.
// Reader/require failures propagate to its existing bounded native transaction;
// this helper grants no action, writes no bodies and retains no borrowed state.
template<class Owner,class Reader,class ObjectValid,class Require,class Consume,class PrepareRig>
Prepared prepare(std::uintptr_t base,const Owner& owner,const std::array<float,3>& velocity,
        Reader& reader,std::uintptr_t native_departure,bool air_update,
        ObjectValid object_valid,Require require,Consume consume,PrepareRig prepare_rig) {
    namespace native = game::build::v20260929::trajectory;
    Prepared result;
    result.object=reader.pointer(owner.core,native::core_object);
    require(object_valid(result.object) &&
        reader.pointer(result.object,native::object_context)==owner.context &&
        reader.pointer(owner.rig)==owner.context,"release_trajectory_owner");
    if(native_departure) {
        require(result.object==native_departure,"release_native_departure_owner");
        reader.verify();
        return result;
    }
    // The ordinary solver may leave a completed query awaiting selection at
    // this callback. Let its own selector consume that result once, without
    // clearing pending work or extending the hold when the result is not ready.
    reader.verify();
    // AIR updates leave pending work and its change notification to the native
    // tick. submit_native_air_trajectory checks availability without selecting.
    if(!air_update)require(consume(base,result.object),
        "release_trajectory_busy");
    reader.verify();
    require(prepare_rig(base,owner.rig,result.parameters),
        "release_trajectory_code");
    // The native rig supplies both transforms and the current query origin.
    // Only replace its requested launch, never a cached collision result.
    const auto& values=result.parameters.values;
    require(std::all_of(values.begin(),values.begin()+native::parameter_launch/sizeof(float),
        [](float value){return std::isfinite(value);}) &&
        std::all_of(velocity.begin(),velocity.end(),[](float value){return std::isfinite(value);}),
        "release_trajectory_parameters");
    std::copy(velocity.begin(),velocity.end(),result.parameters.values.begin()+native::parameter_velocity/sizeof(float));
    reinterpret_cast<unsigned char*>(result.parameters.values.data())[native::parameter_launch]=air_update?0:1;
    reader.verify();
    return result;
}
}
