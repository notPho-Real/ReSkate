local catalog = require("catalog")
local Program = require("native_program")
local Diagnostic=require("incident_debug")
local Recovery=require("wipeout_recovery")
local diagnostic=Diagnostic.new(reskate)
local recovery=Recovery.new()

local gameplay, startup_error
local pending_enable = false
local reported_failure
local ready, value = pcall(function()
    assert(type(reskate.input.program_prepare)=="function"
        and type(reskate.input.program_clearance)=="function"
        and type(reskate.input.program_air_motion)=="function"
        and type(reskate.input.program_contact_motion)=="function",
        "Install the matching experimental runtime to enable gameplay.")
    return Program.new(reskate.input,reskate.board,reskate.camera,reskate.animation,reskate.skater)
end)
if ready then
    gameplay=value
    gameplay.diagnostic=diagnostic
    gameplay:bind(reskate.on)
    for _,event in {"trick_started","trick_landed","line_broken"} do
        reskate.on(event,function(value) diagnostic:record(event,value) end)
    end
    reskate.on("tick",function()
        local debug_ok,debug_error=pcall(diagnostic.tick,diagnostic,gameplay)
        if not debug_ok then diagnostic.message="Recorder error: "..tostring(debug_error) end
        -- Keep the first ownership/policy refusal in the normal plugin log,
        -- including failures which occur before the page is reopened.
        if gameplay.failure and gameplay.failure~=reported_failure then
            reported_failure=gameplay.failure
            diagnostic:record("controls_stopped",{reason=gameplay.failure,owner=gameplay.last_owner})
            if not gameplay.cleanup_pending then recovery:arm(gameplay.failure,gameplay.last_owner) end
            pcall(diagnostic.save,diagnostic,"automatic controls stop")
            reskate.log("Controls stopped: "..tostring(gameplay.failure),"warn")
        elseif not gameplay.failure then reported_failure=nil end
        local recovering=recovery.armed~=nil
        if not pending_enable and recovering then
            if recovery:ready(reskate.time.now(),reskate.input.allowed(),reskate.skater.control_state(),reskate.input.gamepad(0)) then
                pending_enable=true
            end
        end
        if not pending_enable then return end
        local preparation=reskate.input.program_prepare()
        if preparation=="loading" then
            -- A delayed preparation cannot reuse a previous neutral interval.
            if recovering then
                pending_enable=false
                recovery:arm(gameplay.failure,gameplay.last_owner)
            end
            startup_error="Preparing native controls."
            return
        end
        if preparation~="ready" then
            pending_enable=false
            startup_error="Native controls could not be prepared from the installed game."
            return
        end
        startup_error=nil
        if not reskate.input.allowed() then return end
        pending_enable=false
        local ok,why=gameplay:start(0)
        startup_error=if ok then nil else tostring(why)
        if ok then
            reported_failure=nil
            if recovering then diagnostic:record("wipeout_recovery",{state="controls resumed after neutral ground"}) end
            reskate.log("Controls enabled.","info")
        end
    end)
    reskate.on("level_unloading",function() pending_enable=false;recovery:cancel() end)
    reskate.on("unload",function() pending_enable=false;recovery:cancel() end)
else startup_error=tostring(value) end

local categories = {"All", "Flip Tricks", "Grab Tricks", "Grinds and Slides",
    "Manuals and Reverts", "Footplants", "Wall Tricks", "Flatland", "Special Tricks"}
local contexts = {
    "Airborne", "Riding on the ground", "On the ground or preparing to land",
    "Approaching a compatible rail", "In an established grind",
    "Balancing in a Manual", "Holding Casper", "Landing from a qualified vert air",
}
local tab, category, search, selected = 1, 1, "", nil
local previous_filter, matches, labels = nil, {}, {}

local function refresh_filter()
    local filter = tostring(category) .. ":" .. string.lower(search)
    if filter == previous_filter then return end
    previous_filter, matches, labels = filter, {}, {}
    local needle = string.lower(search)
    for _, trick in catalog do
        if (category == 1 or trick.category == categories[category])
            and string.find(string.lower(trick.name), needle, 1, true) then
            table.insert(matches, trick)
            table.insert(labels, trick.name)
        end
    end
end

local function guide(ui)
    ui:card("Fixed controller layout", "Steam Deck controls")
    ui:info("Riding", "Automatic pushing; use the left stick to steer.")
    ui:info("A", "Hold to crouch; release to Ollie.")
    ui:info("LB / RB", "Prewind on the ground; rotate during flight.")
    ui:info("Right stick", "Camera orbit and follow adjustment.")
    ui:info("LT tap", "Select Nollie setup, then charge and release A.")
    ui:info("LT hold", "Select Pressure setup; native Pressure execution is unavailable.")
    ui:info("X in the air", "Flip. Direction and repeated presses select the existing variations.")
    ui:info("A beside a wall", "Press again during flight to plant, hold briefly and rebound.")
    ui:info("B in the air", "Hold a grab; release B to let go.")
    ui:info("Y near a rail", "Enter a compatible grind or slide.")
    ui:info("Up then Down", "Enter Manual; reverse the sequence for Nose Manual.")
    ui:info("RT while balancing", "Pivot while maintaining balance.")
    ui:info("X then Y in Manual", "Enter Casper. Repeat to return to Manual.")
    ui:info("X then X in Casper", "Casper Flip; continue balancing after the exit.")
    ui:info("LT / RT in Casper", "Rotate while maintaining balance.")
    ui:info("LT / RT in vert", "Fresh flight input: Level Out. Landing input: Revert.")
    ui:note("A held trigger does not become a fresh transfer or landing command.")
    ui:info("RT on ordinary ground", "Tap to Revert while rolling on both trucks.")
    ui:note("Maintain balance as long as you can. Three seconds is a test minimum, not a timeout.")
end

local function trickpedia(ui)
    local next_category = ui:dropdown("category", "Category", categories, category)
    category = math.clamp(next_category, 1, #categories)
    search = ui:text("search", "Search tricks", search, "Type a trick name")
    refresh_filter()
    ui:info("Matching tricks", tostring(#matches))
    if #matches == 0 then
        ui:note("No matching tricks. Try another category or a shorter name.")
        return
    end
    local index = 0
    for i, trick in matches do
        if trick.key == selected then index = i; break end
    end
    local picked = ui:list("tricks", "Tricks", labels, index, 8)
    if picked < 1 or picked > #matches then
        ui:note("Select a trick to see its controller recipe.")
        return
    end
    local trick = matches[picked]
    selected = trick.key
    ui:card(trick.name, trick.category)
    if #trick.bindings == 0 then
        ui:note("No controller recipe is listed for this entry.")
    end
    for i, binding in trick.bindings do
        ui:heading("Recipe " .. tostring(i))
        ui:label(binding.input)
        ui:note(contexts[binding.context + 1])
        if binding.selected_grab then
            ui:note("Requires this grab to be selected in the experimental runtime.")
        end
        if binding.proposed then
            ui:note("Contact and geometry determine the result; this recipe is experimental.")
        end
    end
end

reskate.menu.page("Arcade Controls", function(ui)
    ui:info("Arcade Controls",if gameplay and gameplay.active then "ON"
        elseif recovery.armed then "Recovering" elseif pending_enable then "Close the menu to enable" else "OFF")
    if gameplay then
        if ui:button("gameplay",if gameplay.active or pending_enable or recovery.armed then "Disable" else "Enable") then
            if gameplay.active or pending_enable or recovery.armed then
                recovery:cancel();pending_enable=false;gameplay:stop();startup_error=gameplay.failure
            else pending_enable=true;startup_error=nil end
        end
        if gameplay.failure and not recovery.armed then startup_error=gameplay.failure end
    end
    if recovery.armed then ui:note("Close the menu, get back on your board and release the controls for half a second.") end
    if ui:button("save_incident","Save recent diagnostic (L5 / F8)") then pcall(diagnostic.save,diagnostic,"owner menu marker") end
    if diagnostic.message then ui:note(diagnostic.message) end
    if startup_error then ui:note(string.sub(startup_error,1,280)) end
    tab = ui:tabs("view", {"TRICKPEDIA", "CONTROLS"}, tab)
    if tab == 2 then guide(ui) else trickpedia(ui) end
end)
