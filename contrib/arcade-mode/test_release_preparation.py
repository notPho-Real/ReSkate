import ast
from pathlib import Path
import tempfile
import unittest
from bind_levelout_worker import bind as bind_levelout, OLD
from bind_release_transport import bind as bind_transport
from release_worker_adapter import jobs


class BindingTests(unittest.TestCase):
    def test_current_workers_are_copied_exactly_and_unknown_jobs_refused(self):
        from prepare_release_workers import prepare
        import hashlib
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            worker = root/'reviewed.py'
            data = b'# Core reviewed compact receipt and current runup\nvalue = 2.4\n'
            worker.write_bytes(data)
            plan = jobs(['vert_combo'])
            overrides = {job.name: worker for job in plan}
            result = prepare(root, root, root/'out', ['vert_combo'], overrides=overrides)
            for record in result['workers']:
                self.assertTrue(record['reviewed_override'])
                self.assertEqual(record['template_sha256'], hashlib.sha256(data).hexdigest())
                self.assertEqual((root/'out'/(record['name']+'.template.py')).read_bytes(), data)
            overrides['arbitrary_command'] = worker
            with self.assertRaises(ValueError):
                prepare(root, root, root/'rejected', ['vert_combo'], overrides=overrides)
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
