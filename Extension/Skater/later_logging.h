#pragma once
#include "later_log.h"
#include "Engine/Core/Log/logging.h"
#include <format>
#include <string>
#include <utility>
namespace dingosdk::logging {
// As log(), but a line from under a Locked mutex waits until that is free.
template<class... Args>
void later(Level level,Channel channel,std::format_string<Args...> format,Args&&... args) noexcept {
    if(!enabled(level))return;
    try {
        auto text=std::format(format,std::forward<Args>(args)...);
        if(!Later::keep(static_cast<int>(level),static_cast<int>(channel),text,
               [](int kept,int where,const std::string& line) noexcept {write(static_cast<Level>(kept),static_cast<Channel>(where),line);}))
            write(level,channel,text);
    } catch(...) {write(Level::error,Channel::runtime,"Could not format a log message.");}
}
}
