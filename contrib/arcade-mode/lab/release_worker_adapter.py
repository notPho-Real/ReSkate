"""Serial adapter over Core's existing frozen-worker execute transport.

Core constructs this in its authorized session. No controller, deployment, SSH,
lease acquisition or authority mutation exists here. Plans name only fixed jobs;
the existing transport remains responsible for worker, process and hardware pins.
"""
from dataclasses import dataclass
import ast
import base64
import io
import lzma
import marshal
import tokenize
import hashlib
import json
from pathlib import Path
import time

SCENARIOS = ('manual_pivot', 'casper_flip', 'natural_return', 'levelout_lt_ascent',
             'levelout_rt_ascent', 'levelout_lt_descent', 'levelout_rt_descent',
             'vert_combo', 'grind_flip', 'ordinary_180_lb', 'ordinary_180_rb')
LIFECYCLE = ('stock_off_unload', 'same_map_reset')
MEGA_PARK = 'levels/game/dingolevel_reskate_skate3_megapark/dingolevel_reskate_skate3_megapark'

# Core must attest these exact private inputs after its reviewed host reload.
# This is a prerequisite binding, not a native gameplay acceptance claim.
RELEASE_PREREQUISITES = {
    'observer_package_sha256': '5ba0d7e4d1a09aa0c0f1ca354ef0ba5646756ffec4639ea951dad27111b2d3ef',
    'observer_manifest_sha256': '8d61456768e5ea3e2868f54bb0208c5ef6c1f4ee9659fd9d8fe9d7af48b025c8',
    'manual_pivot_input_sha256': '13810a44d3e1041050e69bc712056007f50460aaacd4d7a4b26a45c731fa8533',
}
OBSERVER_PACKAGE_BYTES = 99907
LOADER_LIMIT = 65536


def compact_comments(source):
    """Remove comment tokens only; preserve strings, line numbers and execution."""
    lines = source.splitlines(keepends=True)
    comments = [token for token in tokenize.generate_tokens(io.StringIO(source).readline)
                if token.type == tokenize.COMMENT]
    for token in reversed(comments):
        start, finish = token.start, token.end
        if start[0] != finish[0]:
            raise ValueError('Unexpected multiline comment token')
        line = lines[start[0]-1]
        lines[start[0]-1] = line[:start[1]] + line[finish[1]:]
    result = ''.join(lines)
    if ast.dump(ast.parse(source), include_attributes=False) != ast.dump(ast.parse(result), include_attributes=False):
        raise ValueError('Comment compaction changed the worker AST')
    if marshal.dumps(compile(source, '<frozen worker>', 'exec')) != marshal.dumps(compile(result, '<frozen worker>', 'exec')):
        raise ValueError('Comment compaction changed compiled worker code')
    return result


def loader_size(payload):
    """Exact existing LZMA loader; evaluate its final bound size without execution."""
    pin = hashlib.sha256(payload).hexdigest()
    encoded = base64.b85encode(lzma.compress(payload, format=lzma.FORMAT_XZ, preset=6)).decode()
    loader = ("import base64,lzma,hashlib;p=lzma.decompress(base64.b85decode(" + repr(encoded)
              + "),memlimit=16777216);assert len(p)==" + str(len(payload))
              + " and hashlib.sha256(p).hexdigest()==" + repr(pin)
              + ";exec(compile(p,'<reviewed S21 pose window>','exec'))")
    return len(loader)


def preflight_loaders(root, plan):
    sizes = {}
    for job in plan:
        size = loader_size((Path(root)/(job.name+'-payload.py')).read_bytes())
        if size >= LOADER_LIMIT:
            raise RuntimeError('Frozen worker exceeds the transport loader limit: ' + job.name)
        sizes[job.name] = size
    return sizes



@dataclass(frozen=True)
class Job:
    name: str
    kind: str
    scenario: str


def jobs(scenarios=SCENARIOS, lifecycle=True):
    if not scenarios or len(set(scenarios)) != len(scenarios) or any(s not in SCENARIOS for s in scenarios):
        raise ValueError('Unknown, duplicate or empty scenario list')
    result = []
    for scenario in scenarios:
        # Unique aliases retain the transport's no-replay started marker, even
        # when several jobs share exactly the same reviewed setup implementation.
        result += [Job('ac25_' + scenario + '_' + phase, phase, scenario)
                   for phase in ('setup', 'plugins', 'page', 'trial')]
    if lifecycle:
        result += [Job('ac25_stock_off_unload_' + phase, phase, 'stock_off_unload')
                   for phase in ('setup', 'plugins', 'page')]
        result += [Job('ac25_' + s, 'lifecycle', s) for s in LIFECYCLE]
    return tuple(result)


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def checked_receipt(data, job, source, dll_sha256=None):
    if not isinstance(data, dict) or data.get('source') != source:
        raise RuntimeError('Receipt source mismatch')
    if any(data.get(k) for k in ('error', 'errors', 'gameplay_error', 'partial_run',
                                  'log_collector_error', 'physical_contact_failures', 'observer_error',
                                  'owner_failure', 'pose_capture_error')):
        raise RuntimeError('Worker interrupted or retained a native failure')
    acceptance = data.get('native_acceptance')
    if (isinstance(acceptance, str) and acceptance.lower() in ('fail', 'failed', 'rejected')
            or isinstance(acceptance, dict) and str(acceptance.get('status', '')).lower() in ('fail', 'failed', 'rejected')):
        raise RuntimeError('Worker retained an explicit native failure')
    if isinstance(data.get('video'), dict) and data['video'].get('error'):
        raise RuntimeError('Required visual observation failed')
    maps = [data[k] for k in ('map', 'map_before', 'map_after', 'map_final') if k in data]
    if ((job.kind not in ('plugins', 'page') and not maps)
            or any(not isinstance(m, dict) or m.get('sublevel', '').lower() != MEGA_PARK for m in maps)):
        raise RuntimeError('Mega Park evidence missing or changed')
    if job.kind in ('plugins', 'page'):
        if not data.get('frame') or data.get('loaded', {}).get('sha256') != dll_sha256:
            raise RuntimeError('Plugin page capture or loaded DLL evidence missing')
    if job.kind == 'trial':
        trial = data.get('trial', {})
        timing = trial.get('delivery_timing', {})
        if trial.get('neutralized') is not True:
            raise RuntimeError('Trial neutralization is unconfirmed')
        if (not trial.get('input_sent') or timing.get('condition_failed') or timing.get('interrupted')
                or timing.get('dropped') != 0 or not timing.get('samples')):
            raise RuntimeError('Trial delivery incomplete')
        capture = data.get('controller_capture', {})
        count = capture.get('expected')
        if (type(count) is not int or count <= 0 or capture.get('retained') != count
                or capture.get('drained') != count or capture.get('dropped') != 0
                or capture.get('producer_complete') not in (True, 'true')
                or capture.get('overflow') not in (False, 'false')
                or capture.get('ordinal_complete') is not True):
            raise RuntimeError('Native controller capture incomplete')
        samples, scoring = data.get('samples'), data.get('native_scoring')
        if (not isinstance(samples, list) or not samples or not isinstance(scoring, list) or not scoring
                or any(not isinstance(row, dict) or type(row.get('state')) is not int for row in samples)):
            raise RuntimeError('Physical or scoring observations missing')
        if any(500 <= row['state'] <= 504 for row in samples):
            raise RuntimeError('Native bail or offboard state observed; next input withheld')
        if not any(isinstance(row, dict) and not row.get('error') and row.get('stable_root_bytes') is True
                   and isinstance(row.get('active'), dict) and row['active'] for row in scoring):
            raise RuntimeError('No stable native scoring owner observation')
        program_events = [line for line in data.get('final_logs', [])
                          if 'Controls enabled.' in line or 'Controls stopped:' in line]
        if not data.get('menu_reopened_ns') or not program_events or 'Controls stopped:' not in program_events[-1]:
            raise RuntimeError('Post-bank focus cancellation is unconfirmed; next reset withheld')
        # A completed delivery is only a collected experiment. Core still grades
        # native rotation/support/actor/bank evidence independently.
    if job.kind == 'lifecycle':
        checks = data.get('stock_checks', [])
        required_names = ({'user_OFF_stock_controller', 'host_unload_reload_stock_controller'}
                          if job.scenario == 'stock_off_unload' else {'same_map_reload_stock_controller'})
        fields = {'buttons', 'lx', 'ly', 'rx', 'ry', 'lt', 'rt'}
        if (set(c.get('name') for c in checks) != required_names
                or any(c.get('raw_equals_returned') is not True or c.get('qualified_packets', 0) <= 0
                       or set(c.get('fields', [])) != fields for c in checks)):
            raise RuntimeError('Stock packet restoration evidence incomplete')
        captures = data.get('controller_captures', [])
        cameras = data.get('camera_captures', [])
        if not captures or not cameras:
            raise RuntimeError('Lifecycle capture evidence missing')
        for capture in captures:
            footer = capture.get('footer', {})
            if (capture.get('complete') is not True or footer.get('complete') != 'true'
                    or footer.get('overflow') != 'false' or footer.get('dropped') != '0'
                    or int(footer.get('expected', 0)) != capture.get('retained')
                    or int(footer.get('drained', 0)) != capture.get('retained') or capture.get('retained', 0) <= 0):
                raise RuntimeError('Lifecycle input capture incomplete')
        for camera in cameras:
            footer = camera.get('footer', {})
            if (any(footer.get(k) != '0' for k in ('lost', 'uninspected', 'pending', 'late', 'nested', 'truncated'))
                    or int(footer.get('attempted', 0)) != camera.get('retained')
                    or int(footer.get('queued', 0)) != camera.get('retained') or camera.get('retained', 0) <= 0
                    or footer.get('client_drop_begin') is None
                    or footer['client_drop_begin'] != footer.get('client_drop_end')):
                raise RuntimeError('Lifecycle camera capture incomplete')
        if job.scenario == 'stock_off_unload':
            required = ('focus_withdrawal_receipt', 'host_off_ns', 'host_on_ns')
            if any(not data.get(k) for k in required) or data['host_on_ns'] <= data['host_off_ns']:
                raise RuntimeError('OFF/unload ordering evidence missing')
            if not data.get('camera_restored_native_ms') or not any(c.get('owned_then_restored') is True for c in cameras):
                raise RuntimeError('Owned camera restoration missing')
        else:
            if not data.get('map_requested_ns') or not data.get('after_map') or not data.get('after_reset'):
                raise RuntimeError('Map reload and fresh-owner reset evidence missing')
    return 'collected_native_acceptance_unverified'


class CoreWorkerAdapter:
    def __init__(self, execute, receipt_root, read_authority, source, dll_sha256,
                 clock=time.monotonic, wall_clock=time.time, compressed_receipts=()):
        self.execute = execute
        self.root = Path(receipt_root)
        self.read_authority = read_authority
        self.source, self.dll = source, dll_sha256
        self.clock, self.wall_clock = clock, wall_clock
        self.compressed = frozenset(compressed_receipts)
        if not self.compressed <= {job.name for job in jobs() if job.kind == 'trial'}:
            raise ValueError('Compressed envelopes are limited to fixed trial jobs')

    def authority(self, plan):
        authority = self.read_authority()
        if (authority.get('source') != self.source or authority.get('dll_sha256') != self.dll
                or authority.get('operation_owner') != 'Core-AC25'
                or authority.get('exclusive_release') is not True
                or authority.get('transport_revoked') is not False
                or authority.get('queued_actions') != []):
            raise RuntimeError('Core exclusive idle authority unavailable')
        now = self.wall_clock()
        if not authority['slot_started'] <= now <= authority['slot_started'] + authority['slot_seconds']:
            raise RuntimeError('Core slot expired')
        if authority.get('release_prerequisites') != RELEASE_PREREQUISITES:
            raise RuntimeError('Reviewed feedback worker and installed rate64 observer prerequisites missing')
        pins = authority.get('workers', {})
        for job in plan:
            name = job.name + '-payload.py'
            pin = pins.get(name)
            if not isinstance(pin, str) or len(pin) != 64 or digest(self.root / name) != pin:
                raise RuntimeError('Unbound or changed frozen worker: ' + job.name)
            if 'UNBOUND_' in (self.root / name).read_text():
                raise RuntimeError('Worker still contains unbound preparation fields: ' + job.name)
        return authority

    def run(self, plan, checkpoint):
        valid = {job for job in jobs()}
        if not plan or len(plan) > len(valid) or len(set(plan)) != len(plan) or any(j not in valid for j in plan):
            raise ValueError('Invalid bounded native batch')
        if not self.compressed <= {job.name for job in plan}:
            raise ValueError('Compressed receipt job is absent from the selected plan')
        # Preserve the retained setup -> Plugins tab -> observed page -> trial
        # flow. UI helpers take the same exclusive device lock as the trial.
        # Lifecycle stays last;
        # a map reset cannot cut across an active combo or be followed by gameplay.
        for i, job in enumerate(plan):
            phases = ('setup', 'plugins', 'page', 'trial')
            if job.kind in phases:
                start = i-phases.index(job.kind)
                expected = tuple(Job('ac25_'+job.scenario+'_'+phase, phase, job.scenario) for phase in phases)
                if job.scenario == 'stock_off_unload':
                    expected = expected[:3] + (Job('ac25_stock_off_unload', 'lifecycle', job.scenario),)
                if start < 0 or tuple(plan[start:start+4]) != expected:
                    raise ValueError('Scenario lacks its complete ordered reset and page flow')
            if job.kind == 'lifecycle' and any(x.kind != 'lifecycle' for x in plan[i+1:]):
                raise ValueError('Gameplay cannot follow lifecycle cancellation')
            if job.scenario == 'same_map_reset' and (i == 0 or plan[i-1].scenario != 'stock_off_unload'):
                raise ValueError('Map reload requires completed OFF/unload')
        first = self.authority(plan)
        identity = (first['session'], first['slot_started'], first['transport_sha256'])
        # Preflight every no-replay marker before any job, not midway through input.
        for job in plan:
            for suffix in ('-started.json', '.json', '-uncertain.json'):
                if (self.root / (job.name + suffix)).exists():
                    raise RuntimeError('Previously attempted operation must not be replayed: ' + job.name)
        preflight_loaders(self.root, plan)  # All final bound payloads, before any execute call.
        started = self.clock()
        receipts = []
        for job in plan:
            current = self.authority(plan)
            if (current['session'], current['slot_started'], current['transport_sha256']) != identity:
                raise RuntimeError('Core session changed between jobs')
            timeout = 180 if job.scenario == 'same_map_reset' else 55 if job.kind in ('plugins', 'page') else 120
            if (self.clock() - started + timeout > 1100
                    or self.wall_clock() + timeout > current['slot_started'] + current['slot_seconds']):
                raise RuntimeError('Existing batch watchdog exhausted')
            record = {'job': job.name, 'kind': job.kind, 'status': 'started', 'native_acceptance': 'unverified'}
            receipts.append(record)
            checkpoint(receipts)
            try:
                # Existing transport performs and records neutralization and its
                # per-operation timeout. This adapter never retries a lost ACK.
                self.execute(job.name, current['workers'][job.name + '-payload.py'],
                             timeout=timeout, compressed_receipt=job.name in self.compressed)
                path = self.root / (job.name + '.json')
                data = json.loads(path.read_text())
                record.update(receipt_sha256=digest(path), status=checked_receipt(data, job, self.source, self.dll))
            except BaseException:
                record.update(status='stopped_no_retry', cleanup_required=True,
                              cleanup_owner='Core', automatic_retry_allowed=False,
                              remote_completion_unknown=not (self.root/(job.name+'.json')).exists())
                checkpoint(receipts)
                raise
            checkpoint(receipts)
        return receipts
