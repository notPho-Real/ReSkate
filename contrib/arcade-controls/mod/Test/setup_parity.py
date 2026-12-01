"""Compare Luau setup decisions with the retained C++ policy, not a second hand-written oracle."""
import argparse, subprocess
from pathlib import Path
parser = argparse.ArgumentParser()
parser.add_argument("--reference", type=Path, required=True)
parser.add_argument("--luau-runner", type=Path, required=True)
parser.add_argument("--output", type=Path, required=True)
args = parser.parse_args()
root = Path(__file__).resolve().parents[1]
args.output.mkdir(parents=True, exist_ok=True)
result = subprocess.run([str(args.reference)], capture_output=True, text=True, check=True)
(args.output / "setup-reference.luau").write_text(result.stdout)
script = "local Setup = (function()\n" + (root / "plugin/setup.lua").read_text() + "\nend)()\n"
script += "local rows = (function()\n" + result.stdout + "\nend)()\n"
script += """
local id, policy, checks = nil, nil, 0
for _, row in rows do
    if row.id ~= id then id, policy = row.id, Setup.new() end
    policy:sample(row.now, row.trigger, row.frame)
    local frozen = false
    if row.operation == 1 then frozen = policy:freeze_launch(row.now)
    elseif row.operation == 2 then policy:cancel_launch()
    elseif row.operation == 3 then policy:landed() end
    local actual = {policy:desired(false), policy:desired(true), policy.base,
        policy.launch, policy.down, frozen}
    for i = 1, 6 do
        checks += 1
        assert(actual[i] == row.expected[i], "setup parity: fixture "..row.id..
            " time "..row.now.." field "..i.." expected "..tostring(row.expected[i])..
            " got "..tostring(actual[i]))
    end
end
print(checks.." setup policy parity checks passed")
"""
path = args.output / "setup-parity.luau"
path.write_text(script)
result = subprocess.run([str(args.luau_runner), str(path)], capture_output=True, text=True)
(args.output / "setup-parity.log").write_text(result.stdout + result.stderr)
print(result.stdout + result.stderr, end="")
raise SystemExit(result.returncode)
