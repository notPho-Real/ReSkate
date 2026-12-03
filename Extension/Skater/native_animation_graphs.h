#pragma once
#include <cstdint>

namespace dingosdk::native_animation_jobs {
using GraphEvaluate=std::uintptr_t(*)(std::uintptr_t,std::uintptr_t,float,std::uintptr_t);
using GraphObserver=std::uintptr_t(*)(GraphEvaluate,std::uintptr_t,std::uintptr_t,float,std::uintptr_t);
// Share the single native graph hook with a passive development observer. It
// must invoke original exactly once with unchanged arguments. Process lifetime;
// a different observer cannot replace it. This grants no mutation authority.
bool observe_graphs(std::uintptr_t base,GraphObserver observer) noexcept;
}
