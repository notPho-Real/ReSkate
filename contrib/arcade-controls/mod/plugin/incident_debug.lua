-- Bounded retrospective evidence. Recording never owns or modifies gameplay.
local Debug={}
Debug.__index=Debug
local function copy(v,depth)
    local kind=type(v)
    if kind=="number" then return if v==v and math.abs(v)<math.huge then v else tostring(v) end
    if kind=="string" then return string.sub(v,1,512) end
    if kind=="boolean" or kind=="nil" then return v end
    if kind=="vector" then return {v.x,v.y,v.z} end
    if kind~="table" then return "<"..kind..">" end
    if depth==0 then return "<depth limit>" end
    local out,n={},0
    for k,x in v do
        n+=1
        if n>64 then break end
        if type(k)=="string" or type(k)=="number" then out[k]=copy(x,depth-1) end
    end
    return out
end
function Debug.new(api)
    return setmetatable({api=api,ring={},next=1,count=0,total=0,slot=0,last_save=-math.huge},Debug)
end
local buttons={"a","b","back","down","lb","left","left_stick","rb","right","right_stick","start","up","x","y"}
local columns={"sequence","at_ms","button_mask","left_trigger","right_trigger","left_x","left_y","right_x","right_y","playstation"}
local function width(t)
    local n=0
    for _ in t do n+=1 end
    return n
end
local function pack(event)
    if type(event)~="table" or width(event)~=3 or type(event.sequence)~="string"
        or type(event.at_ms)~="number" then return nil end
    local pad=event.pad
    if type(pad)~="table" or width(pad)~=8 or type(pad.playstation)~="boolean"
        or type(pad.buttons)~="table" or width(pad.buttons)~=#buttons then return nil end
    local mask=0
    for i,key in buttons do
        local held=pad.buttons[key]
        if type(held)~="boolean" then return nil end
        if held then mask+=bit32.lshift(1,i-1) end
    end
    local out={event.sequence,event.at_ms,mask}
    for i=4,9 do
        local x=pad[columns[i]]
        if type(x)~="number" or not (math.abs(x)<math.huge) then return nil end
        out[i]=x
    end
    out[10]=pad.playstation
    return out
end
local function snapshot(kind,value)
    if kind=="original_input_history" and value.page and type(value.page.events)=="table" then
        local page=table.clone(value.page)
        page.events=nil
        local meta=table.clone(value)
        meta.page=page
        local out=copy(meta,7)
        out.page.events={}
        for i,event in value.page.events do
            out.page.events[i]=pack(event) or copy(event,4)
        end
        return out
    end
    return copy(value,7)
end
function Debug:record(kind,value)
    local now=self.api.time.now()
    if kind=="physics" then
        local turn=value.balance and value.balance.turn
        if turn and turn.status~="inactive" then
            if self.turn_id~=turn.transition or self.turn_episode~=turn.episode or self.turn_status~=turn.status then
                self:record("pivot_transition",value)
                self.turn_id=turn.transition;self.turn_episode=turn.episode;self.turn_status=turn.status
            end
        else self.turn_status=nil end
        if value.context and value.context.state~=504 then self.fall_at=nil end
    end
    local data=snapshot(kind,value)
    if kind=="trick_landed" then
        data.name_available=type(data.name)=="string" and data.name~=""
        self.fall_at=nil
    elseif kind=="trick_started" or kind=="line_broken" then
        -- Older runtimes can emit a second start/break within 100 ms on foot.
        -- Keep both raw callbacks and never change gameplay or the score.
        local skater=self.api.skater
        local frame=skater and skater.control_state and skater.control_state()
        if frame and frame.state==504 and frame.sampled_at and now>=frame.sampled_at and now-frame.sampled_at<=150 then
            if self.fall_at and now>=self.fall_at and now-self.fall_at<=150 then
                data.raw_kind=kind
                kind="offboard_event"
            elseif kind=="line_broken" and (data.reason=="wipeout" or data.reason=="slam") then
                self.fall_at=now
            end
        else self.fall_at=nil end
    end
    local row={at=now,kind=kind,value=data}
    -- Serialize once while this observation is collected. A marker must not
    -- re-encode thousands of geometry snapshots on the gameplay thread.
    -- Retain only immutable bytes, avoiding a second full history in memory.
    local ok,raw=pcall(self.api.json.encode,row)
    if not ok or type(raw)~="string" then
        self.serialization_dropped=(self.serialization_dropped or 0)+1
        self.message="Recorder could not serialize an observation."
        return
    end
    self.ring[self.next]={at=row.at,kind=kind,encoded=raw}
    self.next=self.next%2048+1;self.count=math.min(self.count+1,2048);self.total+=1
end
function Debug:save(reason)
    local now=self.api.time.now()
    if now-self.last_save<1500 then return false,"Capture cooldown" end
    local rows={}
    for i=1,self.count do
        local row=self.ring[(self.next-self.count+i-2)%2048+1]
        if row and now-row.at<=45000 then table.insert(rows,row) end
    end
    local encoded,total={},0
    for _,row in rows do
        local raw=row.encoded
        table.insert(encoded,raw);total+=#raw+1
    end
    -- Dense contact snapshots previously evicted the event which explained
    -- a failure. Preserve decision/score/HUD rows before routine samples.
    -- Keep the surviving records in their original order; disclose every loss.
    local removed,dropped={},{}
    local count=0
    for pass=1,2 do
        for i,row in rows do
            if total<=4*1024*1024-4096 then break end
            local routine=row.kind=="physics" or row.kind=="live" or row.kind=="original_input_history"
            if not removed[i] and (pass==2 or routine) then
                removed[i]=true;total-=#encoded[i]+1;count+=1
                dropped[row.kind]=(dropped[row.kind] or 0)+1
            end
        end
    end
    local kept={}
    for i,raw in encoded do if not removed[i] then table.insert(kept,raw) end end
    local report={schema=3,version="owner-debug-3",input_columns=columns,button_order=buttons,saved_at=now,reason=reason,
        record_count=#kept,total_seen=self.total,capacity=2048,window_ms=45000,
        size_dropped=count,size_dropped_by_kind=dropped,ring_overwritten=math.max(0,self.total-2048),
        serialization_dropped=self.serialization_dropped or 0,
        note="Observed snapshots/decisions; requests and draw submission do not prove completion or visible rendering. Byte pressure removes routine samples first. Nested copies cap depth at 7 and entries at 64."}
    local header=self.api.json.encode(report)
    local raw=string.sub(header,1,-2)..",\"records\":["..table.concat(kept,",").."]}"
    if #raw>4*1024*1024 then return false,"Capture exceeds size limit" end
    local slot=self.slot%8+1
    local path="diagnostics/incident-"..tostring(slot)..".json"
    local ok,why=self.api.files.write(path,raw)
    if not ok then self.message="Capture failed: "..tostring(why);return false,why end
    self.slot=slot;self.last_save=now;self.message="Saved "..path.." at "..tostring(now)
    self.api.log(self.message,"info")
    if self.api.ui and self.api.ui.toast then self.api.ui.toast("Arcade diagnostic saved: "..path,"info") end
    return true,path
end
function Debug:tick(gameplay)
    local down=self.api.input.key(119) -- F8: owner maps Steam Deck L5 to this key.
    if down and not self.down then
        local ok,why=pcall(self.save,self,"owner F8/L5 marker")
        if not ok then self.message="Capture failed: "..tostring(why) end
    end
    self.down=down
    local now=self.api.time.now()
    if gameplay and gameplay.failure and not self.stop_seen then
        self.stop_seen=true;self.post_stop_at=now+2500
    elseif gameplay and gameplay.active then self.stop_seen=nil end
    if self.post_stop_at and now>=self.post_stop_at then
        self.post_stop_at=nil
        self:save("post-stop recovery observation")
    end
    -- The native reader invalidates continuity after any unqueried client
    -- tick. Read every tick, independently of the bulk snapshot throttle.
    -- Retain every revision/HUD transition plus a 50 ms heartbeat.
    if self.api.score and self.api.score.native_sequences then
        local sequences=self.api.score.native_sequences()
        local hud=self.api.score.current and self.api.score.current()
        local changed=(sequences~=nil)~=self.score_available or (hud~=nil)~=self.hud_available
        if sequences then
            changed=changed or sequences.owner_epoch~=self.score_owner or sequences.revision~=self.score_revision
        end
        if hud then
            for _,key in {"line","multiplier","in_trick","trick","detail","manual"} do
                if not self.score_hud or hud[key]~=self.score_hud[key] then changed=true end
            end
        end
        if changed or not self.last_score or now-self.last_score>=50 then
            self:record("native_score",{sequences=sequences,hud=hud,
                sequence_available=sequences~=nil,hud_available=hud~=nil})
            self.last_score=now
        end
        self.score_available=sequences~=nil;self.hud_available=hud~=nil
        self.score_owner=sequences and sequences.owner_epoch
        self.score_revision=sequences and sequences.revision
        self.score_hud=if hud then table.clone(hud) else nil
    end
    if not self.last_sample or now-self.last_sample>=50 then
        self.last_sample=now
        if self.api.input.history then
            local page=self.api.input.history(0,self.input_cursor)
            if page then
                self.input_cursor=page.cursor
                if #page.events>0 or page.lost>0 or page.status~=self.input_status then
                    self:record("original_input_history",{page=page,event_count=#page.events})
                end
                self.input_status=page.status
            end
        end
        self:record("live",{active=gameplay and gameplay.active,failure=gameplay and gameplay.failure,
            allowed=self.api.input.allowed(),pad=self.api.input.gamepad(0),native=self.api.skater.control_state()})
    end
end
return Debug
