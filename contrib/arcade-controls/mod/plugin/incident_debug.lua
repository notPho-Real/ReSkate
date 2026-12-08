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
function Debug:record(kind,value)
    self.ring[self.next]={at=self.api.time.now(),kind=kind,value=copy(value,7)}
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
        local raw=self.api.json.encode(row)
        table.insert(encoded,raw);total+=#raw+1
    end
    local first=1
    while total>4*1024*1024-2048 and first<=#encoded do
        total-=#encoded[first]+1;first+=1
    end
    local report={schema=1,version="owner-debug-1",saved_at=now,reason=reason,
        record_count=#encoded-first+1,total_seen=self.total,capacity=2048,window_ms=45000,
        size_dropped=first-1,note="Observed snapshots/decisions; requests do not prove completion. Nested copies cap depth at 7 and entries at 64."}
    local header=self.api.json.encode(report)
    local raw=string.sub(header,1,-2)..",\"records\":["..table.concat(encoded,",",first,#encoded).."]}"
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
        if self.api.score and self.api.score.native_sequences then
            self:record("native_score",{sequences=self.api.score.native_sequences(),
                hud=self.api.score.current and self.api.score.current()})
        end
        self:record("live",{active=gameplay and gameplay.active,failure=gameplay and gameplay.failure,
            allowed=self.api.input.allowed(),pad=self.api.input.gamepad(0),native=self.api.skater.control_state()})
    end
end
return Debug
