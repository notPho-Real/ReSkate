#pragma once
#include <cstdint>
#include <array>
namespace dingosdk::game::build::v20260929::native_pose {
// 73900 registers FeatureGameState. 41c3a0 reads its occupied view cell;
// 11fd3f0 publishes the runtime and 11fcd90 destroys/unpublishes it.
// 11fcc90 constructs the runtime. 11fd840 owns provider +10 and pose +18
// with their distinct native retain/release interfaces. Observation only.
inline constexpr std::uintptr_t descriptor=0x71e3608,descriptor_type=0x6079fb0;
inline constexpr std::uintptr_t descriptor_secondary=0x20,descriptor_secondary_type=0x607a068;
inline constexpr std::uintptr_t key=0x28,get_slot=0xa0,get=0x41c3a0;
inline constexpr std::uintptr_t runtime_type=0x61adc68,feature=8,provider=0x10,pose=0x18;
inline constexpr std::uintptr_t pose_definition=0x20;
// 11dcd40 indexes bytes and occupation bits, inheriting missing cells via +8.
inline constexpr std::uintptr_t parent=8,pages=0x18,occupied=0x71c;
// febe60 reads the current model's FeatureGameState pose before filling the
// packet consumed by ff15d0 / 47d7ac0. This is not the render playback path.
inline constexpr std::uintptr_t core_model=0x610,model_view=0x48;
// Ordinary two-pose composition, used by BlendStackController at10ec858 and
// native child composition at1251785. Arguments are output, builder, retained
// provider/definition pair, first job, second job, weight,0.f,false,INT_MIN.
// 10d4f10 constructs BlendNode (runtime table618a598), then1174780 runs
// native pose math488c4d0/4885070. The weight selects the second input; the
// constructor may reorder inputs and complement it without changing that rule.
inline constexpr std::uintptr_t blend_pair=0x10d50a0;
inline constexpr std::array<unsigned char,16> blend_pair_prefix{
    0x48,0x89,0x6c,0x24,0x20,0x56,0x57,0x41,0x57,0x48,0x83,0xec,0x70,0x48,0x8b,0x05};

}
