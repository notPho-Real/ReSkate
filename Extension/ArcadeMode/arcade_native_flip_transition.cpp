#include "arcade_native_flip_transition.h"
#include "arcade_native_grab_transition.h"
#include "Extension/Skater/native_flip.h"
#include <atomic>

// Compatibility adapter while the gameplay session migrates to the plugin.
// There is one actor lease, native hook set and delivery receipt in the SDK.
namespace dingosdk::arcade_mode::native_flip {
namespace actor=skater_actions::flip;
namespace { std::atomic<std::uint64_t> legacy_ticket{}; }
bool start(std::uintptr_t base) noexcept {
    return actor::start(base,{native_grab::before_transition,native_grab::blocks_flip});
}
void tick(bool gameplay) noexcept { actor::tick(gameplay); }
void cancel() noexcept { actor::cancel(legacy_ticket.exchange(0)); }
bool available() noexcept { return actor::available(); }
std::uint64_t arm(const NoBailSkater& owner,bool from_rail) noexcept {
    const auto ticket=actor::arm(owner,from_rail);
    legacy_ticket.store(ticket);
    return ticket;
}
bool request(const NoBailSkater& owner,std::int32_t selection) noexcept { return actor::request(owner,legacy_ticket.load(),selection); }
std::optional<int> observed_trick(const NoBailSkater& owner) noexcept { return actor::observed_trick(owner); }
skater_control::ActionDelivery::Snapshot delivery(const NoBailSkater& owner,std::uint64_t ticket) noexcept {
    return actor::delivery(owner,ticket);
}
}
