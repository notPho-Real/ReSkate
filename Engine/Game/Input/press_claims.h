#pragma once
#include "physical_controls.h"
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace dingosdk::input {
// Retained press/release provenance from the caller's sole physical journal.
// Record supplies action-independent origin metadata. Neither held values nor
// later native observations can create a fresh press or replace that origin.
template<class Record,std::size_t Count>
class PressClaims {
    static_assert(Count>0 && Count<=32);
    using Owner=decltype(Record{}.owner);
public:
    constexpr PressClaims(std::array<ControlToken,Count> channels,Owner unclaimed,Owner cancelled) noexcept
        : channels_(channels),unclaimed_(unclaimed),cancelled_(cancelled) {}
    void reset() noexcept {records_={};cursor_=0;}
    template<class Events,class MakeRecord,class Consume>
    void observe(const Events& events,MakeRecord&& make_record,Consume&& consume) noexcept {
        for(const auto& event:events) {
            if(event.sequence<=cursor_)continue;
            cursor_=event.sequence;
            for(std::size_t channel=0;channel<Count;++channel) {
                const auto token=channels_[channel];
                if(event.token.source!=token.source || event.token.code!=token.code)continue;
                auto& value=records_[channel];
                if(event.token.edge==ControlEdge::press)
                    value=make_record(event,event.owners?cancelled_:unclaimed_);
                else if(value.press.sequence && !value.released && event.at>=value.press.at) {
                    value.release=event;value.released=true;
                    if(value.owner!=unclaimed_) {
                        const std::array footprint{event.sequence};
                        (void)consume(std::span<const std::uint64_t>(footprint));
                    }
                }
            }
        }
    }
    const Record& get(std::size_t channel) const noexcept {
        static const Record empty{};
        return channel<Count?records_[channel]:empty;
    }
    template<class Consume>
    bool claim(std::size_t channel,Owner owner,std::uint64_t deadline,std::uint64_t now,
               Consume&& consume) noexcept {
        if(channel>=Count || owner==unclaimed_)return false;
        auto& value=records_[channel];
        if(!value.press.sequence || value.owner!=unclaimed_ || now<value.press.at)return false;
        const std::array footprint{value.press.sequence,value.release.sequence};
        if(!consume(std::span<const std::uint64_t>(footprint).first(value.released?2:1)))return false;
        value.owner=owner;value.deadline=deadline;
        return true;
    }
private:
    std::array<ControlToken,Count> channels_;
    std::array<Record,Count> records_{};
    Owner unclaimed_,cancelled_;
    std::uint64_t cursor_{};
};
}
