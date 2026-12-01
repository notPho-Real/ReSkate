local checks = 0
local function check(value, why)
    checks += 1
    assert(value, why)
end
local page
local menu_allowed = true
local function load_plugin()
    local api = {menu = {}}
    function api.menu.page(title, callback)
        assert(menu_allowed, "menu permission denied")
        assert(title == "Arcade Controls" and type(callback) == "function")
        assert(page == nil, "one page per plugin")
        page = callback
    end
    local reskate = table.freeze(api)
    local function require(name)
        assert(name == "catalog")
        return catalog
    end
    -- MAIN
end
local frame, widgets, ids, displayed, names, list_called
local function text(value, maximum)
    check(type(value) == "string" and #value <= maximum, "upstream widget text bound")
end
local function widget(id)
    widgets += 1
    check(widgets <= 128, "bounded page")
    if id then
        check(not ids[id] and #id <= 32, "unique bounded widget IDs")
        ids[id] = true
    end
end
local ui = {}
function ui:tabs(id, choices, value)
    widget(id);check(#choices <= 32, "bounded tabs")
    return frame.tab or value
end
function ui:dropdown(id, label, choices, value)
    widget(id);text(label,60);check(#choices >= 1 and #choices <= 32,"bounded category list")
    return frame.category or value
end
function ui:text(id,label,value,placeholder)
    widget(id);text(label,60);text(placeholder,200)
    return frame.search or value
end
function ui:list(id,label,items,chosen,rows)
    widget(id);text(label,60);list_called = true;names = items
    check(#items >= 1 and #items <= 200,"nonempty bounded trick list")
    check(rows >= 3 and rows <= 12,"bounded visible rows")
    for _, item in items do text(item,80) end
    return frame.pick or chosen
end
function ui:card(title,subtitle) widget();text(title,60);text(subtitle,120);displayed=title end
function ui:info(label,value) widget();text(label,60);text(value,200) end
function ui:note(value) widget();text(value,300) end
function ui:label(value) widget();text(value,300) end
function ui:heading(value) widget();text(value,300) end
local function render(values)
    frame,widgets,ids,displayed,names,list_called = values,0,{},nil,{},false
    page(ui)
end
load_plugin()
check(type(page) == "function","page registered")
render({})
check(not displayed and #names == #catalog,"initial page shows catalog without inventing selection")
for i,trick in catalog do
    render({pick=i})
    check(displayed == trick.name,"every existing catalog entry renders its own recipe")
end
render({search="kIcKfLiP",pick=0})
check(#names > 0 and not displayed,"case insensitive search clears invisible selection")
for _, name in names do check(string.find(string.lower(name),"kickflip",1,true) ~= nil,"filter contains only matches") end
render({search="%",pick=1})
check(not list_called and not displayed,"search is literal and empty results never call list with zero items")
render({search="",category=3,pick=1})
check(displayed ~= nil,"category result selects an entry")
for _, name in names do
    local found=false
    for _, entry in catalog do if entry.name==name and entry.category=="Grab Tricks" then found=true end end
    check(found,"category never leaks another group")
end
render({category=7,pick=1})
check(not list_called and not displayed,"currently empty wall category is explicit")
render({category=1,pick=999})
check(not displayed,"stale out-of-range selection cannot index another entry")
render({tab=2})
check(displayed=="Fixed controller layout","fixed control guide renders")
-- Permission refusal happens before any page is installed; the package has no
-- input, native action, storage, console or physics API in its environment.
page=nil;menu_allowed=false
check(not pcall(load_plugin) and page==nil,"denied menu cannot register")
menu_allowed=true;load_plugin();render({})
check(not displayed,"new plugin instance does not inherit prior selection")
print(tostring(checks).." Luau presentation checks passed")
