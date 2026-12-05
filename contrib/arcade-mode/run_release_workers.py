"""Core-only serial entry point over its already reviewed frozen transport."""
import argparse
import importlib.util
import json
from pathlib import Path
import sys
sys.path.insert(0, str(Path(__file__).resolve().parent / 'lab'))
from release_worker_adapter import CoreWorkerAdapter, jobs, SCENARIOS, digest


def run(transport_path, authority_path, checkpoint_path, scenarios, compressed_receipts=()):
    authority = json.loads(authority_path.read_text())
    if digest(transport_path) != authority['transport_sha256']:
        raise RuntimeError('Transport is not the Core-authorized frozen copy')
    if checkpoint_path.exists():
        raise RuntimeError('Prior checkpoint exists; no automatic replay')
    spec = importlib.util.spec_from_file_location('core_frozen_transport', transport_path)
    transport = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(transport)
    if (transport.AUTHORITY_ROOT / 'handoff-authority.json').resolve() != authority_path.resolve():
        raise RuntimeError('Transport and adapter authority paths differ')
    def checkpoint(rows):
        checkpoint_path.write_text(json.dumps({'native_acceptance': 'unverified', 'operations': rows}, indent=2)+'\n')
    adapter = CoreWorkerAdapter(transport.execute, transport.ROOT,
        lambda: json.loads(authority_path.read_text()), authority['source'], authority['dll_sha256'],
        compressed_receipts=compressed_receipts)
    return adapter.run(jobs(scenarios), checkpoint)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--transport', required=True, type=Path)
    parser.add_argument('--authority', required=True, type=Path)
    parser.add_argument('--checkpoint', required=True, type=Path)
    parser.add_argument('--scenario', action='append', choices=SCENARIOS)
    parser.add_argument('--compressed-receipt-job', action='append', default=[],
                        choices=[job.name for job in jobs() if job.kind=='trial'])
    args = parser.parse_args()
    run(args.transport, args.authority, args.checkpoint, args.scenario or SCENARIOS, args.compressed_receipt_job)
