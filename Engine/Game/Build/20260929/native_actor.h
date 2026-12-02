#pragma once
#include <cstdint>
#include <array>

namespace dingosdk::game::build::v20260929::native_actor {
// ActorControllerInitParams constructor 0x127d510 installs these two tables.
// Query 0x257cd87d through the interface at +0x20 returns the complete object.
// ActorController initialization 0x127b090 consumes the fields below. The
// observer accepts only this concrete type; it never calls an unknown query.
inline constexpr std::uintptr_t parameters_type=0x61ba798;
inline constexpr std::uintptr_t parameters_interface_type=0x61ba800;
inline constexpr std::uintptr_t parameters_interface=0x20;
// f40790 constructs a 0x60-byte stack object, supplies it through construction
// context+18, and destroys it after the factory and initialization return.
// Use the non-deleting destructor, never a fabricated table or heap delete.
inline constexpr std::uintptr_t parameters_construct=0x127d510,parameters_destroy=0x127db80;
inline constexpr std::size_t parameters_size=0x60;
inline constexpr std::array<unsigned char,16> parameters_construct_prefix{
    0x40,0x53,0x48,0x83,0xec,0x20,0x48,0x8b,0xd9,0xe8,0xe2,0x62,0xf8,0xff,0x48,0x8d};
inline constexpr std::array<unsigned char,16> parameters_destroy_prefix{
    0x48,0x8d,0x05,0x11,0xcc,0xf3,0x04,0x48,0x89,0x01,0x48,0x8d,0x05,0x6f,0xcc,0xf3};

inline constexpr std::uintptr_t orientation=0x30,position=0x40;
inline constexpr std::uintptr_t scale=0x4c,start_tick=0x50,facing=0x54;
inline constexpr std::uintptr_t mirrored=0x58,orientation_valid=0x59;
// Initialization combines asset flag bit9 with the typed parameter's Mirrored
// value into this actor-local byte. This is not persistent animation stance.
inline constexpr std::uintptr_t actor_mirrored=0x91,asset_content_flags=0x78;
// Asset constructor 127d330 installs the factory interface at +28. Its +18
// slot is 1272550. The factory can select a native clip controller without
// calling ActorController initialization or evaluation. Observe both paths.
inline constexpr std::uintptr_t factory=0x1272550,factory_interface=0x28,factory_slot=0x18;
inline constexpr std::uintptr_t factory_interface_type=0x61ba8d8;
inline constexpr std::uintptr_t construction_parameters=0x18,construction_view=0x20;
inline constexpr std::uintptr_t asset_loop_point=0x70;
inline constexpr std::array<unsigned char,16> factory_prefix{
    0x4c,0x8b,0xdc,0x53,0x57,0x41,0x56,0x41,0x57,0x48,0x83,0xec,0x78,0x8b,0x79,0x50};
// Base controller constructor11f3fe0 reads the asset's optional tag set at+30,
// masks pointer flag4, and only then allocates its runtime tag bundle.
inline constexpr std::uintptr_t asset_tag_collection=0x30;
// Standalone ClipControllerAsset constructor 1127db0 installs primary6197be8
// and the +28 factory interface6197c70. Factory10e7e40 constructs10e46d0;
// it selects plain or extended playback while retaining the same base owner,
// provider, definition and tag bundle initialized by11f3fe0. Neither variant
// consumes ActorController Mirrored parameters or commits persistent stance.
inline constexpr std::uintptr_t clip_asset_type=0x6197be8,clip_factory_interface_type=0x6197c70;
inline constexpr std::uintptr_t clip_factory=0x10e7e40;
// Constructor10e46d0 decodes the primary AnimationClipData from asset+40,
// reads its resource at+28, then calls data's virtual+68 even on the null
// resource branch. Residency locks protect lifetime, not load completeness.
inline constexpr std::uintptr_t clip_primary_data=0x40,clip_data_resource=0x28,clip_data_mapping=0x30;
// 120ac90 uses mapping+38 and the resource's retained runtime at+28;
// 517730 is the same resource+28 getter consumed by the clip controller.
inline constexpr std::uintptr_t clip_resource_runtime=0x28;
inline constexpr std::array<std::uintptr_t,2> clip_runtime_types{0x618c138,0x618c2d8};
inline constexpr std::uintptr_t clip_evaluate=0x10ecd40,extended_clip_evaluate=0x10ed240;
inline constexpr std::array<unsigned char,16> clip_factory_prefix{
    0x48,0x89,0x5c,0x24,0x10,0x48,0x89,0x6c,0x24,0x18,0x41,0x56,0x48,0x83,0xec,0x30};
inline constexpr std::array<unsigned char,16> clip_evaluate_prefix{
    0x48,0x8b,0xc4,0x48,0x89,0x58,0x18,0x55,0x56,0x57,0x41,0x56,0x41,0x57,0x48,0x81};
inline constexpr std::array<unsigned char,16> extended_clip_evaluate_prefix{
    0x48,0x8b,0xc4,0x48,0x89,0x58,0x18,0x55,0x56,0x57,0x41,0x56,0x41,0x57,0x48,0x8d};
// Primary clip mapping: constructor10e47fe calls120ac90, then transfers its
// retained result into controller+70. Evaluation10ecd40/10ed240 consumes that
// slot. Mode1 selects an uncached mapping; OnlyActivateModifiedDofs is the
// second Boolean. This suppresses default-channel activity, not authored motion.
// Native replacement releases the old mapping through its own counted interface.
inline constexpr std::uintptr_t clip_construct=0x10e46d0,clip_mapping_build=0x120ac90;
inline constexpr std::uintptr_t clip_mapping_uncached=0x120c360,clip_mapping_type=0x61b0870;
inline constexpr std::uintptr_t clip_mapping_destroy=0x120a490,clip_mapping_dispose=0x120aea0;
inline constexpr std::uintptr_t clip_mapping_slot=0x70,clip_data_flags=0x52;
inline constexpr std::uintptr_t mapping_references=8,mapping_cache_owner=0x10,
    mapping_size=0x18,mapping_activity_offset=0x58,mapping_activity_size=0x5c;
inline constexpr std::uint32_t mapping_header_size=0x60,mapping_activity_header_size=0x10;
inline constexpr std::array<unsigned char,16> clip_construct_prefix{
    0x48,0x89,0x5c,0x24,0x10,0x48,0x89,0x6c,0x24,0x18,0x56,0x57,0x41,0x56,0x48,0x81};
inline constexpr std::array<unsigned char,16> clip_mapping_build_prefix{
    0x40,0x53,0x55,0x56,0x57,0x48,0x83,0xec,0x58,0x48,0x8b,0x42,0x08,0x48,0x8b,0xf9};
inline constexpr std::array<unsigned char,16> clip_mapping_uncached_prefix{
    0x40,0x55,0x53,0x56,0x57,0x41,0x54,0x41,0x55,0x41,0x56,0x41,0x57,0x48,0x81,0xec};
inline constexpr std::array<unsigned char,16> clip_mapping_destroy_prefix{
    0x48,0x89,0x5c,0x24,0x08,0x57,0x48,0x83,0xec,0x20,0x48,0x8d,0x05,0xcf,0x63,0xfa};
inline constexpr std::array<unsigned char,16> clip_mapping_dispose_prefix{
    0x40,0x53,0x48,0x83,0xec,0x20,0x48,0x83,0x79,0x10,0x00,0x48,0x8b,0xd9,0x75,0x21};
// SignalDrivenBlendSpaceControllerAsset ctor12ac440 and runtime ctor12b26f0.
// The latter owns a master clock/tag controller and a separate pose subject.
inline constexpr std::uintptr_t blendspace_asset_type=0x61c0f08,blendspace_type=0x61c1c48;
inline constexpr std::uintptr_t blendspace_asset=0x60,blendspace_master=0x68,blendspace_subject=0x70;
inline constexpr std::uintptr_t blendspace_evaluate=0x12b87d0;
inline constexpr std::array<unsigned char,17> blendspace_evaluate_prefix{
    0x40,0x53,0x55,0x56,0x57,0x41,0x56,0x41,0x57,0x48,0x83,0xec,0x58,0x48,0x8b,0x41,0x60};
// These controller constructors all retain their source asset at +60.
inline constexpr std::array<std::uintptr_t,4> actor_runtime_types{
    0x61b9ea0,0x61b9fd0,0x619b490,0x61b92e0};
inline constexpr std::uintptr_t sequence_asset_type=0x61bab98;
// The base clip initialization query112abf0 recognizes BA1ABF34. Native
// caller126aec0 constructs48 stack bytes with1129140, writes start+28,
// passes context+18 to the child factory, then calls1129420 (non-deleting).
// Standalone clip constructor10e46d0 consumes this start through that query.
inline constexpr std::uintptr_t clip_parameters_type=0x6198968,clip_parameters_interface_type=0x61989d0;
inline constexpr std::uintptr_t clip_parameters_construct=0x1129140,clip_parameters_destroy=0x1129420;
inline constexpr std::uintptr_t clip_parameters_query=0x112abf0,clip_parameters_start=0x28;
inline constexpr std::size_t clip_parameters_size=0x30;
inline constexpr std::array<unsigned char,16> clip_parameters_construct_prefix{
    0x40,0x53,0x48,0x83,0xec,0x20,0x48,0x8b,0xd9,0xe8,0xb2,0xa6,0x0d,0x00,0x48,0x8d};
inline constexpr std::array<unsigned char,16> clip_parameters_destroy_prefix{
    0x48,0x8d,0x05,0x41,0xf5,0x06,0x05,0x48,0x89,0x01,0x48,0x8d,0x05,0x9f,0xf5,0x06};
inline constexpr std::array<unsigned char,16> clip_parameters_query_prefix{
    0x81,0xfa,0x34,0xbf,0x1a,0xba,0x74,0x08,0x81,0xfa,0xde,0xfb,0x59,0xf5,0x75,0x05};
// ClipControllerInitParamsND ctor1270a90. This type has no Actor Mirrored field.
inline constexpr std::uintptr_t nd_parameters_type=0x61b9978,nd_parameters_interface_type=0x61b99e0;
inline constexpr std::uintptr_t nd_start=0x28,nd_count=0x30,nd_items=0x34;
// StateFlow ctor129c0b0 retains asset+70 and inherited/explicit mirror+A3.
// Asset ctor12ac020 installs primary61c0738;61c0758 is its type-name slot.
// Evaluation forwards (controller, output, XMM2 delta, context); context+8 is view.
inline constexpr std::uintptr_t stateflow_type=0x61be1d0,stateflow_asset_type=0x61c0738;
inline constexpr std::uintptr_t stateflow_asset=0x70,stateflow_child=0x78,stateflow_mirrored=0xa3;
inline constexpr std::uintptr_t stateflow_evaluate=0x12a4e50;
inline constexpr std::array<unsigned char,16> stateflow_evaluate_prefix{
    0xc5,0xfa,0x11,0x54,0x24,0x18,0x53,0x56,0x57,0x48,0x81,0xec,0x90,0x00,0x00,0x00};
// Boolean tag evaluation reads its fifth argument (saved model view) and writes
// live model+48. Mode2 inverts that saved value, not the current live value.
// RDX/R8 and floating-point argument registers are not consumed by this body.
inline constexpr std::uintptr_t bool_tag_evaluate=0x10cb650;
inline constexpr std::uintptr_t bool_tag_descriptor=0x40,bool_tag_mode=0x50;
inline constexpr std::array<unsigned char,16> bool_tag_evaluate_prefix{
    0x48,0x89,0x5c,0x24,0x10,0x56,0x48,0x83,0xec,0x20,0x48,0x8b,0xd9,0x49,0x8b,0xf1};
// S07's setter route reaches 11f5d70 through 11f6930/11f7150, after
// controller evaluation. Constructor 11f41d0 embeds the saved view at +e8;
// 11f5d70 passes that view to tags selected from +80 (16-byte entries).
// 11f7520 queues this collection, retaining it through the model's dispatcher.
// These are observation contracts, not authorization to enqueue or edit tags.
inline constexpr std::uintptr_t tag_collection_type=0x61ac8e0;
inline constexpr std::uintptr_t tag_collection_asset_type=0x61affa0;
inline constexpr std::uintptr_t tag_collection_asset=0x10,tag_collection_queue=0x60;
inline constexpr std::uintptr_t tag_collection_entries=0x80,tag_collection_count=0xa8;
inline constexpr std::uintptr_t tag_collection_flags=0xb8,tag_collection_saved_view=0xe8;
inline constexpr std::uintptr_t tag_entry_size=0x10,tag_entry_object=0x8;
inline constexpr std::uintptr_t bool_tag_type=0x6189e38;
// 11f4640 retains controller+48's tag bundle. 11f7b10 resolves its model queue
// at +88 and 11f7a00 advances its referenced collections; neither is a pose API.
inline constexpr std::uintptr_t controller_tag_bundle=0x48;
inline constexpr std::uintptr_t tag_bundle_begin=0,tag_bundle_end=8,tag_bundle_queue=0x88;
inline constexpr std::uintptr_t view_parent=0x8,view_pages=0x18;
// Factory 1272550 transfers one atomic +8 reference through its output slot.
// Both returned types evaluate through +58 and destroy through +20 after the
// last reference. 487d430 releases a different interface through +8; it must
// not be used to release these controller references.
inline constexpr std::uintptr_t ordinary_evaluate=0x1278770,optimized_evaluate=0x11404e0;
inline constexpr std::array<unsigned char,16> ordinary_evaluate_prefix{
    0x48,0x89,0x5c,0x24,0x18,0x48,0x89,0x74,0x24,0x20,0x57,0x48,0x81,0xec,0x80,0x00};
inline constexpr std::array<unsigned char,16> optimized_evaluate_prefix{
    0x48,0x8b,0xc4,0x48,0x89,0x58,0x20,0x57,0x41,0x56,0x41,0x57,0x48,0x81,0xec,0xd0};
inline constexpr std::uintptr_t destroy=0x12c77e0;
inline constexpr std::array<unsigned char,16> destroy_prefix{
    0x48,0x85,0xc9,0x74,0x0c,0x48,0x8b,0x01,0xba,0x01,0x00,0x00,0x00,0x48,0xff,0x60};
inline constexpr std::uintptr_t references=8,controller_owner=0x30;
// 11f3fe0 copies both provider words. The second word is consumed by native
// pose evaluation and mirroring; retaining only the first does not identify it.
inline constexpr std::uintptr_t controller_provider=0x38,controller_definition=0x40;
inline constexpr std::uintptr_t destroy_slot=0x20,evaluate_slot=0x58;
inline constexpr std::uintptr_t construction_owner=0,construction_provider=8,construction_definition=0x10;
inline constexpr std::uintptr_t evaluation_builder=0,evaluation_view=8,null_pose=0x72bd0b0;
// 11f6d00 appends +48 links to queue 0/8. 11f6930 transfers dispatched
// collections to +58 links at queue 10/18; a later non-advanced pass calls
// 11f5ac0. That exit may itself keep kind2 tags active. Never clear these lists.
inline constexpr std::uintptr_t tag_queued_next=0x48,tag_active_next=0x58;
inline constexpr std::uintptr_t tag_advanced=0x71,tag_previous_flags=0xb0;
inline constexpr std::uintptr_t tag_queue_queued=0,tag_queue_queued_tail=8;
inline constexpr std::uintptr_t tag_queue_active=0x10,tag_queue_active_tail=0x18;
inline constexpr std::uintptr_t tag_bundle_alternative_queue=0x90;

}
