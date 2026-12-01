-- Drain original physics intervals for policies whose clocks must not follow
-- client FPS. Missing history invalidates the consumer; it never resubscribes
-- silently or repeats the most recent interval to fill a gap.
local Input={}
Input.__index=Input
local function later(a,b)
    return #a>#b or (#a==#b and a>b)
end
function Input.new(read,cursor)
    assert(type(read)=="function" and type(cursor)=="table",
        "original physics subscription is required")
    return setmetatable({read=read,cursor=table.clone(cursor),last_at=nil,last_step=nil,
        fault=nil},Input)
end
function Input:fail(why)
    self.fault=why
    return nil,why
end
function Input:poll()
    if self.fault then return nil,self.fault end
    local rows={}
    for _=1,8 do
        local page=self.read(self.cursor)
        if not page then return self:fail("native physics ownership was lost") end
        if page.status~="ready" or page.lost~="0" then
            return self:fail("original physics history was lost")
        end
        if page.cursor.session~=self.cursor.session or page.cursor.epoch~=self.cursor.epoch then
            return self:fail("native physics subscription changed")
        end
        local previous=self.cursor.after
        for _,row in page.rows do
            if not later(row.sequence,previous) or not row.context.valid
                or (self.last_at and row.at<self.last_at)
                or (self.last_step and not later(row.context.step,self.last_step))
                or row.seconds~=row.seconds or row.seconds<=0 or row.seconds>.25 then
                return self:fail("original physics interval is invalid")
            end
            previous,self.last_at,self.last_step=row.sequence,row.at,row.context.step
            table.insert(rows,row)
        end
        if previous~=page.cursor.after then return self:fail("native physics cursor does not match its page") end
        self.cursor=table.clone(page.cursor)
        if #page.rows<32 then return rows end
    end
    return rows,nil,true
end
return Input
