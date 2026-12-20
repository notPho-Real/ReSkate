#pragma once
#include <cstdint>
#if defined(DINGOSDK_DEV_TOOLS)
namespace dingosdk { struct NoBailSkater; }
namespace dingosdk::rail_probe {
void edge(const NoBailSkater&, bool after, std::uint32_t count, std::uint64_t pair, bool disabled) noexcept;
void candidate(const NoBailSkater&, bool after, unsigned count, std::uint64_t pair, bool withheld) noexcept;
void selection(const NoBailSkater&, bool after, unsigned selected, std::uint64_t pair, bool withheld) noexcept;
}
#endif
