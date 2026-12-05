"""Prepare a reviewed worker copy; never execute or edit the supplied worker."""
import argparse
import ast
import hashlib
import json
from pathlib import Path


def repair(source):
    tree = ast.parse(source)
    matches = []
    for node in ast.walk(tree):
        if not isinstance(node, ast.Assert) or not isinstance(node.msg, ast.Constant):
            continue
        if not isinstance(node.msg.value, str) or not node.msg.value.startswith('Native bail before '):
            continue
        old = ast.parse('last["state"] not in (101,102)', mode='eval').body
        if ast.dump(node.test) == ast.dump(old):
            matches.append(node.test)
    if len(matches) != 1:
        raise ValueError('Require exactly one known erroneous balance bail predicate')
    node = matches[0]
    if node.lineno != node.end_lineno:
        raise ValueError('Unexpected multiline predicate')
    # AST columns are UTF-8 bytes. Preserve all unrelated bytes, input edges,
    # timeout values, observer checks and native support admission predicates.
    lines = source.encode().splitlines(keepends=True)
    row = lines[node.lineno-1]
    lines[node.lineno-1] = row[:node.col_offset] + b'last["state"] not in range(500,504)' + row[node.end_col_offset:]
    result = b''.join(lines).decode()
    ast.parse(result)
    return result


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('worker', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    if args.worker.resolve() == args.output.resolve() or args.output.exists():
        parser.error('Output must be a new file distinct from the existing worker')
    source = args.worker.read_bytes()
    result = repair(source.decode()).encode()
    args.output.write_bytes(result)
    print(json.dumps({'original_sha256': hashlib.sha256(source).hexdigest(),
                      'corrected_sha256': hashlib.sha256(result).hexdigest(),
                      'native_executed': False, 'changed_predicates': 1}))
