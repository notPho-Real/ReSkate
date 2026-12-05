"""Bind the dev observer file to Core's existing retained worker receipt.

No polling, transport, hardware authority or fabricated native fields. The
caller supplies the existing collector's monotonic-ns log observations.
"""
import copy
import hashlib
import json
import time
from pathlib import Path
from transfer_acceptance import require, exact, physics_rows, grade


def record_log_batch(worker_receipt, batch, clock=time.monotonic_ns):
    """Call once from existing _read_logs_once after out['logs'].extend(batch).

    AC27's current collector timestamps AC15 only. This explicitly extends that
    same read, preserving a host upper bound without a new thread or log reader.
    """
    markers = [line for line in batch if 'TRANSFER_CAPTURE ' in line]
    if not markers:
        return
    retained = worker_receipt.setdefault('transfer_capture_markers', [])
    require(len(retained)+len(markers) <= 128, 'transfer cursor marker bound exceeded')
    now = clock()
    require(type(now) is int and now > 0, 'missing existing collector monotonic clock')
    retained.extend(dict(message=line, ns=now) for line in markers)


def bind(path, expected_sha256, pins, log_rows, worker_receipt):
    with Path(path).open('rb') as stream:
        payload = stream.read(14*1024*1024+1)
    require(len(payload) <= 14*1024*1024, 'capture file exceeds bound')
    require(hashlib.sha256(payload).hexdigest() == expected_sha256, 'capture file digest changed')
    document = json.loads(payload)
    require(document.get('version') == 1 and document.get('projection') == 'transfer-proof-v1'
            and document.get('complete') is True
            and not document.get('failure') and document.get('pins') == pins, 'capture pins/completion changed')
    raw = document.get('events')
    require(isinstance(raw, list) and 0 < len(raw) <= 8192 and document.get('count') == len(raw),
            'capture event count incomplete')
    require(all(isinstance(item, str) for item in raw)
            and sum(len(item.encode()) for item in raw) == document.get('bytes'), 'capture byte accounting changed')
    events = [json.loads(item) for item in raw]
    require([e.get('ordinal') for e in events] == list(range(1, len(events)+1)), 'capture ordinal gap')
    markers = []
    for line in log_rows:
        message = line.get('message', '')
        if 'TRANSFER_CAPTURE ' not in message:
            continue
        marker = json.loads(message.split('TRANSFER_CAPTURE ', 1)[1])
        require(marker.get('capture') == pins['capture'] and marker.get('session') == pins['session']
                and marker.get('epoch') == pins['epoch'] and exact(marker.get('after'))
                and type(line.get('ns')) is int and line['ns'] > 0, 'foreign or unclocked capture marker')
        require(not any(m['ordinal'] == marker['ordinal'] for m in markers), 'duplicate capture marker')
        require(type(marker.get('ordinal')) is int and 1 <= marker['ordinal'] <= len(events),
                'marker ordinal outside capture')
        event = events[marker['ordinal']-1]
        page = event.get('result', {}).get('values', {}).get('1', {})
        require(event.get('kind') == 'program_steps' and page.get('cursor') == {
            'session': marker['session'], 'epoch': marker['epoch'], 'after': marker['after']},
            'marker does not identify its captured native page')
        marker['ns'] = line['ns']; markers.append(marker)
    require(markers, 'no contemporaneous capture markers')
    pages, stamps, seen, motions, presses, clears, polls = [], [], {}, [], [], [], []
    for event in events:
        values = event.get('result', {}).get('values', {})
        value = values.get('1')
        kind = event.get('kind')
        if kind == 'program_steps':
            require(isinstance(value, dict) and value.get('status') == 'ready'
                    and value.get('lost') == '0', 'original capture lost native physics ownership/history')
        if kind == 'program_steps' and isinstance(value, dict) and value.get('status') == 'ready':
            cursor = value.get('cursor', {})
            require(cursor.get('session') == pins['session'] and cursor.get('epoch') == pins['epoch']
                    and value.get('lost') == '0', 'capture native subscription changed')
            original = value.get('rows')
            require(isinstance(original, list) and len(original) <= 32 and (not original
                    or cursor.get('after') == original[-1].get('sequence')), 'invalid original page cursor/count')
            new = []
            for row in value.get('rows', []):
                sequence = row.get('sequence')
                if sequence in seen:
                    require(row == seen[sequence], 'same native sequence changed')
                else:
                    seen[sequence] = row; new.append(row)
            if new:
                covers = [m for m in markers if m['ordinal'] >= event['ordinal']
                          and int(m['after']) >= int(new[-1]['sequence'])]
                require(covers, 'physics page lacks contemporaneous covering marker')
                pages.append(dict(value, rows=new))
                stamps.append(min(m['ns'] for m in covers))
        elif kind == 'program_air_motion' and isinstance(value, dict):
            polls.append((event, value))
            if value.get('status') == 'submitted': motions.append(value)
        elif kind == 'program_press' and isinstance(value, dict):
            presses.append((event, value))
        elif kind == 'program_clearance' and isinstance(value, dict):
            clears.append(value)
    # The owning callback may drain one row at a time. Repack only immutable
    # original rows, retaining conservative host bounds, not synthetic steps.
    rows = [(row, stamp) for page, stamp in zip(pages, stamps) for row in page['rows']]
    require(0 < len(rows) <= 8192, 'original capture row bound exceeded')
    pages, stamps = [], []
    for first in range(0, len(rows), 32):
        chunk = rows[first:first+32]
        pages.append(dict(status='ready', lost='0', rows=[row for row, _ in chunk],
            cursor=dict(session=pins['session'], epoch=pins['epoch'], after=chunk[-1][0]['sequence'])))
        stamps.append(max(stamp for _, stamp in chunk))
    physics_rows(pages, pins['session'], pins['epoch'])
    require(motions, 'no native AIR submission captured')
    motion = motions[0]
    require(all(m['sequence'] == motion['sequence'] and m['ticket'] == motion['ticket'] for m in motions),
            'multiple AIR submissions require separate trial captures')
    press = next((p for _, p in presses if p.get('claimed') is True and p.get('sequence') == motion['sequence']), None)
    clear = next((c for c in clears if c.get('ticket') == motion['ticket'] and c.get('status') == 'clear'), None)
    require(press is not None and clear is not None, 'missing native claimed press or full clearance')
    receipt = copy.deepcopy(worker_receipt)
    require(receipt.get('source') == pins['source'] and receipt.get('dll_sha256') == pins['dll_sha256'],
            'worker and capture candidate differ')
    receipt.update(session=pins['session'], epoch=pins['epoch'], owner_episode=pins['owner_episode'],
        physics_pages=pages, physics_page_ns=stamps, trigger_receipt=press,
        motion_receipt=motion, clearance_receipt=clear)
    # The SDK's press observed_at is GetTickCount64; reskate.time.now is a
    # different steady clock. Never substitute one for the other. A subsequent
    # already-observed press gives a conservative native-clock upper bound.
    receipt['alignment_polls'] = []
    for event, value in polls:
        before = next((p for e, p in reversed(presses) if e['ordinal'] < event['ordinal']
                       and p.get('control') == press['control']
                       and type(p.get('observed_at')) in (int, float)), None)
        after = next((p for e, p in presses if e['ordinal'] > event['ordinal']
                      and p.get('control') == press['control']
                      and type(p.get('observed_at')) in (int, float)), None)
        if before is not None and after is not None and before['observed_at'] <= after['observed_at']:
            receipt['alignment_polls'].append(dict(observed_before=before['observed_at'],
                observed_at=after['observed_at'], receipt=value))
    return receipt


def finish(spec, worker_receipt, fixture, path, digest, pins, log_rows):
    """Existing worker finish can call this after its normal file retrieval."""
    receipt = bind(path, digest, pins, log_rows, worker_receipt)
    receipt['transfer_acceptance'] = grade(spec, receipt, fixture)
    return receipt
