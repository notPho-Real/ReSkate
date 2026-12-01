#include "arcade_native_held_flip.h"
#include "Extension/Skater/native_held_flip.h"
#include <atomic>
namespace dingosdk::arcade_mode::native_held_flip {
namespace {
std::atomic<std::uint64_t> legacy_session{};
}
void tick(std::uintptr_t image,bool gameplay) noexcept {
    if(!gameplay) {skater_actions::held_flips::release_session(legacy_session.exchange(0));return;}
    auto service=legacy_session.load();
    if(!service) {service=skater_actions::held_flips::acquire_session();legacy_session.store(service);}
    skater_actions::held_flips::tick(service,image,true);
}
HeldFlipObservation observe(const NoBailSkater& owner,std::uint64_t now) noexcept {
    return skater_actions::held_flips::observe(legacy_session.load(),owner,now);
}
void initialized(std::uintptr_t actor,std::uintptr_t view) noexcept {
    skater_actions::held_flips::initialized(actor,view);
}
Evaluation before_evaluate(std::uintptr_t actor,std::uintptr_t context,float delta) noexcept {
    const auto value=skater_actions::held_flips::before_evaluate(actor,context,delta);
    return {value.actor,value.before,value.serial};
}
void after_evaluate(Evaluation value,std::uintptr_t context,float delta) noexcept {
    skater_actions::held_flips::after_evaluate({value.actor,value.before,value.serial},context,delta);
}
}
