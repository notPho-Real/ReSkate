"""Compare the migrated push policy with the retained native implementation."""
import argparse
import subprocess
from pathlib import Path

parser = argparse.ArgumentParser()
parser.add_argument("--reference", type=Path, required=True)
parser.add_argument("--luau-runner", type=Path, required=True)
parser.add_argument("--output", type=Path, required=True)
args = parser.parse_args()
root = Path(__file__).resolve().parents[1]
args.output.mkdir(parents=True, exist_ok=True)
reference = subprocess.run([str(args.reference)], capture_output=True, text=True, check=True)
(args.output / "push-reference.luau").write_text(reference.stdout)
script = "local Push = (function()\n" + (root / "plugin/push.lua").read_text() + "\nend)()\n"
script += "local rows = (function()\n" + reference.stdout + "\nend)()\n"
script += """
local id, policy, checks = nil, nil, 0
for _, row in rows do
    if row.id ~= id then id, policy = row.id, Push.new() end
    if row.reset then policy:reset() end
    local output = policy:poll(row.now, row.x, row.y, row.speed, row.gameplay, row.permitted)
    assert(output == row.output, "push output: fixture "..row.id.." time "..row.now)
    assert(policy:movement_intent() == row.movement, "movement intent: fixture "..row.id.." time "..row.now)
    checks += 2
end
print(checks.." push policy parity checks passed")
"""
path = args.output / "push-parity.luau"
path.write_text(script)
result = subprocess.run([str(args.luau_runner), str(path)], capture_output=True, text=True)
(args.output / "push-parity.log").write_text(result.stdout + result.stderr)
print(result.stdout + result.stderr, end="")
raise SystemExit(result.returncode)
