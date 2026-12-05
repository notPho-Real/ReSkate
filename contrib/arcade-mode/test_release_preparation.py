import ast
from pathlib import Path
import tempfile
import unittest
from bind_levelout_worker import bind as bind_levelout, OLD
from bind_release_transport import bind as bind_transport
from release_worker_adapter import jobs, compact_comments, loader_size, LOADER_LIMIT
from prepare_release_workers import reserve_reset_receipt_time, bind_setup_entry


class BindingTests(unittest.TestCase):
    def test_current_trial_keeps_its_schedule_and_cannot_override_prerequisites(self):
        import prepare_release_workers as preparation
        import hashlib
        import json
        import zipfile
        from unittest.mock import patch
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            worker = root/'reviewed.py'
            data = b'# Core reviewed compact receipt and current runup\nvalue = 2.4\n'
            worker.write_bytes(data)
            overrides = {'ac25_vert_combo_trial': worker}
            package = root/'grind-casper/rate64/Arcade-Controls-observed-rate64.zip'
            package.parent.mkdir(parents=True)
            files = {f'file{i}.lua': hashlib.sha256(b'-- inert').hexdigest() for i in range(40)}
            with zipfile.ZipFile(package, 'w') as archive:
                for name in files:archive.writestr('arcade-controls/'+name, b'-- inert')
            pins = dict(observer_package_sha256=hashlib.sha256(package.read_bytes()).hexdigest(),
                        observer_manifest_sha256=hashlib.sha256((json.dumps(files, indent=2)+'\n').encode()).hexdigest())
            setup = 'try:\n session.pad.neutral();read_logs(baseline=True)\n command("arcademode off")\nfinally: pass\n'
            for name in ('vert/vert_setup.template.py', 'ac25_manual_setup.template.py'):
                path = root/name;path.parent.mkdir(parents=True, exist_ok=True);path.write_text(setup)
            for name in ('ac12_plugins.template.py', 'ac12_page.template.py', 'lifecycle/stock-off-unload.template.py'):
                path = root/name;path.parent.mkdir(parents=True, exist_ok=True);path.write_text('value = 1\n')
            (root/'lifecycle/same-map-reset.template.py').write_text('with ExperimentSession(max_seconds=180): pass\n')
            with patch.object(preparation, 'RELEASE_PREREQUISITES', pins), patch.object(preparation, 'OBSERVER_PACKAGE_BYTES', package.stat().st_size):
                result = preparation.prepare(root, root, root/'out', ['vert_combo'], overrides=overrides)
                record = next(r for r in result['workers'] if r['name']=='ac25_vert_combo_trial')
                self.assertTrue(record['reviewed_override'])
                compact = compact_comments(data.decode()).encode()
                self.assertEqual(record['input_sha256'], hashlib.sha256(data).hexdigest())
                self.assertEqual(record['template_sha256'], hashlib.sha256(compact).hexdigest())
                self.assertEqual((root/'out'/(record['name']+'.template.py')).read_bytes(), compact)
                package.write_bytes(b'changed')
                with self.assertRaises(ValueError):
                    preparation.prepare(root, root, root/'rejected', ['vert_combo'], overrides=overrides)
            overrides['ac25_vert_combo_setup'] = worker
            with self.assertRaises(ValueError):
                preparation.prepare(root, root, root/'rejected', ['vert_combo'], overrides=overrides)
            overrides['arbitrary_command'] = worker
            with self.assertRaises(ValueError):
                preparation.prepare(root, root, root/'rejected', ['vert_combo'], overrides=overrides)
            self.assertFalse((root/'rejected').exists())

    def test_level_out_binds_signed_gate_and_early_ascent_only(self):
        for axis in (2, 5):
            source = ("events=[(0, []), (1, []), (2.35, [(3, AXIS, 255)]), (2.45, [(3, AXIS, 0)])]\n"
                "def gate(kind,row,now,out):\n if kind==0:ready=True\n " + OLD + "\n return ready\n").replace('AXIS', str(axis))
            for phase, times in (('ascent', [0, 1, 1.05, 1.15]), ('descent', [0, 1, 2.35, 2.45])):
                result = bind_levelout(source, phase)
                tree = ast.parse(result)
                event = next(n for n in tree.body if isinstance(n, ast.Assign) and n.targets[0].id == 'events')
                self.assertEqual([e[0] for e in ast.literal_eval(event.value)], times)
                self.assertIn("out['level_out_origin']=row", result)
                with self.assertRaises(ValueError):bind_levelout(result, phase)
            with self.assertRaises(ValueError):bind_levelout(source.replace('2.35', '2.30'), 'ascent')

    def test_comments_only_compaction_preserves_strings_and_compiled_execution(self):
        import marshal
        source = ('# standalone comment\n'
                  'value = "# this is a string"  # trailing comment\n'
                  'def call():\n'
                  '    """# preserved docstring"""\n'
                  '    return value + " café" # unicode comment é\n')
        compact = compact_comments(source)
        self.assertIn('"# this is a string"', compact)
        self.assertIn('"""# preserved docstring"""', compact)
        self.assertNotIn('trailing comment', compact)
        self.assertEqual(source.count('\n'), compact.count('\n'))
        self.assertEqual(marshal.dumps(compile(source, '<frozen worker>', 'exec')),
                         marshal.dumps(compile(compact, '<frozen worker>', 'exec')))
        before, after = {}, {}
        exec(source, before);exec(compact, after)
        self.assertEqual(before['call'](), after['call']())

    def test_comments_can_cross_loader_limit_without_changing_execution(self):
        import random
        randomizer = random.Random(47)
        noise = ''.join(randomizer.choice('abcdefghijklmnopqrstuvwxyz0123456789') for _ in range(120000))
        source = '#'+noise+'\nanswer = 42\n'
        self.assertGreaterEqual(loader_size(source.encode()), LOADER_LIMIT)
        compact = compact_comments(source)
        self.assertLess(loader_size(compact.encode()), LOADER_LIMIT)
        self.assertEqual(ast.dump(ast.parse(source)), ast.dump(ast.parse(compact)))

    def test_map_reset_reserves_outer_cleanup_time_without_changing_inputs(self):
        source = 'with ExperimentSession(max_seconds=180,max_trials=1) as session:\n session.run("reset",[(0,[])],2)\n'
        result = reserve_reset_receipt_time(source)
        self.assertEqual(result, source.replace('max_seconds=180', 'max_seconds=150'))
        with self.assertRaises(ValueError):reserve_reset_receipt_time(result)
        with self.assertRaises(ValueError):reserve_reset_receipt_time(source+source)

    def test_first_setup_preserves_gameplay_and_following_reset_closes_cancelled_page(self):
        source = ('try:\n'
                  ' session.pad.neutral();read_logs(baseline=True)\n'
                  ' command("arcademode off")\n'
                  ' command("teleport")\n'
                  'finally:session.pad.neutral()\n'
                  'xd("key","--clearmodifiers","Insert")\n')
        first = bind_setup_entry(source, menu_open=False)
        following = bind_setup_entry(source, menu_open=True)
        self.assertEqual(first, source)
        self.assertEqual(bind_setup_entry(following, menu_open=True), following)
        with self.assertRaises(ValueError):bind_setup_entry(following, menu_open=False)
        from types import SimpleNamespace
        menu = [False]
        history = []
        def xd(*args):
            self.assertEqual(args, ('key', '--clearmodifiers', 'Insert'))
            menu[0] = not menu[0]
            history.append(('menu', menu[0]))
        def command(value):
            self.assertFalse(menu[0], 'Reset input must not run into the open plugin page')
            history.append(('command', value))
        env = dict(session=SimpleNamespace(pad=SimpleNamespace(neutral=lambda: None)),
                   read_logs=lambda **_: None, xd=xd, command=command,
                   time=SimpleNamespace(sleep=lambda seconds: self.assertEqual(seconds, .2)))
        exec(first, env)
        self.assertTrue(menu[0])
        # The page/trial closes the page for gameplay and reopens it at cancellation.
        exec(following, env)
        self.assertTrue(menu[0])
        self.assertEqual(history, [('command', 'arcademode off'), ('command', 'teleport'),
                                  ('menu', True), ('menu', False),
                                  ('command', 'arcademode off'), ('command', 'teleport'), ('menu', True)])
        with self.assertRaises(ValueError):bind_setup_entry(source.replace('arcademode off', 'unknown'), True)
        with self.assertRaises(ValueError):bind_setup_entry(source+source, True)
        with self.assertRaises(ValueError):bind_setup_entry(following.replace('time.sleep(.2)', 'time.sleep(.4)'), True)

    def test_transport_extends_only_two_literal_lists(self):
        source = ("def execute(name,pin):\n assert name in ('ac25_manual_pivot',) and pin\n"
                  " verify_authority()\n if name in ('ac25_manual_pivot',):\n  import lzma\n"
                  " send_once()\n")
        result = bind_transport(source, jobs())
        before, after = ast.parse(source), ast.parse(result)
        for tree in (before, after):
            fn = tree.body[0]
            fn.body[0].test.values[0].comparators[0] = ast.Constant(value='ALLOWLIST')
            fn.body[2].test.comparators[0] = ast.Constant(value='ALLOWLIST')
        self.assertEqual(ast.dump(before), ast.dump(after))
        for job in jobs():self.assertEqual(result.count(repr(job.name)), 2)
        with self.assertRaises(ValueError):bind_transport(source.replace('in (', 'not in ('), jobs())


if __name__ == '__main__':unittest.main()
