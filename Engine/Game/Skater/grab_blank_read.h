#pragma once
#include <cstdint>

namespace dingosdk::skater_actions::grabs {
// The skater's state can read 0 for a moment in the middle of a flight, twice in
// a row, with the steps before and after it still in the air. AC358 lost a
// fingerflip that way: 68 ms after it was asked for, the hand came off and the
// jump ended as a plain Ollie. Only that exact value is forgiven, once for each
// request, and only until the state can be read again. If it was the landing
// after all, that next read says so.
class BlankStateRead {
public:
    static constexpr std::uint64_t limit_ms=50;
    // blank: the same owner's state was read twice and was 0 both times.
    bool forgives(std::uint64_t now,bool blank) noexcept {
        if(!blank)return false;
        if(!used_) {used_=true;since_=now;}
        return !over_ && now>=since_ && now-since_<=limit_ms;
    }
    // A state that could be read again ends it, whatever that state is.
    void read_again() noexcept {over_=over_ || used_;}
private:
    std::uint64_t since_{};
    bool used_{},over_{};
};
}
