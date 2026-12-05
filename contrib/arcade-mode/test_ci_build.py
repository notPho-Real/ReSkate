"""Build regressions for optional assets and the existing Windows preflight gate."""
import os
import re
import shlex
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]


@unittest.skipUnless(shutil.which("cmake"), "CMake is required for generator integration")
class OptionalAssetTests(unittest.TestCase):
    def test_add_remove_modify_and_noop(self):
        with tempfile.TemporaryDirectory() as temporary:
            source = Path(temporary) / "source"
            build = Path(temporary) / "build"
            source.mkdir()
            module = (ROOT / "cmake/OptionalAssets.cmake").as_posix()
            (source / "CMakeLists.txt").write_text(
                'cmake_minimum_required(VERSION 3.24)\nproject(Assets NONE)\n'
                f'include("{module}")\n'
                'message(STATUS "ASSET_CONFIGURE")\n'
                'get_property(watched DIRECTORY PROPERTY CMAKE_CONFIGURE_DEPENDS)\n'
                'file(WRITE "${CMAKE_BINARY_DIR}/watched.txt" "${watched}")\n')

            def run(*args):
                return subprocess.run(["cmake", *map(str, args)], check=True,
                                      capture_output=True, text=True).stdout

            run("-S", source, "-B", build)
            self.assertNotIn("ASSET_CONFIGURE", run("--build", build))
            asset = source / "assets/emotes/emotes.json"
            asset.parent.mkdir(parents=True)
            asset.write_text("{}")
            self.assertIn("ASSET_CONFIGURE", run("--build", build))
            watched = (build / "watched.txt").read_text().split(";")
            self.assertTrue(any(asset.samefile(name) for name in watched))
            self.assertTrue(all(Path(name).is_file() for name in watched))
            self.assertNotIn("ASSET_CONFIGURE", run("--build", build))
            asset.write_text('{"changed":true}')
            # Coarse Windows filesystem timestamps must still make this newer
            # than the generated stamp; no timer sleep is needed in the test.
            stamp = build / "CMakeCache.txt"
            newer = max(asset.stat().st_mtime, stamp.stat().st_mtime) + 2
            os.utime(asset, (newer, newer))
            self.assertIn("ASSET_CONFIGURE", run("--build", build))
            asset.unlink()
            self.assertIn("ASSET_CONFIGURE", run("--build", build))
            self.assertEqual((build / "watched.txt").read_text(), "")
            self.assertNotIn("ASSET_CONFIGURE", run("--build", build))



class WindowsPreflightTests(unittest.TestCase):
    @staticmethod
    def command(name):
        workflow = (ROOT / ".github/workflows/arcade-validation.yml").read_text()
        step = workflow.split("      - name: " + name + "\n", 1)[1].split("\n      - ", 1)[0]
        return shlex.split(step.split("        run: ", 1)[1].splitlines()[0])

    def test_plugin_host_builds_in_existing_preflight(self):
        command = self.command("Compile Windows test preflight")
        targets = command[command.index("--target") + 1:]
        self.assertIn("dingosdk_plugin_tests", targets)
        self.assertNotIn("dingosdk_runtime", targets)
        self.assertNotIn("dingosdk_launcher", targets)
        workflow = (ROOT / ".github/workflows/arcade-validation.yml").read_text()
        self.assertIn("-DDINGOSDK_BUILD_PLUGIN_TESTS=ON", workflow)

    @unittest.skipUnless(shutil.which("ctest") and shutil.which("cmake"), "CTest and CMake are required")
    def test_actual_preflight_filter_reports_plugin_failure(self):
        command = self.command("Run Windows test preflight")
        pattern = command[command.index("-R") + 1]
        self.assertIsNotNone(re.fullmatch(pattern, "plugins"))
        self.assertIn("--output-on-failure", command)
        self.assertIn("--no-tests=error", command)
        with tempfile.TemporaryDirectory() as directory:
            cmake = Path(shutil.which("cmake")).as_posix()
            # Exercise the workflow regex with CTest itself. A real host failure
            # must fail this early gate, while runtime-only tests stay outside it.
            Path(directory, "CTestTestfile.cmake").write_text(
                f'add_test(plugins "{cmake}" -E false)\n'
                f'add_test(control_program "{cmake}" -E true)\n'
                f'add_test(runtime_dll_smoke "{cmake}" -E false)\n')
            result = subprocess.run(["ctest", "--test-dir", directory, "-R", pattern,
                "--output-on-failure", "--no-tests=error"], capture_output=True, text=True)
            self.assertNotEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertIn("plugins", result.stdout)
            self.assertIn("control_program", result.stdout)
            self.assertNotIn("runtime_dll_smoke", result.stdout)
            self.assertIn("50% tests passed", result.stdout)

if __name__ == "__main__":
    unittest.main()
