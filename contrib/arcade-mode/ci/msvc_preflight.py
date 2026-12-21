"""Compile only the impacted objects in disposable, production-generated VS projects."""
import concurrent.futures
import functools
import json
import os
from pathlib import Path
import re
import subprocess
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[3]
BUILD = ROOT / "build/vs2022-x64"
# Reviewed green integration floor. Never advance to an unverified parent on a red stack.
BASE = "0b62277669b43395f942c345558d6e569b27f819"
UNITS = {".c", ".cc", ".cpp", ".cxx"}
HEADERS = {".h", ".hh", ".hpp", ".hxx", ".inc", ".inl", ".ipp", ".tpp"}
SDK_NAMES = re.compile(r"\b(?:far|near|small|interface|pascal|ERROR|DELETE|OPTIONAL|IN|OUT)\b")
INCLUDE = re.compile(r'^\s*#\s*include\s+(.+)$', re.M)
NS = "{http://schemas.microsoft.com/developer/msbuild/2003}"
ET.register_namespace("", NS[1:-1])
# Shadow locals, members, globals and parameters. Reject loss of precision, sign or size.
STRICT = " ".join("/we" + str(n) for n in
                  (4456, 4457, 4458, 4459, 4244, 4267, 4305, 4389, 4018, 4838))


def git(*args):
    return subprocess.check_output(["git", *args], cwd=ROOT).decode("utf-8", "surrogateescape")


def native(path):
    return path.suffix.lower() in UNITS | HEADERS or path.name.endswith((".cpp.in", ".h.in"))


# The real MSVC preprocessor remains authoritative. Retain the existing
# declaration check and cover pointer-sized and comma-separated names.
_TYPES = re.compile(r"\b(?:auto|bool|char|short|int|long|float|double|unsigned|size_t|"
                    r"struct|class|enum|u?int(?:\d+|ptr)_t|void)\b")
_NAME = r"\s*(?:[*&]\s*(?:(?:const|volatile)\b\s*)*)*([A-Za-z_]\w*)"
_DECL = re.compile(_TYPES.pattern + r"(?:\s+(?:const|volatile|long|int|double)\b)*" + _NAME)
_NEXT = re.compile(_NAME)
_LIMIT = re.compile(r"\bnumeric_limits\s*<[^;()]+?>\s*::\s*(?:max|min)\s*\(\s*\)")
_MASK = re.compile(r"""//.*|/\*.*?(?:\*/|$)|"(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*'""")


def next_declaration(code, start):
    # Scan only one declarator. Commas in calls, subscripts, braced values,
    # lambda bodies and template argument lists do not start new names.
    pairs = {"(": ")", "[": "]", "{": "}"}
    stack = []
    initialized = False
    for i in range(start, len(code)):
        c = code[i]
        if c in pairs:
            stack.append(pairs[c])
        elif stack and c == stack[-1]:
            stack.pop()
        elif stack:
            continue
        elif c == ",":
            return _NEXT.match(code, i + 1)
        elif c in ";)]}":
            break
        elif c == "=":
            initialized = True
        elif not c.isspace() and not initialized:
            break
        elif c == "<" and code[i - 1] not in " <" and ">" in code[i + 1:]:
            stack.append(">")
    return None


def risky_name(line):
    code = _MASK.sub(" ", line)
    # Check every type token so a second type in multi-word declarations
    # can still introduce a name.
    for token in _TYPES.finditer(code):
        decl = _DECL.match(code, token.start())
        while decl:
            if SDK_NAMES.fullmatch(decl[1]):
                return True
            decl = next_declaration(code, decl.end())
    return False


def lint_patch(path, patch):
    number = None
    for line in patch.splitlines():
        hunk = re.match(r"^@@ -[0-9,]+ \+(\d+)", line)
        if hunk:
            number = int(hunk[1])
        elif number is not None and line.startswith("+"):
            if risky_name(line[1:]):
                yield ("error", str(path), number, "Windows SDK name collision")
            if _LIMIT.search(_MASK.sub(" ", line[1:])):
                yield ("review", str(path), number, "Check Windows min/max macro visibility")
            number += 1
        elif number is not None and line.startswith(" "):
            number += 1


def lint(base, paths):
    for path in sorted(paths):
        if native(path) and path.is_file() and "External" not in path.parts:
            patch = git("diff", "--no-ext-diff", "--no-textconv", "-U0",
                        base, "HEAD", "--", str(path))
            yield from lint_patch(path.relative_to(ROOT), patch)


def report_lint(issues):
    errors = []
    for level, path, number, message in sorted(set(issues)):
        text = f"{path}:{number}: {message}"
        if level == "error":
            errors.append(text)
        else:
            print("Review", text)
    if errors:
        raise RuntimeError("\n".join(errors))


def impact(files, changes):
    """Over-approximate by basename, including deleted/renamed files and indirect includes."""
    # These test-local directories produce only generated objects. Every
    # generated (project, source) pair is mandatory, even on a script-only edit.
    local = {"runtime_reset", "manual_channel_reservation", "manual_reservation_consumer"}
    changes = {p for p in changes if not (p.name == "CMakeLists.txt"
               and p.parent.name in local and p.parent.parent == ROOT / "Extension/ArcadeMode/Test")}
    # This hook owns only the extra object probes. They are selected
    # whenever its definition changes. General CMake edits still fan out.
    scripts = ROOT / "contrib/arcade-mode/ci"
    hooks = {scripts / "preflight_sources.cmake", scripts / "preflight/CMakeLists.txt"}
    if hooks & changes:
        changes = (changes - hooks) | {ROOT / "Extension/Skater/Test/air_curve_trace_tests.cpp",
                                       ROOT / "Extension/ArcadeMode/Test/balance_envelope.cpp",
                                       ROOT / "Extension/ArcadeMode/Test/arcade_wallplant_disabled_tests.cpp",
                                       ROOT / "Extension/ArcadeMode/arcade_wallplant_runtime.cpp"}
    affected = {p.name.casefold() for p in changes}
    if any(p.name == "CMakeLists.txt" or p.suffix in (".cmake", ".props", ".targets")
           or p.name == "CMakePresets.json" or p.name.endswith(".h.in")
           or p.suffix in (".hlsl", ".json") for p in changes):
        return set(files)
    if not any(native(p) for p in changes):
        return set()
    reverse = {}
    for path in files:
        code = path.read_text(encoding="utf-8", errors="replace").replace("\\\n", "")
        for raw in INCLUDE.findall(code):
            match = re.match(r'\s*["<]([^">]+)[">]', raw)
            if not match:
                # Vendored ImGui and SQLite have private optional include macros.
                # Fan out through those libraries only for vendor/config edits.
                if ("External" not in path.parts or any("External" in c.parts or
                        c.name == "imconfig.h" for c in changes)):
                    affected.add(path.name.casefold())
                continue
            key = match[1].replace("\\", "/").split("/")[-1].casefold()
            reverse.setdefault(key, set()).add(path.name.casefold())
    todo = list(affected)
    while todo:
        for consumer in reverse.get(todo.pop(), set()) - affected:
            affected.add(consumer)
            todo.append(consumer)
    return {p for p in files if p.name.casefold() in affected}


def sources(tree, directory):
    for group in tree.getroot().findall(NS + "ItemGroup"):
        for item in group.findall(NS + "ClCompile"):
            if "Include" in item.attrib:
                yield group, item, (directory / item.attrib["Include"]).resolve()


def select(project, selected, out, analysis=True):
    """Leave inherited paths, forced includes, defines, runtime and language mode intact."""
    tree = ET.parse(project)
    expected = []
    for group, item, source in list(sources(tree, project.parent)):
        if source not in selected:
            group.remove(item)
            continue
        obj = out / f"{len(expected)}.obj"
        expected.append((source, obj))
        opts = item.findall(NS + "AdditionalOptions")
        if not opts:
            opt = ET.SubElement(item, NS + "AdditionalOptions")
            opt.text = "%(AdditionalOptions)"
            opts = [opt]
        # Conditioned options for another configuration must not swallow these checks.
        suffix = " " + STRICT + (" /analyze /analyze:WX-" if analysis else "")
        for opt in opts:
            opt.text = (opt.text or "") + suffix
        if all("Condition" in each.attrib for each in opts):
            fallback = ET.Element(NS + "AdditionalOptions")
            fallback.text = "%(AdditionalOptions)" + suffix
            item.insert(0, fallback)
        for key, value in (("ObjectFileName", str(obj)), ("WarningLevel", "Level4"),
                           ("TreatWarningAsError", "true")):
            for old in item.findall(NS + key):
                item.remove(old)
            ET.SubElement(item, NS + key).text = value
    if expected:
        out.mkdir(parents=True, exist_ok=False)
        # Never touch the production build directory on another job or run a link step.
        tree.write(project, encoding="utf-8", xml_declaration=True)
    return expected


def command(engine, project):
    return [engine, str(project), "/nologo", "/v:minimal", "/t:ClCompile",
                    "/p:Configuration=Release", "/p:Platform=x64",
                    "/p:BuildProjectReferences=false", "/p:UseMultiToolTask=false"]


# Compiler warnings stay fatal everywhere. Surface every analyzer finding,
# and gate new lines against the installed green revision. This is a source
# comparison, not a claim that earlier builds ran the same analyzer.
ANALYSIS_BASE = "abf3a17b4359eff48ae14af4398ec42233320a21"


@functools.lru_cache(maxsize=None)
def source_diff(path):
    return git("diff", "-U0", ANALYSIS_BASE, "HEAD", "--", path.relative_to(ROOT).as_posix())


@functools.lru_cache(maxsize=None)
def reference_lines(source):
    return {line.strip() for line in git("show", ANALYSIS_BASE + ":" + source).splitlines()}


def fixture_constant(path, text, code):
    # These offline harnesses specialize a copy of production statements
    # with literal controls, including intentional rollback variants. Only
    # accept folding diagnostics for an identical reviewed expression.
    parts = path.relative_to(BUILD).parts
    if parts[:3] != ("Extension", "ArcadeMode", "Test") or len(parts) < 5:
        return False
    kind = parts[3]
    codes = {"ground_writer": {6240, 6285, 6326},
             "manual_channel_reservation": {6240, 6235, 6326},
             "manual_lifecycle": {6240, 6237, 6326},
             "manual_reservation_consumer": {6240, 6326}}
    if code not in codes.get(kind, ()) or len(text) < 24:
        return False
    source = ("Extension/Skater/client_noclip.cpp" if kind == "ground_writer"
              else "Extension/ArcadeMode/arcade_mode.cpp")
    if kind == "manual_channel_reservation" and text.endswith("|| result.flatland_triggers_owned);"):
        # generate.py copies up to the first closing parenthesis.
        text = text[:-1] + ");"
    if text in reference_lines(source):
        return True
    # The reservation harness supplies the same rail expression for its controls.
    return (kind == "manual_reservation_consumer" and text.startswith("const auto rail_pad=")
            and text in reference_lines("Extension/ArcadeMode/Test/manual_reservation_consumer/generate.py"))


def unchanged_location(path, line, code):
    if not path.is_relative_to(ROOT) or not path.is_file():
        return False
    lines = path.read_text(encoding="utf-8", errors="replace").splitlines()
    if not 1 <= line <= len(lines):
        return False
    text = lines[line-1].strip()
    if code == 6320 and not re.search(r"__except\s*\(EXCEPTION_EXECUTE_HANDLER\)", text):
        return False
    if BUILD in path.parents:
        # Generated project inputs are compiled in full. For stack estimates
        # on copied functions, require a matching original declaration.
        if code != 6262:
            return fixture_constant(path, text, code)
        if len(text) < 12:
            # A short signature such as void run() does not identify a
            # function. Require its surrounding lines in the same template.
            if line + 3 > len(lines):
                return False
            context = "\n".join(lines[line-1:line+3])
            parts = path.relative_to(BUILD).parts
            if parts[:3] == ("Extension", "ArcadeMode", "Test") and len(parts) >= 5:
                if parts[3] not in ("capture_schema4_emitter", "ground_writer"):
                    return False
                template = "/".join(parts[:4]) + "/fixture.cpp.in"
                return context in git("show", ANALYSIS_BASE + ":" + template).replace("\r\n", "\n")
            templates = git("ls-tree", "-r", "--name-only", ANALYSIS_BASE,
                            "Engine", "Extension", "Runtime").splitlines()
            return any(context in git("show", ANALYSIS_BASE + ":" + name).replace("\r\n", "\n")
                       for name in templates if name.endswith("/" + path.name + ".in"))
        return subprocess.run(
            ["git", "grep", "-q", "-F", "-e", text, ANALYSIS_BASE, "--", "Engine", "Extension", "Runtime"],
            cwd=ROOT).returncode == 0
    return code not in (6240, 6235, 6237, 6285) and outside_changes(line, source_diff(path))


def outside_changes(line, patch):
    for start, count in re.findall(r"^@@ -[\d,]+ \+(\d+)(?:,(\d+))? @@", patch, re.M):
        if int(start) <= line < int(start) + int(count or "1"):
            return False
    return True


class ObjectFailure(RuntimeError):
    """The compiler rejected a project, with full diagnostics in the log."""


class AnalysisFailure(ObjectFailure):
    """Object exists, but this project failed static analysis."""


def check_analysis(output):
    failures = []
    for line in output.splitlines():
        if not re.search(r"\bwarning C\d+:", line, re.I):
            continue
        match = re.match(r"^\s*(?:\d+>)?(.+?)\((\d+)(?:,\d+)?\)\s*:\s*warning C(6320|6262|28020|6326|6336|6240|6235|6237|6285):", line)
        if match and unchanged_location(Path(match[1]).resolve(), int(match[2]), int(match[3])):
            continue
        failures.append(line)
    if failures:
        raise AnalysisFailure("MSVC warnings found:\n" + "\n".join(failures))


def compile_project(job):
    engine, project, expected = job
    print(project.stem, *(os.path.relpath(p, ROOT) for p, _ in expected), flush=True)
    try:
        result = subprocess.run(command(engine, project), check=True, cwd=project.parent,
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                text=True, errors="replace")
    except subprocess.CalledProcessError as exc:
        print(exc.stdout, flush=True)
        raise ObjectFailure(f"{project.stem} failed with exit {exc.returncode}") from exc
    print(result.stdout, flush=True)
    missing = [str(src) for src, obj in expected if not obj.exists() or not obj.stat().st_size]
    if missing:
        raise RuntimeError(f"MSBuild skipped required inputs: {missing}")
    check_analysis(result.stdout)


def compile_all(jobs):
    # Run runtime and focused tests first. Let in-flight compiler invocations finish
    # and collect all source diagnostics. Infrastructure failures stop the gate.
    priority = ("dingosdk_runtime", "dingosdk_placement_motion_tests",
                "dingosdk_control_program_tests", "dingosdk_arcade_controller_route_tests")
    def rank(job):
        name = job[1].stem
        return priority.index(name) if name in priority else len(priority)
    pending = iter(sorted(jobs, key=rank))
    with concurrent.futures.ThreadPoolExecutor(max_workers=2) as pool:
        running = set()
        findings = []
        while True:
            while len(running) < 2:
                job = next(pending, None)
                if job is None:
                    break
                running.add(pool.submit(compile_project, job))
            if not running:
                if findings:
                    raise ObjectFailure("\n".join(findings))
                return
            finished, running = concurrent.futures.wait(
                running, return_when=concurrent.futures.FIRST_COMPLETED)
            for future in finished:
                try:
                    future.result()
                except ObjectFailure as finding:
                    # No dependent full build can start until all objects pass.
                    findings.append(str(finding))


def release_model(root, build):
    """Independent CMake inventory. One wrapper may be compiled by several projects."""
    reply = build / ".cmake/api/v1/reply"
    index, = reply.glob("index-*.json")
    model = json.loads(index.read_bytes())["reply"]["codemodel-v2"]
    config, = [c for c in json.loads((reply / model["jsonFile"]).read_bytes())["configurations"]
               if c["name"] == "Release"]
    pairs = set()
    for ref in config["targets"]:
        target = json.loads((reply / ref["jsonFile"]).read_bytes())
        for row in target.get("sources", []):
            path = (root / row["path"]).resolve()
            if "compileGroupIndex" in row and path.suffix.lower() in UNITS:
                pairs.add((target["name"], path))
    return pairs


def verify_inputs(model, projects, build, chosen):
    generated = {(name, path) for name, path in model if build in path.parents}
    if not any(p.name == "arcade_wallplant_wrapper_tests.cpp" for _, p in generated):
        raise RuntimeError("Missing Arcade wrapper configuration")
    expected = generated | {(name, p) for name, p in model if p in chosen}
    missing = {str(p) for _, p in expected if not p.is_file() or p.stat().st_size == 0}
    if missing:
        raise RuntimeError(f"Missing generated or source inputs: {sorted(missing)}")
    found = {(project.stem, path) for project in projects
             for _, _, path in sources(ET.parse(project), project.parent)}
    if expected - found:
        raise RuntimeError(f"Missing project consumers: {sorted(expected - found)}")
    return expected


def verify_coverage(model, files, changes):
    # A changed header can affect any consumer, including an opt-in test.
    # Reject missing first-party consumers even for header-only changes.
    configured = {p for _, p in model}
    missed = sorted(str(p.relative_to(ROOT)) for p in files - configured
                    if p.suffix.lower() in UNITS and
                    ("External" not in p.relative_to(ROOT).parts or p in changes))
    if missed:
        raise RuntimeError(f"Unconfigured translation units: {missed}")


def run():
    sha = os.environ["GITHUB_SHA"]
    if git("rev-parse", "HEAD").strip() != sha or git("status", "--porcelain", "-uno").strip():
        raise RuntimeError("Preflight requires the exact clean workflow SHA")
    engine = (BUILD / "preflight-msbuild.txt").read_text().strip()
    if not Path(engine).is_file():
        raise RuntimeError("VS 2022 MSBuild missing")
    files = {ROOT / s for s in git("ls-files", "-z").split("\0") if s and native(Path(s))}
    # Check the original push range as well. An intervening red commit must
    # not become the only baseline. A revert to the green floor is still an edit.
    event = json.loads(Path(os.environ["GITHUB_EVENT_PATH"]).read_bytes())
    before = event.get("pull_request", {}).get("base", {}).get("sha") or event.get("before")
    if not before or before == "0" * 40:
        parents = git("rev-list", "--parents", "-n", "1", sha).split()
        before = parents[1] if len(parents) > 1 else None
    chosen = set()
    changes = set()
    findings = set()
    for base in {BASE, before}:
        if not base or not re.fullmatch("[0-9a-f]{40}", base) or subprocess.run(
                ["git", "merge-base", "--is-ancestor", base, sha], cwd=ROOT).returncode:
            # A disconnected history must still compile every configured unit.
            # Disabled test groups are not necessarily changed files.
            chosen.update(files)
            continue
        changes.update(ROOT / p for p in git("diff", "--no-renames", "--name-only",
                                              "-z", base, sha).split("\0") if p)
        findings.update(lint(base, changes))
    report_lint(findings)
    chosen.update(impact(files, changes))
    model = release_model(ROOT, BUILD)
    names = {name for name, _ in model}
    projects = sorted(p for p in BUILD.rglob("*.vcxproj")
                      if "CMakeFiles" not in p.parts and p.stem in names)
    expected = verify_inputs(model, projects, BUILD, chosen)
    verify_coverage(model, files, changes)
    generated = {p for _, p in expected if BUILD in p.parents}
    jobs = []
    for index, project in enumerate(projects):
        selected = {p for owner, p in expected if owner == project.stem}
        if not selected:
            continue
        inputs = select(project, selected, BUILD / "gate" / str(index))
        if inputs:
            jobs.append((engine, project, inputs))
    compiled = [(project.stem, p) for _, project, inputs in jobs for p, _ in inputs]
    if not jobs or set(compiled) != expected or len(compiled) != len(expected):
        raise RuntimeError("Empty, duplicate or incomplete compilation plan")
    print(f"{sha}: {len(generated)} wrappers, {sum(len(j[2]) for j in jobs)} compilations")
    compile_all(jobs)
    if git("rev-parse", "HEAD").strip() != sha or git("status", "--porcelain", "-uno").strip():
        raise RuntimeError("Source changed during preflight")
    print("MSVC preflight passed", sha, flush=True)
    with open(os.environ["GITHUB_OUTPUT"], "a", encoding="utf-8") as output:
        print("validated=" + sha, file=output)


if __name__ == "__main__":
    run()
