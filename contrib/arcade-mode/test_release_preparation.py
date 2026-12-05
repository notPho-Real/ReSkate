import ast
from pathlib import Path
import tempfile
import unittest
from bind_levelout_worker import bind as bind_levelout, OLD
from bind_release_transport import bind as bind_transport
from release_worker_adapter import jobs


class BindingTests(unittest.TestCase):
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
