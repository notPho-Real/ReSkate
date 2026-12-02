local function frame(at,air,owner)
    return {valid=true,owner_episode=owner or "7",contact_revision="8",action_revision="9",
        step="10",sampled_at=at,airborne=air or false,rail_family=false,
        airborne_episode=if air then "2" else "0",air_departure="0",
        state=if air then 201 else 100,mode=if air then 2 else 1}
end
local function later(a,b) return #a > #b or (#a == #b and a > b) end
local function harness(cursor)
    local h={now=1000,tail=cursor or "0",rows={[12]={},[16]={}},calls={},allow=true,owner="7",air=false,
        status={gesture_press="0",gesture_release="0",decision_dependency="0",gesture_delivery="idle"}}
    function h:read(control,query)
        local rows=self.rows[control]
        local row
        if type(query) == "table" then
            if self.lost then return {lost=true,sequence="0"} end
            for _,value in rows do if later(value.sequence,query.after) then row=value;break end end
        elseif query then
            if not self.allow then return nil end
            for _,value in rows do if value.sequence==query then row=value;row.claimed=true;break end end
        else row=rows[#rows] end
        if not row and query then return nil end
        local copy=if row then table.clone(row) else {sequence="0",cursor=cursor or "0",released=false}
        copy.tail=self.tail;copy.observed_at=self.now;copy.current=frame(self.now,self.air,self.owner)
        local captured_at=self.capture_at or self.now
        copy.capture={known=true,at=captured_at,context=frame(captured_at,self.air,self.owner)}
        if self.unpublished then copy.current.valid=false;copy.capture.context.valid=false end
        return copy
    end
    function h:edge(control,sequence,at,released)
        self.now=at;self.tail=sequence
        local rows=self.rows[control]
        if released then
            local row=rows[#rows]
            row.released=true;row.release_sequence=sequence;row.release_at=at;row.release_origin=frame(at,self.air,self.owner)
        else
            table.insert(rows,{sequence=sequence,cursor=sequence,at=at,origin=frame(at,self.air,self.owner),
                released=false,release_sequence="0",release_at=0,claimed=false})
        end
        if control==12 then
            if not released then
                self.status={gesture_press=sequence,gesture_release="0",decision_dependency=sequence,gesture_delivery="awaiting"}
            else
                self.status.gesture_release=sequence
                self.status.gesture_delivery="releasing"
            end
        elseif self.status.gesture_press~="0" and self.status.gesture_release=="0" then
            self.status.decision_dependency=sequence
        end
    end
    h.input=LaunchInput.new(function(...) return h:read(...) end,function(value)
        table.insert(h.calls,value)
        return true
    end,cursor or "0")
    function h:poll(at) self.now=at;return self.input:poll(self.status) end
    return h
end
for _,hz in {30,60,120} do
    local h=harness()
    h:edge(16,"1",1001,false);h:edge(16,"2",1002,true)
    h:edge(12,"3",1003,false);h:edge(12,"4",1004,true)
    assert(h:poll(1000+1000/hz)=="nollie")
    assert(#h.calls==1 and h.calls[1].action=="nollie" and h.calls[1].press=="3"
        and h.calls[1].release=="4" and h.calls[1].through=="4")
    assert(h.rows[16][1].claimed,"tap selection consumes the original LT")
    h:poll(1040)
    assert(#h.calls==1,"poll cadence cannot replay the launch decision")
end
local h=harness()
assert(h:poll(1000)=="normal" and #h.calls==0)
h:edge(12,"1",1001,false);assert(h:poll(1002)=="normal")
assert(h.calls[1].action=="ollie" and h.calls[1].release=="0")
h:edge(12,"2",1003,true);h:poll(1004)
assert(#h.calls==1,"unchanged A release does not require a script acknowledgment")
h=harness()
h:edge(16,"1",1001,false);assert(h:poll(1002)=="normal" and #h.calls==0)
h:edge(12,"2",1003,false);assert(h:poll(1004)=="nollie")
assert(h.calls[1].valid_until==1201)
assert(h:poll(1201)=="pressure" and h.calls[2].action=="unsupported" and h.calls[2].valid_until==0)
h:edge(16,"3",1202,true);assert(h:poll(1203)=="normal" and h.calls[3].action=="ollie")
h=harness()
h:edge(16,"1",1001,false);h:edge(12,"2",1002,false);h:poll(1003)
h:edge(12,"3",1010,true);h:edge(16,"4",1300,true)
assert(h:poll(1301)=="nollie" and #h.calls==1,"post-release LT cannot change frozen launch identity")
h=harness()
h:edge(16,"1",1001,false);h:edge(12,"2",1002,false);h:edge(12,"3",1201,true)
assert(h:poll(1202)=="pressure" and h.calls[1].action=="unsupported",
    "the exact physical hold boundary applies even between callbacks")
h=harness()
h.allow=false;h:edge(16,"1",1001,false);h:edge(12,"2",1002,false)
assert(h:poll(1003)=="normal" and h.calls[1].action=="ollie","an unclaimed LT is not a setup selection")
h=harness()
h.air=true;h:edge(16,"1",1001,false);h:poll(1002);h.air=false;h:poll(1003)
h:edge(12,"2",1004,false);h:poll(1005)
assert(not h.rows[16][1].claimed and h.calls[1].action=="ollie","flight LT cannot replay as ground setup")
h=harness("9007199254740992")
h:edge(16,"9007199254740993",1001,false);h:edge(16,"9007199254740994",1002,true)
h:edge(12,"9007199254740995",1003,false);h:edge(12,"9007199254740996",1004,true)
assert(h:poll(1005)=="nollie" and h.calls[1].press=="9007199254740995"
    and h.calls[1].through=="9007199254740996","merge ordering preserves identities above double precision")
h=harness();h:edge(12,"1",1001,false);h.lost=true
local value,why=h:poll(1002)
assert(value==nil and why=="original input history was lost" and #h.calls==0)
h=harness()
h:poll(1000);h.tail="500";h:poll(1001)
assert(h.input.cursors[12]=="500" and h.input.cursors[16]=="500",
    "idle controls advance past already observed unrelated journal events")
h:edge(12,"501",1002,false)
assert(h:poll(1003)=="normal" and h.calls[1].press=="501")
h=harness();h:edge(12,"1",1001,false)
local attempts=0
h.input.decide=function()
    attempts+=1
    return attempts>1,"physical selection evidence changed"
end
assert(h:poll(1002)=="normal" and h.input.sent==nil)
assert(h:poll(1003)=="normal" and attempts==2 and h.input.sent~=nil,
    "a racing native release is retried without resetting controller ownership")
h=harness()
local read=h.input.read
local injected=false
h.input.read=function(control,query)
    if control==16 and not injected then
        injected=true
        h:edge(12,"1",1001,false)
        h:edge(16,"2",1002,false)
    end
    return read(control,query)
end
assert(h:poll(1000)=="normal" and #h.calls==0 and h.input.processed=="0",
    "a later channel read cannot advance beyond the common snapshot")
assert(h:poll(1003)=="nollie" and #h.calls==1 and h.calls[1].press=="1" and h.calls[1].through=="2",
    "A arriving before LT during a callback is replayed in its original order")
h=harness()
h:edge(12,"1",1001,false);h:poll(1002)
h:edge(12,"2",1003,true);h:poll(1004)
h:edge(12,"3",1005,false);h:poll(1006)
assert(#h.calls==2 and h.calls[2].press=="3","a fresh launch owns a new decision")
h=harness()
h:edge(16,"1",1001,false);h:edge(16,"2",1002,true)
h:edge(12,"3",1003,false);h:poll(1004)
h:edge(12,"4",1005,true);h.rows[12][1].release_origin.valid=false
h.unpublished=true
assert(h:poll(1006)=="nollie" and #h.calls==1 and not h.rows[12][1].release_origin.valid,
    "an owned A release freezes from earlier evidence without repairing the missing original observation")
h=harness()
h:edge(16,"1",1001,false);h.rows[16][1].origin.valid=false
local missing=h:poll(1002)
assert(missing==nil and #h.calls==0,"an unobserved new LT cannot borrow a later ground frame")
h=harness()
h.capture_at=1000;h:poll(1002)
h:edge(16,"1",1001,false);h:edge(16,"2",1002,true);h.capture_at=1002
assert(h:poll(1003)=="nollie","client read time must not advance policy past a later-published original input")
print("Original A/LT merge, native decision lifetime and 30/60/120 Hz launch policy checks passed")

do
    local h=harness()
    h:edge(12,"1",1000,false)
    h.status.decision_dependency="0";h.status.gesture_delivery="holding"
    assert(h:poll(1000)=="normal" and #h.calls==0,
        "fixed rail recipe does not issue a Lua reselection")
    h:edge(12,"2",1010,true)
    assert(h:poll(1010)=="normal" and #h.calls==0,
        "fixed recipe release remains original input without a decision request")
    h:edge(12,"3",1020,false)
    assert(h:poll(1020)=="normal" and #h.calls==1,
        "a later script-selected ground command still receives its decision")
end

for _,hz in {30,60,120} do
    for _,released in {false,true} do
        local h=harness()
        h:edge(16,"1",1001,false)
        h.rows[16][1].claimed=true -- Another contextual action owns this original edge.
        if released then h:edge(16,"2",1002,true) end
        h:edge(12,"3",1003,false)
        assert(h:poll(1000+1000/hz)=="normal" and h.calls[1].action=="ollie",
            "a foreign landing LT claim cannot select Nollie")
        assert(h:poll(1250)=="normal","a foreign held LT cannot select Pressure")
    end
end
do
    local h=harness("10")
    h:edge(16,"9",999,false);h.tail="10"
    assert(h:poll(1000)=="normal" and not h.rows[16][1].claimed,
        "an edge before activation is not claimed as setup")
end
do
    local h=harness()
    local read=h.input.read
    local injected=false
    h.input.read=function(control,query)
        if control==16 and not injected then injected=true;h:edge(16,"1",1001,false) end
        return read(control,query)
    end
    assert(h:poll(1000)=="normal" and not h.rows[16][1].claimed,
        "LT arriving after the common journal snapshot stays unclaimed until its own poll")
    h:edge(16,"2",1002,true)
    assert(h:poll(1003)=="nollie" and h.rows[16][1].claimed)
end
print("Foreign trigger ownership and common-prefix claim checks passed")

do
    local h=harness()
    local prefix=h:read(12)
    h:edge(16,"1",1001,false);h:edge(16,"2",1002,true)
    h:edge(12,"3",1003,false)
    assert(h.input:poll(h.status,prefix)=="normal" and not h.rows[16][1].claimed and #h.calls==0,
        "ground setup cannot pass the prefix already inspected by the landing controller")
    assert(h.input:poll(h.status,h:read(12))=="nollie" and h.rows[16][1].claimed and #h.calls==1,
        "a later qualified prefix retains the original quick tap without a new edge")
end
print("Landing-before-setup journal prefix checks passed")
