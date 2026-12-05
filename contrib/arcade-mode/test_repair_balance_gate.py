import unittest
from repair_balance_gate import repair


class RepairTests(unittest.TestCase):
    def test_turn_waits_but_never_satisfies_manual_gate_and_bail_stops(self):
        source = '''def gate(last):
    assert last["state"] not in (101,102),"Native bail before Casper continuation"
    return last["state"] == 100 and last["contacts"] in (0x4000,0x8000)
'''
        old, fixed = {}, {}
        exec(source, old)
        exec(repair(source), fixed)
        for state in (101, 102):
            with self.assertRaises(AssertionError):
                old['gate']({'state': state, 'contacts': 0x4000})
            self.assertFalse(fixed['gate']({'state': state, 'contacts': 0x4000}))
        for state in range(500, 504):
            with self.assertRaises(AssertionError):
                fixed['gate']({'state': state, 'contacts': 0x4000})
        self.assertTrue(fixed['gate']({'state': 100, 'contacts': 0x4000}))
        self.assertFalse(fixed['gate']({'state': 100, 'contacts': 0xc000}))
        self.assertEqual(repair(source), source.replace('not in (101,102)', 'not in range(500,504)'))

    def test_unknown_duplicate_or_already_fixed_worker_is_refused(self):
        line = 'assert last["state"] not in (101,102),"Native bail before Pivot continuation"\n'
        for source in ('pass', line+line, repair(line), line.replace('last', 'other')):
            with self.assertRaises(ValueError):
                repair(source)


if __name__ == '__main__':
    unittest.main()
