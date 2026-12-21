from pathlib import Path
import tempfile
import unittest
import xml.etree.ElementTree as ET

import msvc_preflight as gate


class TestPreflight(unittest.TestCase):
    def test_only_preexisting_seh_statement_can_report_6320(self):
        from unittest.mock import patch
        warning = str(gate.ROOT / "Engine/Core/Platform/memory.h") + "(29): warning C6320: filter"
        with patch.object(gate, "source_diff", return_value="@@ -28 +28 @@"):
            gate.check_analysis(warning)
            for code in ("C6011", "C4456", "C4244", "C6385"):
                with self.assertRaises(RuntimeError):
                    gate.check_analysis(warning + "\n" + warning.replace("C6320", code))
        for diff in ("@@ -20,0 +28,2 @@", "@@ -30 +29 @@"):
            with patch.object(gate, "source_diff", return_value=diff):
                with self.assertRaises(RuntimeError):
                    gate.check_analysis(warning)
                for code in ("C6262", "C6326", "C28020", "C6336"):
                    with self.assertRaises(RuntimeError):
                        gate.check_analysis(warning.replace("C6320", code))
        with self.assertRaises(RuntimeError):
            gate.check_analysis(warning.replace("(29)", "(28)"))

    def test_constant_analysis_is_limited_to_reviewed_copied_fixture_code(self):
        from unittest.mock import patch
        path = gate.BUILD / "Extension/ArcadeMode/Test/manual_channel_reservation/generated/current.cpp"
        line = "!(physical_buttons & (classic_a | 0x0030u)) &&"
        with patch.object(gate, "reference_lines", return_value={line}):
            self.assertTrue(gate.fixture_constant(path, line, 6240))
            self.assertFalse(gate.fixture_constant(path, line + " true", 6240))
            self.assertFalse(gate.fixture_constant(path, line, 6011))
            self.assertFalse(gate.fixture_constant(gate.BUILD / "unknown.cpp", line, 6240))
            self.assertFalse(gate.fixture_constant(path, line, 6285))

    def test_sdk_naming(self):
        self.assertTrue(gate.risky_name("const float far=.029f+time;"))
        self.assertTrue(gate.risky_name("struct interface {"))
        self.assertFalse(gate.risky_name("const float return_limit = 0; // near"))
        self.assertFalse(gate.risky_name("const auto far_wall = 4;"))

    def test_sdk_names_in_a_declaration_list(self):
        for line in ("std::uintptr_t type{},interface{},child{};",
                     "int *far;", "int id, small;", "void near();",
                     "auto OUT = 2;", "long double small;", "const float far=.029f+time;"):
            with self.subTest(line=line):
                self.assertTrue(gate.risky_name(line))
        for line in ('auto s="float far";', "float x=other.interface;",
                     "int x = f(0, near);", "int normal; // int near;",
                     "/* int far; */ float plot;", "auto far_wall=2;"):
            with self.subTest(line=line):
                self.assertFalse(gate.risky_name(line))

    def test_initialized_names_and_nested_commas(self):
        for line in ("unsigned first = 0, near = 1;", "int farthest{3}, far{4};",
                     "const auto a = f(4, 5), b{2}, small = 1;",
                     "int a[2]{1,2}, * const interface = ptr;",
                     "int *const near = p;", "bool ok(true), OUT(false);"):
            with self.subTest(line=line):
                self.assertTrue(gate.risky_name(line))
        for line in ("int x = f(1, near);", "auto t{f(2, far)};",
                     "auto v = [](int i) { return f(i, ERROR); };",
                     "auto p = pair<int, small>{};", 'auto msg = "a, near";',
                     "int x = f(1, 2); log(x, OUT);"):
            with self.subTest(line=line):
                self.assertFalse(gate.risky_name(line))

    def test_submission_requires_exactly_one_destination_parent(self):
        from unittest.mock import patch
        import pre_submit
        parent, head, tree = "1"*40, "2"*40, "3"*40
        for parents, argument, accepted in (
            ([parent], parent, True), ([parent], "HEAD", False),
            ([parent], head, False), ([parent], "4"*40, False),
            ([parent, "4"*40], parent, False), ([], parent, False)
        ):
            header = "tree " + tree + "\n" + "".join("parent " + p + "\n" for p in parents)
            with self.subTest(parents=parents, argument=argument), patch.object(
                    gate, "git", side_effect=[head, header + "\nmessage", tree, ""]):
                if accepted:
                    self.assertEqual(pre_submit.snapshot(argument), (head, tree))
                else:
                    with self.assertRaises(RuntimeError):
                        pre_submit.snapshot(argument)

    def test_direct_numeric_limit_call_is_advisory(self):
        patch = ("@@ -3 +4,2 @@\n+if(v == std::numeric_limits<unsigned>::max())\n"
                 "+    return (std::numeric_limits<int>::min)();")
        issues = list(gate.lint_patch(Path("a.h"), patch))
        self.assertEqual([i[:3] for i in issues], [("review", "a.h", 4)])

    def test_report_all_sdk_errors_once_across_ranges(self):
        patch = ("+++ b/source.h\n@@ -1 +5,2 @@\n-float small;\n+int a;\n"
                 "+unsigned a{},interface{};\n@@ -13 +19 @@\n+float far;\n")
        issues = list(gate.lint_patch(Path("source.h"), patch))
        other = list(gate.lint_patch(Path("wrapper.cpp.in"), "@@ -0,0 +1 @@\n+int near;"))
        with self.assertRaises(RuntimeError) as error:
            gate.report_lint(issues + issues + other)
        result = str(error.exception)
        self.assertEqual(result.count("Windows SDK name collision"), 3)
        for where in ("source.h:6:", "source.h:19:", "wrapper.cpp.in:1:"):
            self.assertIn(where, result)

    def test_transitive_and_deleted_header(self):
        with tempfile.TemporaryDirectory() as folder:
            a, b, c, d = (Path(folder) / n for n in ("a.h", "b.h", "c.cpp", "d.cpp"))
            b.write_text('# include "child/a.h"\n#include "c.cpp"')
            c.write_text('#include <B.h>')
            d.write_text('int x;')
            self.assertEqual(gate.impact({b, c, d}, {a}), {b, c})
            self.assertEqual(gate.impact({b, c, d}, {d}), {d})
            self.assertEqual(gate.impact({b, c, d}, {Path("CMakeLists.txt")}), {b, c, d})

    def test_historical_consumers(self):
        files = {gate.ROOT / p for p in gate.git("ls-files", "-z").split("\0")
                 if p and gate.native(Path(p))}
        for header, names in (
                ("Extension/Skater/landing_redirect.h",
                 ["client_noclip.cpp", "control_program_tests.cpp"]),
                ("Extension/Objects/rail_candidate.h",
                 ["placement_adapters.cpp", "placement_motion_tests.cpp"])):
            found = {p.name for p in gate.impact(files, {gate.ROOT / header})}
            self.assertTrue(set(names) <= found, found)

    def test_preserve_consumer_settings_and_compile_wrapper(self):
        with tempfile.TemporaryDirectory() as folder:
            base = Path(folder).resolve()
            project = base / "test.vcxproj"
            project.write_text(f'''<Project xmlns="{gate.NS[1:-1]}">
              <ItemDefinitionGroup><ClCompile><LanguageStandard>stdcpp23</LanguageStandard>
              <PreprocessorDefinitions>DEV</PreprocessorDefinitions></ClCompile></ItemDefinitionGroup>
              <ItemGroup><ClCompile Include="wrapper.cpp"><AdditionalOptions>/FIforced.h
              %(AdditionalOptions)</AdditionalOptions></ClCompile>
              <ClCompile Include="unrelated.cpp"/></ItemGroup></Project>''')
            picked = gate.select(project, {base / "wrapper.cpp"}, base / "out")
            self.assertEqual(len(picked), 1)
            xml = project.read_text()
            for flag in ("Level4", "TreatWarningAsError>true", "/we4456", "/we4267",
                         "stdcpp23", "DEV", "/FIforced.h", "/analyze", "wrapper.cpp"):
                self.assertIn(flag, xml)
            self.assertNotIn("unrelated.cpp", xml)
            self.assertEqual(len(list(gate.sources(ET.parse(project), base))), 1)


    def test_every_generated_consumer_is_required(self):
        with tempfile.TemporaryDirectory() as folder:
            base = Path(folder).resolve()
            unit = base / "arcade_wallplant_wrapper_tests.cpp"
            unit.write_text("int x;")
            model = {("normal", unit), ("hud", unit)}
            projects = []
            for name in ("normal", "hud"):
                project = base / (name + ".vcxproj")
                projects.append(project)
                project.write_text(f'<Project xmlns="{gate.NS[1:-1]}"><ItemGroup>'
                                   f'<ClCompile Include="{unit.name}"/></ItemGroup></Project>')
            self.assertEqual(gate.verify_inputs(model, projects, base, set()), model)
            with self.assertRaisesRegex(RuntimeError, "Missing project consumers"):
                gate.verify_inputs(model, projects[:1], base, set())
            unit.write_bytes(b"")
            with self.assertRaisesRegex(RuntimeError, "Missing generated"):
                gate.verify_inputs(model, projects, base, set())
            unit.unlink()
            with self.assertRaisesRegex(RuntimeError, "Missing generated"):
                gate.verify_inputs(model, projects, base, set())

    def test_generated_flag_survives_other_configuration(self):
        with tempfile.TemporaryDirectory() as folder:
            base = Path(folder).resolve()
            project = base / "debug.vcxproj"
            project.write_text(f'<Project xmlns="{gate.NS[1:-1]}"><ItemGroup>'
                               '<ClCompile Include="unit.cpp">'
                               '<AdditionalOptions Condition="debug">/FIspecial.h</AdditionalOptions>'
                               '</ClCompile></ItemGroup></Project>')
            gate.select(project, {base / "unit.cpp"}, base / "obj")
            _, item, _ = next(gate.sources(ET.parse(project), base))
            default, debug = item.findall(gate.NS + "AdditionalOptions")
            self.assertNotIn("Condition", default.attrib)
            self.assertIn("/FIspecial.h", debug.text)
            for node in (default, debug):
                for flag in ("/we4459", "/we4244", "/analyze"):
                    self.assertIn(flag, node.text)

    def test_coverage_includes_header_consumers_without_direct_changes(self):
        header = gate.ROOT / "Engine/a.h"
        unit = gate.ROOT / "Extension/Test/probe.cpp"
        vendor = gate.ROOT / "External/vendor/platform.cpp"
        files = {header, unit, vendor}
        with self.assertRaisesRegex(RuntimeError, "probe.cpp"):
            gate.verify_coverage(set(), files, {header})
        gate.verify_coverage({("test", unit)}, files, {header})
        with self.assertRaisesRegex(RuntimeError, "platform.cpp"):
            gate.verify_coverage({("test", unit)}, files, {vendor})

    def test_preflight_generators_compile_their_consumers(self):
        root = gate.ROOT
        targets = {root / p for p in (
            "Extension/ArcadeMode/Test/arcade_wallplant_disabled_tests.cpp",
            "Extension/ArcadeMode/arcade_wallplant_runtime.cpp",
            "Extension/Skater/Test/air_curve_trace_tests.cpp",
            "Extension/ArcadeMode/Test/balance_envelope.cpp")}
        files = targets | {root / "Extension/Skater/Test/control_program_tests.cpp"}
        for change in ("preflight_sources.cmake", "preflight/CMakeLists.txt"):
            config = root / "contrib/arcade-mode/ci" / change
            self.assertEqual(gate.impact(files, {config}), targets)
            self.assertEqual(gate.impact(files, {config, root / "CMakeLists.txt"}), files)

    def test_no_output_for_wrong_sha(self):
        import os
        from unittest.mock import patch
        with patch.dict(os.environ, GITHUB_SHA="b" * 40), \
                patch.object(gate, "git", return_value="a" * 40):
            with self.assertRaisesRegex(RuntimeError, "exact clean workflow SHA"):
                gate.run()

    def test_compile_rejection_does_not_start_backlog(self):
        from unittest.mock import patch
        jobs = [("msbuild", Path(f"target{i}.vcxproj"), []) for i in range(9)]
        jobs.append(("msbuild", Path("dingosdk_runtime.vcxproj"), []))
        with patch.object(gate, "compile_project", side_effect=RuntimeError("compiler error")) as invoke:
            with self.assertRaisesRegex(RuntimeError, "compiler error"):
                gate.compile_all(jobs)
            self.assertLessEqual(invoke.call_count, 2)
            self.assertIn(jobs[-1], [c.args[0] for c in invoke.call_args_list])
        with patch.object(gate, "compile_project") as invoke:
            gate.compile_all(jobs)
            self.assertEqual(invoke.call_count, len(jobs))

    def test_collect_every_completed_object_analysis_before_failing(self):
        from unittest.mock import patch
        jobs = [("msbuild", Path(f"t{i}.vcxproj"), []) for i in range(5)]
        with patch.object(gate, "compile_project", side_effect=gate.AnalysisFailure("warning")) as run:
            with self.assertRaises(gate.ObjectFailure) as error:
                gate.compile_all(jobs)
            self.assertEqual(run.call_count, len(jobs))
            self.assertEqual(str(error.exception).count("warning"), len(jobs))

    def test_report_rejected_projects_together(self):
        from unittest.mock import patch
        failures = [gate.ObjectFailure("bad object"), gate.AnalysisFailure("bad analysis"), None]
        with patch.object(gate, "compile_project", side_effect=failures) as run:
            with self.assertRaises(gate.ObjectFailure) as error:
                gate.compile_all([("msbuild", Path(f"u{i}.vcxproj"), []) for i in range(3)])
            self.assertEqual(run.call_count, 3)
            self.assertIn("bad object", str(error.exception))
            self.assertIn("bad analysis", str(error.exception))

    def test_no_false_success_when_compiler_skips(self):
        from unittest.mock import patch
        with patch("msvc_preflight.subprocess.run") as run:
            run.return_value.stdout = ""
            with self.assertRaisesRegex(RuntimeError, "skipped"):
                gate.compile_project(("msbuild", Path("test.vcxproj"),
                                      [(gate.ROOT / "a.cpp", Path("missing.obj"))]))
            self.assertTrue(run.call_args.kwargs["check"])
            self.assertIn("/t:ClCompile", run.call_args.args[0])


if __name__ == "__main__":
    unittest.main()
