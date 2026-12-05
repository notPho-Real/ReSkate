-- Development capture adapter only. Wrap the owning plugin's existing calls;
-- never start a poller, claim input, subscribe, install a timer, or change an API result.
local Capture={}
function Capture.new(api,services,pins,path)
    assert(type(path)=="string" and string.match(path,"^transfer%-[%w%-]+%.json$"),"unique transfer filename required")
    assert(services.files.info(path)==nil,"capture file already exists")
    local self={events={},pages={},presses={},bytes=0,ordinal=0,last_marker=-math.huge,closed=false,failure=nil,
        pins=table.clone(pins),path=path}
    local proxy=table.clone(api)
    local function packed(value)
        local out={count=value.n,values={}}
        for i=1,value.n do out.values[tostring(i)]=value[i] end
        return out
    end
    local function physics_evidence(page)
        -- Copy the proof fields, not the duplicate publication/balance diagnostic
        -- trees. All wheel contacts remain, including contradictory ones.
        local copy=table.clone(page)
        copy.rows={}
        for _,row in page.rows do
            local input=row.input
            local contacts=row.contacts
            local support=nil
            if type(contacts)=="table" then
                support={known=contacts.known,publication=contacts.publication,
                    sampled_at=contacts.sampled_at,seconds=contacts.seconds,
                    state=contacts.state,state_after=contacts.state_after,records={}}
                for _,contact in contacts.records or {} do
                    if type(contact.bone)=="number" and contact.bone>=0 and contact.bone<4 then
                        table.insert(support.records,{bone=contact.bone,point=contact.point,normal=contact.normal,
                            identity_valid=contact.identity_valid,static_body=contact.static_body,
                            owner_known=contact.owner_known,surface_revision=contact.surface_revision})
                    end
                end
            end
            table.insert(copy.rows,{sequence=row.sequence,at=row.at,seconds=row.seconds,
                context=row.context,motion=row.motion,contacts=support,
                input=if type(input)=="table" then {known=input.known,at=input.at,
                    controls=input.controls,context=input.context} else nil})
        end
        return copy
    end
    local function retain(kind,args,result)
        if self.closed or self.failure then return end
        if kind=="program_steps" and type(result[1])=="table" then
            if result[1].lost~="0" or (result[1].status~="ready" and result[1].status~="baseline") then
                self.failure="native physics history unavailable";return
            end
        end
        if kind=="program_press" and type(result[1])=="table" and result[1].lost then
            self.failure="native press history lost";return
        end
        if kind=="program_status" then
            -- Repeated enabled status is gameplay traffic, not capture evidence.
            local absent=result[1]==nil
            if not absent or self.status_absent then return end
            self.status_absent=true
        elseif kind=="program_press" and not self.sampling then
            local press=result[1]
            if type(press)~="table" or (press.control~=16 and press.control~=17) then return end
            if press.claimed~=true then return end
            local key=tostring(press.control)..":"..tostring(press.sequence)..":"..tostring(press.release_sequence)..":"..tostring(press.released)
            if self.presses[key] then return end
            self.presses[key]=true
        end
        -- Search observations contain many geometry hits but only the final
        -- owned clearance receipt belongs in this acceptance capture.
        if kind=="program_clearance" and type(result[1])=="table" and result[1].status~="clear" then return end
        if kind=="program_steps" and type(result[1])=="table" and result[1].status=="ready" then
            local page=result[1]
            if page.lost~="0" then self.failure="native physics history lost";return end
            if #page.rows==0 then return end
            local key=page.cursor.session..":"..page.cursor.epoch..":"..page.rows[1].sequence..":"..page.cursor.after
            local snapshot=services.json.encode(page)
            if self.pages[key] then
                if self.pages[key]~=snapshot then self.failure="duplicate native page changed" end
                return
            end
            self.pages[key]=snapshot
        end
        local retained=result
        if kind=="program_steps" and type(result[1])=="table" and result[1].status=="ready" then
            retained=table.clone(result);retained[1]=physics_evidence(result[1])
        end
        local event={kind=kind,args=packed(args),result=packed(retained),at=services.time.now(),ordinal=self.ordinal+1}
        local encoded=services.json.encode(event)
        if #self.events>=8192 or self.bytes+#encoded>12*1024*1024 then
            self.failure="capture overflow";return
        end
        self.bytes+=#encoded;self.ordinal+=1
        -- Snapshot immediately: gameplay consumers may mutate returned tables.
        table.insert(self.events,encoded)
        if kind=="program_air_motion" and type(result[1])=="table" and result[1].status=="submitted" then
            self.motion_ticket=result[1].ticket
        elseif kind=="program_press" and type(result[1])=="table" and result[1].claimed then
            self.motion_control=result[1].control
        end
        if kind=="program_steps" and type(result[1])=="table" then
            local page=result[1]
            if page.status=="ready" and #page.rows>0 then
                self.tail={capture=pins.capture,ordinal=event.ordinal,session=page.cursor.session,
                    epoch=page.cursor.epoch,after=page.cursor.after}
            end
            if self.tail and page.status=="ready" and #page.rows>0 and event.at-self.last_marker>=1000 then
                self.last_marker=event.at
                self.marker_ordinal=event.ordinal
                services.log("TRANSFER_CAPTURE "..services.json.encode(self.tail))
            end
        end
    end
    function self:observe_alignment()
        -- Called only by the existing development observer tick. No timer,
        -- input claim, subscription or geometry request is created here.
        local now=services.time.now()
        if self.closed or self.failure or not self.motion_ticket or not self.motion_control
            or (self.last_probe and now-self.last_probe<64) then return end
        self.last_probe=now
        self.sampling=true
        local ok,why=pcall(function()
            proxy.program_press(self.motion_control)
            proxy.program_air_motion({operation="poll",ticket=self.motion_ticket})
            proxy.program_press(self.motion_control)
        end)
        self.sampling=false
        if not ok then self.failure=tostring(why) end
    end
    for _,name in {"program_steps","program_press","program_clearance","program_air_motion",
        "program","program_status"} do
        local method=api[name]
        assert(type(method)=="function",name.." unavailable")
        proxy[name]=function(...)
            local args=table.pack(...)
            local result=table.pack(method(...))
            -- table.pack retains nil results through the explicit n member.
            local ok,why=pcall(retain,name,args,result)
            if not ok then self.failure=tostring(why) end
            return table.unpack(result,1,result.n)
        end
    end
    function self:finish()
        assert(not self.closed,"capture already closed")
        self.closed=true
        assert(services.files.info(path)==nil,"capture file collision")
        if self.tail and self.marker_ordinal~=self.tail.ordinal then
            services.log("TRANSFER_CAPTURE "..services.json.encode(self.tail))
        end
        local document={version=1,projection="transfer-proof-v1",pins=self.pins,events=self.events,complete=self.failure==nil,
            failure=self.failure,count=self.ordinal,bytes=self.bytes}
        local encoded=services.json.encode(document)
        assert(#encoded<=14*1024*1024,"capture export overflow")
        local ok,why=services.files.write(path,encoded)
        assert(ok==true,why or "capture write failed")
        return document
    end
    return proxy,self
end
return Capture
