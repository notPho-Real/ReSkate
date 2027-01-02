#include "plugin_api.h"
#include "plugin_game.h"
#include "Engine/Game/Input/control_edges.h"
#include "Engine/Game/Skater/grab_catalog.h"
#include "lua.h"
#include "lualib.h"
#include <cmath>
#include <algorithm>
#include <charconv>

namespace dingosdk::plugins {
struct ControlProgramApi {
    static unsigned ray_allowance(const Plugin& plugin) {
        const auto remaining=plugin.limits_.raycasts_per_tick-plugin.raycasts_;
        return remaining>0?static_cast<unsigned>(remaining):0;
    }
    static unsigned native_allowance(const Plugin& plugin) {return plugin.native_casts_.remaining();}
    static float ray_metres(const Plugin& plugin) {return std::min(plugin.limits_.raycast_metres,1000.f);}
    static bool account(Plugin& plugin,const control_clearance::Result& receipt,unsigned rays,unsigned casts) {
        if(!receipt.accounting_valid || receipt.rays>rays ||
           !plugin.native_casts_.consume(receipt.native_casts,casts)) {
            plugin.native_casts_.poison();plugin.raycasts_=plugin.limits_.raycasts_per_tick;return false;
        }
        plugin.raycasts_+=static_cast<int>(receipt.rays);
        return true;
    }
    static bool configure_allowed(Plugin& plugin) {
        return within(plugin.services_.now_ms(),plugin.control_second_,plugin.controls_,Plugin::control_budget);
    }
};
namespace {
unsigned integer(lua_State* L,int index,unsigned maximum,const char* what) {
    if(lua_type(L,index)!=LUA_TNUMBER)luaL_error(L,"%s must be an integer",what);
    const double value=lua_tonumber(L,index);
    if(!std::isfinite(value) || value<0 || value>maximum || value!=std::floor(value))
        luaL_error(L,"%s is outside its supported integer range",what);
    return static_cast<unsigned>(value);
}
unsigned number_field(lua_State* L,int table,const char* name,unsigned maximum,unsigned fallback=0,bool required=false) {
    lua_getfield(L,table,name);
    if(lua_isnil(L,-1) && !required){lua_pop(L,1);return fallback;}
    const auto value=integer(L,-1,maximum,name);lua_pop(L,1);return value;
}
bool boolean_field(lua_State* L,int table,const char* name,bool fallback=false) {
    lua_getfield(L,table,name);
    if(lua_isnil(L,-1)){lua_pop(L,1);return fallback;}
    luaL_checktype(L,-1,LUA_TBOOLEAN);
    const bool value=lua_toboolean(L,-1)!=0;lua_pop(L,1);return value;
}
std::string text_field(lua_State* L,int table,const char* name) {
    lua_getfield(L,table,name);luaL_checktype(L,-1,LUA_TSTRING);
    std::size_t size{};const char* text=lua_tolstring(L,-1,&size);
    if(!size || size>32 || std::string_view(text,size).find('\0')!=std::string_view::npos)
        luaL_error(L,"%s must be a short symbolic name",name);
    std::string result(text,size);lua_pop(L,1);return result;
}
std::size_t array_size(lua_State* L,int index,std::size_t minimum,std::size_t maximum,const char* what) {
    luaL_checktype(L,index,LUA_TTABLE);
    const auto count=lua_objlen(L,index);
    const auto size=static_cast<std::size_t>(count);
    if(count<0 || size<minimum || size>maximum)luaL_error(L,"%s has an unsupported length",what);
    return size;
}
input::ControlToken token(lua_State* L,int table) {
    luaL_checktype(L,table,LUA_TTABLE);
    const auto source=text_field(L,table,"source"),edge=text_field(L,table,"edge");
    input::ControlToken value;
    if(source=="button")value.source=input::ControlSource::buttons;
    else if(source=="trigger")value.source=input::ControlSource::triggers;
    else if(source=="direction")value.source=input::ControlSource::direction;
    else luaL_error(L,"source is button, trigger or direction");
    if(edge=="press")value.edge=input::ControlEdge::press;
    else if(edge=="release")value.edge=input::ControlEdge::release;
    else luaL_error(L,"edge is press or release");
    value.code=static_cast<std::int16_t>(number_field(L,table,"code",15,0,true));
    return value;
}
int prepare(lua_State* L) {
    auto& plugin=permitted(L,"input.write","reskate.input.program_prepare");
    need(L,plugin,"skater.control","reskate.input.program_prepare");
    const auto state=game_of(plugin).prepare_input_program();
    const char* name=state==Game::InputProgramPreparation::ready?"ready":
        state==Game::InputProgramPreparation::loading?"loading":"unavailable";
    lua_pushstring(L,name);
    return 1;
}
int configure(lua_State* L) {
    auto& plugin=permitted(L,"input.write","reskate.input.program");
    need(L,plugin,"skater.control","reskate.input.program");
    if(lua_isnoneornil(L,1))return result(L,game_of(plugin).configure_input_program(plugin.id(),std::nullopt));
    if(!ControlProgramApi::configure_allowed(plugin))
        return result(L,"asked more than 20 times in a second");
    luaL_checktype(L,1,LUA_TTABLE);
    control_program::Definition definition;
    definition.controller=number_field(L,1,"controller",3);
    definition.capture_buttons=static_cast<std::uint16_t>(number_field(L,1,"capture_buttons",65535));
    definition.capture_triggers=static_cast<std::uint8_t>(number_field(L,1,"capture_triggers",3));
    definition.capture_axes=static_cast<std::uint8_t>(number_field(L,1,"capture_axes",15));
    lua_getfield(L,1,"gates");luaL_checktype(L,-1,LUA_TTABLE);
    const int gates=lua_gettop(L);
    definition.gates={number_field(L,gates,"positive_x",32767,0,true),number_field(L,gates,"negative_x",32768,0,true),
        number_field(L,gates,"positive_y",32767,0,true),number_field(L,gates,"negative_y",32768,0,true),
        number_field(L,gates,"trigger",255,0,true)};
    lua_pop(L,1);
    if(!definition.gates.valid())luaL_error(L,"physical gates must be nonzero");
    lua_getfield(L,1,"axis_projection");
    if(!lua_isnil(L,-1)) {
        luaL_checktype(L,-1,LUA_TTABLE);const int projection=lua_gettop(L);
        const auto axis=text_field(L,projection,"axis");
        if(axis!="x" && axis!="y")luaL_error(L,"projection axis is x or y");
        definition.axis_projection=input::AxisProjection{
            number_field(L,projection,"positive",32767,0,true),
            number_field(L,projection,"negative",32768,0,true),
            number_field(L,projection,"axis_multiplier",16,0,true),
            number_field(L,projection,"cross_multiplier",16,0,true),axis=="x"};
        if(!definition.axis_projection->valid())luaL_error(L,"projection gates must be nonzero");
    }
    lua_pop(L,1);
    lua_getfield(L,1,"balance");
    if(!lua_isnil(L,-1)) {
        need(L,plugin,"input","reskate.input.program");
        need(L,plugin,"skater.read","reskate.input.program");
        luaL_checktype(L,-1,LUA_TTABLE);const int balance=lua_gettop(L);
        definition.balance=skater_control::BalancePolicy{
            number_field(L,balance,"acquisition_ms",2000,0,true),
            number_field(L,balance,"air_request_ms",2000,0,true),
            number_field(L,balance,"airborne_retention_ms",2000,0,true),
            static_cast<std::uint16_t>(number_field(L,balance,"entry_cancel_buttons",65535)),
            static_cast<std::uint16_t>(number_field(L,balance,"cancel_buttons",65535)),
            static_cast<std::uint8_t>(number_field(L,balance,"entry_cancel_triggers",3)),
            static_cast<std::uint8_t>(number_field(L,balance,"cancel_triggers",3)),
            number_field(L,balance,"flight_ms",static_cast<unsigned>(skater_control::BalancePolicy::maximum_flight_ms)),
            number_field(L,balance,"level_ms",1000)};
        if(!definition.balance->valid())luaL_error(L,"balance time bounds must be nonzero, and flight_ms no shorter than air_request_ms");
    }
    lua_pop(L,1);
    lua_getfield(L,1,"support_turn");
    if(!lua_isnil(L,-1)) {
        need(L,plugin,"input","reskate.input.program");
        need(L,plugin,"skater.read","reskate.input.program");
        luaL_checktype(L,-1,LUA_TTABLE);
        const int turn_policy=lua_gettop(L);
        definition.support_turn=skater_control::SupportTurnPolicy{
            number_field(L,turn_policy,"waiting_ms",2000,0,true),
            number_field(L,turn_policy,"publication_ms",150,0,true),
            number_field(L,turn_policy,"direct_control",18,18,false)};
        if(!definition.balance || !definition.support_turn->valid())
            luaL_error(L,"supported turns require bounded turn and balance policies");
    }
    lua_pop(L,1);
    definition.observe_motion=boolean_field(L,1,"observe_motion");
    definition.observe_contacts=boolean_field(L,1,"observe_contacts");
    definition.walk_controls=boolean_field(L,1,"walk_controls");
    definition.stick_push=boolean_field(L,1,"stick_push");
    definition.push_keep_ms=number_field(L,1,"push_keep_ms",control_program::Definition::longest_push_keep_ms);
    if(definition.push_keep_ms && !definition.stick_push)luaL_error(L,"push_keep_ms needs stick_push");
    definition.keep_left_over_grab=boolean_field(L,1,"keep_left_over_grab");
    definition.full_grab_exit=boolean_field(L,1,"full_grab_exit");
    if(definition.walk_controls) {
        need(L,plugin,"input","reskate.input.program");
        need(L,plugin,"skater.read","reskate.input.program");
        if((definition.capture_buttons&0xd300u)!=0xd300u)
            luaL_error(L,"walking controls require A, X, Y and both shoulders");
    }
    if(definition.observe_motion || definition.observe_contacts) {
        need(L,plugin,"input","reskate.input.program");
        need(L,plugin,"skater.read","reskate.input.program");
        need(L,plugin,"events.physics","reskate.input.program");
        need(L,plugin,"events.physics.geometry","reskate.input.program");
    }
    lua_getfield(L,1,"control_order");
    const auto controls=array_size(L,-1,1,18,"control_order");
    for(std::size_t index=1;index<=controls;++index) {
        lua_rawgeti(L,-1,static_cast<int>(index));
        const auto control=integer(L,-1,17,"control_order entry");
        if(control<4)luaL_error(L,"D-pad input uses canonical direction tokens");
        definition.control_order.push_back(control);lua_pop(L,1);
    }
    lua_pop(L,1);
    lua_getfield(L,1,"direction_order");(void)array_size(L,-1,8,8,"direction_order");
    for(unsigned index=0;index<8;++index) {
        lua_rawgeti(L,-1,static_cast<int>(index+1));
        definition.direction_order[index]=static_cast<std::int16_t>(integer(L,-1,9,"direction_order entry"));lua_pop(L,1);
    }
    lua_pop(L,1);
    if(!input::ControlEdges::make(definition.control_order,definition.direction_order,definition.gates.trigger))
        luaL_error(L,"invalid or duplicate physical edge order");
    lua_getfield(L,1,"balance_input");
    if(!lua_isnil(L,-1)) {
        need(L,plugin,"input","reskate.input.program");
        need(L,plugin,"skater.read","reskate.input.program");
        luaL_checktype(L,-1,LUA_TTABLE);const int row=lua_gettop(L);
        control_program::BalanceInputPolicy policy{
            number_field(L,row,"prefix",15,0,true),number_field(L,row,"control",15,0,true),
            number_field(L,row,"window_ms",input::SequenceProgram::maximum_window_ms,0,true),
            number_field(L,row,"cancel_controls",0x3ffffu)};
        const auto declared=[&](unsigned control) {
            return (definition.capture_buttons&(1u<<control)) &&
                std::find(definition.control_order.begin(),definition.control_order.end(),control)!=definition.control_order.end();
        };
        if(!definition.balance || !policy.valid() || !declared(policy.prefix) || !declared(policy.control) ||
           !(definition.balance->cancel_buttons&(1u<<policy.control)))
            luaL_error(L,"balanced input reservation requires captured buttons and an existing support conflict");
        definition.balance_input=policy;
    }
    lua_pop(L,1);
    lua_getfield(L,1,"rail_entry");
    if(!lua_isnil(L,-1)) {
        need(L,plugin,"input","reskate.input.program");
        need(L,plugin,"skater.read","reskate.input.program");
        luaL_checktype(L,-1,LUA_TTABLE);const int row=lua_gettop(L);
        const control_program::RailEntryPolicy policy{
            number_field(L,row,"control",15,0,true),number_field(L,row,"cancel_controls",0x3ffffu,0,true),
            boolean_field(L,row,"require_launch_input"),
            number_field(L,row,"tap_ms",control_program::RailEntryPolicy::longest_tap_ms,0),
            boolean_field(L,row,"late_launch_input"),
            number_field(L,row,"reach_cm",control_program::RailEntryPolicy::longest_reach_cm,0)};
        if(!policy.valid() || !(definition.capture_buttons&(1u<<policy.control)) ||
           std::find(definition.control_order.begin(),definition.control_order.end(),policy.control)==definition.control_order.end())
            luaL_error(L,"rail entry requires a declared captured button and separate conflicting controls");
        definition.rail_entry=policy;
    }
    lua_pop(L,1);
    lua_getfield(L,1,"press_wait");
    if(!lua_isnil(L,-1)) {
        need(L,plugin,"input","reskate.input.program");
        need(L,plugin,"skater.read","reskate.input.program");
        luaL_checktype(L,-1,LUA_TTABLE);const int row=lua_gettop(L);
        constexpr auto longest=control_program::PressWaitPolicy::maximum_ms;
        const control_program::PressWaitPolicy policy{
            number_field(L,row,"jump_ms",longest),number_field(L,row,"air_ms",longest),
            number_field(L,row,"before_takeoff_ms",longest),
            boolean_field(L,row,"during_hold"),boolean_field(L,row,"keep_balance"),
            number_field(L,row,"launch_ms",longest),
            number_field(L,row,"direction_ms",control_program::PressWaitPolicy::maximum_direction_ms)};
        if(!policy.valid())luaL_error(L,"a waiting press needs a time for jumps or for tricks in the air");
        definition.press_wait=policy;
    }
    lua_pop(L,1);
    definition.double_press_ms=number_field(L,1,"double_press_ms",control_program::Definition::longest_double_press_ms);
    if(definition.double_press_ms) {
        need(L,plugin,"input","reskate.input.program");
        need(L,plugin,"skater.read","reskate.input.program");
    }
    lua_getfield(L,1,"air_sticks");
    if(!lua_isnil(L,-1)) {
        need(L,plugin,"input","reskate.input.program");
        need(L,plugin,"skater.read","reskate.input.program");
        const auto count=array_size(L,-1,1,8,"air_sticks");
        std::uint32_t sources{};
        for(std::size_t index=1;index<=count;++index) {
            lua_rawgeti(L,-1,static_cast<int>(index));luaL_checktype(L,-1,LUA_TTABLE);
            const int row=lua_gettop(L);control_program::AirStickBinding binding;
            binding.control=number_field(L,row,"control",15,0,true);
            const auto axis=[&](const char* name) {
                lua_getfield(L,row,name);
                if(lua_type(L,-1)!=LUA_TNUMBER)luaL_error(L,"stick axis must be an integer");
                const auto value=lua_tonumber(L,-1);lua_pop(L,1);
                if(!std::isfinite(value) || value<-32768 || value>32767 || value!=std::floor(value))
                    luaL_error(L,"stick axis is outside its native integer range");
                return static_cast<std::int16_t>(value);
            };
            binding.x=axis("x");binding.y=axis("y");
            lua_getfield(L,row,"prepare_control");
            if(!lua_isnil(L,-1))binding.prepare_control=integer(L,-1,15,"prepare_control");
            lua_pop(L,1);
            binding.preparation_ms=number_field(L,row,"preparation_ms",500);
            binding.neutral_delay_ms=number_field(L,row,"neutral_delay_ms",2000);
            binding.cancel_controls=number_field(L,row,"cancel_controls",0x3ffffu);
            const auto declared=[&](unsigned control) {
                return (definition.capture_buttons&(1u<<control)) &&
                    std::find(definition.control_order.begin(),definition.control_order.end(),control)!=definition.control_order.end();
            };
            if(!binding.valid() || !declared(binding.control) || (sources&(1u<<binding.control)) ||
               (binding.prepare_control && !declared(*binding.prepare_control)))
                luaL_error(L,"held stick bindings require distinct captured original buttons and bounded preparation");
            sources|=1u<<binding.control;
            definition.air_sticks.push_back(binding);lua_pop(L,1);
        }
    }
    lua_pop(L,1);
    lua_getfield(L,1,"rules");
    const auto rules=array_size(L,-1,1,input::SequenceProgram::maximum_rules,"rules");
    std::array<input::SequenceProgram::Rule,input::SequenceProgram::maximum_rules> patterns{};
    for(std::size_t index=0;index<rules;++index) {
        lua_rawgeti(L,-1,static_cast<int>(index+1));luaL_checktype(L,-1,LUA_TTABLE);
        const int row=lua_gettop(L);control_program::Rule rule;
        const auto action=text_field(L,row,"action"),context=text_field(L,row,"context");
        if(const auto flip=control_program::flip_action(action))rule.action=*flip;
        else if(action=="move") {
            need(L,plugin,"input","reskate.input.program");
            need(L,plugin,"skater.read","reskate.input.program");
            const auto* move=moves::find(text_field(L,row,"move"));
            if(!move)luaL_error(L,"unsupported move");
            rule.action=control_program::Action::move;rule.move=move->id;
        }
        else if(action=="rail_align")rule.action=control_program::Action::rail_align;
        else if(action=="rail_nose")rule.action=control_program::Action::rail_nose;
        else if(action=="rail_tail")rule.action=control_program::Action::rail_tail;
        else if(action=="grab") {
            rule.action=control_program::Action::grab;
            rule.grab=text_field(L,row,"grab");
            if(!skater_actions::grabs::find(rule.grab))luaL_error(L,"unsupported native grab");
        }
        else if(action=="ollie")rule.action=control_program::Action::ollie;
        else if(action=="nollie")rule.action=control_program::Action::nollie;
        else if(action=="select_held")rule.action=control_program::Action::select_held;
        else if(action=="balance_rear")rule.action=control_program::Action::balance_rear;
        else if(action=="balance_front")rule.action=control_program::Action::balance_front;
        else if(action=="balance_turn_frontside")rule.action=control_program::Action::balance_turn_frontside;
        else if(action=="balance_turn_backside")rule.action=control_program::Action::balance_turn_backside;
        else luaL_error(L,"unsupported native action");
        if(context=="airborne")rule.pattern.required_tags=1;
        else if(context=="grounded")rule.pattern.required_tags=2;
        else if(context=="rail")rule.pattern.required_tags=4;
        else if(context=="balanced") {
            need(L,plugin,"input","reskate.input.program");
            need(L,plugin,"skater.read","reskate.input.program");
            rule.pattern.required_tags=8;
        } else luaL_error(L,"context is airborne, grounded, rail or balanced");
        if(boolean_field(L,row,"exclude_balanced")) {
            if(context!="grounded")luaL_error(L,"exclude_balanced applies only to a grounded rule");
            need(L,plugin,"input","reskate.input.program");
            need(L,plugin,"skater.read","reskate.input.program");
            rule.pattern.forbidden_tags|=8;
        }
        lua_getfield(L,row,"direction");
        if(!lua_isnil(L,-1)) {
            const auto direction=integer(L,-1,9,"terminal direction");
            if(direction==5)luaL_error(L,"terminal direction is zero or a direction code");
            rule.direction=static_cast<std::int16_t>(direction);
        }
        lua_pop(L,1);
        lua_getfield(L,row,"modifier");
        if(!lua_isnil(L,-1)) {
            const auto button=integer(L,-1,15,"modifier button");
            if(button<4 || !(definition.capture_buttons&(1u<<button)) ||
               (!control_program::flip_identity(rule.action) && rule.action!=control_program::Action::move))
                luaL_error(L,"a flip modifier requires a captured button");
            rule.modifier=static_cast<unsigned>(button);
        }
        lua_pop(L,1);
        lua_getfield(L,row,"upgrade");
        if(!lua_isnil(L,-1)) {
            rule.upgrade=control_program::flip_action(text_field(L,row,"upgrade"));
            rule.upgrade_ms=number_field(L,row,"upgrade_ms",500,0,true);
            if(!rule.upgrade || !rule.upgrade_ms || !definition.press_wait || !control_program::flip_identity(rule.action))
                luaL_error(L,"a second press needs two flips, a short time and waiting presses");
        }
        lua_pop(L,1);
        rule.wait_ms=number_field(L,row,"wait_ms",moves::PlantInput::longest_wait_ms);
        if(rule.wait_ms && (rule.action!=control_program::Action::move || moves::find(rule.move)->kind!=moves::Kind::plant))
            luaL_error(L,"only a plant waits for the game");
        rule.after_release=boolean_field(L,row,"after_release");
        rule.pressed_again=boolean_field(L,row,"pressed_again");
        if(rule.pressed_again && (!definition.double_press_ms || context!="airborne"))
            luaL_error(L,"pressed_again needs double_press_ms and an airborne rule");
        rule.cancel_controls=number_field(L,row,"cancel_controls",0x3ffffu);
        rule.repeat_limit=number_field(L,row,"repeat_limit",3,1);
        rule.repeat_ms=number_field(L,row,"repeat_ms",input::SequenceProgram::maximum_window_ms);
        if(!rule.repeat_limit || (rule.repeat_limit>1 &&
           ((rule.action!=control_program::Action::kickflip && rule.action!=control_program::Action::heelflip) || !rule.repeat_ms)) ||
           (rule.repeat_limit==1 && rule.repeat_ms))luaL_error(L,"invalid native repeat policy");
        rule.decision_controls=number_field(L,row,"decision_controls",0x3ffffu);
        rule.pattern.priority=static_cast<std::uint16_t>(number_field(L,row,"priority",65535));
        rule.pattern.window_ms=number_field(L,row,"window_ms",input::SequenceProgram::maximum_window_ms,0,true);
        rule.pattern.allow_intervening=boolean_field(L,row,"allow_intervening",true);
        rule.pattern.simultaneous=boolean_field(L,row,"simultaneous");
        rule.pattern.inclusive_boundary=boolean_field(L,row,"inclusive_boundary");
        rule.pattern.opposed_axis=boolean_field(L,row,"opposed_axis");
        lua_getfield(L,row,"steps");
        const auto count=array_size(L,-1,1,input::SequenceProgram::maximum_steps,"steps");
        rule.pattern.count=static_cast<std::uint8_t>(count);
        for(std::size_t step=0;step<count;++step) {
            lua_rawgeti(L,-1,static_cast<int>(step+1));
            rule.pattern.steps[step]=token(L,lua_gettop(L));lua_pop(L,1);
        }
        lua_pop(L,1);
        rule.pattern.command=static_cast<std::uint32_t>(index+1);
        patterns[index]=rule.pattern;definition.rules.push_back(rule);
        lua_pop(L,1);
    }
    lua_pop(L,1);
    if(!input::SequenceProgram::make(std::span(patterns).first(rules)))luaL_error(L,"invalid physical input sequence");
    for(const auto& binding:definition.air_sticks)
        for(const auto& rule:definition.rules)
            // A held stick turns a flight, so a move on the ground can share its button.
            for(std::size_t i=0;i<rule.pattern.count && !(rule.action==control_program::Action::move && rule.pattern.required_tags==2);++i)
                if(rule.pattern.steps[i].source==input::ControlSource::buttons &&
                   rule.pattern.steps[i].code==static_cast<std::int16_t>(binding.control))
                    luaL_error(L,"a held stick source cannot also select another action");
    return result(L,game_of(plugin).configure_input_program(plugin.id(),std::move(definition)));
}
void identity(lua_State* L,const char* name,std::uint64_t value) {
    const auto text=std::to_string(value);lua_pushlstring(L,text.data(),text.size());lua_setfield(L,-2,name);
}
void balance_receipt(lua_State* L,const skater_control::BalanceReceipt& value) {
    lua_createtable(L,0,10);
    field_bool(L,"pending",value.pending);field_bool(L,"holding",value.holding);field_bool(L,"releasing",value.releasing);
    field_bool(L,"supported",value.supported);field_bool(L,"airborne",value.airborne);field_bool(L,"ended",value.ended);
    field_number(L,"direction",value.direction);field_number(L,"recognized_at",static_cast<double>(value.recognized_at));
    identity(L,"input_sequence",value.input_sequence);identity(L,"episode",value.episode);
    identity(L,"integration_step",value.integration_step);
    const auto& turn=value.turn;
    using Episode=skater_control::BalanceEpisode;
    const char* state="inactive";
    switch(turn.status) {
    case Episode::PivotStatus::tracking:state="tracking";break;
    case Episode::PivotStatus::rejected:state="rejected";break;
    case Episode::PivotStatus::observed:state="observed";break;
    default:break;
    }
    const char* rejection="none";
    switch(turn.rejection) {
    case Episode::PivotRejection::identity:rejection="identity";break;
    case Episode::PivotRejection::motion:rejection="motion";break;
    case Episode::PivotRejection::support:rejection="support";break;
    case Episode::PivotRejection::sampling:rejection="sampling";break;
    case Episode::PivotRejection::rotation:rejection="rotation";break;
    case Episode::PivotRejection::successor:rejection="successor";break;
    default:break;
    }
    lua_createtable(L,0,9);
    lua_pushstring(L,state);lua_setfield(L,-2,"status");
    lua_pushstring(L,rejection);lua_setfield(L,-2,"rejection");
    identity(L,"transition",turn.transition);identity(L,"episode",turn.episode);
    identity(L,"completed_step",turn.completed_step);
    field_number(L,"started_at",static_cast<double>(turn.started_at));
    field_number(L,"completed_at",static_cast<double>(turn.completed_at));
    field_number(L,"board_radians",turn.board_radians);field_number(L,"body_radians",turn.body_radians);
    lua_setfield(L,-2,"turn");
}
void native_frame(lua_State* L,const skater_control::Frame& frame) {
    lua_createtable(L,0,20);
    field_bool(L,"valid",frame.valid);
    identity(L,"owner_episode",frame.owner_generation);
    identity(L,"contact_revision",frame.contact_generation);
    identity(L,"action_revision",frame.action_generation);
    identity(L,"mode_revision",frame.mode_generation);
    identity(L,"flip_wait_revision",frame.flip_wait_generation);
    // A selection generation is correlation evidence, never an action handle.
    const bool selection_known=frame.valid && frame.flip_known && frame.selection_object &&
        frame.selection_generation;
    identity(L,"selection_revision",selection_known?frame.selection_generation:0);
    field_bool(L,"flip_known",frame.valid && frame.flip_known);
    if(frame.valid && frame.flip_known)field_number(L,"flip_id",frame.flip_id);
    identity(L,"step",frame.physics_step);
    identity(L,"airborne_episode",frame.airborne_episode);
    identity(L,"air_departure",frame.air_departure);
    field_bool(L,"airborne_started_known",frame.valid && frame.airborne_started_known);
    if(frame.valid && frame.airborne_started_known)
        field_number(L,"airborne_started_at",static_cast<double>(frame.airborne_started_at));
    field_number(L,"sampled_at",static_cast<double>(frame.sampled_at));
    field_number(L,"state",frame.state);field_number(L,"mode",frame.mode);
    field_number(L,"contacts",frame.contacts);field_number(L,"request_flags",frame.stance_and_push);
    field_bool(L,"airborne",frame.airborne);field_bool(L,"rail_family",frame.rail_family);
}
void captured_input(lua_State* L,const control_program::Capture& value) {
    lua_createtable(L,0,10);
    field_bool(L,"known",value.known);
    field_bool(L,"push_permitted",value.push_permitted);
    field_number(L,"at",static_cast<double>(value.at));
    field_number(L,"buttons",value.pad.buttons);
    field_number(L,"left_x",value.pad.left_x);field_number(L,"left_y",value.pad.left_y);
    field_number(L,"right_x",value.pad.right_x);field_number(L,"right_y",value.pad.right_y);
    field_number(L,"left_trigger",value.pad.left_trigger);
    field_number(L,"right_trigger",value.pad.right_trigger);
    native_frame(L,value.origin);lua_setfield(L,-2,"context");
    lua_createtable(L,0,6);
    field_bool(L,"available",value.controls.available);
    field_number(L,"buttons",value.controls.buttons);
    field_number(L,"stick_buttons",value.controls.stick_buttons);
    field_number(L,"pad_buttons",value.controls.pad_buttons);
    field_number(L,"triggers",value.controls.triggers);
    field_number(L,"direction",value.controls.direction);
    lua_setfield(L,-2,"controls");
}
int press(lua_State* L) {
    auto& plugin=permitted(L,"input.write","reskate.input.program_press");
    need(L,plugin,"skater.control","reskate.input.program_press");
    need(L,plugin,"input","reskate.input.program_press");
    need(L,plugin,"skater.read","reskate.input.program_press");
    const auto control=integer(L,1,17,"physical control");
    const bool next=lua_type(L,2)==LUA_TTABLE;
    const bool claim=!next && !lua_isnoneornil(L,2);
    std::uint64_t sequence{};
    if(claim || next) {
        if(next)lua_getfield(L,2,"after");
        const int index=next?lua_gettop(L):2;
        luaL_checktype(L,index,LUA_TSTRING);
        std::size_t size{};const auto* text=lua_tolstring(L,index,&size);
        if(!size || size>20 || (text[0]=='0' && (claim || size!=1)))
            luaL_argerror(L,2,"an exact decimal press identity");
        const auto parsed=std::from_chars(text,text+size,sequence);
        if(parsed.ec!=std::errc{} || parsed.ptr!=text+size || (claim && !sequence))
            luaL_argerror(L,2,"an exact decimal press identity");
        if(next)lua_pop(L,1);
    }
    const auto value=game_of(plugin).input_program_press(plugin.id(),control,sequence,claim,next);
    if(!value){lua_pushnil(L);return 1;}
    lua_createtable(L,0,9);
    identity(L,"sequence",value->sequence);identity(L,"release_sequence",value->release_sequence);
    identity(L,"cursor",value->cursor);identity(L,"tail",value->tail);field_bool(L,"lost",value->lost);
    field_number(L,"at",static_cast<double>(value->at));
    field_number(L,"release_at",static_cast<double>(value->release_at));
    field_number(L,"observed_at",static_cast<double>(value->observed_at));
    field_number(L,"control",control);identity(L,"balance_episode",value->balance_episode);
    field_number(L,"direction",value->direction);
    field_bool(L,"released",value->released);field_bool(L,"claimed",value->claimed);field_bool(L,"turned",value->turned);
    field_bool(L,"direct_candidate",value->direct_candidate);
    if(value->push_lease_owner)identity(L,"push_lease_owner",value->push_lease_owner);
    native_frame(L,value->origin);lua_setfield(L,-2,"origin");
    native_frame(L,value->current);lua_setfield(L,-2,"current");
    if(value->landing_truck.valid) {
        native_frame(L,value->landing_truck);lua_setfield(L,-2,"landing_truck");
    }
    native_frame(L,value->release_origin);lua_setfield(L,-2,"release_origin");
    captured_input(L,value->capture);
    lua_setfield(L,-2,"capture");
    return 1;
}
std::uint64_t exact_field(lua_State* L,int table,const char* name,bool nonzero=false) {
    lua_getfield(L,table,name);luaL_checktype(L,-1,LUA_TSTRING);
    std::size_t size{};const auto* text=lua_tolstring(L,-1,&size);
    std::uint64_t value{};
    if(!size || size>20 || (text[0]=='0' && size!=1))luaL_error(L,"%s must be an exact decimal identity",name);
    const auto parsed=std::from_chars(text,text+size,value);
    if(parsed.ec!=std::errc{} || parsed.ptr!=text+size || (nonzero && !value))
        luaL_error(L,"%s must be an exact decimal identity",name);
    lua_pop(L,1);return value;
}
int decide(lua_State* L) {
    auto& plugin=permitted(L,"input.write","reskate.input.program_decide");
    need(L,plugin,"skater.control","reskate.input.program_decide");
    need(L,plugin,"input","reskate.input.program_decide");
    need(L,plugin,"skater.read","reskate.input.program_decide");
    if(!ControlProgramApi::configure_allowed(plugin))return result(L,"asked more than 20 times in a second");
    luaL_checktype(L,1,LUA_TTABLE);
    control_program::Decision decision;
    decision.press=exact_field(L,1,"press",true);decision.release=exact_field(L,1,"release");
    decision.through=exact_field(L,1,"through",true);
    lua_getfield(L,1,"valid_until");
    if(!lua_isnil(L,-1)) {
        luaL_checktype(L,-1,LUA_TNUMBER);const auto at=lua_tonumber(L,-1);
        if(!std::isfinite(at) || at<0 || at>9007199254740991.0 || at!=std::floor(at))
            luaL_error(L,"valid_until must be an exact nonnegative millisecond timestamp");
        decision.valid_until=static_cast<std::uint64_t>(at);
    }
    lua_pop(L,1);
    const auto action=text_field(L,1,"action");
    if(action=="ollie")decision.action=control_program::Action::ollie;
    else if(action=="nollie")decision.action=control_program::Action::nollie;
    else if(action!="unsupported")luaL_error(L,"held selection is ollie, nollie or unsupported");
    return result(L,game_of(plugin).decide_input_program(plugin.id(),decision));
}
void motion_sample(lua_State* L,const control_program::MotionSample& sample) {
    lua_createtable(L,0,5);field_bool(L,"known",sample.known);
    if(!sample.known)return;
    const auto vector=[&](const char* name,const std::array<float,3>& values) {
        lua_createtable(L,3,0);
        for(int i=0;i<3;++i){lua_pushnumber(L,values[static_cast<std::size_t>(i)]);lua_rawseti(L,-2,i+1);}
        lua_setfield(L,-2,name);
    };
    vector("board_position",sample.board_position);vector("board_up",sample.board_up);
    vector("board_forward",sample.board_forward);vector("velocity",sample.velocity);
    field_bool(L,"root_known",sample.root_known);
    if(sample.root_known)vector("root_position",sample.root_position);
}
void contact_sample(lua_State* L,const skater_control::ContactSample& sample) {
    lua_createtable(L,0,7);field_bool(L,"known",sample.known);
    if(!sample.known)return;
    identity(L,"publication",sample.publication);field_number(L,"sampled_at",static_cast<double>(sample.sampled_at));
    field_number(L,"seconds",sample.seconds);field_number(L,"state",sample.state);
    field_number(L,"state_after",sample.state_after);
    for(const auto& [name,values]:{std::pair{"velocity_before",sample.velocity_before},
                                  std::pair{"velocity_after",sample.velocity_after}}) {
        lua_createtable(L,3,0);
        for(int axis=0;axis<3;++axis){lua_pushnumber(L,values[static_cast<std::size_t>(axis)]);lua_rawseti(L,-2,axis+1);}
        lua_setfield(L,-2,name);
    }
    const auto material=sample.material_label();
    if(!material.empty()){lua_pushlstring(L,material.data(),material.size());lua_setfield(L,-2,"support_material");}
    lua_createtable(L,static_cast<int>(sample.count),0);
    for(std::size_t i=0;i<std::min(sample.count,sample.contacts.size());++i) {
        const auto& contact=sample.contacts[i];lua_createtable(L,0,15);
        const auto vector=[&](const char* name,const std::array<float,3>& value) {
            lua_createtable(L,3,0);
            for(int n=0;n<3;++n){lua_pushnumber(L,value[static_cast<std::size_t>(n)]);lua_rawseti(L,-2,n+1);}
            lua_setfield(L,-2,name);
        };
        vector("point",contact.point);vector("normal",contact.normal);
        field_number(L,"bone",contact.bone);field_number(L,"kind",contact.kind);
        field_number(L,"categories",contact.categories);field_number(L,"packed_material",contact.packed_material);
        field_bool(L,"identity_valid",contact.identity_valid);field_bool(L,"static_body",contact.static_body);
        field_bool(L,"categories_known",contact.categories_known);field_bool(L,"owner_known",contact.owner_known);
        field_number(L,"world_group",contact.world_group);field_number(L,"shape_group",contact.shape_group);
        field_number(L,"body_group",contact.body_group);field_number(L,"owner_group",contact.owner_group);
        identity(L,"surface_revision",contact.identity_valid && contact.static_body && contact.owner_known
            ?contact.surface_revision:0);
        lua_rawseti(L,-2,static_cast<int>(i+1));
    }
    lua_setfield(L,-2,"records");
}
void motion_publication(lua_State* L,const control_program::PublicationSample& value) {
    lua_createtable(L,0,9);field_bool(L,"known",value.known);
    if(!value.known)return;
    field_number(L,"at",static_cast<double>(value.at));
    field_number(L,"state",value.state);field_number(L,"mode",value.mode);
    field_number(L,"contacts",value.contacts);field_number(L,"request_flags",value.request_flags);
    field_number(L,"mismatches",value.mismatches);
    motion_sample(L,value.motion);lua_setfield(L,-2,"motion");
    contact_sample(L,value.support);lua_setfield(L,-2,"support");
}
void step_cursor(lua_State* L,const control_program::StepCursor& value) {
    lua_createtable(L,0,3);
    identity(L,"session",value.session);identity(L,"epoch",value.epoch);identity(L,"after",value.after);
}
int steps(lua_State* L) {
    auto& plugin=permitted(L,"input.write","reskate.input.program_steps");
    need(L,plugin,"skater.control","reskate.input.program_steps");
    need(L,plugin,"input","reskate.input.program_steps");
    need(L,plugin,"skater.read","reskate.input.program_steps");
    std::optional<control_program::StepCursor> cursor;
    if(!lua_isnoneornil(L,1)) {
        luaL_checktype(L,1,LUA_TTABLE);
        cursor=control_program::StepCursor{exact_field(L,1,"session",true),exact_field(L,1,"epoch",true),
            exact_field(L,1,"after")};
    }
    const auto value=game_of(plugin).input_program_steps(plugin.id(),cursor);
    if(!value){lua_pushnil(L);return 1;}
    lua_createtable(L,0,4);
    constexpr const char* states[]{"baseline","ready","reset","ahead"};
    lua_pushstring(L,states[static_cast<unsigned>(value->state)]);lua_setfield(L,-2,"status");
    step_cursor(L,value->cursor);lua_setfield(L,-2,"cursor");
    identity(L,"lost",value->lost);
    lua_createtable(L,static_cast<int>(value->count),0);
    for(std::size_t index=0;index<value->count;++index) {
        const auto& row=value->rows[index];
        lua_createtable(L,0,5);
        identity(L,"sequence",row.sequence);field_number(L,"at",static_cast<double>(row.at));
        field_number(L,"seconds",row.seconds);
        native_frame(L,row.frame);lua_setfield(L,-2,"context");
        if(row.rail_flip>=0)field_number(L,"rail_flip",row.rail_flip);
        if(row.air_flip>=0)field_number(L,"air_flip",row.air_flip);
        if(row.air_grab) {
            field_number(L,"air_grab",row.air_grab);
            if(row.air_grab_sequence)identity(L,"air_grab_sequence",row.air_grab_sequence);
        }
        if(row.landing_grab && row.landing_grab_sequence) {
            field_number(L,"landing_grab",row.landing_grab);
            identity(L,"landing_grab_sequence",row.landing_grab_sequence);
            field_number(L,"landing_grab_at",static_cast<double>(row.landing_grab_at));
        }
        if(row.walk_runout)field_bool(L,"walk_runout",true);
        if(row.walk_wipeout)field_bool(L,"walk_wipeout",true);
        if(row.rail_x_edges[0]) {
            lua_createtable(L,4,0);
            int edge_slot=0;
            for(const auto edge_at:row.rail_x_edges) {
                if(!edge_at)break;
                lua_pushnumber(L,static_cast<double>(edge_at));
                ++edge_slot;
                lua_rawseti(L,-2,edge_slot);
            }
            lua_setfield(L,-2,"rail_x_edges");
        }
        if(row.rail_input_at) {
            field_number(L,"rail_input_at",static_cast<double>(row.rail_input_at));
            if(row.rail_input_context.valid) {
                native_frame(L,row.rail_input_context);lua_setfield(L,-2,"rail_input_context");
            }
        }
#if defined(DINGOSDK_DEV_TOOLS)
        const auto& probe=row.rail_input_probe;
        if(probe.reason) {
            lua_createtable(L,0,10);
            lua_pushstring(L,probe.reason);lua_setfield(L,-2,"reason");
            field_number(L,"at",static_cast<double>(probe.at));
            identity(L,"step",probe.step);
            field_number(L,"press_at",static_cast<double>(probe.press_at));
            identity(L,"sequence",probe.sequence);
            field_number(L,"buttons",probe.buttons);field_number(L,"triggers",probe.triggers);
            field_number(L,"mismatches",probe.mismatches);field_number(L,"live_contacts",probe.live_contacts);
            field_bool(L,"from_neutral",probe.from_neutral);
            if(probe.push_gap) {
                field_number(L,"live_state",probe.live_state);
                field_number(L,"live_mode",probe.live_mode);
                field_number(L,"live_stance_and_push",probe.live_stance_and_push);
            }
            lua_setfield(L,-2,"rail_input_probe");
        }
#endif
        captured_input(L,row.input);lua_setfield(L,-2,"input");
        balance_receipt(L,row.balance);lua_setfield(L,-2,"balance");
        if(plugin.has("events.physics") && plugin.has("events.physics.geometry")) {
            motion_sample(L,row.motion);lua_setfield(L,-2,"motion");
            contact_sample(L,row.contacts);lua_setfield(L,-2,"contacts");
            motion_publication(L,row.publication);lua_setfield(L,-2,"publication");
        }
        lua_rawseti(L,-2,static_cast<int>(index+1));
    }
    lua_setfield(L,-2,"rows");return 1;
}
int clearance(lua_State* L) {
    auto& plugin=permitted(L,"input.write","reskate.input.program_clearance");
    need(L,plugin,"skater.control","reskate.input.program_clearance");
    need(L,plugin,"input","reskate.input.program_clearance");
    need(L,plugin,"skater.read","reskate.input.program_clearance");
    need(L,plugin,"world.raycast","reskate.input.program_clearance");
    need(L,plugin,"world.physics.observe","reskate.input.program_clearance");
    control_clearance::Request request;
    using Operation=control_clearance::Request::Operation;
    if(!lua_isnoneornil(L,1)) {
        luaL_checktype(L,1,LUA_TTABLE);
        const auto operation=text_field(L,1,"operation");
        if(operation=="begin") {
            request.operation=Operation::begin;
            request.session=exact_field(L,1,"session",true);
            request.epoch=exact_field(L,1,"epoch",true);
            request.sequence=exact_field(L,1,"sequence",true);
            request.step=exact_field(L,1,"step",true);
            request.control=number_field(L,1,"control",17,0,true);
            lua_getfield(L,1,"valid_until");luaL_checktype(L,-1,LUA_TNUMBER);
            const auto until=lua_tonumber(L,-1);lua_pop(L,1);
            if(!std::isfinite(until) || until<=0 || until>9007199254740991.0 || until!=std::floor(until))
                luaL_error(L,"valid_until must be an exact positive millisecond timestamp");
            request.valid_until=static_cast<std::uint64_t>(until);
            lua_getfield(L,1,"rays");
            const auto count=array_size(L,-1,1,control_clearance::maximum_rays,"clearance rays");
            request.rays.resize(count);
            const auto metres=ControlProgramApi::ray_metres(plugin);
            if(!std::isfinite(metres) || metres<=0)luaL_error(L,"ray distance is unavailable");
            const auto coordinates=[&](std::array<float,3>& out,const char* what) {
                for(int axis=0;axis<3;++axis) {
                    lua_rawgeti(L,-1,axis+1);luaL_checktype(L,-1,LUA_TNUMBER);
                    const auto value=lua_tonumber(L,-1);lua_pop(L,1);
                    if(!std::isfinite(value) || std::abs(value)>100000)luaL_error(L,"%s is out of range",what);
                    out[static_cast<unsigned>(axis)]=static_cast<float>(value);
                }
            };
            lua_getfield(L,1,"landing");
            if(!lua_isnil(L,-1)) {
                if(request.control!=17 || metres<.41f || array_size(L,-1,3,3,"landing")!=3)
                    luaL_error(L,"landing requires RT and a three-coordinate probe location");
                coordinates(request.landing.emplace(),"landing");
            }
            lua_pop(L,1);
            // A wall beside the rider, for a surface ride: a point on it and the level
            // way out. The host measures the wall there itself.
            lua_getfield(L,1,"wall");
            if(!lua_isnil(L,-1)) {
                luaL_checktype(L,-1,LUA_TTABLE);
                if(request.landing || request.control>=16 || metres<.25f)luaL_error(L,"wall requires a button and no landing");
                lua_getfield(L,-1,"point");
                array_size(L,-1,3,3,"wall point");
                coordinates(request.landing.emplace(),"wall point");
                lua_pop(L,1);
                lua_getfield(L,-1,"out");
                array_size(L,-1,3,3,"wall direction");
                auto& out=request.wall.emplace();
                coordinates(out,"wall direction");
                lua_pop(L,1);
                if(std::abs(out[1])>.0005f || std::abs(std::hypot(out[0],out[2])-1)>.005f)
                    luaL_error(L,"wall direction must be level and one metre long");
            }
            lua_pop(L,1);
            request.require_lip=boolean_field(L,1,"require_lip");
            if(request.require_lip && (!request.landing || request.wall))
                luaL_error(L,"require_lip needs a landing probe");
            for(std::size_t i=0;i<count;++i) {
                lua_rawgeti(L,-1,static_cast<int>(i+1));luaL_checktype(L,-1,LUA_TTABLE);
                for(const auto name:{"from","to"}) {
                    lua_getfield(L,-1,name);
                    if(array_size(L,-1,3,3,"ray vector")!=3)luaL_error(L,"ray vector requires three coordinates");
                    auto& vector=name==std::string_view("from")?request.rays[i].from:request.rays[i].to;
                    for(int axis=0;axis<3;++axis) {
                        lua_rawgeti(L,-1,axis+1);luaL_checktype(L,-1,LUA_TNUMBER);
                        const auto value=lua_tonumber(L,-1);lua_pop(L,1);
                        if(!std::isfinite(value) || std::abs(value)>100000)luaL_error(L,"ray coordinate is out of range");
                        vector[static_cast<unsigned>(axis)]=static_cast<float>(value);
                    }
                    lua_pop(L,1);
                }
                double length_squared{};
                for(unsigned axis=0;axis<3;++axis) {
                    const double delta=double(request.rays[i].to[axis])-request.rays[i].from[axis];
                    length_squared+=delta*delta;
                }
                if(length_squared<=1e-12 || length_squared>double(metres)*metres)
                    luaL_error(L,"ray must be nonzero and within the configured distance");
                lua_pop(L,1);
            }
            lua_pop(L,1);
        } else if(operation=="poll") {
            request.operation=Operation::poll;request.ticket=exact_field(L,1,"ticket",true);
        } else if(operation!="cancel")luaL_error(L,"clearance operation is begin, poll or cancel");
    }
    const auto rays=ControlProgramApi::ray_allowance(plugin),casts=ControlProgramApi::native_allowance(plugin);
    const auto receipt=game_of(plugin).input_program_clearance(plugin.id(),request,rays,casts);
    using State=control_clearance::State;
    const bool accounted=ControlProgramApi::account(plugin,receipt,rays,casts);
    const bool progress=receipt.state==State::pending || receipt.state==State::clear;
    if(!accounted || (progress && (!receipt.ticket || !receipt.count ||
       receipt.count>control_clearance::maximum_rays || receipt.completed>receipt.count ||
       (receipt.state==State::clear)!=(receipt.completed==receipt.count))) ||
       (!progress && receipt.state!=State::unavailable && receipt.state!=State::cancelled))
        return failed(L,"invalid native clearance receipt");
    if(receipt.state==State::unavailable)return failed(L,"native clearance is unavailable");
    lua_createtable(L,0,6);
    lua_pushstring(L,receipt.state==State::clear?"clear":receipt.state==State::pending?"pending":"cancelled");lua_setfield(L,-2,"status");
    identity(L,"ticket",receipt.ticket);
    field_number(L,"completed",receipt.completed);field_number(L,"count",receipt.count);
    field_number(L,"native_casts",receipt.native_casts);field_number(L,"rays",receipt.rays);
    if(receipt.state==State::clear && receipt.lip) {
        const auto coordinates=[&](const char* key,const std::array<float,3>& values) {
            lua_createtable(L,3,0);
            for(int i=0;i<3;++i){lua_pushnumber(L,values[static_cast<std::size_t>(i)]);lua_rawseti(L,-2,i+1);}
            lua_setfield(L,-2,key);
        };
        coordinates("landing_point",receipt.lip->point);
        coordinates("landing_normal",receipt.lip->normal);
    }
    return 1;
}
float bounded_number(lua_State* L,int table,const char* name,float maximum) {
    lua_getfield(L,table,name);luaL_checktype(L,-1,LUA_TNUMBER);
    const auto value=lua_tonumber(L,-1);lua_pop(L,1);
    if(!std::isfinite(value) || value<0 || value>maximum)luaL_error(L,"%s is outside its native motion range",name);
    return static_cast<float>(value);
}
int air_motion(lua_State* L) {
    constexpr auto api="reskate.input.program_air_motion";
    auto& plugin=permitted(L,"input.write",api);
    for(const auto permission:{"skater.control","input","skater.read","world.raycast","world.physics.observe"})
        need(L,plugin,permission,api);
    Game::InputAirMotion request;
    using Operation=Game::InputAirMotion::Operation;
    if(!lua_isnoneornil(L,1)) {
        luaL_checktype(L,1,LUA_TTABLE);
        const auto operation=text_field(L,1,"operation");
        if(operation=="submit" || operation=="poll") {
            request.operation=operation=="submit"?Operation::submit:Operation::poll;
            request.ticket=exact_field(L,1,"ticket",true);
            if(request.operation==Operation::submit) {
                lua_getfield(L,1,"velocity");
                array_size(L,-1,3,3,"motion velocity");
                for(int axis=0;axis<3;++axis) {
                    lua_rawgeti(L,-1,axis+1);luaL_checktype(L,-1,LUA_TNUMBER);
                    const auto value=lua_tonumber(L,-1);lua_pop(L,1);
                    if(!std::isfinite(value) || std::abs(value)>=1000)luaL_error(L,"motion velocity is out of range");
                    request.velocity[static_cast<unsigned>(axis)]=static_cast<float>(value);
                }
                lua_pop(L,1);
                request.gravity=bounded_number(L,1,"gravity",60);
                request.cancel_controls=number_field(L,1,"cancel_controls",0x3ffff,0,true);
                lua_getfield(L,1,"limits");luaL_checktype(L,-1,LUA_TTABLE);
                const int limits=lua_gettop(L);
                request.limits={bounded_number(L,limits,"elapsed",.15f),bounded_number(L,limits,"cadence",.1f),
                    bounded_number(L,limits,"velocity",100),bounded_number(L,limits,"position",10)};
                lua_pop(L,1);
                lua_getfield(L,1,"guide");
                if(!lua_isnil(L,-1)) {
                    luaL_checktype(L,-1,LUA_TTABLE);
                    const int guide=lua_gettop(L);
                    request.guide={true,bounded_number(L,guide,"lever",1.2f),bounded_number(L,guide,"gap",.5f),
                        bounded_number(L,guide,"settle",.4f),bounded_number(L,guide,"rate",7)};
                    lua_getfield(L,guide,"path");
                    const bool path=!lua_isnil(L,-1);lua_pop(L,1);
                    if(path)request.guide.path=bounded_number(L,guide,"path",1);
                    lua_getfield(L,guide,"brushes");
                    if(!lua_isnil(L,-1)){luaL_checktype(L,-1,LUA_TBOOLEAN);request.guide.brushes=lua_toboolean(L,-1)!=0;}
                    lua_pop(L,1);
                    if(!request.guide.valid())luaL_error(L,"guided transfer is outside its native range");
                }
                lua_pop(L,1);
                lua_getfield(L,1,"ride");
                if(!lua_isnil(L,-1)) {
                    luaL_checktype(L,-1,LUA_TTABLE);
                    const int ride=lua_gettop(L);
                    if(request.guide.on)luaL_error(L,"a motion is either a guided transfer or a ride");
                    lua_getfield(L,ride,"floor");luaL_checktype(L,-1,LUA_TNUMBER);
                    const auto floor=lua_tonumber(L,-1);lua_pop(L,1);
                    if(!std::isfinite(floor) || std::abs(floor)>100000)luaL_error(L,"ride floor is out of range");
                    request.ride={true,bounded_number(L,ride,"lever",1.2f),bounded_number(L,ride,"gap",.5f),
                        bounded_number(L,ride,"lean",1.5708f),bounded_number(L,ride,"rate",9),
                        bounded_number(L,ride,"length",40),static_cast<float>(floor),
                        number_field(L,ride,"ms",3000,0,true),boolean_field(L,ride,"leave"),boolean_field(L,ride,"free")};
                    if(!request.ride.valid() || request.gravity<3)luaL_error(L,"surface ride is outside its native range");
                }
                lua_pop(L,1);
                if(!ControlProgramApi::configure_allowed(plugin))return failed(L,"asked more than 20 times in a second");
            }
        } else if(operation=="rollout") {
            request.operation=Operation::rollout;
            request.ticket=exact_field(L,1,"ticket",true);
            request.landing=exact_field(L,1,"step",true);
            lua_getfield(L,1,"normal");
            array_size(L,-1,3,3,"landing normal");
            double length_squared=0;
            for(int axis=0;axis<3;++axis) {
                lua_rawgeti(L,-1,axis+1);luaL_checktype(L,-1,LUA_TNUMBER);
                const auto value=lua_tonumber(L,-1);lua_pop(L,1);
                length_squared+=value*value;
                request.normal[static_cast<unsigned>(axis)]=static_cast<float>(value);
            }
            lua_pop(L,1);
            if(!(std::abs(length_squared-1)<.02 && request.normal[1]>=-.00001f && request.normal[1]<=.98f))
                luaL_error(L,"rollout needs a unit transition normal");
            if(!ControlProgramApi::configure_allowed(plugin))return failed(L,"asked more than 20 times in a second");
        } else if(operation!="cancel")luaL_error(L,"motion operation is submit, poll, rollout or cancel");
    }
    const auto receipt=game_of(plugin).input_air_motion(plugin.id(),request);
    if(!receipt)return failed(L,"owned native motion is unavailable");
    using State=control_program::AirMotionReceipt::State;
    const auto state=static_cast<unsigned>(receipt->state);
    constexpr const char* names[]{"none","pending","submitted","refused","trajectory_submitted"};
    const bool trajectory_only=receipt->state==State::trajectory_submitted;
    if(state>=std::size(names) || (receipt->state!=State::none && !receipt->sequence) ||
       ((receipt->state==State::submitted || trajectory_only) && (!receipt->frame.valid ||
        !std::all_of(receipt->velocity.begin(),receipt->velocity.end(),
            [](float value){return std::isfinite(value) && std::abs(value)<1000;}))))
        return failed(L,"invalid native motion receipt");
    lua_createtable(L,0,6);
    lua_pushstring(L,names[state]);lua_setfield(L,-2,"status");
    if(receipt->state==State::refused && receipt->reason) {
        lua_pushstring(L,receipt->reason);lua_setfield(L,-2,"reason");
    }
    identity(L,"ticket",request.ticket);identity(L,"sequence",receipt->sequence);
    field_number(L,"at",static_cast<double>(receipt->at));
    native_frame(L,receipt->frame);lua_setfield(L,-2,"frame");
    lua_createtable(L,3,0);
    for(unsigned axis=0;axis<3;++axis) {
        lua_pushnumber(L,receipt->velocity[axis]);lua_rawseti(L,-2,static_cast<int>(axis+1));
    }
    lua_setfield(L,-2,trajectory_only?"trajectory_velocity":"velocity");
    return 1;
}
// program_ground_motion{operation="submit", ..., velocity={x,0,z}}: turns the rolling board's
// velocity once, never faster than it rolls. {operation="poll", sequence=...} tells what came of it.
int ground_motion(lua_State* L) {
    constexpr auto api="reskate.input.program_ground_motion";
    auto& plugin=permitted(L,"input.write",api);
    for(const auto permission:{"skater.control","input","skater.read"})need(L,plugin,permission,api);
    luaL_checktype(L,1,LUA_TTABLE);
    const auto operation=text_field(L,1,"operation");
    const auto sequence=exact_field(L,1,"sequence",true);
    std::optional<control_program::GroundMotionRequest> request;
    if(operation=="submit") {
        auto& r=request.emplace();
        r.sequence=sequence;
        r.binding.session=exact_field(L,1,"session",true);
        r.binding.epoch=exact_field(L,1,"epoch",true);
        r.step=exact_field(L,1,"step",true);
        r.control=number_field(L,1,"control",15,0,true);
        r.cancel_controls=number_field(L,1,"cancel_controls",0x3ffff,0,true);
        r.keep_spin=boolean_field(L,1,"keep_spin");
        lua_getfield(L,1,"valid_until");luaL_checktype(L,-1,LUA_TNUMBER);
        const auto until=lua_tonumber(L,-1);lua_pop(L,1);
        if(!std::isfinite(until) || until<=0 || until>9007199254740991.0 || until!=std::floor(until))
            luaL_error(L,"valid_until must be an exact positive millisecond timestamp");
        r.valid_until=static_cast<std::uint64_t>(until);
        lua_getfield(L,1,"velocity");
        array_size(L,-1,3,3,"ground velocity");
        for(int axis=0;axis<3;++axis) {
            lua_rawgeti(L,-1,axis+1);luaL_checktype(L,-1,LUA_TNUMBER);
            const auto value=lua_tonumber(L,-1);lua_pop(L,1);
            if(!std::isfinite(value) || std::abs(value)>=100 || (axis==1 && value!=0))luaL_error(L,"ground velocity must be level and in range");
            r.velocity[static_cast<unsigned>(axis)]=static_cast<float>(value);
        }
        lua_pop(L,1);
        if(!ControlProgramApi::configure_allowed(plugin))return failed(L,"asked more than 20 times in a second");
    } else if(operation!="poll")luaL_error(L,"ground motion operation is submit or poll");
    std::string why;
    const auto receipt=game_of(plugin).input_ground_motion(plugin.id(),sequence,request,why);
    if(!receipt)return failed(L,why.empty()?"ground motion is unavailable":why);
    using State=control_program::AirMotionReceipt::State;
    if(receipt->sequence!=sequence || (receipt->state!=State::pending && receipt->state!=State::submitted && receipt->state!=State::refused))
        return failed(L,"invalid ground motion receipt");
    lua_createtable(L,0,5);
    lua_pushstring(L,receipt->state==State::pending?"pending":receipt->state==State::submitted?"submitted":"refused");
    lua_setfield(L,-2,"status");
    if(receipt->state==State::refused && receipt->reason){lua_pushstring(L,receipt->reason);lua_setfield(L,-2,"reason");}
    identity(L,"sequence",receipt->sequence);
    field_number(L,"at",static_cast<double>(receipt->at));
    native_frame(L,receipt->frame);lua_setfield(L,-2,"frame");
    return 1;
}
// program_brace{session, epoch, control, valid_until, point={x,y,z}, out={x,0,z}}: names a measured
// wall for up to half a second. While `control` is down there in a jump, touching it is no wipeout.
// controls={12,15} names several buttons instead, and unpressed=true also forgives one touch in
// the jump that comes before any of them.
int brace(lua_State* L) {
    constexpr auto api="reskate.input.program_brace";
    auto& plugin=permitted(L,"input.write",api);
    for(const auto permission:{"skater.control","input","skater.read"})need(L,plugin,permission,api);
    luaL_checktype(L,1,LUA_TTABLE);
    control_program::WallBrace request;
    request.binding.session=exact_field(L,1,"session",true);
    request.binding.epoch=exact_field(L,1,"epoch",true);
    lua_getfield(L,1,"controls");
    if(lua_isnil(L,-1))request.controls=1u<<static_cast<unsigned>(number_field(L,1,"control",15,0,true));
    else {
        const auto count=array_size(L,-1,1,4,"controls");
        for(int i=1;i<=static_cast<int>(count);++i) {
            lua_rawgeti(L,-1,i);luaL_checktype(L,-1,LUA_TNUMBER);
            const auto value=lua_tonumber(L,-1);lua_pop(L,1);
            if(!(value>=0 && value<=15) || value!=std::floor(value))luaL_error(L,"controls are buttons 0 to 15");
            request.controls|=1u<<static_cast<unsigned>(value);
        }
    }
    lua_pop(L,1);
    lua_getfield(L,1,"unpressed");
    if(!lua_isnil(L,-1)){luaL_checktype(L,-1,LUA_TBOOLEAN);request.unpressed=lua_toboolean(L,-1)!=0;}
    lua_pop(L,1);
    lua_getfield(L,1,"valid_until");luaL_checktype(L,-1,LUA_TNUMBER);
    const auto until=lua_tonumber(L,-1);lua_pop(L,1);
    if(!std::isfinite(until) || until<=0 || until>9007199254740991.0 || until!=std::floor(until))
        luaL_error(L,"valid_until must be an exact positive millisecond timestamp");
    request.valid_until=static_cast<std::uint64_t>(until);
    const auto place=[&](const char* name,std::array<float,3>& target,double most) {
        lua_getfield(L,1,name);
        array_size(L,-1,3,3,name);
        for(int axis=0;axis<3;++axis) {
            lua_rawgeti(L,-1,axis+1);luaL_checktype(L,-1,LUA_TNUMBER);
            const auto value=lua_tonumber(L,-1);lua_pop(L,1);
            if(!std::isfinite(value) || std::abs(value)>most)luaL_error(L,"%s is out of range",name);
            target[static_cast<unsigned>(axis)]=static_cast<float>(value);
        }
        lua_pop(L,1);
    };
    place("point",request.point,100000);
    place("out",request.out,1);
    if(!ControlProgramApi::configure_allowed(plugin))return failed(L,"asked more than 20 times in a second");
    const auto why=game_of(plugin).input_wall_brace(plugin.id(),request);
    if(!why.empty())return failed(L,why);
    lua_pushboolean(L,1);
    return 1;
}
// program_step_up{session, epoch, valid_until, point={x,y,z}, out={x,0,z}, rise, controls={15}}:
// names a measured low step across the rolling rider's way for up to .6 s. The board is lifted over
// it in time and keeps its level speed. While one of `controls` is down it is left alone.
int step_up(lua_State* L) {
    constexpr auto api="reskate.input.program_step_up";
    auto& plugin=permitted(L,"input.write",api);
    for(const auto permission:{"skater.control","input","skater.read"})need(L,plugin,permission,api);
    luaL_checktype(L,1,LUA_TTABLE);
    control_program::StepUp request;
    request.binding.session=exact_field(L,1,"session",true);
    request.binding.epoch=exact_field(L,1,"epoch",true);
    lua_getfield(L,1,"controls");
    if(!lua_isnil(L,-1)) {
        const auto count=array_size(L,-1,1,4,"controls");
        for(int i=1;i<=static_cast<int>(count);++i) {
            lua_rawgeti(L,-1,i);luaL_checktype(L,-1,LUA_TNUMBER);
            const auto value=lua_tonumber(L,-1);lua_pop(L,1);
            if(!(value>=0 && value<=15) || value!=std::floor(value))luaL_error(L,"controls are buttons 0 to 15");
            request.controls|=1u<<static_cast<unsigned>(value);
        }
    }
    lua_pop(L,1);
    const auto number=[&](const char* name) {
        lua_getfield(L,1,name);luaL_checktype(L,-1,LUA_TNUMBER);
        const auto value=lua_tonumber(L,-1);lua_pop(L,1);
        return value;
    };
    const auto until=number("valid_until");
    if(!std::isfinite(until) || until<=0 || until>9007199254740991.0 || until!=std::floor(until))
        luaL_error(L,"valid_until must be an exact positive millisecond timestamp");
    request.valid_until=static_cast<std::uint64_t>(until);
    const auto rise=number("rise");
    if(!std::isfinite(rise) || rise<=0 || rise>1)luaL_error(L,"rise is out of range");
    request.rise=static_cast<float>(rise);
    const auto place=[&](const char* name,std::array<float,3>& target,double most) {
        lua_getfield(L,1,name);
        array_size(L,-1,3,3,name);
        for(int axis=0;axis<3;++axis) {
            lua_rawgeti(L,-1,axis+1);luaL_checktype(L,-1,LUA_TNUMBER);
            const auto value=lua_tonumber(L,-1);lua_pop(L,1);
            if(!std::isfinite(value) || std::abs(value)>most)luaL_error(L,"%s is out of range",name);
            target[static_cast<unsigned>(axis)]=static_cast<float>(value);
        }
        lua_pop(L,1);
    };
    place("point",request.point,100000);
    place("out",request.out,1);
    if(!ControlProgramApi::configure_allowed(plugin))return failed(L,"asked more than 20 times in a second");
    const auto why=game_of(plugin).input_step_up(plugin.id(),request);
    if(!why.empty())return failed(L,why);
    lua_pushboolean(L,1);
    return 1;
}
// program_air_turn{session, epoch, flight, valid_until, toward={x,0,z}, either}: turns the board
// toward a level direction in this flight, with the game's own air steering. either=true lets the
// tail point there if it is nearer. The player's own direction ends it, and so does nil.
int air_turn(lua_State* L) {
    constexpr auto api="reskate.input.program_air_turn";
    auto& plugin=permitted(L,"input.write",api);
    for(const auto permission:{"skater.control","input","skater.read"})need(L,plugin,permission,api);
    std::optional<control_program::AirTurn> wanted;
    if(!lua_isnoneornil(L,1)) {
        luaL_checktype(L,1,LUA_TTABLE);
        control_program::AirTurn request;
        request.binding.session=exact_field(L,1,"session",true);
        request.binding.epoch=exact_field(L,1,"epoch",true);
        request.episode=exact_field(L,1,"flight",true);
        lua_getfield(L,1,"valid_until");luaL_checktype(L,-1,LUA_TNUMBER);
        const auto until=lua_tonumber(L,-1);lua_pop(L,1);
        if(!std::isfinite(until) || until<=0 || until>9007199254740991.0 || until!=std::floor(until))
            luaL_error(L,"valid_until must be an exact positive millisecond timestamp");
        request.valid_until=static_cast<std::uint64_t>(until);
        lua_getfield(L,1,"toward");array_size(L,-1,3,3,"toward");
        for(int axis=0;axis<3;++axis) {
            lua_rawgeti(L,-1,axis+1);luaL_checktype(L,-1,LUA_TNUMBER);
            const auto value=lua_tonumber(L,-1);lua_pop(L,1);
            if(!std::isfinite(value) || std::abs(value)>1)luaL_error(L,"toward is a direction of length one");
            request.toward[static_cast<unsigned>(axis)]=static_cast<float>(value);
        }
        lua_pop(L,1);
        lua_getfield(L,1,"either");
        if(!lua_isnil(L,-1)){luaL_checktype(L,-1,LUA_TBOOLEAN);request.either=lua_toboolean(L,-1)!=0;}
        lua_pop(L,1);
        wanted=request;
    }
    if(!ControlProgramApi::configure_allowed(plugin))return failed(L,"asked more than 20 times in a second");
    const auto why=game_of(plugin).input_air_turn(plugin.id(),wanted);
    if(!why.empty())return failed(L,why);
    lua_pushboolean(L,1);
    return 1;
}
int contact_motion(lua_State* L) {
    constexpr auto api="reskate.input.program_contact_motion";
    auto& plugin=permitted(L,"input.write",api);
    for(const auto permission:{"skater.control","input","skater.read","world.raycast","world.physics.observe"})
        need(L,plugin,permission,api);
    Game::InputContactMotion request;
    using Operation=Game::InputContactMotion::Operation;
    if(!lua_isnoneornil(L,1)) {
        luaL_checktype(L,1,LUA_TTABLE);
        const auto operation=text_field(L,1,"operation");
        if(operation=="submit" || operation=="poll") {
            request.operation=operation=="submit"?Operation::submit:Operation::poll;
            request.sequence=exact_field(L,1,"sequence",true);
            if(request.operation==Operation::submit) {
                request.session=exact_field(L,1,"session",true);
                request.epoch=exact_field(L,1,"epoch",true);
                request.step=exact_field(L,1,"step",true);
                request.control=number_field(L,1,"control",17,0,true);
                request.cancel_controls=number_field(L,1,"cancel_controls",0x3ffff,0,true);
                lua_getfield(L,1,"valid_until");luaL_checktype(L,-1,LUA_TNUMBER);
                const auto until=lua_tonumber(L,-1);lua_pop(L,1);
                if(!std::isfinite(until) || until<=0 || until>9007199254740991.0 || until!=std::floor(until))
                    luaL_error(L,"valid_until must be an exact positive millisecond timestamp");
                request.valid_until=static_cast<std::uint64_t>(until);
                auto& parameters=request.parameters;
                parameters.hold_ms=number_field(L,1,"hold_ms",1000,0,true);
                lua_getfield(L,1,"patch");luaL_checktype(L,-1,LUA_TTABLE);const auto patch=lua_gettop(L);
                parameters.geometry.motion.patch={bounded_number(L,patch,"half_width",2),
                    bounded_number(L,patch,"half_height",2),bounded_number(L,patch,"maximum_normal_y",1)};
                lua_pop(L,1);
                lua_getfield(L,1,"probe");luaL_checktype(L,-1,LUA_TTABLE);const auto probe=lua_gettop(L);
                parameters.geometry.motion.origin_offset=bounded_number(L,probe,"origin_offset",2);
                parameters.geometry.motion.extension=bounded_number(L,probe,"extension",2);
                lua_getfield(L,probe,"minimum_up_y");luaL_checktype(L,-1,LUA_TNUMBER);
                const auto up=lua_tonumber(L,-1);lua_pop(L,1);
                if(!std::isfinite(up) || up< -1 || up>1)luaL_error(L,"minimum_up_y must be between -1 and 1");
                parameters.geometry.motion.minimum_up_y=static_cast<float>(up);
                parameters.level_probe=boolean_field(L,probe,"level");lua_pop(L,1);
                lua_getfield(L,1,"anchor");luaL_checktype(L,-1,LUA_TTABLE);const auto anchor=lua_gettop(L);
                parameters.geometry.anchor={bounded_number(L,anchor,"distance",2),
                    bounded_number(L,anchor,"maximum_displacement",2),bounded_number(L,anchor,"maximum_normal_y",1)};
                lua_pop(L,1);
                parameters.geometry.minimum_clearance=bounded_number(L,1,"minimum_clearance",20);
                lua_getfield(L,1,"floor");array_size(L,-1,5,5,"floor footprint");
                for(unsigned i=0;i<5;++i) {
                    lua_rawgeti(L,-1,static_cast<int>(i+1));luaL_checktype(L,-1,LUA_TTABLE);
                    for(const auto name:{"from","to"}) {
                        lua_getfield(L,-1,name);array_size(L,-1,3,3,"relative footprint vector");
                        auto& value=name==std::string_view("from")?parameters.geometry.floor[i].start:parameters.geometry.floor[i].end;
                        for(unsigned axis=0;axis<3;++axis) {
                            lua_rawgeti(L,-1,static_cast<int>(axis+1));luaL_checktype(L,-1,LUA_TNUMBER);
                            const auto component=lua_tonumber(L,-1);lua_pop(L,1);
                            if(!std::isfinite(component) || std::abs(component)>20)
                                luaL_error(L,"relative footprint coordinate is out of range");
                            value[axis]=static_cast<float>(component);
                        }
                        lua_pop(L,1);
                    }
                    lua_pop(L,1);
                }
                lua_pop(L,1);
                lua_getfield(L,1,"response");luaL_checktype(L,-1,LUA_TTABLE);const auto response=lua_gettop(L);
                parameters.response={bounded_number(L,response,"minimum_incidence",1),
                    bounded_number(L,response,"speed_loss",999),bounded_number(L,response,"minimum_speed",999),
                    bounded_number(L,response,"vertical_speed",999),bounded_number(L,response,"maximum_normal_y",1),
                    bounded_number(L,response,"minimum_approach_speed",999),bounded_number(L,response,"zero_horizontal_speed",999)};
                lua_pop(L,1);
                if(!parameters.valid())luaL_error(L,"invalid bounded contact operation");
                if(!ControlProgramApi::configure_allowed(plugin))return failed(L,"asked more than 20 times in a second");
            }
        } else if(operation!="cancel")luaL_error(L,"contact operation is submit, poll or cancel");
    }
    std::string why;
    const auto receipt=game_of(plugin).input_contact_motion(plugin.id(),request,why);
    if(!receipt)return failed(L,why.empty()?"owned native contact motion is unavailable":why);
    constexpr const char* states[]{"none","pending","submitted","refused"};
    constexpr const char* phases[]{"none","holding","released","cancelled"};
    const auto state=static_cast<unsigned>(receipt->input.state);
    const auto phase=static_cast<unsigned>(receipt->physical.state);
    const auto& physical=receipt->physical;
    if(state>=std::size(states) || phase>=std::size(phases) ||
       (state && !receipt->input.sequence) || (phase && physical.sequence!=receipt->input.sequence) ||
       ((phase==1 || phase==2) && (!physical.frame.valid || !physical.contact || !physical.started_at)) ||
       (phase==2 && physical.finished_at<physical.started_at))
        return failed(L,"invalid native contact receipt");
    for(const auto& value:{physical.point,physical.normal,physical.anchor})
        for(float component:value)if(!std::isfinite(component) || std::abs(component)>100000)
            return failed(L,"invalid native contact geometry receipt");
    lua_createtable(L,0,13);
    lua_pushstring(L,states[state]);lua_setfield(L,-2,"status");
    lua_pushstring(L,phases[phase]);lua_setfield(L,-2,"phase");
    lua_pushstring(L,receipt->input.reason);lua_setfield(L,-2,"reason");
    identity(L,"sequence",receipt->input.sequence);identity(L,"contact",physical.contact);
    field_number(L,"at",static_cast<double>(receipt->input.at));
    field_number(L,"started_at",static_cast<double>(physical.started_at));
    field_number(L,"finished_at",static_cast<double>(physical.finished_at));
    native_frame(L,physical.frame);lua_setfield(L,-2,"frame");
    const auto vector=[&](const char* name,const auto& value) {
        lua_createtable(L,3,0);
        for(unsigned axis=0;axis<3;++axis) {
            lua_pushnumber(L,value[axis]);lua_rawseti(L,-2,static_cast<int>(axis+1));
        }
        lua_setfield(L,-2,name);
    };
    vector("point",physical.point);vector("normal",physical.normal);vector("anchor",physical.anchor);
    // Tells a plugin that probe.level is known here; older builds ignore it.
    lua_pushboolean(L,1);lua_setfield(L,-2,"level_probe");
    return 1;
}
int support_turn(lua_State* L) {
    auto& plugin=permitted(L,"input.write","reskate.input.program_turn");
    need(L,plugin,"skater.control","reskate.input.program_turn");
    need(L,plugin,"input","reskate.input.program_turn");
    need(L,plugin,"skater.read","reskate.input.program_turn");
    luaL_checktype(L,1,LUA_TTABLE);
    const auto side=text_field(L,1,"side");
    if(side!="frontside" && side!="backside")luaL_argerror(L,1,"turn side is frontside or backside");
    if(!ControlProgramApi::configure_allowed(plugin))return result(L,"asked more than 20 times in a second");
    lua_getfield(L,1,"valid_until");luaL_checktype(L,-1,LUA_TNUMBER);
    const auto until=lua_tonumber(L,-1);lua_pop(L,1);
    if(!std::isfinite(until) || until<=0 || until>9007199254740991.0 || until!=std::floor(until))
        luaL_error(L,"valid_until must be an exact positive millisecond timestamp");
    control_program::SupportTurnRequest request{
        number_field(L,1,"control",17,0,true),exact_field(L,1,"sequence",true),
        static_cast<std::uint64_t>(until),
        side=="frontside"?skater_control::RevertSide::frontside:skater_control::RevertSide::backside,
        boolean_field(L,1,"reserve")};
    lua_getfield(L,1,"balance_episode");
    const bool balanced=!lua_isnil(L,-1);lua_pop(L,1);
    if(balanced)request.balance_episode=exact_field(L,1,"balance_episode",true);
    lua_getfield(L,1,"landing_step");
    const bool landing=!lua_isnil(L,-1);lua_pop(L,1);
    if(landing)request.landing_step=exact_field(L,1,"landing_step",true);
    request.decline=boolean_field(L,1,"decline");
    if(request.decline && (request.reserve || request.balance_episode))
        luaL_argerror(L,1,"only direct turns can be declined");
    if(request.balance_episode && request.reserve)
        luaL_argerror(L,1,"an established balance turn cannot reserve landing support");
    if(request.control<4)luaL_argerror(L,1,"turn input must be an original button or trigger");
    return result(L,game_of(plugin).support_input_turn(plugin.id(),request));
}
// One of the game's own moves, from a press the plugin judged itself.
int request_move(lua_State* L) {
    auto& plugin=permitted(L,"input.write","reskate.input.program_move");
    need(L,plugin,"skater.control","reskate.input.program_move");
    need(L,plugin,"input","reskate.input.program_move");
    need(L,plugin,"skater.read","reskate.input.program_move");
    luaL_checktype(L,1,LUA_TTABLE);
    const auto* move=moves::find(text_field(L,1,"move"));
    if(!move)luaL_argerror(L,1,"unsupported move");
    if(!ControlProgramApi::configure_allowed(plugin))return result(L,"asked more than 20 times in a second");
    lua_getfield(L,1,"valid_until");luaL_checktype(L,-1,LUA_TNUMBER);
    const auto until=lua_tonumber(L,-1);lua_pop(L,1);
    if(!std::isfinite(until) || until<=0 || until>9007199254740991.0 || until!=std::floor(until))
        luaL_error(L,"valid_until must be an exact positive millisecond timestamp");
    const control_program::MoveRequest request{move->id,number_field(L,1,"control",15,0,true),
        exact_field(L,1,"sequence",true),static_cast<std::uint64_t>(until)};
    if(request.control<4)luaL_argerror(L,1,"a move starts from an original button");
    return result(L,game_of(plugin).move_input_program(plugin.id(),request));
}
int end_balance(lua_State* L) {
    auto& plugin=permitted(L,"input.write","reskate.input.program_end_balance");
    need(L,plugin,"skater.control","reskate.input.program_end_balance");
    need(L,plugin,"input","reskate.input.program_end_balance");
    need(L,plugin,"skater.read","reskate.input.program_end_balance");
    std::size_t length{};
    const char* text=luaL_checklstring(L,1,&length);
    const std::string_view outcome{text,length};
    if(outcome!="putdown" && outcome!="bail")luaL_argerror(L,1,"the endpoint is putdown or bail");
    luaL_checktype(L,2,LUA_TTABLE);
    const auto sequence=exact_field(L,2,"input_sequence",true);
    return result(L,game_of(plugin).end_input_balance(plugin.id(),sequence,outcome=="bail"));
}
int resistance(lua_State* L) {
    auto& plugin=permitted(L,"input.write","reskate.input.program_resistance");
    need(L,plugin,"skater.control","reskate.input.program_resistance");
    need(L,plugin,"input","reskate.input.program_resistance");
    need(L,plugin,"skater.read","reskate.input.program_resistance");
    if(lua_isnoneornil(L,1))return result(L,game_of(plugin).input_resistance(plugin.id(),std::nullopt));
    luaL_checktype(L,1,LUA_TTABLE);
    control_program::ResistanceRequest request;
    request.input_sequence=exact_field(L,1,"input_sequence",true);
    request.balance_episode=exact_field(L,1,"balance_episode",true);
    lua_getfield(L,1,"animation_ticket");const bool animated=!lua_isnil(L,-1);lua_pop(L,1);
    if(animated) {
        need(L,plugin,"skater.animation","reskate.input.program_resistance");
        request.animation_ticket=exact_field(L,1,"animation_ticket",true);
    }
    request.curve={bounded_number(L,1,"soft_limit",100),bounded_number(L,1,"hard_limit",100),
        bounded_number(L,1,"linear",100),bounded_number(L,1,"quadratic",1),bounded_number(L,1,"above_limit",1)};
    lua_getfield(L,1,"materials");
    if(!lua_isnil(L,-1)) {
        luaL_checktype(L,-1,LUA_TTABLE);
        const auto count=array_size(L,-1,0,request.materials.size(),"material resistance");
        for(std::size_t i=0;i<count;++i) {
            lua_rawgeti(L,-1,static_cast<int>(i+1));luaL_checktype(L,-1,LUA_TTABLE);
            const int entry=lua_gettop(L);
            lua_getfield(L,entry,"material");luaL_checktype(L,-1,LUA_TSTRING);
            std::size_t length{};const auto* text=lua_tolstring(L,-1,&length);
            if(!length || length>=request.materials[i].material.size())
                luaL_error(L,"material is a nonempty copied label of at most 63 bytes");
            for(std::size_t n=0;n<length;++n)
                if(static_cast<unsigned char>(text[n])<32 || static_cast<unsigned char>(text[n])>126)
                    luaL_error(L,"material labels use printable bytes");
            std::copy_n(text,length,request.materials[i].material.begin());lua_pop(L,1);
            request.materials[i].linear=bounded_number(L,entry,"linear",100);
            lua_pop(L,1);
        }
        request.material_count=count;
    }
    lua_pop(L,1);
    if(!request.valid())luaL_error(L,"resistance needs bounded coefficients, ordered positive limits and unique material labels");
    // Same O(1), 100ms lease as held balance. No native operation runs here.
    return result(L,game_of(plugin).input_resistance(plugin.id(),request));
}
int hold(lua_State* L) {
    auto& plugin=permitted(L,"input.write","reskate.input.program_hold");
    need(L,plugin,"skater.control","reskate.input.program_hold");
    need(L,plugin,"input","reskate.input.program_hold");
    need(L,plugin,"skater.read","reskate.input.program_hold");
    luaL_checktype(L,1,LUA_TSTRING);std::size_t size{};
    const auto* name=lua_tolstring(L,1,&size);
    const auto action=std::string_view(name,size);
    const bool stick=action=="steer" || action=="pull" || action=="rest" || action=="lip";
    if(action!="push" && action!="balance" && action!="balance_input" && !stick)
        luaL_argerror(L,1,"the supported native hold is push, balance, balance_input, steer, pull, rest or lip");
    luaL_checktype(L,2,LUA_TBOOLEAN);
    std::uint64_t sequence{};
    if(action!="push" && !stick) {luaL_checktype(L,3,LUA_TTABLE);sequence=exact_field(L,3,"input_sequence",true);}
    // Like input.write, renewal is a bounded O(1) lease operation. The native
    // service expires it after 100ms and rechecks each original controller poll.
    using control_program::Hold;
    auto kind=action=="push"?Hold::push:(action=="balance"?Hold::balance:Hold::balance_input);
    if(stick)kind=action=="steer"?Hold::steer:(action=="pull"?Hold::pull:(action=="rest"?Hold::rest:Hold::lip));
    return result(L,game_of(plugin).hold_input_program(plugin.id(),kind,lua_toboolean(L,2)!=0,sequence));
}
int status(lua_State* L) {
    auto& plugin=permitted(L,"input.write","reskate.input.program_status");
    need(L,plugin,"skater.control","reskate.input.program_status");
    std::string why;
    const auto value=game_of(plugin).input_program_status(plugin.id(),&why);
    if(!value){lua_pushnil(L);if(why.empty())lua_pushnil(L);else lua_pushlstring(L,why.data(),why.size());return 2;}
    lua_createtable(L,0,9);
    field_bool(L,"walk_controls",value->walk_controls);
    field_bool(L,"enabled",value->enabled);identity(L,"session",value->session);
    identity(L,"samples",value->samples);identity(L,"matches",value->matches);identity(L,"requests",value->requests);
    identity(L,"input_sequence",value->last_sequence);field_number(L,"input_at",static_cast<double>(value->last_input_at));
    const auto& link=value->successor;
    if(link.reason) {
        lua_createtable(L,0,11);
        identity(L,"revision",link.revision);identity(L,"parent",link.parent);
        identity(L,"first",link.first);identity(L,"terminal",link.terminal);
        identity(L,"step",link.step);identity(L,"owner",link.owner);identity(L,"air",link.air);
        field_number(L,"at",static_cast<double>(link.at));
        field_number(L,"observed",static_cast<double>(link.observed));
        field_number(L,"direction",link.direction);
        lua_pushstring(L,link.reason);lua_setfield(L,-2,"reason");lua_setfield(L,-2,"turn_successor");
    }
    constexpr const char* phases[]{"unavailable","armed","requested","intent","committed","initialized","cancelled","expired"};
    const auto phase=static_cast<unsigned>(value->delivery.phase);
    lua_pushstring(L,phase<std::size(phases)?phases[phase]:"unavailable");lua_setfield(L,-2,"delivery");
    identity(L,"action_ticket",value->delivery.ticket);
    step_cursor(L,value->physics_cursor);lua_setfield(L,-2,"physics_cursor");
    balance_receipt(L,value->balance);lua_setfield(L,-2,"balance");
    identity(L,"activation_cursor",value->activation_cursor);identity(L,"decision_dependency",value->decision_dependency);
    constexpr const char* gesture_phases[]{"unavailable","holding","releasing","delivered","cancelled","awaiting","unsupported"};
    const auto gesture_phase=static_cast<unsigned>(value->gesture.phase);
    lua_pushstring(L,gesture_phase<std::size(gesture_phases)?gesture_phases[gesture_phase]:"unavailable");
    lua_setfield(L,-2,"gesture_delivery");
    identity(L,"gesture_press",value->gesture.press_sequence);
    identity(L,"gesture_release",value->gesture.release_sequence);
    field_number(L,"gesture_pressed_at",static_cast<double>(value->gesture.pressed_at));
    field_number(L,"gesture_released_at",static_cast<double>(value->gesture.released_at));
    field_number(L,"gesture_id",value->gesture.native_id);
    if(const auto* move=moves::find(value->move.move)) {
        lua_createtable(L,0,4);
        lua_pushlstring(L,move->name.data(),move->name.size());lua_setfield(L,-2,"name");
        lua_pushstring(L,moves::phase_name(value->move.phase));lua_setfield(L,-2,"phase");
        identity(L,"sequence",value->move.sequence);
        field_number(L,"at",static_cast<double>(value->move.at));
        lua_setfield(L,-2,"move");
    }
    return 1;
}
}
void install_control_program_api(Plugin&,lua_State* L) {
    add_functions(L,"input",{{"program_prepare",prepare},{"program",configure},{"program_status",status},{"program_press",press},{"program_decide",decide},{"program_hold",hold},{"program_resistance",resistance},{"program_end_balance",end_balance},{"program_turn",support_turn},{"program_move",request_move},{"program_clearance",clearance},{"program_air_motion",air_motion},{"program_ground_motion",ground_motion},{"program_contact_motion",contact_motion},{"program_brace",brace},{"program_step_up",step_up},{"program_air_turn",air_turn},{"program_steps",steps}});
    // Lets a plugin tell this host's guided transfers from an older one's.
    lua_getfield(L,-1,"input");
    lua_setreadonly(L,-1,false);
    lua_pushboolean(L,1);lua_setfield(L,-2,"guided_transfers");
    // This host can keep a refused press waiting: press_wait, and a balance's flight_ms and level_ms.
    lua_pushboolean(L,1);lua_setfield(L,-2,"waiting_presses");
    // This host can tell the second of two quick presses: double_press_ms, and a rule's pressed_again.
    lua_pushboolean(L,1);lua_setfield(L,-2,"double_presses");
    // This host can wait for a direction that comes just after its button: press_wait's direction_ms.
    lua_pushboolean(L,1);lua_setfield(L,-2,"late_directions");
    // This host can keep the stick from steering for a moment: program_hold("steer").
    lua_pushboolean(L,1);lua_setfield(L,-2,"steer_holds");
    // And from pulling back: program_hold("pull").
    lua_pushboolean(L,1);lua_setfield(L,-2,"pull_holds");
    // And from the whole stick, or to give the game the down it stalls on a lip with:
    // program_hold("rest") and program_hold("lip").
    lua_pushboolean(L,1);lua_setfield(L,-2,"lip_holds");
    // The game's own moves a rule or program_move may name, and where each starts.
    lua_createtable(L,0,static_cast<int>(moves::catalog.size()));
    for(const auto& move:moves::catalog) {
        lua_pushlstring(L,move.name.data(),move.name.size());
        lua_pushstring(L,moves::context(move.kind));lua_rawset(L,-3);
    }
    lua_setreadonly(L,-1,true);lua_setfield(L,-2,"program_moves");
    // A plant's rule may say how long it waits for the game: wait_ms.
    lua_pushboolean(L,1);lua_setfield(L,-2,"program_move_wait");
    // The flips a rule may name, as its action or as the upgrade of a second press.
    namespace flips=skater_actions::flips;
    lua_createtable(L,0,static_cast<int>(flips::catalog.size()+flips::more.size()));
    const auto list=[L](const flips::Identity& flip) {
        lua_pushlstring(L,flip.name.data(),flip.name.size());
        lua_pushboolean(L,1);lua_rawset(L,-3);
    };
    for(const auto& flip:flips::catalog)list(flip);
    for(const auto& flip:flips::more)list(flip);
    lua_setreadonly(L,-1,true);lua_setfield(L,-2,"program_flips");
    // How long after its press a refused guided start may be tried again.
    lua_pushnumber(L,static_cast<double>(transfer_guide::press_window_ms));lua_setfield(L,-2,"guided_window_ms");
    // How long such a press may wait while something blocks the way down.
    lua_pushnumber(L,static_cast<double>(transfer_guide::blocked_press_ms));lua_setfield(L,-2,"guided_wait_ms");
    // This host starts a guided flight from a press on the ramp, and under a flip.
    lua_pushnumber(L,static_cast<double>(transfer_guide::early_press_ms));lua_setfield(L,-2,"guided_early_ms");
    lua_pushnumber(L,static_cast<double>(transfer_guide::foot_press_ms));lua_setfield(L,-2,"guided_foot_ms");
    lua_pushboolean(L,1);lua_setfield(L,-2,"guided_under_flip");
    // An RT held since before the wheels left may start one as well, however old it is,
    // counted from the take-off. Also one that turned the board on the ground.
    lua_pushboolean(L,1);lua_setfield(L,-2,"guided_held");
    // A landing's supported turn that a bump interrupts before it has begun turns when the wheels are back.
    lua_pushboolean(L,1);lua_setfield(L,-2,"turn_after_hop");
    // How far along the wall from its aim a guided flight may start, in metres.
    lua_pushnumber(L,static_cast<double>(landing_pitch::greatest_shift));lua_setfield(L,-2,"guided_shift");
    // This host can choose where the game's own path crosses the lip: a guide's path.
    lua_pushboolean(L,1);lua_setfield(L,-2,"guided_path");
    // A clean guided landing survives a touch of his body on the ground, unless a guide says brushes=false.
    lua_pushboolean(L,1);lua_setfield(L,-2,"guided_brushes");
    // This host can ride along a wall: program_clearance's wall, program_air_motion's ride.
    lua_pushboolean(L,1);lua_setfield(L,-2,"surface_rides");
    lua_setreadonly(L,-1,true);
    lua_pop(L,1);
}
}
