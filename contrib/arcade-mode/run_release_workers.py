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
    latest = []
    def checkpoint(rows, failure=None):
        nonlocal latest
        latest = list(rows)
        value = {'native_acceptance': 'unverified', 'operations': latest,
                 'automatic_retry_allowed': False,
                 'cleanup_required': failure is not None or any(r.get('cleanup_required') for r in rows),
                 'cleanup_owner': 'Core',
                 'remote_completion_unknown': any(r.get('remote_completion_unknown') for r in rows)}
        if failure is not None:
            value['failure'] = type(failure).__name__ + ': ' + str(failure)[:500]
            value['next_action'] = ('Core verifies the previous remote worker has finished, then performs '
                                    'its existing serialized close, restore and preservation checks; no replay.')
        checkpoint_path.write_text(json.dumps(value, indent=2)+'\n')
    adapter = CoreWorkerAdapter(transport.execute, transport.ROOT,
        lambda: json.loads(authority_path.read_text()), authority['source'], authority['dll_sha256'],
        compressed_receipts=compressed_receipts)
    try:
        return adapter.run(jobs(scenarios), checkpoint)
    except BaseException as error:
        # A timeout can leave a remote job finishing its own neutralization.
        # Never launch cleanup input concurrently or claim the lifecycle tail ran.
        checkpoint(latest, failure=error)
        raise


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
