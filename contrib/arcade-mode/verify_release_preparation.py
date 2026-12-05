"""Compare AC25 worker event literals without importing or executing a worker."""
import argparse
import ast
import hashlib
import json
from pathlib import Path
import sys
sys.path.insert(0, str(Path(__file__).resolve().parent / 'lab'))
from release_sequences import recipe

CASES = {
    'casper-flip': 'grind-casper/casper-flip.observed.template.py',
    'grind-pop-flip': 'grind-casper/grind-pop-flip-bank.template.py',
    'ordinary-180-lb': 'lifecycle/ordinary-180.inputs-only.template.py',
    'level-out-descending-lt': 'vert/levelout_lt.template.py',
    'level-out-descending-rt': 'vert/levelout_rt.template.py',
    'vert-revert-manual': 'vert/vert_combo.template.py',
}


class Buttons(ast.NodeTransformer):
    def visit_Subscript(self, node):
        if isinstance(node.value, ast.Name) and node.value.id == 'BUTTONS':
            key = ast.literal_eval(node.slice)
            return ast.copy_location(ast.Constant({'A': 304, 'X': 307, 'Y': 308}[key]), node)
        return self.generic_visit(node)


def events(source):
    candidates = []
    for node in ast.walk(ast.parse(source)):
        if (isinstance(node, ast.Assign) and any(isinstance(t, ast.Name) and t.id == 'events'
                                                for t in node.targets)
                and isinstance(node.value, ast.List) and node.value.elts
                and isinstance(node.value.elts[0], ast.Tuple)):
            candidates.append(ast.literal_eval(Buttons().visit(node.value)))
    if len(candidates) != 1:
        raise ValueError('Expected one literal gameplay event schedule')
    return candidates[0]


def verify(root):
    report = []
    for name, relative in CASES.items():
        raw = (root / relative).read_bytes()
        retained = events(raw)
        prepared = recipe(name)['events']
        if len(retained) != len(prepared) or any(abs(a[0] - b[0]) > 1e-9 or a[1] != b[1]
                                                for a, b in zip(retained, prepared)):
            raise ValueError('Event schedule differs: ' + name)
        report.append({'sequence': name, 'worker_sha256': hashlib.sha256(raw).hexdigest(),
                       'events_equal': True, 'native_executed': False})
    return report


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('preparation', type=Path)
    args = parser.parse_args()
    print(json.dumps(verify(args.preparation), indent=2))
