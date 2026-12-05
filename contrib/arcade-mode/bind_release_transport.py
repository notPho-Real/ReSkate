"""Prepare a new frozen transport copy with fixed regression aliases only.

Does not install the copy or change authority. Core reviews and pins the output.
"""
import argparse
import ast
from pathlib import Path
import sys
sys.path.insert(0, str(Path(__file__).resolve().parent / 'lab'))
from release_worker_adapter import jobs


def bind(source, plan):
    tree = ast.parse(source)
    functions = [n for n in tree.body if isinstance(n, ast.FunctionDef) and n.name == 'execute']
    if len(functions) != 1:
        raise ValueError('Expected one reviewed execute transport')
    execute = functions[0]
    first = execute.body[0]
    if not isinstance(first, ast.Assert):
        raise ValueError('Transport allowlist moved')
    comparisons = [n for n in ast.walk(first) if isinstance(n, ast.Compare)
                   and isinstance(n.left, ast.Name) and n.left.id == 'name']
    loaders = [n for n in execute.body if isinstance(n, ast.If)
               and any(isinstance(x, ast.Import) and any(a.name == 'lzma' for a in x.names)
                       for x in n.body)]
    if len(comparisons) != 1 or len(loaders) != 1:
        raise ValueError('Reviewed transport shape changed')
    edits = []
    valid = set(jobs())
    if not plan or len(set(plan)) != len(plan) or any(job not in valid for job in plan):
        raise ValueError('Unknown regression jobs')
    for comparison in (comparisons[0], loaders[0].test):
        if (not isinstance(comparison, ast.Compare) or len(comparison.ops) != 1
                or not isinstance(comparison.ops[0], ast.In)):
            raise ValueError('Expected literal positive allowlist')
        node = comparison.comparators[0]
        names = ast.literal_eval(node)
        if (not isinstance(names, tuple) or 'ac25_manual_pivot' not in names
                or not all(isinstance(name, str) for name in names) or node.lineno != node.end_lineno):
            raise ValueError('Unexpected reviewed operation list')
        names = tuple(dict.fromkeys((*names, *(job.name for job in plan))))
        edits.append((node, repr(names).encode()))
    lines = source.encode().splitlines(keepends=True)
    for node, value in sorted(edits, key=lambda pair: pair[0].lineno, reverse=True):
        line = lines[node.lineno-1]
        lines[node.lineno-1] = line[:node.col_offset] + value + line[node.end_col_offset:]
    result = b''.join(lines).decode()
    ast.parse(result)
    return result


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('transport', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    result = bind(args.transport.read_text(), jobs())
    with args.output.open('x') as stream:
        stream.write(result)
