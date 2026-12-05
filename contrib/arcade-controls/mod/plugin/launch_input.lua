-- Replay original A/LT edges into plugin policy. Native code owns the held
-- recipe and release; script decisions cannot replace a delivered launch.
local Setup = require("setup")
local Frames = require("setup_input")
local Input = {}
Input.__index = Input
local function later(a,b)
    return #a > #b or (#a == #b and a > b)
end
local function empty()
    return {sequence="0",at=0,claimed=false,released=false,release_sequence="0",release_at=0}
end
function Input.new(read,decide,cursor)
    assert(type(cursor) == "string", "the native activation cursor is required")
    return setmetatable({read=read,decide=decide,policy=Setup.new(),
        cursors={[12]=cursor,[16]=cursor},processed=cursor,trigger=empty(),
        selection="normal",deadline=0},Input)
end
function Input:sample(at,frame)
    local trigger=self.trigger
    local origin=trigger.origin or frame
    self.policy:sample(at,{
        sequence=trigger.sequence,at=trigger.at,channel=0,
        press_valid=trigger.sequence ~= "0" and origin.valid,
        owner=if trigger.claimed and trigger.setup_owned then "setup" else "none",
        context=Frames.context(origin),native=Frames.native(origin),
        released=trigger.released,release_sequence=trigger.release_sequence,
        release_at=trigger.release_at,release_valid=trigger.released,
    },{enabled=true,context=Frames.context(frame),native=Frames.native(frame)})
end
function Input:poll(status,prefix)
    local events,seen,setup_claims={},{},{}
    -- Both channels replay one common journal prefix. Reading LT later must
    -- not skip an A edge that arrived after the earlier channel read.
    local snapshot=prefix or self.read(12)
    if not snapshot or snapshot.lost then return nil,"original input ownership was lost" end
    if not snapshot.capture.known then return self.selection end
    local cutoff=snapshot.tail
    local function append(control,receipt)
        local function event(sequence,at,frame,released)
            if later(sequence,self.processed) and not later(sequence,cutoff) and not seen[sequence] then
                seen[sequence]=true
                table.insert(events,{control=control,sequence=sequence,at=at,frame=frame,
                    released=released,receipt=receipt})
            end
        end
        if receipt.sequence == "0" then return end
        if control==16 then
            -- A claim reports consumption, not which gameplay policy owns it.
            -- Only our successful claim may select setup. The common journal
            -- prefix also bounds claims, not just the later replay of edges.
            local owned=self.trigger.sequence==receipt.sequence and self.trigger.setup_owned
            if not receipt.claimed and later(receipt.sequence,self.processed) and not later(receipt.sequence,cutoff) then
                local context=Frames.context(receipt.origin)
                if context=="ground" or context=="rail" then
                    local claimed=self.read(16,receipt.sequence)
                    if claimed and claimed.claimed then
                        receipt=claimed;setup_claims[receipt.sequence]=true
                    end
                end
            end
            receipt=table.clone(receipt)
            receipt.setup_owned=receipt.claimed and (owned==true or setup_claims[receipt.sequence]==true)
        end
        event(receipt.sequence,receipt.at,receipt.origin,false)
        if receipt.released then event(receipt.release_sequence,receipt.release_at,receipt.release_origin,true) end
    end
    for _,control in {12,16} do
        for _=1,100 do
            local receipt=self.read(control,{after=self.cursors[control]})
            if not receipt then break end
            if receipt.lost or receipt.sequence == "0" then return nil,"original input history was lost" end
            if later(receipt.sequence,cutoff) then break end
            self.cursors[control]=receipt.cursor
            append(control,receipt)
        end
        -- Advance an idle control past unrelated events already present at
        -- the beginning of this read. Never skip events arriving during it.
        if later(cutoff,self.cursors[control]) then self.cursors[control]=cutoff end
        local latest=self.read(control)
        if not latest or latest.lost then return nil,"original input ownership was lost" end
        append(control,latest)
    end
    table.sort(events,function(a,b) return later(b.sequence,a.sequence) end)
    for _,event in events do
        -- The journal keeps uncorrelated A edges readable so consumers can
        -- advance. Without an owned setup decision, refuse that press and
        -- its release; a later valid frame cannot give either edge authority.
        if event.control==12 and (not event.receipt.origin or not event.receipt.origin.valid)
            and self.command~=event.receipt.sequence
            and (status.gesture_press~=event.receipt.sequence or status.decision_dependency=="0") then
            self.processed=event.sequence
            continue
        end
        if not event.frame or not event.frame.valid then
            -- Ending an already owned A hold creates no new setup choice.
            -- Use only its earlier authenticated frame, never a later native
            -- state attributed to the release. Native execution still waits
            -- for current correlation and may cancel this command.
            local before=self.last_frame
            if event.control~=12 or not event.released or self.command~=event.receipt.sequence
                or status.gesture_press~=self.command or not before or not before.valid
                or before.owner_episode~=event.receipt.origin.owner_episode
                or event.at<before.sampled_at or event.at-before.sampled_at>150 then
                return nil,"original input context is unavailable"
            end
            event.frame=before
        end
        if not self.policy.clocked then self:sample(event.at,event.frame) end
        if event.control == 16 then
            if not event.released then
                self.trigger=table.clone(event.receipt)
                self.trigger.released=false
            else
                self.trigger.released=true
                self.trigger.release_sequence=event.sequence
                self.trigger.release_at=event.at
            end
        elseif not event.released then
            self.policy:cancel_launch()
            self.command=event.receipt.sequence
            self.released=false
        end
        self:sample(event.at,event.frame)
        self.last_frame=event.frame
        if event.control == 12 then
            if event.released and self.command == event.receipt.sequence then
                self.selection,self.deadline=self.policy:decision(true)
                self.policy:freeze_launch(event.at,self.selection)
                self.released=true
            end
        end
        self.processed=event.sequence
    end
    -- A completed command keeps the choice at its physical release, even if
    -- LT changed later in this callback. A held command follows the policy clock.
    if snapshot.capture.context.valid then
        self:sample(snapshot.capture.at,snapshot.capture.context)
        self.last_frame=snapshot.capture.context
    end
    if not self.released then self.selection,self.deadline=self.policy:decision(self.command ~= nil) end
    -- A fixed native recipe (such as rail pop) has no script decision
    -- dependency. Reading its original A edges must not try to reselect it.
    if not self.command or status.gesture_press ~= self.command or status.decision_dependency=="0"
        or (status.gesture_delivery ~= "awaiting" and status.gesture_delivery ~= "holding"
            and status.gesture_delivery ~= "releasing" and status.gesture_delivery ~= "unsupported") then
        return self.selection
    end
    if later(status.decision_dependency,self.processed) then return self.selection end
    local action=if self.selection == "normal" then "ollie"
        elseif self.selection == "nollie" then "nollie" else "unsupported"
    local signature=self.command..":"..action..":"..tostring(self.deadline)..":"..status.decision_dependency
    if self.sent == signature then return self.selection end
    local ok,why=self.decide({press=self.command,release=status.gesture_release,
        through=self.processed,valid_until=self.deadline,action=action})
    if not ok then
        -- Capture may publish a release after status was read. Retry from its
        -- new receipt; never reinstall the program or fabricate a fresh edge.
        if why == "physical selection evidence changed" or why == "native release is already delivered"
            or why == "native action publication pending" then
            return self.selection,why
        end
        return nil,why
    end
    self.sent=signature
    return self.selection
end
return Input
