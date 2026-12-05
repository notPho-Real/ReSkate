#include "Engine/Game/Skater/native_orientation.h"
#include "Engine/Game/Skater/native_launch_selection.h"
#include "Engine/Game/Skater/native_riding_publication.h"
#include "Engine/Game/Skater/native_bool_default.h"
#include "Extension/ArcadeMode/arcade_input_policy.h"
#include <cstring>
#include <cstdlib>
#include <iostream>
#include <map>
#include <limits>
#include "Engine/Game/Skater/native_push_frame.h"
#include "Engine/Game/Skater/native_riding_actions.h"
#include "Engine/Game/Skater/native_riding_steering.h"
#include "Engine/Game/Skater/native_animation_root_frame.h"
#include "Engine/Game/Skater/native_pose_root_rotation.h"
#include "Extension/ArcadeMode/arcade_stance_profile.h"
#include <vector>
using namespace dingosdk;
namespace layout=game::build::v20260929::animation_values;
unsigned checks{};
void check(bool value){++checks;if(!value){std::cerr<<"Native orientation check "<<checks<<" failed\n";std::exit(1);}}
struct Memory {
    std::map<std::uintptr_t,std::vector<unsigned char>> cells;
    template<class T> void put(std::uintptr_t address,const T& value){
        auto& bytes=cells[address];bytes.resize(sizeof(T));std::memcpy(bytes.data(),&value,sizeof(T));
    }
    template<class T> bool read(std::uintptr_t address,T& value)const{
        const auto it=cells.find(address);
        if(it==cells.end() || it->second.size()!=sizeof(T))return false;
        std::memcpy(&value,it->second.data(),sizeof(T));return true;
    }
};
#include "native_launch_selection_tests.h"
void pose_root_rotations() {
    namespace a=game::build::v20260929::native_pose;
    namespace r=game::build::v20260929::pose_root_frame;
    constexpr std::uintptr_t base=0x140000000,definition=0x10000,pose=0x20000,defaults=0x40000,table=0x60000;
    constexpr std::uint32_t joint=380,index=joint*3+1,count=1301,offset=0x6000;
    constexpr auto entry=table+a::layout_entries+a::layout_entry_size*index;
    constexpr std::uint16_t relative=0x100;
    const std::array<float,4> identity{0,0,0,1},quarter{0,.70710677f,0,.70710677f};
    NativePoseSource source;source.pose=pose;source.definition=definition;
    for(bool field_relative:{false,true})for(bool default_quarter:{false,true}) {
        Memory memory;
        for(const auto& pin:r::contracts)memory.put(base+pin.rva,pin.bytes);
        memory.put(pose+a::pose_definition,definition);memory.put(definition,base+a::trajectory_definition_type);
        memory.put(base+a::trajectory_definition_type+r::default_pose_slot,base+r::default_pose_get);
        memory.put(base+r::default_pose_get,r::default_pose_get_prefix);
        memory.put(base+a::trajectory_definition_type+a::definition_layout_slot,base+a::definition_layout_get);
        memory.put(base+a::definition_layout_get,a::definition_layout_get_prefix);
        memory.put(definition+r::default_pose,defaults);memory.put(definition+a::definition_layout,table);
        std::array<std::int32_t,8> header{0,count-1,0x10000,0,
            static_cast<std::int32_t>(a::layout_entries+a::layout_entry_size*count),64,0,0};
        memory.put(table,header);memory.put(entry+a::layout_entry_bytes,std::uint32_t{16});
        memory.put(entry+a::layout_entry_count,std::uint16_t{});
        memory.put(entry+a::layout_entry_offset,offset);memory.put(entry+a::layout_entry_name,std::uint32_t{});
        constexpr char name[]="fixture_native_root.q";
        for(unsigned i=0;i<sizeof(name);++i)memory.put(table+header[4]+i,name[i]);
        for(auto at:{pose,defaults}) {
            memory.put(at+a::pose_definition,definition);
            const std::uint64_t tagged=field_relative?
                (std::uint64_t{1}<<60)|((table-at-a::pose_layout)&((std::uint64_t{1}<<60)-1)):table;
            memory.put(at+a::pose_layout,tagged);memory.put(at+a::pose_data_relative,relative);
            memory.put(at+relative,count);memory.put(at+relative+a::pose_activity+index,std::uint8_t{0xff});
            memory.put(at+relative+offset,at==defaults && default_quarter?quarter:identity);
        }
        const auto read=[&](auto at,auto& value){return memory.read(at,value);};
        const auto get=[&]{return read_native_pose_rotation_pair(read,[]{return true;},base,source,joint);};
        const auto result=get();
        check(result && result->current.value==identity && result->defaults.value==(default_quarter?quarter:identity));
        check(result->current.channel==index && result->current.pose==pose && result->defaults.pose==defaults);
        check(std::string_view(result->current.name.data())==name);
        memory.put(table+header[4],char{});
        const auto unnamed=get();
        check(unnamed && unnamed->current.name[0]==0 && unnamed->defaults.name[0]==0);
        memory.put(table+header[4],name[0]);
        check(!read_native_pose_rotation_pair(read,[]{return false;},base,source,joint));
        check(!read_native_pose_rotation_pair(read,[]{return true;},base,source,1024));
        const auto original=memory;
        for(const auto& [address,bytes]:original.cells) {
            (void)bytes;memory=original;memory.cells.erase(address);check(!get());
        }
        for(unsigned fault=0;fault<15;++fault) {
            memory=original;
            if(fault==0)memory.put(definition+r::default_pose,pose);
            if(fault==1)memory.put(defaults+a::pose_layout,table+8);
            if(fault==2)memory.put(defaults+a::pose_data_relative,std::uint16_t{});
            if(fault==3)memory.put(defaults+relative,count-1);
            if(fault==4)memory.put(entry+a::layout_entry_bytes,std::uint32_t{12});
            if(fault==5)memory.put(entry+a::layout_entry_count,std::uint16_t{2});
            if(fault==6)memory.put(entry+a::layout_entry_offset,std::uint32_t{4});
            if(fault==7)memory.put(entry+a::layout_entry_name,std::uint32_t{64});
            if(fault==8)memory.put(defaults+relative+a::pose_activity+index,std::uint8_t{1});
            if(fault==9)memory.put(defaults+relative+offset,std::array<float,4>{0,0,0,2});
            if(fault==10)memory.put(defaults+relative+offset,std::array<float,4>{0,0,0,std::numeric_limits<float>::quiet_NaN()});
            if(fault==11){auto h=header;h[0]=h[1]=-1;memory.put(table,h);}
            if(fault==12){auto h=header;h[5]=1;memory.put(table,h);}
            if(fault==13)memory.put(pose+a::pose_definition,definition+8);
            if(fault==14)memory.put(defaults+a::pose_definition,definition+8);
            check(!get());
        }
        memory=original;unsigned owner_reads{};
        check(!read_native_pose_rotation_pair([&](auto at,auto& value) {
            if(at==defaults+a::pose_definition && ++owner_reads==2)memory.put(at,definition+8);
            return memory.read(at,value);
        },[]{return true;},base,source,joint));
        memory=original;unsigned reads{};
        const auto changing=[&](auto at,auto& value) {
            if(at==defaults+relative+offset && ++reads==2)memory.put(at,quarter);
            return memory.read(at,value);
        };
        if(!default_quarter)check(!read_native_pose_rotation_pair(changing,[]{return true;},base,source,joint));
    }
}

void animation_root_frames() {
    namespace a=game::build::v20260929::animation_root_frame;
    constexpr std::uintptr_t base=0x140000000,core=0x10000,rig=0x20000,skeleton=0x30000,
        records=0x40000,record=0x41000,node=0x50000,view=0x60000,matrices=0x70000,locals=0x90000;
    using Transform=NativeAnimationRootFrame::Transform;
    const auto yaw=[](float angle) {
        Transform result{};const float c=std::cos(angle),s=std::sin(angle);
        result[0]=c;result[2]=-s;result[5]=1;result[8]=s;result[10]=c;result[15]=1;
        result[12]=2;result[13]=3;result[14]=4;return result;
    };
    for(float physics_angle:{-1.1f,0.f,2.7f})for(float local_angle:{-1.570796327f,1.570796327f}) {
        Memory memory;
        for(const auto& pin:a::contracts)memory.put(base+pin.rva,pin.bytes);
        memory.put(rig+a::skeleton,skeleton);memory.put(skeleton,base+a::skeleton_type);
        memory.put(base+a::skeleton_type+a::skeleton_parent_slot,base+a::skeleton_parent);
        // S32:27 sparse entries resolve root380 in the separate pose array.
        memory.put(base+a::skeleton_type+a::skeleton_count_slot,base+a::skeleton_count_getter);
        memory.put(skeleton+a::skeleton_count,std::int32_t{27});
        memory.put(rig+a::root_index,std::int32_t{380});memory.put(rig+a::mapping_count,std::int32_t{27});
        memory.put(rig+a::root_record,record);memory.put(rig+a::records,records);
        memory.put(records,record);memory.put(records+8,record+24*a::record_size);
        memory.put(record,a::root_name);memory.put(record+a::record_rotation,std::array<float,4>{0,0,0,1});
        memory.put(record+a::record_translation,std::array<float,4>{});
        memory.put(skeleton+a::tree_root,node);memory.put(node+a::tree_key,std::int32_t{380});
        memory.put(node+a::tree_parent,std::int32_t{1});memory.put(node+8,std::uintptr_t{});
        memory.put(core+a::core_rig,rig);memory.put(core+a::core_input,view);
        memory.put(core+a::core_skeleton,skeleton);
        memory.put(core+a::core_joint_count,std::int32_t{395});
        memory.put(view+a::input_joint_count,std::int32_t{395});
        memory.put(rig+a::evaluated_view,view);memory.put(view,matrices);
        // Composed physics coordinates and local authored coordinates differ.
        // Parent1 is not in the named map and has no published matrix here.
        memory.put(matrices+380*a::transform_size,yaw(physics_angle));
        memory.put(view+a::input_local_matrices,locals);
        memory.put(locals+380*a::transform_size,yaw(local_angle));
        auto identity=yaw(0);identity[12]=identity[13]=identity[14]=0;
        identity[11]=1;identity[15]=0; // Captured native SIMD padding is not a homogeneous matrix.
        memory.put(rig+a::inverse_calibration,identity);
        memory.put(rig+a::calibrated_root,yaw(physics_angle));
        const auto read=[&](auto address,auto& value){return memory.read(address,value);};
        const auto result=read_native_animation_root_frame(read,[]{return true;},base,core,rig);
        check(result && result->root==380 && result->count==395 && result->mapping_count==27 && result->parent==1 && result->parent_node==node);
        check(std::abs(result->local_z[0]-(local_angle>0?1.f:-1.f))<.00001f &&
              std::abs(result->local_z[2])<.00001f && std::abs(result->local_y[1]-1)<.00001f);
        using namespace dingosdk::arcade_mode;
        StancePoseProfile profile;
        profile.source={PreferredRidingStance::regular,RelativeRidingStance::natural};
        profile.target=profile.source.opposite();profile.view=view;profile.root_frame=result;
        check(!profile.clip_parent_conversion()); // Physics coordinates alone never authorize animation conversion.
        check(!read_native_animation_root_frame(read,[]{return false;},base,core,rig));
        const auto original=memory;
        // Even an allocated parent cell contains no authoritative local frame.
        memory.put(matrices+a::transform_size,yaw(2.1f));
        check(read_native_animation_root_frame(read,[]{return true;},base,core,rig)==result);
        memory=original;
        for(const auto& [address,bytes]:original.cells) {
            (void)bytes;memory=original;memory.cells.erase(address);
            check(!read_native_animation_root_frame(read,[]{return true;},base,core,rig));
        }
        for(unsigned fault=0;fault<26;++fault) {
            memory=original;
            if(fault==0)memory.put(node+8,node);
            if(fault==1)memory.put(node+a::tree_key,std::int32_t{379});
            if(fault==2)memory.put(node+a::tree_parent,std::int32_t{380});
            if(fault==3)memory.put(node+a::tree_parent,std::int32_t{-1});
            if(fault==4)memory.put(view+a::input_joint_count,std::int32_t{1025});
            if(fault==5)memory.put(records+8,record+23*a::record_size);
            if(fault==6)memory.put(record+a::record_rotation,std::array<float,4>{0,1,0,0});
            if(fault==7){auto invalid=identity;invalid[0]=-1;memory.put(rig+a::inverse_calibration,invalid);}
            if(fault==8)memory.put(rig+a::calibrated_root,yaw(physics_angle+.1f));
            if(fault==9){auto invalid=yaw(physics_angle);invalid[0]=std::numeric_limits<float>::quiet_NaN();
                memory.put(locals+380*a::transform_size,invalid);}
            if(fault==10)memory.put(base+a::skeleton_type+a::skeleton_parent_slot,base+a::skeleton_parent+1);
            if(fault==11)memory.put(view+a::input_joint_count,std::int32_t{27});
            if(fault==12)memory.put(skeleton+a::skeleton_count,std::int32_t{26});
            if(fault==13)memory.put(base+a::skeleton_type+a::skeleton_count_slot,base+a::skeleton_count_getter+1);
            if(fault==14)memory.put(core+a::core_rig,rig+16);
            if(fault==15)memory.put(core+a::core_input,view+16);
            if(fault==16)memory.put(core+a::core_joint_count,std::int32_t{394});
            if(fault==17)memory.put(node+a::tree_key,std::int32_t{395});
            if(fault==18)memory.put(node+a::tree_parent,std::int32_t{395});
            if(fault==19)memory.put(rig+a::root_index,std::int32_t{395});
            if(fault==20)memory.put(rig+a::mapping_count,std::int32_t{396});
            if(fault==21) {
                memory.put(view+a::input_joint_count,std::int32_t{27});
                memory.put(core+a::core_joint_count,std::int32_t{27});
            }
            if(fault==22)memory.put(core+a::core_skeleton,skeleton+16);
            if(fault==23)memory.put(view+a::input_local_matrices,matrices);
            if(fault==24)memory.put(view+a::input_local_matrices,std::uintptr_t{});
            if(fault==25){auto invalid=yaw(local_angle);invalid[5]=2;memory.put(locals+380*a::transform_size,invalid);}
            check(!read_native_animation_root_frame(read,[]{return true;},base,core,rig));
        }
        // Exercise every spatial and non-coordinate lane independently.
        // An unchanged fourth-lane payload is preserved, never interpreted.
        for(const auto address:{matrices+380*a::transform_size,locals+380*a::transform_size,
                                rig+a::inverse_calibration,rig+a::calibrated_root})
            for(unsigned lane=0;lane<16;++lane)
                for(float nonfinite:{std::numeric_limits<float>::quiet_NaN(),
                                     std::numeric_limits<float>::infinity(),
                                     -std::numeric_limits<float>::infinity()}) {
                    memory=original;Transform value{};check(memory.read(address,value));
                    value[lane]=nonfinite;memory.put(address,value);
                    const auto observed=read_native_animation_root_frame(read,[]{return true;},base,core,rig);
                    check(observed.has_value()==(lane%4==3));
                    if(observed) {
                        const auto& actual=address==rig+a::inverse_calibration?observed->calibration:
                            address==rig+a::calibrated_root?observed->calibrated:
                            address==matrices+380*a::transform_size?observed->evaluated:observed->local_root;
                        check(std::bit_cast<std::uint32_t>(actual[lane])==std::bit_cast<std::uint32_t>(nonfinite));
                    }
                }
        memory=original;unsigned padding_reads{};
        check(!read_native_animation_root_frame([&](auto address,auto& value) {
            if(address==rig+a::inverse_calibration) {
                auto changed=identity;
                changed[3]=std::bit_cast<float>(std::uint32_t{0x7fc00001}+padding_reads++);
                memory.put(address,changed);
            }
            return memory.read(address,value);
        },[]{return true;},base,core,rig));
        memory=original;unsigned reads{};
        check(!read_native_animation_root_frame([&](auto address,auto& value) {
            if(address==rig+a::root_index && ++reads==2)
                memory.put(node+a::tree_parent,std::int32_t{3});
            return memory.read(address,value);
        },[]{return true;},base,core,rig));
    }
}

void native_bool_defaults() {
    constexpr std::uintptr_t base=0x140000000,descriptor=0x20000,table=0x30000;
    for(bool value:{false,true})for(std::uint32_t key:{0u,0x1234u}) {
        Memory memory;
        memory.put(descriptor+layout::type,base+layout::bool_type);
        memory.put(descriptor+layout::secondary_type,base+layout::bool_secondary);
        memory.put(descriptor+layout::key,key);memory.put(descriptor,table);
        memory.put(table+layout::bool_default_slot,base+layout::bool_default_getter);
        memory.put(base+layout::bool_default_getter,layout::bool_default_getter_prefix);
        memory.put(descriptor+layout::bool_default,static_cast<std::uint8_t>(value));
        const auto read=[&](auto address,auto& result){return memory.read(address,result);};
        check(read_native_bool_default(read,base,descriptor)==value);
        const auto original=memory;
        for(const auto& [address,bytes]:original.cells) {
            (void)bytes;memory=original;memory.cells.erase(address);
            check(!read_native_bool_default(read,base,descriptor).has_value());
        }
        memory=original;memory.put(descriptor+layout::key,std::uint32_t{0x01000000});
        check(!read_native_bool_default(read,base,descriptor).has_value()); // No occupied page is not a default.
        memory=original;memory.put(descriptor+layout::type,base+layout::enum_type);
        check(!read_native_bool_default(read,base,descriptor).has_value());
        memory=original;memory.put(descriptor+layout::secondary_type,base+layout::enum_type);
        check(!read_native_bool_default(read,base,descriptor).has_value());
        memory=original;memory.put(table+layout::bool_default_slot,base+layout::bool_default_getter+1);
        check(!read_native_bool_default(read,base,descriptor).has_value());
        memory=original;auto prefix=layout::bool_default_getter_prefix;prefix[0]^=1;
        memory.put(base+layout::bool_default_getter,prefix);
        check(!read_native_bool_default(read,base,descriptor).has_value());
        memory=original;memory.put(descriptor+layout::bool_default,std::uint8_t{2});
        check(!read_native_bool_default(read,base,descriptor).has_value());
        memory=original;unsigned key_reads{};
        check(!read_native_bool_default([&](auto address,auto& result) {
            if(address==descriptor+layout::key && ++key_reads==2)
                memory.put(address,std::uint32_t{0x01000000});
            return memory.read(address,result);
        },base,descriptor).has_value());
    }
}
void riding_publication() {
    constexpr std::uintptr_t core=0x10000,context=0x20000,packet=0x30000,root=0x40000,exported=0x50000;
    for(bool mirrored:{false,true})for(bool goofy:{false,true})for(bool backwards:{false,true})for(bool fakie:{false,true}) {
        Memory memory;
        memory.put(core+layout::frame_source,packet);memory.put(core+layout::state_root,root);
        memory.put(root+layout::export_state,exported);
        std::array<std::uint8_t,5> flags{static_cast<std::uint8_t>(backwards!=mirrored),0,
            static_cast<std::uint8_t>(mirrored),static_cast<std::uint8_t>(goofy?mirrored:!mirrored),static_cast<std::uint8_t>(fakie)};
        memory.put(packet+layout::frame_flags,flags);
        memory.put(exported+layout::exported_flags,std::array<std::uint8_t,3>{flags[4],flags[2],flags[3]});
        memory.put(context+layout::basis_context,flags[0]?layout::basis_mask:0u);
        memory.put(context+layout::mirrored_context,flags[2]?layout::mirrored_mask:0u);
        memory.put(context+layout::preferred_mirroring_context,flags[3]?layout::preferred_mirroring_mask:0u);
        memory.put(context+layout::frame_context,flags[4]?layout::native_mask:0u);
        const auto read=[&](auto address,auto& value){return memory.read(address,value);};
        const auto result=read_native_riding_publication(read,core,context);
        check(result && result->packet==packet && result->matches(mirrored,backwards,goofy,fakie));
        check(!result->matches(!mirrored,backwards,goofy,fakie));
        check(!result->matches(mirrored,!backwards,goofy,fakie));
        check(!result->matches(mirrored,backwards,!goofy,fakie));
        check(!result->matches(mirrored,backwards,goofy,!fakie));
        const auto original=memory;
        for(const auto& [address,bytes]:original.cells) {
            (void)bytes;memory=original;memory.cells.erase(address);
            check(!read_native_riding_publication(read,core,context));
        }
        for(auto offset:{layout::basis_context,layout::mirrored_context,layout::preferred_mirroring_context,layout::frame_context}) {
            memory=original;std::uint32_t value{};check(memory.read(context+offset,value));
            memory.put(context+offset,~value);check(!read_native_riding_publication(read,core,context));
        }
        for(unsigned index:{0u,2u,3u,4u}) {
            memory=original;auto invalid=flags;invalid[index]=2;memory.put(packet+layout::frame_flags,invalid);
            check(!read_native_riding_publication(read,core,context));
        }
        for(const auto& [address,bytes]:original.cells) {
            memory=original;unsigned visits{};const auto changing=address;
            check(!read_native_riding_publication([&](auto at,auto& value) {
                if(at==changing && ++visits==2)memory.cells[changing][0]^=1;
                return memory.read(at,value);
            },core,context));
            (void)bytes;
        }
    }
}


void native_push_frames() {
    namespace p=game::build::v20260929::push_frame;
    constexpr std::uintptr_t base=0x140000000,core=0x10000,context=0x20000;
    for(bool reverse:{false,true})for(float axis_sign:{-1.f,1.f})for(bool pushing:{false,true}) {
        Memory memory;
        const std::array<float,3> axis{0,0,axis_sign};
        const float sign=reverse?-1.f:1.f;
        const std::array<float,3> push{0,0,sign*axis_sign};
        memory.put(base+p::update,p::update_prefix);memory.put(base+p::increment,p::increment_prefix);
        memory.put(core+p::core_context,context);memory.put(context+p::board_axis,axis);
        memory.put(context+p::push_axis,push);memory.put(context+p::direction_sign,sign);
        memory.put(context+p::request_word,(reverse?p::reverse_mask:0u)|(pushing?p::push_mask:0u));
        memory.put(context+p::requested_speed,6.98f);memory.put(context+p::fallback_speed,4.f);
        memory.put(context+p::forward_speed,3.8f);
        const auto read=[&](auto at,auto& value){return memory.read(at,value);};
        NativePushFrameStatus status{NativePushFrameStatus::not_sampled};
        const auto observe=[&] {
            const auto result=read_native_push_frame(read,[]{return true;},base,core,context,&status);
            check((status==NativePushFrameStatus::ready)==result.has_value());
            return result;
        };
        const auto observed=observe();
        check(observed && observed->board_axis==axis && observed->push_axis==push);
        check(observed && observed->follows({0,0,axis_sign*4})==!reverse);
        check(observed && observed->follows({0,0,-axis_sign*4})==reverse);
        check(observed && !observed->follows({0,0,0}) && !observed->follows({4,0,0}));
        check(observed && !observed->follows({0,0,std::numeric_limits<float>::quiet_NaN()}));
        // The native push producer caches its board basis. A later rigid-body
        // pitch must not erase that internally coherent native input frame.
        // S41 first lost this observation while the board pitched about .003.
        const std::array<float,3> later_axis{0,-.0030947765f,axis_sign*.9999952f};
        const auto cached=read_native_push_frame(read,[]{return true;},base,core,context);
        check(cached && cached->board_axis==axis);
        check(cached && cached->follows({later_axis[0]*4,later_axis[1]*4,later_axis[2]*4})==!reverse);
        const auto original=memory;
        for(const auto& [address,bytes]:original.cells) {
            (void)bytes;memory=original;memory.cells.erase(address);check(!observe());
        }
        for(auto address:{base+p::update,base+p::increment}) {
            memory=original;memory.cells[address][0]^=1;check(!observe());
            check(status==NativePushFrameStatus::contract_unavailable);
        }
        for(auto offset:{p::requested_speed,p::fallback_speed,p::forward_speed,p::direction_sign}) {
            memory=original;memory.put(context+offset,std::numeric_limits<float>::quiet_NaN());check(!observe());
        }
        memory=original;memory.put(context+p::direction_sign,-sign);check(!observe());
        check(status==NativePushFrameStatus::inconsistent_sign);
        memory=original;memory.put(context+p::push_axis,std::array<float,3>{0,0,-sign*axis_sign});check(!observe());
        check(status==NativePushFrameStatus::inconsistent_axis);
        memory=original;memory.put(context+p::board_axis,std::array<float,3>{0,0,-axis_sign});check(!observe());
        memory=original;memory.put(core+p::core_context,context+8);check(!observe());
        for(const auto& [address,bytes]:original.cells) {
            if(address==base+p::update || address==base+p::increment)continue;
            (void)bytes;memory=original;unsigned visits{};const auto changing=address;
            check(!read_native_push_frame([&](auto at,auto& value) {
                if(at==changing && ++visits==2)memory.cells[changing][0]^=1;
                return memory.read(at,value);
            },[]{return true;},base,core,context,&status));
            check(status==NativePushFrameStatus::changed_snapshot || status==NativePushFrameStatus::snapshot_unavailable);
        }
        memory=original;
        for(unsigned lose_at:{1u,2u}) {
            unsigned visits{};
            check(!read_native_push_frame(read,[&]{return ++visits<lose_at;},base,core,context,&status));
            check(status==NativePushFrameStatus::owner_unavailable);
        }
        check(!read_native_push_frame(read,[]{return true;},base,core+1,context));
        memory=original;memory.put(context+p::board_axis,std::array<float,3>{});
        memory.put(context+p::push_axis,std::array<float,3>{});check(!observe());
    }
}

void native_riding_action_inputs() {
    namespace r=game::build::v20260929::riding_actions;
    namespace n=game::build::v20260929::native_actor;
    namespace e=game::build::v20260929::effects;
    constexpr std::uintptr_t base=0x140000000,core=0x10000,provider=0x20000,model=0x30000,
        config=0x40000,parent=0xa0000,view=model+layout::model_state;
    const auto fixture=[&](bool pushing,bool trick,bool defaults,bool inherited) {
        Memory memory;
        for(const auto& pin:r::contracts)memory.put(base+pin.rva,pin.bytes);
        memory.put(core+layout::provider,provider);memory.put(core+layout::model,model);
        memory.put(provider+layout::input,config|std::uintptr_t{4});
        memory.put(config-r::guid_prefix,r::config_guid);
        for(unsigned i=0;i<2;++i) {
            const std::uintptr_t descriptor=0x50000+i*0x1000,page=0x70000+i*0x1000,table=0x90000;
            memory.put(config+(i?r::doing_trick:r::generally_pushing),descriptor|std::uintptr_t{4});
            memory.put(descriptor-r::guid_prefix,r::action_guids[i]);
            memory.put(descriptor+e::asset_compartment,std::uint16_t{5});
            memory.put(descriptor+layout::type,base+layout::bool_type);
            memory.put(descriptor+layout::secondary_type,base+layout::bool_secondary);
            memory.put(descriptor+layout::key,defaults?0u:0x01000000u|((8u+i)<<12)|i);
            const auto value=static_cast<std::uint8_t>(i?trick:pushing);
            if(defaults) {
                memory.put(descriptor,table);memory.put(table+layout::bool_default_slot,base+layout::bool_default_getter);
                memory.put(base+layout::bool_default_getter,layout::bool_default_getter_prefix);
                memory.put(descriptor+layout::bool_default,value);
            } else {
                const auto selected=inherited?parent:view;
                if(inherited) {
                    memory.put(view+n::view_pages+i*sizeof(std::uintptr_t),std::uintptr_t{});
                    memory.put(view+n::view_parent,parent);
                }
                memory.put(selected+n::view_pages+i*sizeof(std::uintptr_t),page);
                memory.put(page+layout::occupied,std::uint32_t{1}<<(8+i));
                memory.put(page+8+i,value);
            }
        }
        return memory;
    };
    for(bool pushing:{false,true})for(bool trick:{false,true})for(unsigned mode=0;mode<3;++mode) {
        const bool defaults=mode==1,inherited=mode==2;
        const auto memory=fixture(pushing,trick,defaults,inherited);
        std::vector<std::uintptr_t> reads;
        const auto result=read_native_riding_actions([&](auto at,auto& out) {
            reads.push_back(at);return memory.read(at,out);
        },[]{return true;},base,core);
        check(result && result->classification_held()==(pushing || trick));
        check(result->provider==provider && result->model==model && result->config==config && result->view==view);
        check(result->generally_pushing.value==pushing && result->doing_trick.value==trick);
        check(result->generally_pushing.defaulted==defaults && result->doing_trick.defaulted==defaults);
        check(result->generally_pushing.source_view==(defaults?0:inherited?parent:view));
        // A missing property, config link, contract or inherited cell never
        // becomes idle merely because another observation was negative.
        for(auto address:reads) {
            auto missing=memory;missing.cells.erase(address);
            check(!read_native_riding_actions([&](auto at,auto& out){return missing.read(at,out);},
                []{return true;},base,core));
        }
        for(unsigned lose_at=1;lose_at<=3;++lose_at) {
            unsigned visits{};
            check(!read_native_riding_actions([&](auto at,auto& out){return memory.read(at,out);},
                [&]{return ++visits<lose_at;},base,core));
        }
    }
    auto memory=fixture(true,false,false,false);
    for(unsigned fault=0;fault<8;++fault) {
        auto bad=memory;
        switch(fault) {
        case 0:bad.put(config-r::guid_prefix,NativePropertyGuid{});break;
        case 1:bad.put(0x50000-r::guid_prefix,r::action_guids[1]);break;
        case 2:bad.put(0x50000+layout::key,std::uint32_t{0x04008000});break;
        case 3:bad.put(0x50000+e::asset_compartment,std::uint16_t{6});break;
        case 4:bad.put(0x70008,std::uint8_t{2});break;
        case 5:bad.put(core+layout::model,model+1);break;
        case 6:bad.put(0x50000+layout::secondary_type,base+layout::float_secondary);break;
        case 7:bad.put(config+r::generally_pushing,std::uintptr_t{});break;
        }
        check(!read_native_riding_actions([&](auto at,auto& out){return bad.read(at,out);},
            []{return true;},base,core));
    }
    for(auto address:{core+layout::model,config+r::generally_pushing,
                     std::uintptr_t{0x70008},std::uintptr_t{0x70000}+layout::occupied,
                     view+n::view_pages}) {
        auto changing=memory;unsigned reads{};
        check(!read_native_riding_actions([&](auto at,auto& out) {
            if(at==address && ++reads==2)changing.cells.erase(at);
            return changing.read(at,out);
        },[]{return true;},base,core));
    }
    auto inherited=fixture(true,false,false,true);
    inherited.put(parent+n::view_pages,std::uintptr_t{});
    inherited.put(parent+n::view_parent,view);
    check(!read_native_riding_actions([&](auto at,auto& out){return inherited.read(at,out);},
        []{return true;},base,core));
}


void native_riding_steering_inputs() {
    namespace r=game::build::v20260929::riding_steering;
    namespace b=game::build::v20260929::rigid_bodies;
    namespace e=game::build::v20260929::effects;
    constexpr std::uintptr_t base=0x140000000,core=0x10000,context=0x20000,
        provider=0x30000,model=0x40000,config=0x50000;
    const auto fixture=[&](bool tagged) {
        Memory memory;
        for(const auto& pin:r::contracts)memory.put(base+pin.rva,pin.bytes);
        memory.put(core+b::core_context,context);
        memory.put(core+layout::provider,provider);memory.put(core+layout::model,model);
        memory.put(provider+layout::input,config|(tagged?std::uintptr_t{4}:0));
        memory.put(config-r::guid_prefix,r::config_guid);
        for(unsigned i=0;i<4;++i) {
            const std::uintptr_t descriptor=0x60000+i*0x1000;
            memory.put(config+r::config_fields[i],descriptor|(tagged?std::uintptr_t{4}:0));
            memory.put(descriptor-r::guid_prefix,r::property_guids[i]);
            memory.put(descriptor+e::asset_compartment,std::uint16_t{5});
            memory.put(descriptor+layout::type,base+(i==3?layout::bool_type:layout::float_type));
            memory.put(descriptor+layout::secondary_type,base+(i==3?layout::bool_secondary:layout::float_secondary));
        }
        memory.put(context+r::turning,-.75f);memory.put(context+r::damping,.25f);
        memory.put(context+r::hard_turn,.5f);memory.put(context+r::kickturn_override,-.125f);
        return memory;
    };
    for(bool tagged:{false,true}) {
        auto memory=fixture(tagged);
        const auto read=[&](auto at,auto& out){return memory.read(at,out);};
        const auto get=[&]{return read_native_riding_steering(read,[]{return true;},base,core,context);};
        const auto result=get();
        check(result && result->core==core && result->context==context &&
            result->provider==provider && result->model==model && result->config==config);
        check(result->turning==-.75f && result->damping==.25f &&
            result->hard_turn==.5f && result->kickturn_override==-.125f);
        // Neither a current graph value nor a current backwards timer is part
        // of this cached snapshot. Opposed/override inputs remain observable.
        const auto original=memory;
        for(float turning:{-1.f,0.f,1.f,std::numeric_limits<float>::max()}) {
            memory=original;memory.put(context+r::turning,turning);
            const auto value=get();check(value && value->turning==turning);
        }
        memory=original;
        for(unsigned lose_at=1;lose_at<=4;++lose_at) {
            unsigned visits{};
            check(!read_native_riding_steering(read,[&]{return ++visits<lose_at;},base,core,context));
        }
        check(!read_native_riding_steering(read,[]{return true;},base,core,context+8));
        check(!read_native_riding_steering(read,[]{return true;},base,core+8,context));
        check(!read_native_riding_steering(read,[]{return true;},base+1,core,context));
        for(const auto& [at,bytes]:original.cells) {
            (void)bytes;memory=original;memory.cells.erase(at);check(!get());
        }
        for(const auto& pin:r::contracts) {
            memory=original;auto bytes=pin.bytes;bytes[0]^=1;
            memory.put(base+pin.rva,bytes);check(!get());
        }
        for(auto field:{r::turning,r::damping,r::hard_turn,r::kickturn_override})
            for(float value:{std::numeric_limits<float>::quiet_NaN(),std::numeric_limits<float>::infinity(),
                             -std::numeric_limits<float>::infinity()}) {
                memory=original;memory.put(context+field,value);check(!get());
            }
        for(unsigned i=0;i<4;++i)for(unsigned fault=0;fault<5;++fault) {
            memory=original;const std::uintptr_t descriptor=0x60000+i*0x1000;
            if(fault==0)memory.put(descriptor-r::guid_prefix,r::property_guids[(i+1)%4]);
            if(fault==1)memory.put(descriptor+layout::type,base+(i==3?layout::float_type:layout::bool_type));
            if(fault==2)memory.put(descriptor+layout::secondary_type,base+(i==3?layout::float_secondary:layout::bool_secondary));
            if(fault==3)memory.put(descriptor+e::asset_compartment,std::uint16_t{0xffff});
            if(fault==4)memory.put(config+r::config_fields[i],std::uintptr_t{0x60000+(i+1)%4*0x1000});
            check(!get());
        }
        memory=original;memory.put(config-r::guid_prefix,NativePropertyGuid{});check(!get());
        memory=original;memory.put(provider+layout::input,config|std::uintptr_t{2});check(!get());
        // The entire identity and values are reread. A witnessed change in
        // any dependency, including tagged pointer identity, refuses the sample.
        for(const auto& [changed,bytes]:original.cells) {
            (void)bytes;
            bool contract{};for(const auto& pin:r::contracts)contract|=changed==base+pin.rva;
            if(contract)continue;
            memory=original;unsigned visits{};const auto changed_address=changed;
            check(!read_native_riding_steering([&](auto at,auto& out) {
                if(at==changed_address && ++visits==2)memory.cells[at][0]^=1;
                return memory.read(at,out);
            },[]{return true;},base,core,context));
        }
        memory=original;unsigned visits{};
        check(!read_native_riding_steering([&](auto at,auto& out) {
            if(at==provider+layout::input && ++visits==2)
                memory.put(at,config|(tagged?std::uintptr_t{0}:std::uintptr_t{4}));
            return memory.read(at,out);
        },[]{return true;},base,core,context));
    }
}

int main(){
    launch_selection_observations();
    native_riding_steering_inputs();
    native_riding_action_inputs();
    pose_root_rotations();animation_root_frames();
    native_push_frames();
    native_bool_defaults();
    riding_publication();
    constexpr std::uintptr_t core=0x10000,context=0x20000,source=0x30000,root=0x40000,exported=0x50000;
    for(bool fakie:{false,true})for(bool basis:{false,true})for(bool foot:{false,true})for(bool adjacent:{false,true}){
        Memory memory;
        memory.put(core+layout::frame_source,source);memory.put(core+layout::state_root,root);
        memory.put(root+layout::export_state,exported);
        std::array<std::uint8_t,5> flags{static_cast<std::uint8_t>(basis),0,static_cast<std::uint8_t>(foot),static_cast<std::uint8_t>(adjacent),static_cast<std::uint8_t>(fakie)};
        std::array<std::uint8_t,3> exports{flags[4],flags[2],flags[3]};
        memory.put(source+layout::frame_flags,flags);memory.put(exported+layout::exported_flags,exports);
        memory.put(context+layout::frame_context,fakie?layout::native_mask:0u);
        memory.put(context+layout::basis_context,basis?layout::basis_mask:0u);
        const auto read=[&](auto address,auto& value){return memory.read(address,value);};
        check(native_frame_flags_valid(flags));
        check(read_native_orientation(read,core,context)==NativeOrientation{true,fakie});
        for (unsigned index:{0u,2u,3u,4u}) {
            auto invalid=flags;invalid[index]=2;
            check(!native_frame_flags_valid(invalid));
        }
        const auto original=memory;
        // Any missing source invalidates the observation, without guessing from
        // leading foot, last frame or the other corroborating sources.
        for(const auto& [address,bytes]:original.cells){
            (void)bytes;memory=original;memory.cells.erase(address);
            check(!read_native_orientation(read,core,context).valid);
        }
        memory=original;memory.put(context+layout::frame_context,fakie?0u:layout::native_mask);
        check(!read_native_orientation(read,core,context).valid);
        memory=original;exports[0]=!exports[0];memory.put(exported+layout::exported_flags,exports);
        check(!read_native_orientation(read,core,context).valid);
        memory=original;flags[2]=2;memory.put(source+layout::frame_flags,flags);
        check(!read_native_orientation(read,core,context).valid);
        memory=original;exports={static_cast<std::uint8_t>(fakie),static_cast<std::uint8_t>(!foot),static_cast<std::uint8_t>(adjacent)};
        memory.put(exported+layout::exported_flags,exports);
        check(!read_native_orientation(read,core,context).valid);
        memory=original;memory.put(core+layout::frame_source,std::uintptr_t{3});
        check(!read_native_orientation(read,core,context).valid);
    }
    std::cout<<checks<<" native orientation checks passed\n";
}
