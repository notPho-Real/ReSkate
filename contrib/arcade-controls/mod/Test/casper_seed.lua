-- Exercise the actual seed lifecycle without claiming native pose execution.
do
    local prepared,snapshots,builds,serial=true,0,0,0
    local sampled,fail_forget=nil,false
    local alive={}
    local api={}
    function api.prepare_controlled() return prepared end
    function api.snapshot()
        snapshots+=1
        if not sampled then return nil,"no pose" end
        serial+=1;local handle="seed"..serial;alive[handle]=true
        return handle,table.clone(sampled)
    end
    function api.forget(handle)
        if fail_forget then error("cache release refused") end
        assert(alive[handle],"only owned handles are released")
        alive[handle]=nil
    end
    local build=function(_,seed)
        assert(alive[seed]);builds+=1
        local clips={}
        for _,name in {"entry","flip_exit","direct_exit"} do
            local handle=name..builds;alive[handle]=true;clips[name]={handle=handle}
        end
        return clips
    end
    local Seed=load_seed(build)
    for _,hz in {30,60,120} do
        local seed=Seed.new(api)
        local c=table.clone(cases.clock[1].context);c.native=table.clone(c.native)
        c.now=1000;c.native.sampled_at=1000;c.native.step="9007199254740993"
        local before=snapshots
        sampled=nil
        assert(not seed:poll(c) and snapshots==before+1,"initial read warms original native pose observation")
        assert(not seed:poll(c) and snapshots==before+1,"one discovery read per original step")
        c.now=1100;c.native.sampled_at=1100;c.native.step="9007199254740994"
        sampled={sequence="9007199254740995",owner_episode=c.native.owner_episode,
            step=c.native.step,sampled_at="1100",age=.01}
        local clips=assert(seed:poll(c))
        assert(builds>0 and alive[clips.entry.handle],"ready clips follow the independently supported episode")
        local count=builds
        c.now=1120;c.native.sampled_at=1120
        assert(seed:poll(c)==clips and builds==count,"readiness does not repeatedly author the same episode")
        sampled.sequence="9007199254740996";sampled.sampled_at="1120"
        local fresh=assert(seed:entry(c))
        assert(builds==count+1 and not alive[clips.entry.handle] and alive[fresh.entry.handle],
            "actual entry reauthors the current native foot pose and releases the previous clip set")
        prepared=false
        assert(not seed:entry(c) and builds==count+1,"occupied player cannot acquire a new entry")
        prepared=true
        sampled.owner_episode="999"
        assert(not seed:entry(c) and alive[fresh.entry.handle],"foreign seed cannot replace the prepared native pose")
        sampled.owner_episode=c.native.owner_episode;sampled.age=.15
        assert(not seed:entry(c),"expired pose refuses")
        sampled.age=.01;sampled.step="9007199254740997"
        assert(not seed:entry(c),"a different original publication cannot be retagged")
        sampled.step=c.native.step;sampled.sampled_at="9007199254740993"
        assert(not seed:entry(c),"an unrepresentable/future time cannot round into acceptance")
        sampled.sampled_at="1120"
        c.manual_episode="999";assert(not seed:entry(c),"new balance requires a post-admission pose")
        assert(not alive[fresh.entry.handle],"episode change releases previous clip ownership")
        c.now=1220;c.native.sampled_at=1220;c.native.step="9007199254740995"
        sampled.step=c.native.step;sampled.sampled_at="1220"
        local prepared_clips=assert(seed:entry(c))
        fail_forget=true;assert(not seed:cancel(),"failed cleanup remains visible")
        assert(alive[prepared_clips.entry.handle] and seed.cleanup_pending,"unreleased handles remain owned for retry")
        fail_forget=false;assert(seed:cancel() and next(alive)==nil,"cleanup retry releases exactly the retained handles")
    end
    print("Casper live-seed freshness, reauthoring, refusal and cleanup checks passed at 30/60/120 Hz")
end
