"""Bind signed Level Out gates into a new copy of Core's retained worker."""
import argparse
import ast
from pathlib import Path
import sys
sys.path.insert(0, str(Path(__file__).resolve().parent / 'lab'))
import release_predicates

OLD = "else:ready=row['state']==201 and row['request_words'][1]&0xc000==0 and not(row['request_words'][0]&0x40) and 0<=now-row['ns']<150000000"


def bind(source, phase):
    if phase not in ('ascent', 'descent') or source.count(OLD) != 1:
        raise ValueError('Unknown phase or changed reviewed airborne gate')
    if 'def level_out_ready(' in source:
        raise ValueError('Worker already bound')
    if phase == 'ascent':
        nodes = [n for n in ast.walk(ast.parse(source)) if isinstance(n, ast.Assign)
                 and any(isinstance(t, ast.Name) and t.id == 'events' for t in n.targets)
                 and isinstance(n.value, ast.List) and len(n.value.elts) == 4]
        if len(nodes) != 1:
            raise ValueError('Retained Level Out schedule is ambiguous')
        node = nodes[0].value
        events = ast.literal_eval(node)
        if ([e[0] for e in events] != [0, 1, 2.35, 2.45]
                or events[2][1] not in ([(3, 2, 255)], [(3, 5, 255)])
                or events[3][1] != [(3, events[2][1][0][1], 0)] or node.lineno != node.end_lineno):
            raise ValueError('Retained Level Out schedule changed')
        events[2] = (1.05, events[2][1])
        events[3] = (1.15, events[3][1])
        rows = source.encode().splitlines(keepends=True)
        row = rows[node.lineno-1]
        rows[node.lineno-1] = row[:node.col_offset]+repr(events).encode()+row[node.end_col_offset:]
        source = b''.join(rows).decode()
    lines = source.splitlines(keepends=True)
    i = next(i for i, line in enumerate(lines) if OLD in line)
    prefix = lines[i][:len(lines[i])-len(lines[i].lstrip())]
    lines[i] = prefix + "else:ready=level_out_ready(row,now,out['before']['owner']," + repr(phase) + ",out.get('level_out_origin'))\n"
    lines.insert(i+1, prefix + "if kind==0 and ready:out['level_out_origin']=row\n")
    predicate_source = Path(release_predicates.__file__).read_text()
    result = predicate_source + '\n' + ''.join(lines)
    ast.parse(result)
    return result


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('worker', type=Path)
    parser.add_argument('output', type=Path)
    parser.add_argument('--phase', choices=('ascent', 'descent'), required=True)
    args = parser.parse_args()
    if args.output.exists() or args.output.resolve() == args.worker.resolve():
        parser.error('Output must be a new worker copy')
    result = bind(args.worker.read_text(), args.phase)
    with args.output.open('x') as stream:
        stream.write(result)
