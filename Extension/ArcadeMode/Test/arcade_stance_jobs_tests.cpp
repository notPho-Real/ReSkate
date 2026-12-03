#ifndef DINGOSDK_DEV_TOOLS
#define DINGOSDK_DEV_TOOLS
#endif
#include "Extension/ArcadeMode/arcade_stance_jobs.cpp"
#include <cstdio>
#include <cstdlib>
namespace fixture {
using namespace dingosdk;
unsigned checks{},starts{},production_visits{},diagnostic_visits{},production_graphs{},diagnostic_graphs{};
bool production{},diagnostic{},allow_start=true;
native_animation_jobs::Client installed{};
void check(bool value,const char* message) {
    ++checks;if(!value){std::fprintf(stderr,"stance worker routing: %s\n",message);std::exit(1);}
}
struct Submission final:native_animation_jobs::Submission {
    unsigned calls{};
    NativePoseSubmissionResult finish(void*,native_animation_jobs::Compose) noexcept override {
        ++calls;return {0x90000,false,true};
    }
};
}
namespace dingosdk::arcade_mode::native_stance {
native_animation_jobs::Client animation_client() noexcept {
    return {[]() noexcept {return fixture::production;},
        [](const native_animation_jobs::Job&,native_animation_jobs::Submission& submission) noexcept {
            ++fixture::production_visits;submission.finish();
        },[](const native_animation_jobs::Graph&) noexcept {++fixture::production_graphs;}};
}
}
namespace dingosdk::arcade_mode::stance_pose_probe {
native_animation_jobs::Client animation_client() noexcept {
    return {[]() noexcept {return fixture::diagnostic;},
        [](const native_animation_jobs::Job&,native_animation_jobs::Submission& submission) noexcept {
            ++fixture::diagnostic_visits;submission.finish();
        },[](const native_animation_jobs::Graph&) noexcept {++fixture::diagnostic_graphs;}};
}
}
namespace dingosdk::native_animation_jobs {
bool start(std::uintptr_t,Client client) noexcept {
    ++fixture::starts;
    if(!fixture::allow_start)return false;
    fixture::check(!fixture::installed.visit || fixture::installed==client,"one native composition client across ownership changes");
    fixture::installed=client;return true;
}
}
int main() {
    using namespace fixture;
    using namespace dingosdk::arcade_mode::stance_jobs;
    check(!start(0,Owner::production) && !starts,"zero image cannot register a native client");
    production=true;
    check(start(0x140000000,Owner::production) && installed.interested(),"production owns the shared client");
    const auto first_starts=starts;
    diagnostic=true;
    check(!start(0x140000000,Owner::diagnostic) && starts==first_starts,"active production prevents diagnostic takeover");
    Submission one;installed.visit({},one);installed.graph({});
    check(one.calls==1 && production_visits==1 && diagnostic_visits==0 && production_graphs==1 && diagnostic_graphs==0,
          "production receives one original submission and its graph");
    production=false;
    check(start(0x140000000,Owner::diagnostic) && installed.interested(),"retired production can hand off to the bounded diagnostic");
    const auto second_starts=starts;
    check(!start(0x140000000,Owner::production) && starts==second_starts,"active diagnostic prevents production takeover");
    Submission two;installed.visit({},two);installed.graph({});
    check(two.calls==1 && diagnostic_visits==1 && diagnostic_graphs==1,"diagnostic receives one original submission and its graph");
    diagnostic=false;allow_start=false;
    check(!start(0x140000000,Owner::production),"failed native startup refuses handoff");
    Submission three;installed.visit({},three);
    check(three.calls==1 && diagnostic_visits==2 && production_visits==1,"failed startup preserves previous routing");
    allow_start=true;production=true;
    check(start(0x140000000,Owner::production),"released diagnostic hands back the same client");
    check(start(0x140000000,Owner::production),"same-owner initialization remains idempotent");
    std::printf("stance worker routing: %u checks passed\n",checks);
}
