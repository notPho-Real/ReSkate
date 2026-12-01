#pragma once
#include "native_score_snapshot.h"
#include <optional>

namespace dingosdk::tricks {
// Pointer-free native sequence observations. Neither a displayed score nor a
// revision is a bank event. Asset identities stay private and are not trick
// occurrence identifiers; equal-looking repeated native lines can be ambiguous.
struct ScoreSequenceView {
    std::uint32_t points{},index{},kind{},actions{};
    bool action_selected{};
};
struct NativeScoreView {
    std::uint64_t owner_epoch{},revision{},previous_line_revision{},sampled_at{};
    ScoreSequenceView current{},previous{};
    std::vector<ScoreSequenceView> current_line,previous_line;
};
class NativeScoreViewReader {
public:
    // Called once per client tick. A missed observation breaks continuity;
    // rereading one cached tick never manufactures another native revision.
    void next_tick() {
        if(!queried_)invalidate();
        queried_=false;cached_.reset();
    }
    bool queried() const noexcept {return queried_;}
    const std::optional<NativeScoreView>& cached() const noexcept {return cached_;}
    std::optional<NativeScoreView> observe(const std::optional<NativeScoreSnapshot>& value,std::uint64_t now) {
        if(queried_)return cached_;
        queried_=true;
        if(!value || !valid(*value) || (last_ && now<at_)) {invalidate();return {};}
        const auto& next=*value;
        const bool owner=!last_ || last_->manager!=next.manager || last_->hud!=next.hud || last_->scoring!=next.scoring;
        if(owner) {
            if(epoch_==UINT64_MAX) {invalidate();return {};}
            ++epoch_;revision_=line_revision_=1;
        } else {
            const bool changed=!same(last_->current,next.current) || !same(last_->previous,next.previous) ||
                !same(last_->completed,next.completed) || !same(last_->previous_line,next.previous_line);
            const bool line_changed=!same(last_->previous_line,next.previous_line);
            if((changed && revision_==UINT64_MAX) || (line_changed && line_revision_==UINT64_MAX)) {invalidate();return {};}
            if(changed)++revision_;
            if(line_changed)++line_revision_;
        }
        NativeScoreView out{epoch_,revision_,line_revision_,now,view(next.current),view(next.previous),{},{}};
        for(const auto& sequence:next.completed)out.current_line.push_back(view(sequence));
        for(const auto& sequence:next.previous_line)out.previous_line.push_back(view(sequence));
        last_=next;at_=now;cached_=out;return out;
    }
private:
    static ScoreSequenceView view(const NativeScoreSequence& s) {
        return {s.points,s.index,s.kind,static_cast<std::uint32_t>(s.action_objects.size()),s.current_action!=0};
    }
    static bool same(const NativeScoreSequence& a,const NativeScoreSequence& b) {
        return a.points==b.points && a.index==b.index && a.kind==b.kind &&
            a.current_action==b.current_action && a.action_objects==b.action_objects && a.ollie_actions==b.ollie_actions;
    }
    static bool same(const std::vector<NativeScoreSequence>& a,const std::vector<NativeScoreSequence>& b) {
        if(a.size()!=b.size())return false;
        for(std::size_t i=0;i<a.size();++i)if(!same(a[i],b[i]))return false;
        return true;
    }
    static bool valid(const NativeScoreSnapshot& s) {
        if(!s.manager || !s.hud || !s.scoring || s.completed.size()>64 || s.previous_line.size()>64)return false;
        const auto sequence=[](const NativeScoreSequence& value) {
            if(value.action_objects.size()>64 || value.ollie_actions.size()>64)return false;
            for(auto action:value.action_objects)if(!action)return false;
            return true;
        };
        if(!sequence(s.current) || !sequence(s.previous))return false;
        for(const auto& value:s.completed)if(!sequence(value))return false;
        for(const auto& value:s.previous_line)if(!sequence(value))return false;
        return true;
    }
    void invalidate() {last_.reset();cached_.reset();revision_=line_revision_=at_=0;}
    std::optional<NativeScoreSnapshot> last_;
    std::optional<NativeScoreView> cached_;
    std::uint64_t epoch_{},revision_{},line_revision_{},at_{};
    bool queried_{};
};
}
