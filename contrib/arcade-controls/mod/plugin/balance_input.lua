-- Manual policy consumes original native support receipts. Requested stick
-- pressure is never admission, and a late endpoint cannot cancel a newer input.
local Balance = require("manual_balance")
local Control = require("manual_control")
local Input = {}
Input.__index = Input

function Input.new(hold,finish,parameters,seed)
    assert(type(hold)=="function" and type(finish)=="function",
        "native hold and endpoint services are required")
    return setmetatable({hold=hold,endpoint=finish,model=Balance.new(parameters,seed),
        control=Control.new(),sequence=nil,episode=nil,closed=nil,view=nil},Input)
end

function Input:finish()
    self.model:stop()
    self.control:reset()
    self.sequence,self.episode,self.view=nil,nil,nil
end

function Input:sample(row)
    local receipt=row.balance
    if not receipt or receipt.ended or not receipt.holding then
        self:finish()
        return
    end
    -- Native contact rebound suspends integration without pretending that an
    -- established episode ended. Its previous meter position remains stable.
    if not receipt.supported or receipt.episode=="0" then return end
    if self.closed==receipt.input_sequence and self.closed_episode==receipt.episode then return end
    if self.sequence~=receipt.input_sequence or self.episode~=receipt.episode then
        self:finish()
        if not self.model:begin(receipt.direction>0) then return end
        self.sequence,self.episode=receipt.input_sequence,receipt.episode
    else
        self.model:transfer(receipt.direction>0)
    end
    -- The retained native dynamics path skips an interval whose original
    -- controls were unavailable or sampled later. Missing input is not neutral.
    local original=row.input
    local controls=original and original.controls
    if not original or not original.known or not controls or not controls.available
        or original.at>row.at or row.at-original.at>150 then
        self.view=self.model:snapshot()
        return
    end
    local control=self.control:sample(row,self.model.lean)
    local value=self.model:sample(row.seconds,control)
    self.view=value
    if not value.valid then return "invalid original balance interval" end
    if value.exit~="none" then
        self.closed=receipt.input_sequence;self.closed_episode=receipt.episode
        return nil,{input_sequence=receipt.input_sequence,episode=receipt.episode,
            exit=value.exit}
    end
end

function Input:poll(rows,current,on_sample)
    local endpoint
    for _,row in rows do
        local why,result=self:sample(row)
        if why then return false,why end
        if result then endpoint=result end
        if on_sample then on_sample(row,self:snapshot({balance=row.balance})) end
    end
    local receipt=current and current.balance
    if not receipt then self:finish();return true end
    if endpoint and endpoint.input_sequence==receipt.input_sequence and
        endpoint.episode==receipt.episode and receipt.holding and receipt.supported then
        return self.endpoint(endpoint.exit,{input_sequence=endpoint.input_sequence})
    end
    if self.closed==receipt.input_sequence and self.closed_episode==receipt.episode then
        if receipt.holding or receipt.pending then
            return self.hold("balance",false,{input_sequence=receipt.input_sequence})
        end
        return true
    end
    if receipt.holding or receipt.pending then
        return self.hold("balance",true,{input_sequence=receipt.input_sequence})
    end
    return true
end

function Input:snapshot(current)
    local receipt=current and current.balance
    if not self.view or not receipt or self.sequence~=receipt.input_sequence or
        self.episode~=receipt.episode or receipt.ended or not receipt.holding then return nil end
    local value=table.clone(self.view)
    value.supported=receipt.supported
    value.nose=receipt.direction>0
    value.limit=self.model:display_limit()
    return value
end

return Input
