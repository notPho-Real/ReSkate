#pragma once
// Included by the actual native_orientation target after its Memory fixture.
void launch_selection_observations() {
    namespace a=game::build::v20260929::launch_selection;
    constexpr std::uintptr_t base=0x140000000,ptm=0x100000,context=0x200000,view=0x300000;
    constexpr std::uintptr_t asset=0x400000,result=0x500000,database=0x600000,clips=0x700004;
    constexpr std::uintptr_t clip=0x800000,sequence=0x900000;
    constexpr NativeLaunchGuid asset_guid{1,2},database_guid{3,4},sequence_guid{5,6};
    const NativeLaunchScope scope{ptm,context,view};
    Memory memory;
    for(const auto& pin:a::contracts)memory.put(base+pin.rva,pin.bytes);
    memory.put(context+a::evaluation_view,view);memory.put(ptm,base+a::ptm_type);
    memory.put(ptm+a::ptm_asset,asset);memory.put(asset-a::guid_prefix,asset_guid);
    memory.put(ptm+a::tick,3.5f);memory.put(ptm+a::duration,40.f);
    memory.put(result+a::result_database,database);
    memory.put(database-a::guid_prefix,database_guid);memory.put(database+a::database_clips,clips);
    memory.put(clip,base+a::clip_type);memory.put(clip+a::clip_sequence,sequence|a::object_tag);
    memory.put(sequence,base+a::sequence_type);memory.put(sequence-a::guid_prefix,sequence_guid);
    const auto read=[&](auto at,auto& value){return memory.read(at,value);};
    const auto get=[&] {
        return read_native_launch_selection(read,[]{return true;},base,scope,ptm+a::motion_path,result,asset_guid,database_guid);
    };
    // Preserve all key bits; decode only native-defined indices and mirror.
    // No sample/actor/tag array or guessed table count is read.
    for(auto key:{0u,1u,(37u<<12)|(17u<<1),(16383u<<12)|(2047u<<1)|1u,0x80000000u}) {
        memory.put(result+a::result_key,key);
        memory.put(clips+a::clip_stride*((key>>a::clip_shift)&a::clip_mask),clip|a::object_tag);
        const auto observation=get();
        check(observation && observation->ptm.scope==scope && observation->ptm.asset==asset &&
              observation->ptm.asset_guid==asset_guid && observation->ptm.tick==3.5f &&
              observation->ptm.duration==40.f && observation->path==ptm+a::motion_path &&
              observation->result==result && observation->database==database && observation->clips==clips &&
              observation->clip==clip && observation->sequence==sequence &&
              observation->database_guid==database_guid && observation->sequence_guid==sequence_guid &&
              observation->key==key && observation->clip_index==((key>>1)&2047) &&
              observation->sample_index==((key>>12)&16383) && observation->selection_mirrored==bool(key&1));
    }
    constexpr std::uint32_t key=(37u<<12)|(17u<<1)|1u;
    constexpr auto clip_slot=clips+a::clip_stride*17;
    memory.put(result+a::result_key,key);
    const auto original=memory;
    check(!read_native_launch_selection(read,[]{return false;},base,scope,ptm+a::motion_path,result,asset_guid,database_guid));
    unsigned owners{};
    check(!read_native_launch_selection(read,[&]{return ++owners==1;},base,scope,ptm+a::motion_path,result,asset_guid,database_guid));
    check(owners==2);
    check(!read_native_launch_selection(read,[]{return true;},base,scope,ptm+a::motion_path+8,result,asset_guid,database_guid));
    check(!read_native_launch_selection(read,[]{return true;},base,scope,ptm+a::motion_path,result,{},database_guid));
    check(!read_native_launch_selection(read,[]{return true;},base,scope,ptm+a::motion_path,result,asset_guid,{}));
    check(!read_native_launch_selection(read,[]{return true;},base,{ptm,context,view+8},ptm+a::motion_path,result,asset_guid,database_guid));
    check(!read_native_launch_selection(read,[]{return true;},base,scope,ptm+a::motion_path,result,sequence_guid,database_guid));
    check(!read_native_launch_selection(read,[]{return true;},base,scope,ptm+a::motion_path,result,asset_guid,sequence_guid));
    // Every source on the selected path is mandatory; spare indexed slots are
    // deliberately not visited.
    std::vector<std::uintptr_t> mandatory{
        context+a::evaluation_view,ptm,ptm+a::ptm_asset,asset-a::guid_prefix,
        ptm+a::tick,ptm+a::duration,result+a::result_key,result+a::result_database,
        database-a::guid_prefix,database+a::database_clips,clip_slot,clip,
        clip+a::clip_sequence,sequence,sequence-a::guid_prefix};
    for(const auto& pin:a::contracts)mandatory.push_back(base+pin.rva);
    for(auto at:mandatory) {
        memory=original;memory.cells.erase(at);check(!get());
    }
    for(unsigned fault=0;fault<18;++fault) {
        memory=original;
        if(fault==0)memory.put(result+a::result_key,a::no_selection);
        if(fault==1)memory.put(ptm,base+a::clip_type);
        if(fault==2)memory.put(clip,base+a::sequence_type);
        if(fault==3)memory.put(sequence,base+a::clip_type);
        if(fault==4)memory.put(database+a::database_clips,clips&~a::object_tag); // Clearing a raw array-address bit selects a different slot.
        if(fault==5)memory.put(clip_slot,std::uintptr_t{3});
        if(fault==6)memory.put(clip+a::clip_sequence,std::uintptr_t{3});
        if(fault==7)memory.put(result+a::result_database,std::uintptr_t{3});
        if(fault==8)memory.put(ptm+a::ptm_asset,std::uintptr_t{3});
        if(fault==9)memory.put(ptm+a::tick,std::numeric_limits<float>::quiet_NaN());
        if(fault==10)memory.put(ptm+a::duration,std::numeric_limits<float>::infinity());
        if(fault==11)memory.put(sequence-a::guid_prefix,NativeLaunchGuid{});
        if(fault==12)memory.put(context+a::evaluation_view,view+8);
        if(fault==13)memory.put(database+a::database_clips,std::uintptr_t{0x00007ffffffff000ULL});
        if(fault==14)memory.put(clip_slot,std::uintptr_t{0xfffffffffffffff8ULL});
        if(fault==15)memory.put(clip+a::clip_sequence,std::uintptr_t{0xfffffffffffffff8ULL});
        if(fault==17)memory.put(result+a::result_database,database|a::object_tag);
        if(fault==16) {
            auto bytes=a::contracts.front().bytes;bytes.front()^=1;
            memory.put(base+a::contracts.front().rva,bytes);
        }
        check(!get());
    }
    // Every repeated identity/timing read rejects a witnessed change, including
    // a valid alternate sequence GUID or mirror bit. Nothing is retained.
    mandatory.resize(mandatory.size()-a::contracts.size());
    for(auto changed:mandatory) {
        memory=original;unsigned visits{};
        const auto changing=[&](auto at,auto& value) {
            if(at==changed && ++visits==2)memory.cells.at(at).front()^=1;
            return memory.read(at,value);
        };
        check(!read_native_launch_selection(changing,[]{return true;},base,scope,
                                            ptm+a::motion_path,result,asset_guid,database_guid));
    }
    memory=original;unsigned database_reads{};
    check(!read_native_launch_selection([&](auto at,auto& value) {
        if(at==result+a::result_database && ++database_reads==2)
            memory.put(at,database|a::object_tag);
        return memory.read(at,value);
    },[]{return true;},base,scope,ptm+a::motion_path,result,asset_guid,database_guid));
    memory=original;
    const auto untouched=memory.cells;
    check(get().has_value());check(memory.cells==untouched);
    const auto ptm_observation=read_native_launch_ptm(read,[]{return true;},base,scope,asset_guid);
    check(ptm_observation && ptm_observation->tick==3.5f && ptm_observation->duration==40.f);
    // Construction observations must not masquerade as initialized/advancing
    // playback. The helper returns finite raw timing without success flags.
    memory.put(ptm+a::tick,-1.f);memory.put(ptm+a::duration,1e31f);
    const auto initializing=read_native_launch_ptm(read,[]{return true;},base,scope,asset_guid);
    check(initializing && initializing->tick==-1.f && initializing->duration==1e31f);
    check(!read_native_launch_ptm(read,[]{return false;},base,scope,asset_guid));
    owners=0;
    check(!read_native_launch_ptm(read,[&]{return ++owners==1;},base,scope,asset_guid));
    memory=original;unsigned visits{};
    check(!read_native_launch_ptm([&](auto at,auto& value) {
        if(at==ptm+a::tick && ++visits==2)memory.put(at,4.f);
        return memory.read(at,value);
    },[]{return true;},base,scope,asset_guid));
}
