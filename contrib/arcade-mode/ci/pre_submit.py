"""Fast read-only checks of a clean, trusted, committed ReSkate candidate."""
import argparse
import concurrent.futures
import os
import re
from pathlib import Path
import subprocess
import sys

import msvc_preflight as gate


def snapshot(destination):
    if not re.fullmatch(r"[0-9a-f]{40}", destination):
        raise RuntimeError("Supply the full lowercase destination SHA")
    head = gate.git("rev-parse", "--verify", "HEAD").strip()
    # Inspect the literal commit. A merge or a different ancestor is not
    # the single-parent object the connector is expected to publish.
    header = gate.git("cat-file", "commit", head).split("\n\n", 1)[0].splitlines()
    if [line for line in header if line.startswith("parent ")] != ["parent " + destination]:
        raise RuntimeError("Destination must be the candidate's only direct parent")
    tree = gate.git("rev-parse", "--verify", head + "^{tree}").strip()
    if gate.git("status", "--porcelain", "--untracked-files=normal"):
        raise RuntimeError("Check a clean candidate in a separate worktree")
    return head, tree


def check_sdk(destination):
    findings = set()
    for base in sorted({gate.BASE, destination}):
        ref = gate.git("rev-parse", "--verify", "--end-of-options", base + "^{commit}").strip()
        gate.git("merge-base", "--is-ancestor", ref, "HEAD")
        paths = {gate.ROOT / s for s in gate.git("diff", "--no-renames", "--name-only",
                                                "-z", ref, "HEAD").split("\0") if s}
        findings.update(gate.lint(ref, paths))
    gate.report_lint(findings)


def suite(script, args):
    path = Path(__file__).resolve().parent
    job = subprocess.run([sys.executable, "-B", str(path / script), *args],
                         cwd=gate.ROOT, timeout=180, stdout=subprocess.PIPE,
                         stderr=subprocess.STDOUT, text=True, errors="replace")
    if job.returncode:
        raise RuntimeError(job.stdout or f"Exit {job.returncode}")


def main():
    os.environ.update(GIT_OPTIONAL_LOCKS="0", GIT_NO_REPLACE_OBJECTS="1")
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument("--before", required=True, help="Destination before the proposed update")
    args = parser.parse_args()
    head, tree = snapshot(args.before)
    suites = [
        ("workflow security", "../test_security.py", ["WorkflowSecurity.test_permissions_and_action_pins"]),
        ("policy", "test_policy.py", []),
        ("Windows rules", "test_msvc_preflight.py", []),
    ]
    ok = True
    with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
        jobs = [(label, pool.submit(suite, script, options)) for label, script, options in suites]
        jobs.append(("Windows identifiers", pool.submit(check_sdk, args.before)))
        for label, job in jobs:
            try:
                job.result()
                print("PASS", label)
            except (RuntimeError, OSError, subprocess.SubprocessError) as exc:
                ok = False
                print("FAIL", label, str(exc), file=sys.stderr)
    if snapshot(args.before) != (head, tree):
        raise RuntimeError("Candidate changed during checks")
    if ok:
        print(f"Local checks passed for commit {head} tree {tree} "
              f"parent {args.before} floor {gate.BASE}")
    return 0 if ok else 1


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (RuntimeError, OSError, subprocess.SubprocessError) as error:
        print("Incomplete checks", error, file=sys.stderr)
        sys.exit(2)
