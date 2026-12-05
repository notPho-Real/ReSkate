"""Assemble existing Core worker templates offline; never bind hardware authority."""
import argparse
import ast
import hashlib
import json
from pathlib import Path
import re
import sys
sys.path.insert(0, str(Path(__file__).resolve().parent / 'lab'))
from release_worker_adapter import jobs, SCENARIOS
from bind_levelout_worker import bind as bind_levelout
from repair_balance_gate import repair


def prepare(preparation, observed, output, scenarios, rail_setup=None, overrides=None):
    plan = jobs(scenarios)
    overrides = overrides or {}
    if not set(overrides) <= {job.name for job in plan}:
        raise ValueError('Override is not a fixed job in this selected plan')
    trials = {
        'manual_pivot': observed/'ac25_manual_pivot.template.py',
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
        source = raw.decode()
        overridden = job.name in overrides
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
        ast.parse(source)
        data=source.encode()
        record={'name':job.name,'kind':job.kind,'scenario':job.scenario,
                'reviewed_override':overridden,
                'input_sha256':hashlib.sha256(raw).hexdigest(),'template_sha256':hashlib.sha256(data).hexdigest(),
                'unbound_tokens':sorted(set(re.findall(r'UNBOUND_[A-Z_]+',source))),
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
                        help='Copy Core’s newer reviewed worker unchanged; it retains every existing acceptance gate')
    args=parser.parse_args()
    overrides={}
    for entry in args.worker:
        name,separator,path=entry.partition('=')
        if not separator or not path or name in overrides:parser.error('Worker override must be unique FIXED_JOB=FILE')
        overrides[name]=Path(path)
    result=prepare(args.preparation,args.observed,args.output,args.scenario or SCENARIOS,args.rail_setup,overrides)
    print(json.dumps({'prepared_workers':len(result['workers']),'hardware_ready':False}))
