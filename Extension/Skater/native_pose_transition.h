#pragma once
#include "native_animation_jobs.h"

namespace dingosdk::native_animation_jobs {
// The entrance blend of a clip must consume the pose currently owned by the
// caller. Otherwise a transition out of a reflected configuration snaps back
// toward the untouched original before its authored motion has advanced.
//
// Both native operations keep their scoped references alive until the one
// original submission returns. A refused clip preserves the reflected source,
// but its own composition receipt remains false. A refused source never invokes
// the clip composer. This adapter owns no action, phase, stance or native pointer.
template<class Sample,class Reflect>
ReflectedClipResult sample_from_reflected_original(Submission& original,
        Sample&& sample,Reflect&& reflect) noexcept {
    ReflectedClipResult result;
    class Source final:public Submission {
        Submission& original_;
        Reflect& reflect_;
        NativePoseLiveReflectionResult& source_;
        NativePoseSubmissionResult receipt_{};
        bool finished_{};
    public:
        Source(Submission& original,Reflect& reflect,NativePoseLiveReflectionResult& source):
            original_(original),reflect_(reflect),source_(source) {}
        NativePoseSubmissionResult finish(void* clip_context,Compose clip_compose) noexcept override {
            if(finished_)return receipt_;
            finished_=true;
            class Tail final:public Submission {
                Submission& original_;
                void* clip_context_;
                Compose clip_compose_;
                NativePoseSubmissionResult receipt_{};
                bool finished_{};
            public:
                bool clip_composed{};
                Tail(Submission& original,void* context,Compose compose):
                    original_(original),clip_context_(context),clip_compose_(compose) {}
                NativePoseSubmissionResult finish(void* source_context,Compose source_compose) noexcept override {
                    if(finished_)return receipt_;
                    finished_=true;
                    receipt_=original_.finish([&](const auto& input,const auto& observed)->std::optional<std::uintptr_t> {
                        const auto source=source_compose?source_compose(source_context,input,observed):std::nullopt;
                        if(!source)return std::nullopt;
                        auto reflected=input;reflected.job=*source;
                        const auto clip=clip_compose_?clip_compose_(clip_context_,reflected,observed):std::nullopt;
                        clip_composed=clip.has_value();
                        return clip?clip:source;
                    });
                    return receipt_;
                }
            } tail(original_,clip_context,clip_compose);
            source_=reflect_(tail);
            receipt_=source_.submission;
            receipt_.composed=receipt_.composed && tail.clip_composed;
            return receipt_;
        }
    } source(original,reflect,result.source);
    result.clip=sample(source);
    return result;
}
}
