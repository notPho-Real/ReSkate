#pragma once
#include <cstdint>
#include <array>
namespace dingosdk::game::build::v20260929::native_pose {
// 41b9c20 names Static (1) and Game (5). Game lookup41b5800 can return
// imported Static assets. 41b4870 takes output, u16 compartment, flags and
// queues native unload through the manager's +50 slot. Guard this BEFORE
// calling the original, not its asynchronous return. Static teardown4649f60
// and level teardown464b450 both use it.
inline constexpr std::uint16_t static_compartment=1,game_compartment=5;
constexpr bool resident_compartment(std::uint16_t value) noexcept {
    return value==static_compartment || value==game_compartment;
}
inline constexpr std::uintptr_t asset_unload=0x41b4870;
inline constexpr std::array<unsigned char,19> asset_unload_prefix{
    0x40,0x53,0x48,0x83,0xec,0x20,0x48,0x8b,0xd9,0x45,0x8b,0xc8,
    0x48,0x8b,0x0d,0xdd,0x94,0x59,0x03};

// 73900 registers FeatureGameState. 41c3a0 reads its occupied view cell;
// 11fd3f0 publishes the runtime and 11fcd90 destroys/unpublishes it.
// 11fcc90 constructs the runtime. 11fd840 owns provider +10 and pose +18
// with their distinct native retain/release interfaces. Observation only.
inline constexpr std::uintptr_t descriptor=0x71e3608,descriptor_type=0x6079fb0;
inline constexpr std::uintptr_t descriptor_secondary=0x20,descriptor_secondary_type=0x607a068;
inline constexpr std::uintptr_t key=0x28,get_slot=0xa0,get=0x41c3a0;
// The historical source field name provider is the definition input to487c770,
// not its returned counted provider. S08 matched it to pose_definition in7/7 rows.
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

// Native composition10e1cc3..10e1da3 assigns zero second-input weight to
// two native sets. This only preserves channels active in both inputs:
// 4886df8/4886e24 copies a solely active input without consulting its weight.
// 487c9b0 constructs this definition; its B8/C0 getters copy20-byte descriptors.
// 1122510 copies the four mask parameters into the scheduled job before return;
// the stack mask is then destroyed. No pose or persistent property is written.
inline constexpr std::uintptr_t trajectory_definition_type=0x65ed528;
inline constexpr std::array<std::uintptr_t,2> trajectory_descriptor_slots{0xb8,0xc0};
inline constexpr std::array<std::uintptr_t,2> trajectory_descriptor_fields{0x140,0x154};
inline constexpr std::uintptr_t provider_channel_count=0x18,provider_channels=0x30;
// Native provider allocation and exclusion: 4882720 owns definition+10,
// reference count+8, set count+18 and summary mode+1c. 487e137 clears mode
// bit0 and a selected set byte before clip mapping construction120c360.
inline constexpr std::uintptr_t provider_type=0x65ed4b8;
inline constexpr std::uintptr_t provider_definition=0x10,provider_references=8,provider_mode=0x1c;
inline constexpr std::uintptr_t provider_allocate=0x4882720,provider_exclude_store=0x487e137;
inline constexpr std::array<unsigned char,16> provider_allocate_prefix{
    0x48,0x89,0x5c,0x24,0x08,0x48,0x89,0x74,0x24,0x10,0x57,0x48,0x83,0xec,0x30,0x48};
inline constexpr std::array<unsigned char,9> provider_exclude_store_prefix{
    0x83,0x61,0x1c,0xfe,0xc6,0x44,0x08,0x30,0x00};
inline constexpr std::size_t mask_size=0x18;
inline constexpr std::uintptr_t mask_type=0x6197248,mask_evaluate_slot=8,mask_kind_slot=0x10;
inline constexpr std::uintptr_t mask_kind=0x1fe380;
inline constexpr std::array<unsigned char,3> mask_kind_prefix{0x33,0xc0,0xc3};
inline constexpr std::uintptr_t blend_masked=0x10d51f0;
inline constexpr std::array<unsigned char,16> blend_masked_prefix{
    0x4c,0x8b,0xdc,0x49,0x89,0x6b,0x20,0x57,0x41,0x56,0x41,0x57,0x48,0x83,0xec,0x60};
inline constexpr std::uintptr_t mask_construct=0x111f340;
inline constexpr std::array<unsigned char,16> mask_construct_prefix{
    0x48,0x8d,0x05,0x01,0x7f,0x07,0x05,0x44,0x89,0x49,0x10,0x48,0x89,0x01,0x8b,0x44};
inline constexpr std::uintptr_t mask_destroy=0x111f4c0;
inline constexpr std::array<unsigned char,16> mask_destroy_prefix{
    0x48,0x8d,0x05,0xc1,0xac,0x06,0x05,0x48,0x89,0x01,0xc3,0xcc,0xcc,0xcc,0xcc,0xcc};
inline constexpr std::uintptr_t mask_evaluate=0x1122510;
inline constexpr std::array<unsigned char,16> mask_evaluate_prefix{
    0x48,0x89,0x5c,0x24,0x08,0x57,0x48,0x83,0xec,0x20,0x49,0x8b,0xf8,0x48,0x8b,0xda};
inline constexpr std::uintptr_t mask_kernel=0x1116ab0;
inline constexpr std::array<unsigned char,16> mask_kernel_prefix{
    0x40,0x53,0x55,0x56,0x57,0x41,0x56,0x48,0x83,0xec,0x40,0x48,0x8b,0x41,0x10,0x48};
inline constexpr std::uintptr_t trajectory_descriptor=0x11e5610;
inline constexpr std::array<unsigned char,16> trajectory_descriptor_prefix{
    0x8b,0x81,0x50,0x01,0x00,0x00,0xc5,0xf8,0x10,0x81,0x40,0x01,0x00,0x00,0xc5,0xf8};
inline constexpr std::uintptr_t delta_descriptor=0x11e4c30;
inline constexpr std::array<unsigned char,16> delta_descriptor_prefix{
    0x8b,0x81,0x64,0x01,0x00,0x00,0xc5,0xf8,0x10,0x81,0x54,0x01,0x00,0x00,0xc5,0xf8};

// Read-only evaluated trajectory layout. 11e4bd0 returns definition+178;
// 4882580 publishes the trajectory's first SRT index in descriptor+0c.
// 24f39f0 reads each 32-byte channel entry; 114b2b0 resolves pose+1c
// and tests its activity bytes at data+10 before applying compiled mirroring.
inline constexpr std::uintptr_t definition_layout=0x178,definition_layout_slot=0x28;
inline constexpr std::uintptr_t definition_layout_get=0x11e4bd0;
inline constexpr std::array<unsigned char,8> definition_layout_get_prefix{
    0x48,0x8b,0x81,0x78,0x01,0x00,0x00,0xc3};
inline constexpr std::uintptr_t pose_layout=0x10,pose_data_relative=0x1c,pose_activity=0x10;
inline constexpr std::uintptr_t layout_entries=0x20,layout_entry_size=0x20;
inline constexpr std::uintptr_t layout_entry_bytes=4,layout_entry_offset=8,
    layout_entry_name=0xc,layout_entry_count=0x10;

// MirrorController evaluation10ee290 passes output,builder,controller+38's
// retained provider/definition pair and the child job to110dd80. That helper
// selects the rig's native mirror channels and schedules110dc70 or110f500.
// It does not commit the model's persistent Mirrored property.
inline constexpr std::uintptr_t mirror_job=0x110dd80;
inline constexpr std::array<unsigned char,16> mirror_job_prefix{
    0x40,0x53,0x55,0x56,0x57,0x48,0x83,0xec,0x78,0x49,0x8b,0xd9,0x49,0x8b,0xf8,0x48};

// Native model-job callbacks receive their batch in RDX. Its pointer array at
// +10 contains entries whose model is +58 and whose native evaluation delta is
// +64. Each evaluates model+48 and submits at the corresponding callsite below.
inline constexpr std::array<std::uintptr_t,3> model_jobs{0x116b300,0x116b570,0x1228d60};
inline constexpr std::array<std::array<unsigned char,16>,3> model_job_prefixes{{
    {0x4c,0x8b,0xdc,0x49,0x89,0x53,0x10,0x49,0x89,0x4b,0x08,0x55,0x41,0x54,0x41,0x55},
    {0x48,0x89,0x54,0x24,0x10,0x53,0x56,0x57,0x41,0x54,0x41,0x55,0x41,0x56,0x48,0x81},
    {0x4c,0x8b,0xdc,0x55,0x41,0x55,0x41,0x56,0x49,0x8d,0x6b,0xa1,0x48,0x81,0xec,0xf0}}};
inline constexpr std::uintptr_t batch_entries=0x10,batch_count=0x18,entry_model=0x58,entry_delta=0x64;

// Physical model jobs 116b300/116b570/1228d60 resolve the root through
// 11f61d0, evaluate with the model+48 view, dispatch tags through11f71d0,
// then submit to the FeatureGameState pose. Other callers are not admitted.
inline constexpr std::uintptr_t submit=0x11e5fc0;
inline constexpr std::array<unsigned char,16> submit_prefix{
    0x40,0x53,0x56,0x57,0x41,0x56,0x48,0x83,0xec,0x68,0x48,0x8b,0xb4,0x24,0xb8,0x00};
inline constexpr std::array<std::uintptr_t,3> submit_call_sites{0x116b4aa,0x116b745,0x1228f6a};
inline constexpr std::array<std::array<unsigned char,5>,3> submit_call_prefixes{{
    {0xe8,0x11,0xab,0x07,0x00},
    {0xe8,0x76,0xa8,0x07,0x00},
    {0xe8,0x51,0xd0,0xfb,0xff}}};
// A nonzero profile+10 selects120d810's alternate route, which can queue
// work through11e5cf0. The ordinary
// route executes dependency kernels via11e6290/11e37e0, releases job resources
// through120af70 and returns an empty task handle. Tag retirement is separate.
inline constexpr std::uintptr_t submit_profile_type=0x619e350,submit_queued=0x10;
inline constexpr std::size_t submit_profile_size=0x20;

// Root construction11f5480 derives a counted provider from the physical source
// definition through487c770(output,definition,null,null). The output pair owns
// its first pointer;487d430 releases that reference. The pose uses a distinct
// +18 reference count through18a80d0/24f4090. Factory context is five pointers:
// pose,derived_provider,definition,initialization_parameters,model_view.
inline constexpr std::uintptr_t construction_pair=0x487c770,construction_pair_release=0x487d430;
inline constexpr std::uintptr_t construction_pose_retain=0x18a80d0,construction_pose_release=0x24f4090;
inline constexpr std::array<unsigned char,16> construction_pair_prefix{
    0x40,0x53,0x55,0x56,0x57,0x41,0x56,0x41,0x57,0x48,0x83,0xec,0x78,0x48,0xc7,0x01};
inline constexpr std::array<unsigned char,16> construction_pair_release_prefix{
    0x48,0x8b,0x09,0x48,0x85,0xc9,0x74,0x17,0xb8,0xff,0xff,0xff,0xff,0xf0,0x0f,0xc1};
inline constexpr std::array<unsigned char,13> construction_pose_retain_prefix{
    0xb8,0x01,0x00,0x00,0x00,0xf0,0x0f,0xc1,0x41,0x18,0xff,0xc0,0xc3};
inline constexpr std::array<unsigned char,16> construction_pose_release_prefix{
    0x40,0x53,0x48,0x83,0xec,0x20,0xbb,0xff,0xff,0xff,0xff,0xf0,0x0f,0xc1,0x59,0x18};

}
