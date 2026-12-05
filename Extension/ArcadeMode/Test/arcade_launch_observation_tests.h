#pragma once
// The actual adapter is included by the producer target. These fixtures own
// every modeled byte; native writes below represent only the fake original.
namespace launch_fixture {
using namespace dingosdk;
using namespace dingosdk::arcade_mode;
using namespace dingosdk::arcade_mode::native_stance;
namespace a=game::build::v20260929::launch_selection;
namespace p=game::build::v20260929::arcade_native_probe;
NativeInputState cleanup_state;
bool inspected=true;
template<class T> void put(std::vector<unsigned char>& bytes,std::size_t at,const T& value) {
    fixture::check(at+sizeof(T)<=bytes.size(),"launch fixture write is bounded");
    std::memcpy(bytes.data()+at,&value,sizeof(T));
}
std::uintptr_t address(const std::vector<unsigned char>& bytes){return reinterpret_cast<std::uintptr_t>(bytes.data());}
std::uintptr_t expected_ptm{},expected_result{},expected_context{};
unsigned evaluate_calls{},commit_calls{};
bool fake_commit(std::uintptr_t path,std::uintptr_t result,std::uintptr_t parameters,bool update) {
    ++commit_calls;
    fixture::check(path==expected_ptm+a::motion_path && result==expected_result && parameters==37 && update,
        "actual commit wrapper forwards all original arguments");
    fixture::check(GetLastError()==123,"passive commit reads preserve original entry last-error");
    SetLastError(456);return true;
}
std::uintptr_t fake_evaluate(std::uintptr_t ptm,std::uintptr_t output,float delta,std::uintptr_t context) {
    ++evaluate_calls;
    fixture::check(ptm==expected_ptm && output==23 && delta==1.0f && context==expected_context,
        "actual evaluate wrapper forwards all original arguments");
    fixture::check(GetLastError()==123 && LaunchProbeScope::current(),
        "actual evaluate wrapper preserves entry error and installs separate observation scope");
    fixture::check(native_flip::commit(ptm+a::motion_path,expected_result,37,true) && GetLastError()==456,
        "actual commit wrapper preserves native return and last-error");
    const float advanced=2.0f;std::memcpy(reinterpret_cast<void*>(ptm+a::tick),&advanced,sizeof(advanced));
    SetLastError(789);return 0x12345678;
}
std::uintptr_t expected_graph{},selected_node{};
std::uintptr_t fake_parent_evaluate(std::uintptr_t graph,std::uintptr_t output,float delta,std::uintptr_t) {
    fixture::check(graph==expected_graph,"actual graph callback owns selected candidate fixture");
    std::memcpy(reinterpret_cast<void*>(graph+game::build::v20260929::launch_parent::graph_child),&selected_node,sizeof(selected_node));
    return native_flip::evaluate(expected_ptm,output,delta,expected_context);
}
std::uintptr_t fake_unavailable_parent(std::uintptr_t,std::uintptr_t,float,std::uintptr_t) {
    auto row=before_launch_evaluate(expected_ptm,expected_context,1);
    LaunchProbeScope scope(row);after_launch_evaluate(row,expected_context);return 0;
}
void checks() {
    const auto previous_owner=fixture::owner;
    std::vector<unsigned char> image_bytes(0x12a5400),entity(0x100),core(0x700),context(0x1500),rig(0x5a00),
        collection(0x60),component(0x80),animatable(0x100),holder(0x20),model(0x100),provider(0x80),
        graph(0x500),descriptor_bytes(0x180),page(0x900),ptm(0x8980),evaluation(0x20),
        asset_bytes(0x100),database_bytes(0x100),clips(0x20),clip(0x60),sequence_bytes(0x80),result(0x20);
    const auto base=address(image_bytes),descriptor=address(descriptor_bytes)+a::guid_prefix;
    const auto asset=address(asset_bytes)+a::guid_prefix,database=address(database_bytes)+a::guid_prefix;
    const auto sequence=address(sequence_bytes)+a::guid_prefix;
    for(const auto& pin:a::contracts)put(image_bytes,pin.rva,pin.bytes);
    fixture::owner={base,address(entity),address(core),address(context),address(rig)};
    put(entity,a::collection,address(collection));put(collection,a::collection_owner,address(entity));
    put(collection,a::collection_count,std::uint8_t{1});put(collection,a::components,address(component));
    put(component,0,base+a::component_type);put(component,a::animatable,address(animatable));
    put(animatable,a::holder,address(holder));put(holder,a::state_block,address(model));
    put(model,0,base+a::block_type);put(core,a::model,address(model));put(core,a::provider,address(provider));
    put(provider,a::input,address(graph)|a::object_tag);put(provider,a::output,std::uintptr_t{});
    put(graph,0,descriptor|a::object_tag);put(descriptor_bytes,0,a::current_flip_guid);
    put(descriptor_bytes,a::guid_prefix+a::descriptor_type,base+a::enum_type);
    put(descriptor_bytes,a::guid_prefix+a::descriptor_secondary,base+a::enum_secondary);
    constexpr std::uint32_t value_offset=0x40,key=(1u<<24)|(value_offset<<12);
    put(descriptor_bytes,a::guid_prefix+a::descriptor_key,key);
    put(model,a::pages,address(page));put(page,a::occupied+(value_offset>>5)*4,std::uint32_t{1});
    put(page,value_offset,std::int32_t{-1});
    put(ptm,0,base+a::ptm_type);put(ptm,a::ptm_asset,asset);put(asset_bytes,0,a::launch_asset_guid);
    put(evaluation,a::evaluation_view,address(model)+a::model_view);
    put(database_bytes,0,a::ground_database_guid);put(database_bytes,a::guid_prefix+a::database_clips,address(clips));
    put(clips,0,address(clip)|a::object_tag);put(clip,0,base+a::clip_type);
    put(clip,a::clip_sequence,sequence|a::object_tag);put(sequence_bytes,a::guid_prefix,base+a::sequence_type);
    auto sequence_guid=a::launch_asset_guid;sequence_guid[0]^=1;put(sequence_bytes,0,sequence_guid);
    put(result,a::result_database,database);put(result,a::result_key,std::uint32_t{1});
    NativeRequestSample sample{};sample.valid=true;sample.state=105;
    put(context,p::selected_state,sample.state);put(context,p::request_words,sample.words);
    put(rig,p::crouch_mode,sample.crouch_mode);
    auto reset=[&] {
        producer.owner=fixture::owner;producer.model=address(model);producer.pending=true;
        producer.until.store(GetTickCount64()+1000);++producer.epoch;producer.launch_count=producer.launches_drained=0;
        producer.launch_started=producer.launch_paired=producer.launch_foreign=0;producer.dropped.store(0);
        put(ptm,a::tick,1.0f);put(ptm,a::duration,10.0f);put(result,a::result_key,std::uint32_t{1});
        put(evaluation,a::evaluation_view,address(model)+a::model_view);
        cleanup_state={};inspected=true;
        (void)cleanup_state.observe(GetTickCount64(),{base,address(entity),address(core),address(context),address(rig)},sample,{});
        prepare_launch_binding(fixture::owner);
    };
    reset();
    fixture::check(producer.launch_model && producer.launch_enum,"signed minus one binds once by exact descriptor identity");
    auto begin=[&](float delta=1.0f){return before_launch_evaluate(address(ptm),address(evaluation),delta);};
    auto commit=[&](bool contamination=false) {
        const auto ticket=before_launch_commit(address(ptm)+a::motion_path,address(result),contamination);
        after_launch_commit(ticket,true);
    };
    auto evaluate=[&](float delta,bool with_commit,bool contamination=false) {
        auto row=begin(delta);LaunchProbeScope scope(row);
        if(with_commit)commit(contamination);
        put(ptm,a::tick,2.0f);
        after_launch_evaluate(row,address(evaluation));return row;
    };
    auto row=evaluate(1,true);
    fixture::check(row.current_before && *row.current_before==-1 && !row.advanced,
        "occupied signed minus one stays known and cannot establish advancement");
    reset();put(page,value_offset,std::int32_t{1});
    expected_ptm=address(ptm);expected_result=address(result);expected_context=address(evaluation);
    native_flip::original_evaluate=&fake_evaluate;native_flip::original_commit=&fake_commit;
    native_flip::Evaluation outer_evaluation{};native_flip::evaluating=&outer_evaluation;
    SetLastError(123);
    fixture::check(native_flip::evaluate(expected_ptm,23,1.0f,expected_context)==0x12345678 &&
        GetLastError()==789 && evaluate_calls==1 && commit_calls==1,
        "actual evaluate wrapper preserves original return/error and one call");
    fixture::check(native_flip::evaluating==&outer_evaluation && !LaunchProbeScope::current() &&
        producer.launches[0].advanced && !producer.launches[0].contaminated,
        "passive OFF scope stays independent and restores prior ordinary-flip TLS");
    native_flip::evaluating=nullptr;
    reset();row=evaluate(1,true);
    fixture::check(row.advanced && row.selection && row.selection->selection_mirrored &&
        row.current_before==1 && row.current_after==1,"fresh matching native callback joins local selection and timing");
    fixture::check(row.physics_before.sampled_at==GetTickCount64() && row.physics_before.owner_generation,
        "OFF cleanup receipt preserves original physics clock");
    reset();row=evaluate(1,false);
    fixture::check(row.after && row.after->tick==2 && row.status==LaunchProbeStatus::selection_unavailable &&
        !row.advanced,"no-commit timing is retained without persistent selection ownership");
    reset();row=evaluate(0,true);fixture::check(!row.advanced && row.before && row.after,"zero delta is observation only");
    reset();row=evaluate(1,true,true);fixture::check(row.contaminated && !row.advanced,"actuator contamination excludes advancement");
    reset();put(ptm,a::duration,1e35f);
    {
        auto init=begin();LaunchProbeScope scope(init);commit();put(ptm,a::duration,10.0f);put(ptm,a::tick,2.0f);
        after_launch_evaluate(init,address(evaluation));
        fixture::check(init.initialization && !init.advanced,"initialization is separate from stable advancement");
    }
    reset();
    {
        auto outer=begin();LaunchProbeScope outer_scope(outer);
        LaunchProbeTicket unavailable;
        {LaunchProbeScope inner_scope(unavailable);commit();LaunchProbeScope::contaminate();
            fixture::check(!outer.commits && unavailable.contaminated,"unavailable nested evaluation suspends outer commit attribution");}
        fixture::check(LaunchProbeScope::current()==&outer && outer.contaminated,"nested contamination reaches suspended ancestor");
        commit();after_launch_evaluate(outer,address(evaluation));
    }
    fixture::check(!LaunchProbeScope::current(),"TLS restores after nested callbacks");
    reset();put(evaluation,a::evaluation_view,address(model)+a::model_view+8);
    row=evaluate(1,true);
    fixture::check(row.status==LaunchProbeStatus::foreign_view && row.scope.view!=address(model)+a::model_view &&
        !row.before && !row.advanced && producer.launch_count==1,"foreign view is retained explicitly unattributed");
    reset();
    {
        auto changed=begin();LaunchProbeScope scope(changed);auto c=before_launch_commit(address(ptm)+a::motion_path,address(result),false);
        put(result,a::result_key,std::uint32_t{0});after_launch_commit(c,true);
        put(ptm,a::tick,2.0f);after_launch_evaluate(changed,address(evaluation));
        fixture::check(changed.selection_changed && !changed.advanced,"selection change across commit refuses joined ownership");
    }
    reset();
    {
        std::vector<unsigned char> replacement_asset(0x100);
        put(replacement_asset,0,a::launch_asset_guid);
        const auto replacement=address(replacement_asset)+a::guid_prefix;
        auto changed=begin();LaunchProbeScope scope(changed);
        put(ptm,a::ptm_asset,replacement);commit();
        fixture::check(changed.selection_changed && changed.selection && changed.selection->ptm.asset==replacement,
            "same-GUID replacement during commit latches mismatch and preserves its raw selection");
        put(ptm,a::ptm_asset,asset);put(ptm,a::tick,2.0f);
        after_launch_evaluate(changed,address(evaluation));
        fixture::check(changed.before && changed.after && changed.before->asset==asset && changed.after->asset==asset &&
            changed.selection_changed && !changed.advanced,
            "temporary same-GUID PTM asset replacement cannot join restored evaluation endpoints");
        changed.selection_changed=false;classify_launch_observation(changed);
        fixture::check(!changed.advanced,"final classification independently joins commit PTM identity to both endpoints");
    }
    reset();
    {
        auto changed=begin();LaunchProbeScope scope(changed);commit();fixture::owner.entity+=8;
        after_launch_evaluate(changed,address(evaluation));fixture::owner.entity-=8;
        fixture::check(changed.status==LaunchProbeStatus::owner_changed && !changed.advanced,"changed native owner cancels observation");
    }
    reset();producer.launch_enum={};row=evaluate(1,true);
    fixture::check(!row.current_before && !row.current_after && row.selection && !row.advanced,
        "missing enum stays unknown while independent selection remains observed");
    reset();
    {
        auto expired=begin();LaunchProbeScope scope(expired);commit();producer.until.store(GetTickCount64());
        after_launch_evaluate(expired,address(evaluation));
        fixture::check(expired.status==LaunchProbeStatus::expired && !expired.advanced,"expiry cannot renew an interval");
    }
    reset();inspected=false;row=evaluate(1,true);
    fixture::check(row.status==LaunchProbeStatus::owner_unavailable && !row.advanced,"cleanup lock contention yields unavailable");
    reset();
    {
        auto changed=begin();LaunchProbeScope scope(changed);commit();put(graph,0,descriptor);
        after_launch_evaluate(changed,address(evaluation));
        fixture::check(changed.current_before && !changed.current_after && !changed.advanced,"changed tagged membership invalidates cached enum");
    }
    put(graph,0,descriptor|a::object_tag);reset();
    {
        auto changed=begin();LaunchProbeScope scope(changed);commit();put(page,value_offset,std::int32_t{16});
        after_launch_evaluate(changed,address(evaluation));
        fixture::check(changed.current_before==1 && changed.current_after==16 && !changed.advanced,
            "changed current selection refuses stable interpretation");
    }
    reset();
    {
        const auto before_ptm=ptm,before_result=result,before_page=page,before_model=model,before_graph=graph;
        auto passive=begin();LaunchProbeScope scope(passive);commit();after_launch_evaluate(passive,address(evaluation));
        fixture::check(ptm==before_ptm && result==before_result && page==before_page && model==before_model && graph==before_graph,
            "observer never mutates PTM selection model graph or enum memory");
    }
    reset();
    {
        auto outer=begin();LaunchProbeScope scope(outer);const auto saved=producer.epoch;++producer.epoch;
        after_launch_evaluate(outer,address(evaluation));
        fixture::check(!producer.launch_count,"old capture cannot append into a replacement epoch");producer.epoch=saved;
    }
    reset();
    {
        auto changed=begin();LaunchProbeScope scope(changed);commit();
        put(evaluation,a::evaluation_view,address(model)+a::model_view+8);
        after_launch_evaluate(changed,address(evaluation));
        fixture::check(!changed.after && !changed.current_after && !changed.advanced,
            "changed callback view invalidates both timing and cached enum");
    }
    reset();
    {
        auto unmatched=begin();LaunchProbeScope scope(unmatched);
        const auto ignored=before_launch_commit(address(ptm)+a::motion_path+8,address(result),false);
        after_launch_commit(ignored,true);commit();put(ptm,a::tick,2.0f);
        after_launch_evaluate(unmatched,address(evaluation));
        fixture::check(unmatched.unmatched_commits==1 && !unmatched.advanced,
            "unmatched nested path prevents advancement attribution");
    }
    reset();
    {
        auto failed=begin();LaunchProbeScope scope(failed);
        const auto c=before_launch_commit(address(ptm)+a::motion_path,address(result),false);
        after_launch_commit(c,false);put(ptm,a::tick,2.0f);after_launch_evaluate(failed,address(evaluation));
        fixture::check(failed.commits==1 && !failed.committed && !failed.advanced,
            "native commit failure cannot establish observed advancement");
    }
    reset();
    {
        auto stale=begin();LaunchProbeScope scope(stale);commit();
        cleanup_state={};
        (void)cleanup_state.observe(GetTickCount64()-151,{base,address(entity),address(core),address(context),address(rig)},sample,{});
        after_launch_evaluate(stale,address(evaluation));
        fixture::check(stale.status==LaunchProbeStatus::owner_changed && !stale.advanced,
            "expired original physics cannot be renewed by a callback");
    }
    reset();
    {
        auto cached=*producer.launch_enum;
        auto live=[&]{return true;};auto read=[](auto at,auto& value){return memory::peek(at,value);};
        put(page,a::occupied+(value_offset>>5)*4,std::uint32_t{0});
        fixture::check(!read_native_launch_enum(read,live,base,cached),"unoccupied local cell has no inherited/default fallback");
        put(page,a::occupied+(value_offset>>5)*4,std::uint32_t{1});
        put(descriptor_bytes,a::guid_prefix+a::descriptor_key,key+4);
        fixture::check(!read_native_launch_enum(read,live,base,cached),"changed resident descriptor key invalidates binding");
        put(descriptor_bytes,a::guid_prefix+a::descriptor_key,key);
        put(core,a::model,address(model)+8);
        fixture::check(!read_native_launch_enum(read,live,base,cached),"core model must equal component-chain model");
        put(core,a::model,address(model));
    }
    reset();
    reset();
    {
        auto previous=begin();
        cleanup_state.invalidate();
        (void)cleanup_state.observe(GetTickCount64(),{base,address(entity),address(core),address(context),address(rig)},sample,{});
        auto replacement=begin();
        fixture::check(previous.before && !replacement.before && producer.launch_retired,
            "original physics epoch break retires cached same-pointer enum binding");
        fixture::check(!begin().before,"retired binding cannot reacquire within the same capture");
    }
    reset();

    reset();
    {
        namespace parent_layout=game::build::v20260929::launch_parent;
        std::vector<unsigned char> parent_graph(0x150),parent_asset(0x100),parent_context(0x20),
            old_node(0xc0),active_node(0xc0),node_asset(0xc0),adapter(0x888),mapping(0x40),
            wrapper(0x90),wrapper_asset(0x70),config_asset(0x80),configuration(0x60),derived_view(0x40);
        const auto graph_address=address(parent_graph),parent_asset_address=address(parent_asset)+a::guid_prefix;
        const auto node_asset_address=address(node_asset)+a::guid_prefix;
        const auto wrapper_asset_address=address(wrapper_asset)+a::guid_prefix;
        const auto config_address=address(config_asset)+a::guid_prefix;
        for(const auto& pin:parent_layout::contracts)put(image_bytes,pin.rva,pin.bytes);
        put(parent_graph,0,base+parent_layout::graph_type);
        put(parent_graph,parent_layout::graph_asset,parent_asset_address);
        put(parent_asset,a::guid_prefix,base+parent_layout::graph_asset_type);
        auto graph_guid=a::launch_asset_guid;graph_guid[0]^=2;put(parent_asset,0,graph_guid);
        put(parent_graph,parent_layout::graph_child,address(active_node));
        put(parent_context,parent_layout::evaluation_view,address(model)+a::model_view);
        put(active_node,0,base+parent_layout::node_type);
        put(active_node,parent_layout::node_asset,node_asset_address);
        put(node_asset,0,parent_layout::node_guid);
        put(active_node,parent_layout::node_child,address(wrapper));
        put(wrapper,0,base+parent_layout::wrapper_type);
        put(wrapper,parent_layout::wrapper_asset,wrapper_asset_address);
        put(wrapper_asset,a::guid_prefix,base+parent_layout::wrapper_asset_type);
        put(wrapper_asset,0,parent_layout::wrapper_guid);
        put(wrapper_asset,a::guid_prefix+parent_layout::asset_config,config_address|a::object_tag);
        put(config_asset,a::guid_prefix,base+parent_layout::config_asset_type);
        put(config_asset,0,parent_layout::config_guid);
        put(configuration,0,base+parent_layout::configuration_type);
        put(wrapper,parent_layout::wrapper_config,address(configuration));
        put(wrapper,parent_layout::wrapper_child,address(ptm));
        put(adapter,0,base+parent_layout::adapter_type);
        put(adapter,parent_layout::adapter_child,address(wrapper));
        put(adapter,parent_layout::adapter_mapping,address(mapping));
        put(adapter,parent_layout::adapter_view+parent_layout::view_parent,address(model)+a::model_view);
        put(derived_view,parent_layout::view_parent,address(adapter)+parent_layout::adapter_view);
        const auto activate=[&] {
            const auto graph=read_native_stateflow([](auto at,auto& value){return memory::peek(at,value);},
                base,graph_address,address(parent_context));
            fixture::check(graph.has_value(),"parent fixture graph anchor is readable");
            executing_stateflow={producer.epoch,*graph,address(parent_context),++producer.stateflow_invocation};
        };
        activate();
        row=evaluate(1,false);
        fixture::check(row.parent_before.status==NativeLaunchParentStatus::direct_candidate &&
            row.parent_after.status==NativeLaunchParentStatus::direct_candidate && row.parent_interval_stable,
            "bounded direct parent chain is stable raw evidence");
        fixture::check(!row.advanced,"parent shape cannot replace missing native commit");
        reset();put(active_node,parent_layout::node_child,address(adapter));
        put(evaluation,a::evaluation_view,address(derived_view));activate();
        row=evaluate(1,true);
        fixture::check(row.parent_before.status==NativeLaunchParentStatus::derived_candidate &&
            row.parent_interval_stable && row.parent_before.adapter==address(adapter) &&
            row.parent_before.view_parent==address(adapter)+parent_layout::adapter_view &&
            row.parent_before.view_root==address(model)+a::model_view,
            "derived candidate retains exact adapter and both view edges");
        fixture::check(row.status==LaunchProbeStatus::foreign_view && !row.before && !row.current_before &&
            !row.current_after && !row.advanced && !row.selection,
            "plausible derived shape never attributes foreign PTM enum selection or advancement");
        reset();put(evaluation,a::evaluation_view,address(derived_view));activate();
        {
            auto changed=begin();LaunchProbeScope scope(changed);
            put(wrapper,parent_layout::wrapper_child,address(ptm)+8);
            after_launch_evaluate(changed,address(evaluation));
            fixture::check(changed.parent_before.status==NativeLaunchParentStatus::derived_candidate &&
                changed.parent_after.status==NativeLaunchParentStatus::wrong_ptm && !changed.parent_interval_stable,
                "changed current child survives as separate raw exit evidence");
            put(wrapper,parent_layout::wrapper_child,address(ptm));
        }
        reset();put(evaluation,a::evaluation_view,address(derived_view));activate();
        {
            auto changed=begin();LaunchProbeScope scope(changed);++executing_stateflow.invocation;
            after_launch_evaluate(changed,address(evaluation));
            fixture::check(changed.parent_after.status==NativeLaunchParentStatus::owner_unavailable &&
                !changed.parent_interval_stable,"same-pointer graph invocation replacement invalidates scope lifetime");
        }
        reset();put(evaluation,a::evaluation_view,address(derived_view));activate();
        {
            auto changed=begin();LaunchProbeScope scope(changed);
            put(derived_view,parent_layout::view_parent,address(model)+a::model_view);
            after_launch_evaluate(changed,address(evaluation));
            fixture::check(changed.parent_after.status==NativeLaunchParentStatus::unsupported_view &&
                !changed.parent_interval_stable,"changed derived view edge is never inferred local");
            put(derived_view,parent_layout::view_parent,address(adapter)+parent_layout::adapter_view);
        }
        reset();put(evaluation,a::evaluation_view,address(derived_view));activate();
        {
            auto changed=begin();LaunchProbeScope scope(changed);
            put(parent_graph,parent_layout::graph_asset,parent_asset_address+8);
            after_launch_evaluate(changed,address(evaluation));
            fixture::check(changed.parent_after.status==NativeLaunchParentStatus::graph_changed &&
                changed.parent_after.graph_asset==parent_asset_address+8 && !changed.parent_interval_stable,
                "changed graph asset remains visible beside original scope anchor");
            put(parent_graph,parent_layout::graph_asset,parent_asset_address);
        }
        reset();put(evaluation,a::evaluation_view,address(derived_view));activate();
        {
            const auto scope=launch_parent_scope();
            const NativeLaunchScope launch{address(ptm),address(evaluation),address(derived_view)};
            unsigned child_reads{};
            const auto torn=[&](auto at,auto& value) {
                const bool good=memory::peek(at,value);
                if constexpr(std::is_same_v<std::remove_cvref_t<decltype(value)>,std::uintptr_t>)
                    if(at==address(wrapper)+parent_layout::wrapper_child && ++child_reads==2)value+=8;
                return good;
            };
            const auto value=read_native_launch_parent(torn,[]{return true;},base,scope,launch,address(model)+a::model_view);
            fixture::check(value.status==NativeLaunchParentStatus::changed && !value.stable,
                "reader refuses a torn child chain without mutating native memory");
            const auto saved=image_bytes[parent_layout::contracts[0].rva];
            image_bytes[parent_layout::contracts[0].rva]^=1;
            fixture::check(begin().parent_before.status==NativeLaunchParentStatus::contract_mismatch,
                "wrong supported-build byte window refuses parent candidate");
            image_bytes[parent_layout::contracts[0].rva]=saved;
        }
        reset();put(evaluation,a::evaluation_view,address(derived_view));activate();
        put(active_node,parent_layout::node_child,address(mapping));
        put(mapping,0,base+parent_layout::wrapper_type+8);
        row=evaluate(1,false);
        fixture::check(row.parent_before.status==NativeLaunchParentStatus::unknown_child &&
            row.parent_before.node_child==address(mapping) &&
            row.parent_before.child_type==base+parent_layout::wrapper_type+8,
            "unknown child runtime type is retained without traversing arbitrary shapes");
        put(active_node,parent_layout::node_child,address(adapter));
        reset();put(evaluation,a::evaluation_view,address(derived_view));activate();
        {
            const auto before_graph=parent_graph,before_node=active_node,before_adapter=adapter,
                before_wrapper=wrapper,before_view=derived_view;
            row=evaluate(1,false);
            fixture::check(parent_graph==before_graph && active_node==before_node &&
                adapter==before_adapter && wrapper==before_wrapper && derived_view==before_view,
                "candidate reader never mutates graph node adapter wrapper or view");
        }
        reset();put(evaluation,a::evaluation_view,address(derived_view));
        put(parent_graph,parent_layout::graph_child,address(old_node));
        expected_graph=graph_address;selected_node=address(active_node);
        expected_ptm=address(ptm);expected_result=address(result);expected_context=address(evaluation);
        put(page,value_offset,std::int32_t{1});
        native_flip::original_evaluate=&fake_evaluate;native_flip::original_commit=&fake_commit;
        executing_stateflow={};SetLastError(123);
        fixture::check(observe_stateflow_evaluate(&fake_parent_evaluate,graph_address,23,1.0f,address(parent_context))==0x12345678 &&
            GetLastError()==789,"existing graph wrapper forwards original launch without holding observer lock");
        const auto& selected=producer.launches[0];
        fixture::check(selected.parent_before.scope.entry_node==address(old_node) &&
            selected.parent_before.node==address(active_node) &&
            selected.parent_before.status==NativeLaunchParentStatus::derived_candidate &&
            selected.status==LaunchProbeStatus::foreign_view && !selected.advanced && !executing_stateflow.epoch,
            "fresh nested launch reads node selected after graph entry and restores scope");
        reset();put(evaluation,a::evaluation_view,address(derived_view));activate();
        const auto outer=executing_stateflow;
        (void)observe_stateflow_evaluate(&fake_unavailable_parent,0,23,1.0f,address(parent_context));
        fixture::check(producer.launches[0].parent_before.status==NativeLaunchParentStatus::unavailable_scope &&
            executing_stateflow.invocation==outer.invocation,
            "unavailable nested graph suspends parent attribution and restores prior scope");
        reset();put(evaluation,a::evaluation_view,address(derived_view));activate();
        --executing_stateflow.epoch;
        fixture::check(begin().parent_before.status==NativeLaunchParentStatus::owner_unavailable,
            "old graph capture cannot attach to a replacement launch epoch");
        executing_stateflow={};
    }
    reset();
    auto a_frame=cleanup_state.correlate(GetTickCount64(),{base,address(entity),address(core),address(context),address(rig)},sample);
    auto b_frame=a_frame;++b_frame.physics_step;
    fixture::check(launch_physics_continuity(a_frame,b_frame),"distinct original steps may share one millisecond");
    b_frame=a_frame;++b_frame.sampled_at;
    fixture::check(!launch_physics_continuity(a_frame,b_frame),"same original step cannot acquire a newer timestamp");
    producer.model+=8;prepare_launch_binding(fixture::owner);
    fixture::check(!producer.launch_model && !producer.launch_enum,"preparation rejects changed capture model without retaining a split binding");
    producer.until.store(0);producer.pending=false;producer.launch_model={};producer.launch_enum={};
    producer.launch_count=producer.launches_drained=0;fixture::owner=previous_owner;
}
}
namespace dingosdk::arcade_mode {
NativeInputFrame native_air_context(std::uint64_t now,const NativeInputOwner& owner,const NativeRequestSample& sample,
        MotionCleanupProof* cleanup,const char**,NativeInputCorrelation*) noexcept {
    if(cleanup)*cleanup=launch_fixture::inspected?
        MotionCleanupProof{launch_fixture::cleanup_state.correlate(now,owner,sample)}:MotionCleanupProof{};
    return {}; // Command admission remains OFF throughout this production-path fixture.
}
}
