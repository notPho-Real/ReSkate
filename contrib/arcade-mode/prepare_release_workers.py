"""Assemble existing Core worker templates offline; never bind hardware authority."""
import argparse
import ast
import hashlib
import json
from pathlib import Path
import re
import sys
import zipfile
sys.path.insert(0, str(Path(__file__).resolve().parent / 'lab'))
from release_worker_adapter import jobs, SCENARIOS, RELEASE_PREREQUISITES, OBSERVER_PACKAGE_BYTES, compact_comments
from bind_levelout_worker import bind as bind_levelout
from repair_balance_gate import repair


def reserve_reset_receipt_time(source):
    matches = [kw.value for n in ast.walk(ast.parse(source))
               if isinstance(n, ast.Call) and isinstance(n.func, ast.Name) and n.func.id == 'ExperimentSession'
               for kw in n.keywords if kw.arg == 'max_seconds'
               and isinstance(kw.value, ast.Constant) and kw.value.value == 180]
    if len(matches) != 1 or matches[0].lineno != matches[0].end_lineno:
        raise ValueError('Expected one retained 180-second map-reset watchdog')
    node = matches[0]
    lines = source.encode().splitlines(keepends=True)
    line = lines[node.lineno-1]
    lines[node.lineno-1] = line[:node.col_offset] + b'150' + line[node.end_col_offset:]
    return b''.join(lines).decode()


def bind_setup_entry(source, menu_open):
    """Retain gameplay entry first; close the cancelled page before later resets."""
    # Console Escape closes only the console (overlay_input.cpp), so it cannot
    # supply this menu transition. Reuse the already reviewed reset's Insert edge.
    neutral = ast.parse('session.pad.neutral();read_logs(baseline=True)').body
    close = ast.parse('xd("key","--clearmodifiers","Insert");time.sleep(.2)').body
    command = ast.parse('command("arcademode off")').body[0]
    same = lambda left, right: ast.dump(left) == ast.dump(right)
    candidates = [node for node in ast.walk(ast.parse(source)) if isinstance(node, ast.Try)
                  and len(node.body) >= 3 and all(same(a, b) for a, b in zip(node.body[:2], neutral))]
    if len(candidates) != 1:
        raise ValueError('Unknown retained setup entry')
    body = candidates[0].body
    already_closed = len(body) >= 5 and all(same(a, b) for a, b in zip(body[2:4], close))
    index = 4 if already_closed else 2
    if not same(body[index], command) or (already_closed and not menu_open):
        raise ValueError('Setup menu state or reset preamble changed')
    if not menu_open or already_closed:
        return source
    lines = source.splitlines(keepends=True)
    node = body[index]
    prefix = lines[node.lineno-1][:len(lines[node.lineno-1])-len(lines[node.lineno-1].lstrip())]
    lines.insert(node.lineno-1, prefix+'xd("key","--clearmodifiers","Insert");time.sleep(.2)\n')
    result = ''.join(lines)
    ast.parse(result)
    return result


def prepare(preparation, observed, output, scenarios, rail_setup=None, overrides=None):
    plan = jobs(scenarios)
    overrides = overrides or {}
    if not set(overrides) <= {job.name for job in plan if job.kind == 'trial'}:
        raise ValueError('Override is not a fixed trial in this selected plan')
    package = preparation/'grind-casper/rate64/Arcade-Controls-observed-rate64.zip'
    raw_package = package.read_bytes()
    if (len(raw_package) != OBSERVER_PACKAGE_BYTES
            or hashlib.sha256(raw_package).hexdigest() != RELEASE_PREREQUISITES['observer_package_sha256']):
        raise ValueError('Expected the reviewed rate64 observation package')
    with zipfile.ZipFile(package) as archive:
        names = archive.namelist()
        if len(names) != 40 or len(set(names)) != 40 or any(not name.startswith('arcade-controls/') for name in names):
            raise ValueError('Unexpected observation package manifest')
        files = {name.split('/', 1)[1]: hashlib.sha256(archive.read(name)).hexdigest() for name in names}
    manifest_bytes = (json.dumps(files, indent=2)+'\n').encode()
    if hashlib.sha256(manifest_bytes).hexdigest() != RELEASE_PREREQUISITES['observer_manifest_sha256']:
        raise ValueError('Observation file manifest changed')
    trials = {
        'manual_pivot': observed/'ac25_manual_pivot_feedback-payload.py',
        'casper_flip': preparation/'grind-casper/casper-flip.observed.template.py',
        'natural_return': preparation/'vert/natural_return.template.py',
        'vert_combo': preparation/'vert/vert_combo.template.py',
        'grind_flip': preparation/'grind-casper/grind-pop-flip-bank.template.py',
        'ordinary_180_lb': preparation/'lifecycle/ordinary-180.inputs-only.template.py',
        'ordinary_180_rb': preparation/'lifecycle/ordinary-180.inputs-only.template.py',
    }
    staged = []
    for job in plan:
        if job.name in overrides:
            path = overrides[job.name]
        elif job.kind == 'lifecycle':
            path = preparation/'lifecycle'/('stock-off-unload.template.py' if job.scenario=='stock_off_unload' else 'same-map-reset.template.py')
        elif job.kind in ('plugins', 'page'):
            path = observed/('ac12_'+job.kind+'.template.py')
        elif job.kind == 'setup':
            if job.scenario == 'grind_flip':
                if rail_setup is None:
                    raise ValueError('Core must supply its reviewed owned-rail setup worker; old fixture was removed')
                path = rail_setup
            elif job.scenario.startswith(('levelout_', 'vert_')) or job.scenario == 'natural_return':
                path = preparation/'vert/vert_setup.template.py'
            else:
                path = observed/'ac25_manual_setup.template.py'
        elif job.scenario.startswith('levelout_'):
            path = preparation/'vert'/('levelout_'+job.scenario.split('_')[1]+'.template.py')
        else:
            path = trials[job.scenario]
        raw = path.read_bytes()
        if (job.kind == 'trial' and job.scenario == 'manual_pivot'
                and hashlib.sha256(raw).hexdigest() != RELEASE_PREREQUISITES['manual_pivot_input_sha256']):
            raise ValueError('Expected the latest reviewed Pivot feedback worker')
        source = raw.decode()
        overridden = job.name in overrides
        if job.kind == 'setup':
            source = bind_setup_entry(source, menu_open=job != plan[0])
        if not overridden and job.kind == 'trial' and job.scenario in ('manual_pivot', 'casper_flip'):
            # Accept already-corrected templates only if the erroneous predicate
            # is absent and the known corrected assertion is present.
            try:source = repair(source)
            except ValueError:
                old = ast.dump(ast.parse('last["state"] not in (101,102)', mode='eval').body)
                if (source.count('last["state"] not in range(500,504)') != 1
                        or any(ast.dump(n.test) == old for n in ast.walk(ast.parse(source)) if isinstance(n, ast.Assert))):
                    raise
        if not overridden and job.kind == 'trial' and job.scenario.startswith('levelout_'):
            source = bind_levelout(source, job.scenario.split('_')[2])
        if not overridden and job.kind == 'trial' and job.scenario == 'ordinary_180_rb':
            nodes = [n.value for n in ast.walk(ast.parse(source)) if isinstance(n, ast.Assign)
                     and any(isinstance(t, ast.Name) and t.id=='events' for t in n.targets)
                     and isinstance(n.value, ast.List) and len(n.value.elts)==14]
            if len(nodes)!=1:raise ValueError('Ordinary rotation schedule changed')
            node=nodes[0];events=ast.literal_eval(node)
            if events[5]!=(1.36,[(1,310,1)]) or events[6]!=(1.65,[(1,310,0)]) or node.lineno!=node.end_lineno:
                raise ValueError('Ordinary rotation shoulder edges changed')
            events[5]=(1.36,[(1,311,1)]);events[6]=(1.65,[(1,311,0)])
            lines=source.encode().splitlines(keepends=True);line=lines[node.lineno-1]
            lines[node.lineno-1]=line[:node.col_offset]+repr(events).encode()+line[node.end_col_offset:]
            source=b''.join(lines).decode()
        if job.scenario == 'same_map_reset':
            source = reserve_reset_receipt_time(source)
        ast.parse(source)
        before_comments = hashlib.sha256(source.encode()).hexdigest()
        source = compact_comments(source)
        data=source.encode()
        record={'name':job.name,'kind':job.kind,'scenario':job.scenario,
                'reviewed_override':overridden,
                'input_sha256':hashlib.sha256(raw).hexdigest(),'template_sha256':hashlib.sha256(data).hexdigest(),
                'before_comment_compaction_sha256':before_comments,
                'comment_compaction_ast_and_bytecode_equal':True,
                'unbound_tokens':sorted(set(re.findall(r'UNBOUND_[A-Z_]+',source))),
                'setup_entry':('cancelled_plugin_page' if job != plan[0] else 'gameplay') if job.kind=='setup' else None,
                'requires_owned_rail_receipt':job.scenario=='grind_flip'}
        staged.append((job.name+'.template.py',data,record))
    # Validate all sources before writing anything; never overwrite a differing
    # prepared worker while Core may be reviewing or binding it.
    for name,data,_ in staged:
        target=output/name
        if target.exists() and target.read_bytes()!=data:
            raise ValueError('Prepared output differs: '+name)
    output.mkdir(parents=True,exist_ok=True)
    for name,data,_ in staged:
        target=output/name
        if not target.exists():
            with target.open('xb') as stream:stream.write(data)
    manifest={'schema':1,'native_executed':False,'hardware_ready':False,
              'process_and_candidate_binding':'Core existing frozen-worker procedure',
              'release_prerequisites':RELEASE_PREREQUISITES,
              'installed_observer_verification':'Core must verify installed files and attest these pins before binding authority',
              'workers':[record for _,_,record in staged]}
    (output/'preparation.json').write_text(json.dumps(manifest,indent=2)+'\n')
    return manifest


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--preparation',type=Path,required=True)
    parser.add_argument('--observed',type=Path,required=True)
    parser.add_argument('--output',type=Path,required=True)
    parser.add_argument('--scenario',action='append',choices=SCENARIOS)
    parser.add_argument('--rail-setup',type=Path)
    parser.add_argument('--worker',action='append',default=[],metavar='FIXED_JOB=REVIEWED_FILE',
                        help='Use Core’s reviewed trial schedule; retain package checks and comment-only compaction')
    args=parser.parse_args()
    overrides={}
    for entry in args.worker:
        name,separator,path=entry.partition('=')
        if not separator or not path or name in overrides:parser.error('Worker override must be unique FIXED_JOB=FILE')
        overrides[name]=Path(path)
    result=prepare(args.preparation,args.observed,args.output,args.scenario or SCENARIOS,args.rail_setup,overrides)
    print(json.dumps({'prepared_workers':len(result['workers']),'hardware_ready':False}))
