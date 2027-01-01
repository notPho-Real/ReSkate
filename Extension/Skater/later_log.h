#pragma once
#include <cstddef>
#include <mutex>
#include <string>
#include <utility>
#include <vector>
// Writing a log line takes about a millisecond on a Steam Deck, sometimes several. The controller
// thread and the client tick wrote theirs while they held the lock that a guided flight's physics
// step needs. The step waits 2 ms and then goes without, and the board gets the game's own place for
// that step. In AC431, AC433 and AC439 that was 8 steps of about 9,000, every one with such a line
// being written, and three of them ended in a fall 16 m up. So a line from under a lock is kept
// until the lock is given back, and written then.
namespace dingosdk::logging {
class Later {
public:
    using Write=void(*)(int level,int channel,const std::string& text) noexcept;
    static constexpr std::size_t most=64; // More than this in one hold is written at once, never lost.
    Later() noexcept {++state().depth;}
    Later(const Later&)=delete;
    Later& operator=(const Later&)=delete;
    ~Later() {
        auto& own=state();
        if(--own.depth)return; // An outer lock is still held.
        for(std::size_t i=0;i<own.lines.size();++i)own.lines[i].write(own.lines[i].level,own.lines[i].channel,own.lines[i].text);
        own.lines.clear();
    }
    // False: nothing is held, or there is no room. The caller writes the line itself.
    static bool keep(int level,int channel,std::string& text,Write write) noexcept {
        auto& own=state();
        if(!own.depth || own.lines.size()>=most)return false;
        try {own.lines.push_back({level,channel,std::move(text),write});return true;}
        catch(...) {return false;}
    }
private:
    struct Line {int level{},channel{};std::string text;Write write{};};
    struct State {unsigned depth{};std::vector<Line> lines;};
    static State& state() noexcept {static thread_local State value;return value;}
};
// A lock whose holder's lines are written after it is free.
template<class Mutex> class Locked {
public:
    explicit Locked(Mutex& mutex):lock_(mutex) {}
private:
    Later later_; // First, so that it ends last.
    std::lock_guard<Mutex> lock_;
};
}
