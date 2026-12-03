// Exercise the shipped manifest and actual Luau definition at the host API
// boundary. A mock input.program in the presentation test cannot enforce this.
void packaged_controls_use_declared_observation_permissions() {
    const auto root=std::filesystem::path(RESKATE_SOURCE_DIR)/"contrib/arcade-controls/mod";
    const auto read=[](const std::filesystem::path& path) {
        std::ifstream stream(path,std::ios::binary);
        check(static_cast<bool>(stream),"packaged controls fixture file is available");
        return std::string(std::istreambuf_iterator<char>(stream),{});
    };
    std::map<std::string,std::string> files{{manifest_file,read(root/manifest_file)}};
    for(const auto& entry:std::filesystem::directory_iterator(root/"plugin"))
        if(entry.is_regular_file() && entry.path().extension()==".lua")
            files.emplace("plugin/"+entry.path().filename().string(),read(entry.path()));
    const auto declared=parse_manifest(files.at(manifest_file));
    const std::string definition=R"(
        local Program=require("native_program")
        local definition=Program.definition(0)
        assert(definition.observe_motion and definition.observe_contacts)
        assert(definition.rules[4].context=="grounded" and definition.rules[4].exclude_balanced)
        assert(type(require("wallplant_policy").new)=="function")
        assert(type(require("casper_pose").build)=="function")
        assert(require("casper_seed").new(reskate.animation))
    )";
    {
        TestEnvironment environment;
        Host host(environment,Side::client);
        files["plugin/main.lua"]=definition+R"(
            assert(reskate.input.program(definition))
            assert(#definition.air_sticks==2)
            for _,mutate in {
                function(d) d.air_sticks=table.create(9,d.air_sticks[1]) end,
                function(d) d.air_sticks[1].x=32768 end,
                function(d) d.air_sticks[1].x=-32769 end,
                function(d) d.air_sticks[1].x=0/0 end,
                function(d) d.air_sticks[1].x=.5 end,
                function(d) d.air_sticks[1].x="1" end,
                function(d) d.air_sticks[1].control=3 end,
                function(d) d.air_sticks[1].prepare_control=8 end,
                function(d) d.air_sticks[1].preparation_ms=501 end,
                function(d) d.air_sticks[1].neutral_delay_ms=2001 end,
                function(d) d.air_sticks[1].cancel_controls=262144 end,
                function(d) d.air_sticks[1].cancel_controls=256 end,
                function(d) d.air_sticks[2].control=8 end,
                function(d) d.capture_buttons=0xf000 end,
                function(d) d.rules[1].steps[1].code=8 end,
                function(d) d.rules[4].exclude_balanced="true" end,
                function(d) d.rules[3].exclude_balanced=true end,
            } do
                local bad=Program.definition(0);mutate(bad)
                assert(not pcall(reskate.input.program,bad))
            end
        )";
        host.apply({package("packaged_controls",files)});
        running(host,"packaged_controls",environment);
        check(environment.fake.input_program_writes==1 && environment.fake.input_program &&
              environment.fake.input_program->observe_contacts && environment.fake.input_program->observe_motion &&
              environment.fake.input_program->rules.size()>1,
              "the actual packaged permissions admit its complete native input definition");
        check(environment.fake.input_program->rules[3].pattern.forbidden_tags==8 &&
              environment.fake.input_program->rules[2].pattern.forbidden_tags==0 &&
              environment.fake.input_program->rules[0].pattern.forbidden_tags==0,
              "ground follow-up rules preserve balanced prefixes without delaying A or airborne flips");
        host.apply({});
        check(!environment.fake.input_program,"unloading the packaged definition releases native input");
    }
    for(const std::string missing:{"input.write","skater.control","input","skater.read",
                                  "events.physics","events.physics.geometry"}) {
        TestEnvironment environment;
        Host host(environment,Side::client);
        std::string permissions;
        for(const auto& permission:declared.permissions) {
            // Geometry's manifest dependency must also go when removing physics.
            if(permission==missing || (missing=="events.physics" && permission=="events.physics.geometry"))
                continue;
            if(!permissions.empty())permissions+=",";
            permissions+="\""+permission+"\"";
        }
        files[manifest_file]=manifest(permissions);
        files["plugin/main.lua"]=definition+R"(
            assert(not pcall(reskate.input.program,definition))
        )";
        if(missing=="input" || missing=="skater.read")
            files["plugin/main.lua"]+=R"(
                -- Remove other readers so this tests the held-stick permission
                -- boundary itself, rather than failing at balance or observation.
                definition.balance=nil;definition.support_turn=nil
                definition.observe_motion=false;definition.observe_contacts=false
                assert(not pcall(reskate.input.program,definition))
            )";
        host.apply({package("denied_packaged_controls",files)});
        running(host,"denied_packaged_controls",environment);
        check(environment.fake.input_program_writes==0,
              "missing packaged observation/control permission never reaches native configuration");
    }
    {
        TestEnvironment environment;
        Host host(environment,Side::client);
        files[manifest_file]=read(root/manifest_file);
        files["plugin/main.lua"]=R"(
            assert(#reskate.animation.joints()>0,"packaged animation permission")
            assert(type(require("casper_pose").build)=="function")
        assert(require("casper_seed").new(reskate.animation))
            reskate.log("packaged pose dependency available")
        )";
        host.apply({package("packaged_pose",files)});
        check(environment.logged("[packaged_pose] packaged pose dependency available"),
            "actual standalone manifest admits required animation operations\n"+environment.all());
    }

}
