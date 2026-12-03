#pragma once
#include <cstdint>
namespace dingosdk::arcade_mode::stance_jobs {
enum class Owner { production,diagnostic };
// One process-lifetime native composition client. An interested owner cannot
// be replaced; the diagnostic remains unavailable while production owns a pose.
bool start(std::uintptr_t base,Owner owner) noexcept;
}
