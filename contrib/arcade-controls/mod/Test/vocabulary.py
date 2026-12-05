"""Inventory actual fixed-layout rules against retained native vocabulary.

This executes production Luau. A catalog/presentation entry is never counted as
an installed rule, and an installed rule is not native gameplay acceptance.
"""
import argparse
import json
import re
import subprocess
from pathlib import Path


def inventory(root, runner, output):
    package = root / "contrib/arcade-controls/mod"
    loaded = set()
    chunks = ["local modules={}\nlocal function require(n) assert(modules[n],n);return modules[n] end\n"]

    def include(name):
        if name in loaded:
            return
        loaded.add(name)
        source = (package / "plugin" / (name + ".lua")).read_text()
        for dependency in re.findall(r'require\("([a-z_]+)"\)', source):
            include(dependency)
        chunks.append("modules[" + json.dumps(name) + "]=(function()\n" + source + "\nend)()\n")

    for name in ("native_program", "bindings", "catalog"):
        include(name)
    chunks.append('''
for _,rule in modules.native_program.definition(0).rules do
    print(table.concat({"rule",rule.action,rule.grab or "",rule.context,
        tostring(rule.direction or -1),tostring(rule.repeat_limit or 1)},"\\t"))
end
for _,row in modules.bindings do print("binding\\t"..table.concat(row,"\\t")) end
for _,row in modules.catalog do print("presentation\\t"..row.key) end
''')
    output.mkdir(parents=True, exist_ok=True)
    executable = output / "vocabulary.luau"
    executable.write_text("".join(chunks))
    result = subprocess.run([str(runner), str(executable)], text=True, capture_output=True, check=True)
    (output / "vocabulary.log").write_text(result.stdout + result.stderr)
    rules, bindings, presentation = [], [], []
    for line in result.stdout.splitlines():
        values = line.split("\t")
        if values[0] == "rule":
            _, action, grab, context, direction, repeat = values
            rules.append(dict(action=action, grab=grab or None, context=context,
                              direction=int(direction), repeat_limit=int(repeat)))
        elif values[0] == "binding":
            _, family, direction, presses, key = values
            bindings.append(dict(family=family, direction=direction, presses=int(presses), key=key))
        elif values[0] == "presentation":
            presentation.append(values[1])
        else:
            raise AssertionError("Unexpected VM output: " + line)
    assert rules and bindings and presentation
    native_flips = dict((name, dict(ordinary=int(ordinary), nollie=int(nollie)))
        for name, ordinary, nollie in re.findall(r'Identity\{"(\w+)",(\d+),(\d+)\}',
            (root / "Engine/Game/Skater/flip_catalog.h").read_text()))
    native_grabs = re.findall(r'\{"(\w+)",', (root / "Engine/Game/Skater/grab_catalog.h").read_text())
    registry = (root / "Extension/ArcadeMode/arcade_trick_registry.h").read_text()
    retained = [dict(key=key, name=name, category=category, executor=executor)
        for key, name, category, executor in re.findall(
            r'TrickDefinition\{ArcadeTrick::\w+,"(\w+)","([^"]+)",'
            r'TrickCategory::(\w+),TrickExecutor::(\w+)', registry)]
    assert len(retained) > 50
    for rule in rules:
        if rule["action"] == "grab":
            assert rule["grab"] in native_grabs, rule
        elif rule["action"] not in {"select_held", "ollie", "balance_front", "balance_rear",
                                    "rail_align", "rail_nose", "rail_tail", "board_interaction"}:
            assert rule["action"] in native_flips, rule
    selected_flips = {row["action"] for row in rules if row["action"] in native_flips}
    selected_grabs = {row["grab"] for row in rules if row["action"] == "grab"}
    report = dict(
        evidence="Executed production Luau rule construction; no native gameplay claim",
        rules=rules, semantic_bindings=bindings, presentation=sorted(presentation),
        retained_vocabulary=retained, sdk_flip_identities=native_flips,
        sdk_grab_profiles=sorted(native_grabs),
        fixed_rule_flips=sorted(selected_flips), fixed_rule_grabs=sorted(selected_grabs),
        sdk_flips_without_fixed_rule=sorted(set(native_flips) - selected_flips),
        sdk_grabs_without_fixed_rule=sorted(set(native_grabs) - selected_grabs),
        retained_executors=sorted({row["executor"] for row in retained}),
        note="Scripted Manual/Pivot/Revert/Level Out/Wallplant/Casper paths are outside declarative rules; inspect their production adapters separately.")
    (output / "vocabulary.json").write_text(json.dumps(report, indent=2) + "\n")
    print(f"{len(rules)} installed rules; {len(selected_flips)}/{len(native_flips)} SDK flips and "
          f"{len(selected_grabs)}/{len(native_grabs)} SDK grabs have fixed rules; "
          f"{len(retained)} retained vocabulary entries")
    return report


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--luau-runner", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    arguments = parser.parse_args()
    inventory(Path(__file__).resolve().parents[4], arguments.luau_runner, arguments.output)
