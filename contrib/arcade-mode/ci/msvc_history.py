"""Reproduce failures through original runtime callers, then swap only the fixed header."""
from io import BytesIO
from pathlib import Path
import subprocess
import xml.etree.ElementTree as ET
from zipfile import ZipFile

from msvc_preflight import ROOT, BUILD, NS, sources, select, command, impact, native

CASES = (
    (826, "07324ece9b0de9e778c33cac4f650f0b4635b51a", "ffab3f3823aea0965280745133b1b87bf795da32",
     "Extension/Skater/client_noclip.cpp", "Extension/Skater/landing_redirect.h", "C2513"),
    (845, "dc2d42959148df3bf725fd186763b86977807a57", "abf3a17b4359eff48ae14af4398ec42233320a21",
     "Extension/Objects/placement_adapters.cpp", "Extension/Objects/rail_candidate.h", "C4324"),
)


def replay(engine, number, bad, good, caller, header, diagnostic):
    root = BUILD / f"history-{number}"
    archive = subprocess.check_output(["git", "archive", "--format=zip", bad,
                                       "Engine", "Extension", "Runtime"], cwd=ROOT)
    with ZipFile(BytesIO(archive)) as snapshot:
        for member in snapshot.namelist():
            if Path(member).suffix.lower() in (".cpp", ".h", ".hpp", ".inl", ".inc"):
                snapshot.extract(member, root)
    units = {p for p in root.rglob("*") if native(p)}
    if root / caller not in impact(units, {root / header}):
        raise RuntimeError(f"Selector missed historical header consumer {caller}")
    for fixed in (False, True):
        if fixed:
            (root / header).write_bytes(subprocess.check_output(["git", "show", good + ":" + header], cwd=ROOT))
        project = BUILD / f"control{number}_{int(fixed)}.vcxproj"
        tree = ET.parse(BUILD / "dingosdk_runtime.vcxproj")
        for _, item, path in sources(tree, BUILD):
            if path == ROOT / caller:
                item.set("Include", str(root / caller))
                ET.SubElement(item, NS + "AdditionalIncludeDirectories").text = (
                    str(root) + ";%(AdditionalIncludeDirectories)")
        tree.write(project, encoding="utf-8", xml_declaration=True)
        selected = select(project, {root / caller}, root / project.stem, analysis=False)
        if len(selected) != 1:
            raise RuntimeError(f"Missing historical consumer {caller}")
        result = subprocess.run(command(engine, project), cwd=BUILD, stdout=subprocess.PIPE,
                                stderr=subprocess.STDOUT, text=True, errors="replace")
        matches = [line for line in result.stdout.splitlines()
                   if Path(header).name in line and diagnostic in line]
        if fixed:
            ok = result.returncode == 0 and selected[0][1].is_file() and selected[0][1].stat().st_size > 0
        else:
            ok = result.returncode != 0 and matches and (number != 845 or "C2220" in result.stdout)
        if not ok:
            raise RuntimeError(result.stdout)
        print(number, caller, "fixed header compiled" if fixed else matches[0], flush=True)


if __name__ == "__main__":
    for case in CASES:
        replay((BUILD / "preflight-msbuild.txt").read_text().strip(), *case)
