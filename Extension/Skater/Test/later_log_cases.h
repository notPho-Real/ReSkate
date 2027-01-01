#pragma once
#include "Extension/Skater/later_log.h"
#include <mutex>
#include <string>
#include <thread>
#include <vector>
// Lines written under a lock a physics step needs cost a guided flight that step.
namespace later_log_cases_detail {
inline std::mutex shared;
inline std::vector<std::string> written;
inline bool was_free{true};
inline void write(int level,int channel,const std::string& text) noexcept {
    bool free{};
    std::thread physics([&]{free=shared.try_lock();if(free)shared.unlock();});
    physics.join();
    was_free=was_free && free;
    try {written.push_back(std::to_string(level)+std::to_string(channel)+text);} catch(...) {was_free=false;}
}
inline void say(std::string text) {
    if(!dingosdk::logging::Later::keep(2,5,text,write))write(2,5,text);
}
}
template<class Check> void later_log_cases(Check check) {
    namespace t=later_log_cases_detail;
    using dingosdk::logging::Later;
    using dingosdk::logging::Locked;
    {
        std::lock_guard lock(t::shared);
        t::say("before");
    }
    check(!t::was_free && t::written.size()==1,"an ordinary lock is held while its line is written: the lost step");
    t::was_free=true;t::written.clear();
    {
        Locked lock(t::shared);
        t::say("a");
        {
            std::mutex inner;
            Locked second(inner);
            t::say("b");
        }
        check(t::written.empty(),"nothing is written while either lock is held");
        t::say("c");
    }
    check(t::was_free && t::written==std::vector<std::string>{"25a","25b","25c"},"all of it, in order, once the lock is free");
    t::say("d");
    check(t::written.size()==4,"without a lock a line is written at once");
    t::written.clear();
    {
        std::mutex other;
        Locked lock(other);
        for(std::size_t i=0;i<Later::most+3;++i)t::say("x");
        check(t::written.size()==3,"a flood is written, not lost");
    }
    check(t::written.size()==Later::most+3 && t::was_free,"with the rest after it");
}
