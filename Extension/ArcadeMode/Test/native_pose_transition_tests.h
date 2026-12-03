#pragma once
#include "Extension/Skater/native_pose_transition.h"
#include <cstdio>
#include <cstdlib>

namespace dingosdk::arcade_mode::native_pose_transition_test {
inline unsigned run() {
    using namespace native_animation_jobs;
    unsigned checks{};
    const auto check=[&](bool value,const char* why) {
        ++checks;if(!value){std::fprintf(stderr,"FAIL native pose transition: %s\n",why);std::exit(1);}
    };
    for(unsigned fault=0;fault<5;++fault) {
        unsigned originals{},samples{},reflections{},clip_compositions{},source_compositions{};
        bool source_alive{},clip_alive{};
        std::uintptr_t submitted{};
        const NativePoseSubmissionArguments input{0x10000,0x20000,0x30000,0x40000,0x50000,0x60000};
        const NativePoseSource observed{};
        class Original final:public Submission {
            decltype(check)& check_;
            const NativePoseSubmissionArguments& input_;
            const NativePoseSource& observed_;
            unsigned& originals_;
            bool& source_alive_;bool& clip_alive_;
            std::uintptr_t& submitted_;
            unsigned fault_;
        public:
            Original(decltype(check)& check,const NativePoseSubmissionArguments& input,
                const NativePoseSource& observed,unsigned& originals,bool& source_alive,
                bool& clip_alive,std::uintptr_t& submitted,unsigned fault):
                check_(check),input_(input),observed_(observed),originals_(originals),
                source_alive_(source_alive),clip_alive_(clip_alive),submitted_(submitted),fault_(fault) {}
            NativePoseSubmissionResult finish(void* context,Compose compose) noexcept override {
                ++originals_;
                const auto job=compose?compose(context,input_,observed_):std::nullopt;
                submitted_=job?*job:input_.job;
                check_(source_alive_,"reflected provider stays owned through native submission");
                check_(clip_alive_==(fault_!=1),"clip ownership is acquired only after source composition");
                return {input_.output,job.has_value(),fault_!=3};
            }
        } original(check,input,observed,originals,source_alive,clip_alive,submitted,fault);
        auto sample=[&](Submission& source) noexcept {
            ++samples;NativeClipPoseResult result;
            result.submission=source.finish([&](const auto& reflected,const auto& source_observation)->std::optional<std::uintptr_t> {
                ++clip_compositions;clip_alive=true;
                check(reflected.job==0x70000 && reflected.output==input.output &&
                    reflected.builder==input.builder && reflected.destination==input.destination &&
                    reflected.view==input.view && reflected.profile==input.profile,
                    "clip receives the owned source pose and unchanged native destination");
                check(&source_observation==&observed,"source view evidence is not replaced by the pose transform");
                check(source_alive,"source provider survives the clip constructor");
                return fault==2?std::nullopt:std::optional<std::uintptr_t>{0x80000};
            });
            if(fault==4)check(source.finish().native_result==result.submission.native_result,
                "duplicate clip finish returns the first native receipt");
            result.constructed=clip_compositions!=0;clip_alive=false;result.retired=true;
            return result;
        };
        auto reflect=[&](Submission& destination) noexcept {
            ++reflections;NativePoseLiveReflectionResult result;source_alive=true;
            result.submission=destination.finish([&](const auto& actual,const auto& source_observation)->std::optional<std::uintptr_t> {
                ++source_compositions;
                check(actual.job==input.job && &source_observation==&observed,
                    "source transformation starts from this same original job");
                return fault==1?std::nullopt:std::optional<std::uintptr_t>{0x70000};
            });
            if(fault==4)check(destination.finish().native_result==result.submission.native_result,
                "duplicate reflected finish does not resubmit either native operation");
            source_alive=false;result.retired=true;return result;
        };
        const auto result=sample_from_reflected_original(original,sample,reflect);
        check(samples==1 && reflections==1 && originals==1 && source_compositions==1,
            "both operations consume exactly one original submission");
        check(clip_compositions==(fault==1?0u:1u),"refused source cannot invoke clip construction");
        check(submitted==(fault==1?input.job:fault==2?0x70000u:0x80000u),
            "refused clip retains the owned source instead of snapping to the raw original");
        check(result.clip.submission.composed==(fault!=1 && fault!=2),
            "source-only composition cannot fabricate clip success");
        check(result.source.submission.composed==(fault!=1),
            "source transformation receipt remains separate from clip success");
        check(result.clip.submission.source_current_after_return==(fault!=3) &&
            result.source.submission.source_current_after_return==(fault!=3),
            "post-return owner loss remains visible in both receipts");
        check(result.clip.retired && result.source.retired && !source_alive && !clip_alive,
            "both private ownership scopes retire after native submission");
    }
    return checks;
}
}
