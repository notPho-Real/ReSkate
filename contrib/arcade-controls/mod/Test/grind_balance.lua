local Grind=modules.grind_balance
for _,hz in {30,60,120} do
    local g=Grind.new();g:stop()
    local n={valid=true,owner_episode="1",state=403,rail_family=true,airborne=false,step="1"}
    local function sample(i,axis)
        n.step=tostring(i)
        local at=1000+i*1000/hz
        g:sample({context=n,at=at,seconds=1/hz,input={known=true,at=at,left_x=axis or 0}})
        return at
    end
    local at=sample(1)
    assert(g:snapshot(n,at),"native coping entry needs no Y edge")
    for i=2,hz*3 do
        at=sample(i,if g.position+g.velocity*.5>0 then -12000 else 12000)
    end
    assert(g:snapshot(n,at) and not g.failed)
    local before=g.position;g:sample({context=n,at=at,seconds=1/hz})
    assert(g.position==before,"cached native steps cannot integrate twice")
    assert(not g:snapshot(n,at+151),"stale meter cannot linger")
    n.state=201;n.airborne=true;n.rail_family=false;sample(hz*3+1)
    assert(not g:snapshot(n,at),"air exit retires meter")
end
do
    local g=Grind.new();g:stop()
    local n={valid=true,owner_episode="1",state=403,rail_family=true,airborne=false,step="1"}
    g:sample({context=n,at=1000,seconds=1/60,input={known=true,at=1000,left_x=0}})
    g.failed=true
    local calls=0
    local function impact() calls+=1;return true end
    local other=table.clone(n);other.owner_episode="2"
    g:finish_if_needed(other,1000,impact);assert(calls==0)
    g:finish_if_needed(n,1000,impact);g:finish_if_needed(n,1000,impact)
    assert(calls==1,"endpoint is spent once on matching fresh native rail")
end

-- Match retained native stick deadzone, including asymmetric int16 endpoints.
do
    local function value(axis)
        local g=Grind.new();g:stop()
        g:sample({at=1000,seconds=1/60,context={valid=true,rail_family=true,airborne=false,
            state=403,owner_episode="1",step="1"},input={known=true,at=1000,left_x=axis}})
        return g.velocity
    end
    assert(value(0)==value(7849) and value(0)==value(-7849))
    assert(value(32767)>value(0) and value(-32768)<value(0))
end
