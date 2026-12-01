-- Fixed Arcade Controls selection policy. Semantic names do not authorize
-- a native actor; admission and physical execution remain separate.
local rows = require("bindings")
local named = {}
for _, row in rows do
    local id = row[1] .. ":" .. row[2] .. ":" .. tostring(row[3])
    assert(named[id] == nil, "duplicate control binding")
    named[id] = row[4]
end
local Selection = {}
function Selection.named(family, direction, presses)
    if type(family) ~= "string" or type(direction) ~= "string" or type(presses) ~= "number"
        or presses < 0 or presses > 4 or presses % 1 ~= 0 then return nil end
    return named[family .. ":" .. direction .. ":" .. tostring(presses)]
end
function Selection.grind(direction, presses, direction_presses, relationship)
    if direction_presses == 2 and presses == 1 then
        if direction == "up" then return "nosebluntslide" end
        if direction == "down" then return "bluntslide" end
        return nil
    end
    if direction_presses ~= 1 then return nil end
    if direction == "none" and presses == 1 then
        if relationship == "parallel" then return "grind_50_50" end
        if relationship == "perpendicular" then return "boardslide_or_lipslide" end
        return nil
    end
    return Selection.named("grind", direction, presses)
end
return Selection
