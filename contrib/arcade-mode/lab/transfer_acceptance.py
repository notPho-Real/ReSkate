"""Strict offline grading of retained native data for transfer fixtures.

physics_pages preserve the proof fields of reskate.input.program_steps results.
Their contact records come from the authenticated completed original processor, not AC25's
external raw-memory contact reads. Destination identity is an independently
reviewed exclusive physical region; no cross-publication group-number join is
made. This does not establish persistent query-shape identity across flight.
"""
import json
import math

MEGA_PARK = 'levels/game/dingolevel_reskate_skate3_megapark/dingolevel_reskate_skate3_megapark'


def require(value, reason):
    if not value:
        raise ValueError(reason)


def vector(value):
    return (isinstance(value, (list, tuple)) and len(value) == 3
            and all(type(x) in (float, int) and math.isfinite(x) for x in value))


def exact(value):
    return isinstance(value, str) and value.isascii() and value.isdecimal() and 0 < int(value) < 2**64


def inside(point, region):
    return vector(point) and all(region['min'][i] <= point[i] <= region['max'][i] for i in range(3))


def fixture(contract, spec, source, dll):
    require(isinstance(contract, dict), 'missing reviewed destination fixture')
    require(contract.get('source') == source and contract.get('dll_sha256') == dll,
            'fixture candidate changed')
    require(contract.get('map') == MEGA_PARK and contract.get('exclusive') is True,
            'destination is not an exclusive reviewed Mega Park region')
    require(contract.get('fixture') == spec['fixture'] and contract.get('action') == spec['action']
            and contract.get('direction') == spec['direction'], 'wrong transfer fixture')
    require(isinstance(contract.get('review_sha256'), str) and len(contract['review_sha256']) == 64
            and all(x in '0123456789abcdef' for x in contract['review_sha256']), 'missing fixture review pin')
    for name in ('source_region', 'destination_region'):
        region = contract.get(name, {})
        require(vector(region.get('min')) and vector(region.get('max'))
                and all(a < b for a, b in zip(region['min'], region['max'])), 'invalid fixture region')
    origin, destination = contract['source_region'], contract['destination_region']
    require(any(origin['max'][i] < destination['min'][i] or destination['max'][i] < origin['min'][i]
                for i in range(3)), 'source and destination regions overlap')
    for name in ('source_normal', 'destination_normal'):
        normal = contract.get(name)
        require(vector(normal) and abs(sum(x*x for x in normal)-1) <= .02
                and (-.01 <= normal[1] <= 1 if name == 'source_normal' else .15 <= normal[1] <= .92),
                'invalid reviewed surface normal')
    normal = contract['destination_normal']
    direction = contract.get('travel_direction')
    require(vector(direction) and abs(direction[1]) < .000001
            and abs(sum(x*x for x in direction)-1) <= .02, 'invalid reviewed travel direction')
    require(contract.get('ambiguous_surfaces') == 0 and contract.get('geometry_current') is True,
            'fixture geometry is ambiguous or stale')
    return destination, normal


def physics_rows(pages, session, epoch):
    require(isinstance(pages, list) and 0 < len(pages) <= 256, 'missing or excessive original physics pages')
    rows, sequence, step, at = [], 0, 0, -1
    for page in pages:
        require(page.get('status') == 'ready' and page.get('lost') == '0', 'lost native physics history')
        cursor = page.get('cursor', {})
        require(cursor.get('session') == session and cursor.get('epoch') == epoch, 'physics subscription changed')
        require(isinstance(page.get('rows'), list) and len(page['rows']) <= 32, 'invalid native physics page')
        for row in page['rows']:
            context = row.get('context', {})
            require(exact(row.get('sequence')) and (sequence == 0 or int(row['sequence']) == sequence+1)
                    and exact(context.get('step')) and (step == 0 or int(context['step']) == step+1)
                    and type(row.get('at')) in (int, float) and math.isfinite(row['at']) and row['at'] >= at,
                    'reordered original physics publication')
            sequence, step, at = int(row['sequence']), int(context['step']), row['at']
            rows.append(row)
        require(str(sequence) == cursor.get('after'), 'physics cursor does not match retained rows')
    require(rows, 'empty original physics history')
    return rows


def destination_support(row, owner, region, normal):
    context, contacts, motion = (row.get(k, {}) for k in ('context', 'contacts', 'motion'))
    if (context.get('valid') is not True or context.get('owner_episode') != owner
            or context.get('state') != 100 or context.get('contacts') != 0xc000
            or context.get('airborne') is not False or contacts.get('known') is not True
            or not exact(contacts.get('publication')) or contacts.get('state') != 100
            or contacts.get('state_after') != 100 or motion.get('known') is not True
            or motion.get('root_known') is not True):
        return False
    seconds = row.get('seconds')
    if (type(seconds) not in (int, float) or not .001 <= seconds <= .1
            or type(contacts.get('seconds')) not in (int, float)
            or abs(seconds-contacts['seconds']) > .000001
            or type(contacts.get('sampled_at')) not in (int, float)
            or not 0 <= row['at']-contacts['sampled_at'] <= 1000*seconds+1
            or not inside(motion.get('board_position'), region) or not inside(motion.get('root_position'), region)):
        return False
    records = contacts.get('records')
    if not isinstance(records, list) or not records:
        return False
    wheels = set()
    for contact in records:
        bone = contact.get('bone')
        if type(bone) is not int or not 0 <= bone < 4:
            continue
        if (any(contact.get(k) is not True for k in ('identity_valid', 'static_body', 'owner_known'))
                or not exact(contact.get('surface_revision')) or not inside(contact.get('point'), region)
                or not vector(contact.get('normal'))
                or abs(sum(x*x for x in contact['normal'])-1) > .02
                or sum(a*b for a, b in zip(normal, contact['normal'])) < .98):
            return False
        wheels.add(bone)
    return bool(wheels & {0, 1}) and bool(wheels & {2, 3})


def bank_identity(line):
    """Same native previous-line identity used by Core's AC25 scorer.

    Field hashes are schema identities, not memory addresses. Missing/malformed
    scalar bits or a truncated line cannot turn into a new bank.
    """
    def decode(value):
        if not isinstance(value, dict) or not isinstance(value.get('bits'), str):
            return None
        raw = bytes.fromhex(value['bits'])
        return int.from_bytes(raw, 'little') if len(raw) in (1, 2, 4, 8) else None
    try:
        sequences = line.get('0xbcc10735')
        if not isinstance(sequences, list) or not sequences:
            return None
        result = dict(points=decode(line.get('0x40bff667')), valid=decode(line.get('0x369babfe')),
                      kind=decode(line.get('0x43c9cad6')), sequences=[])
        for sequence in sequences:
            actions = sequence.get('0x16c8ee36')
            if not isinstance(actions, list) or not actions:
                return None
            result['sequences'].append(dict(index=decode(sequence.get('0x8c2ce177')),
                points=decode(sequence.get('0x7d1e237c')), actions=[decode(a) for a in actions]))
        if result['points'] is None or result['points'] <= 0 or result['valid'] != 1 or result['kind'] is None:
            return None
        if any(s['index'] is None or s['points'] is None or any(a is None for a in s['actions'])
               for s in result['sequences']):
            return None
        return json.dumps(result, sort_keys=True)
    except (ValueError, TypeError, AttributeError):
        return None


def cancellation(spec, receipt, rows, owner, motion, adopted):
    """Existing AIR poll plus original input, or synchronous program release.

    observed_at comes from the existing program_press observation paired with
    that poll; receipt.at remains the original submission timestamp. These
    records prove lease withdrawal, never adoption or destination landing.
    """
    polls = receipt.get('alignment_polls', [])
    require(isinstance(polls, list), 'missing installed-alignment observations')
    installed = [p for p in polls if type(p.get('observed_at')) in (int, float)
        and type(p.get('observed_before')) in (int, float)
        and p.get('receipt', {}).get('sequence') == motion['sequence']
        and p['receipt'].get('ticket') == motion['ticket']
        and type(p['receipt'].get('alignment_expires')) in (int, float)
        and adopted['at'] <= p['observed_before'] <= p['observed_at'] < p['receipt']['alignment_expires']]
    require(installed, 'no observed installed alignment before cancellation')
    if spec['tail'] == 'cancel-input':
        for prior in installed:
            expiry = prior['receipt']['alignment_expires']
            cancelled = next((row for row in rows if prior['observed_at'] <= row['at'] < expiry
                and row['context'].get('valid') and row['context'].get('owner_episode') == owner
                and row['context'].get('airborne') is True and row.get('input', {}).get('known') is True
                and row['input'].get('controls', {}).get('available') is True
                and type(row['input']['controls'].get('buttons')) is int
                and row['input']['controls']['buttons'] & 0x1000
                and prior['observed_at'] <= row['input'].get('at', -1) <= row['at']), None)
            if cancelled is None:
                continue
            cleared = next((p for p in polls if type(p.get('observed_at')) in (int, float)
                and type(p.get('observed_before')) in (int, float)
                and cancelled['at'] <= p['observed_before'] <= p['observed_at'] < expiry
                and p.get('receipt', {}).get('sequence') == motion['sequence']
                and p['receipt'].get('ticket') == motion['ticket'] and p['receipt'].get('alignment_expires') == 0), None)
            if cleared and any(row['at'] > cleared['observed_at'] and row['context'].get('valid')
                and row['context'].get('owner_episode') == owner and row.get('motion', {}).get('known')
                and vector(row['motion'].get('velocity')) for row in rows):
                return
        raise ValueError('cancel input lacks original AIR edge, cleared same-sequence lease, or subsequent native motion')
    release = receipt.get('program_release', {})
    status = receipt.get('program_status_after_release', {})
    expected = {'cancel-off': 'user_OFF', 'cancel-unload': 'host_unload', 'cancel-map': 'level_unloading'}[spec['tail']]
    require(release.get('ok') is True and release.get('session') == receipt['session']
            and release.get('cause') == expected and type(release.get('observed_at')) in (int, float),
            'missing synchronous native program release acknowledgement')
    when = release['observed_at']
    require(any(p['observed_at'] <= when < p['receipt']['alignment_expires'] for p in installed),
            'program release occurred after the installed alignment already expired')
    require(any(row['context'].get('valid') and row['context'].get('owner_episode') == owner
                and row['context'].get('airborne') is True
                and 0 <= when-row['at'] <= row['seconds']*1000+1 for row in rows),
            'program release lacks current original AIR evidence')
    require(status.get('read_completed') is True and 'value' in status and status['value'] is None
            and type(status.get('observed_at')) in (int, float) and when <= status['observed_at'] <= when+150,
            'native program ownership was not observed withdrawn')
    stock_name = {'cancel-off': 'user_OFF_stock_controller', 'cancel-unload': 'host_unload_reload_stock_controller',
                  'cancel-map': 'same_map_reload_stock_controller'}[spec['tail']]
    require(any(check.get('name') == stock_name and check.get('raw_equals_returned') is True
                and type(check.get('qualified_packets')) is int and check['qualified_packets'] > 0
                and set(check.get('fields', [])) == {'buttons', 'lx', 'ly', 'rx', 'ry', 'lt', 'rt'}
                for check in receipt.get('stock_checks', [])), 'native stock packet restoration missing')


def grade(spec, receipt, contract):
    result = {'name': spec['name'], 'accepted': False, 'destination_landed': False, 'native_bank': False}
    try:
        source, dll = receipt.get('source'), receipt.get('dll_sha256')
        require(isinstance(source, str) and len(source) == 40 and isinstance(dll, str) and len(dll) == 64
                and all(c in '0123456789abcdef' for c in source+dll),
                'missing exact candidate identity')
        region, normal = fixture(contract, spec, source, dll)
        require(not any(receipt.get(k) for k in ('error', 'errors', 'gameplay_error', 'observer_error',
                                                'physical_contact_failures', 'log_collector_error')),
                'native capture retained an error')
        trial = receipt.get('trial', {})
        timing = trial.get('delivery_timing', {})
        require(trial.get('neutralized') is True and trial.get('input_sent') is True
                and timing.get('dropped') == 0 and not timing.get('condition_failed')
                and not timing.get('interrupted'), 'input delivery incomplete')
        capture = receipt.get('controller_capture', {})
        expected = capture.get('expected')
        require(type(expected) is int and expected > 0 and capture.get('retained') == expected
                and capture.get('drained') == expected and capture.get('dropped') == 0
                and capture.get('ordinal_complete') is True and capture.get('producer_complete') in (True, 'true')
                and capture.get('overflow') in (False, 'false'), 'native controller capture incomplete')
        require(exact(receipt.get('session')) and exact(receipt.get('epoch')) and exact(receipt.get('owner_episode')),
                'missing native owner binding')
        rows = physics_rows(receipt.get('physics_pages'), receipt['session'], receipt['epoch'])
        require(all(type(row.get('seconds')) in (int, float) and abs(row['seconds']-1/spec['hz']) < .000001 for row in rows),
                'original physics interval differs from requested cadence')
        elapsed = rows[-1]['at']-rows[0]['at']
        cadence = 1000*(int(rows[-1]['context']['step'])-int(rows[0]['context']['step']))/elapsed if elapsed > 0 else 0
        require(elapsed >= 150 and abs(cadence-spec['hz']) <= .05*spec['hz'],
                'native original callback cadence is unmeasured or wrong')
        page_times = receipt.get('physics_page_ns')
        require(isinstance(page_times, list) and len(page_times) == len(receipt['physics_pages'])
                and all(type(t) is int and t > 0 for t in page_times)
                and page_times == sorted(page_times), 'missing monotonic physics page capture times')
        captured_at = {row['sequence']: stamp for page, stamp in zip(receipt['physics_pages'], page_times)
                       for row in page['rows']}
        owner = receipt['owner_episode']
        require(all(not row.get('context', {}).get('valid') or row['context'].get('owner_episode') == owner for row in rows),
                'native rider ownership changed')
        require(not any(500 <= row.get('context', {}).get('state', 0) <= 504 for row in rows), 'native bail observed')
        motion = receipt.get('motion_receipt', {})
        frame = motion.get('frame', {})
        require(motion.get('status') == 'submitted' and exact(motion.get('sequence'))
                and exact(motion.get('ticket')) and vector(motion.get('velocity'))
                and frame.get('valid') is True and frame.get('owner_episode') == owner
                and exact(frame.get('airborne_episode')) and exact(frame.get('air_departure')),
                'missing owned AIR submission')
        press = receipt.get('trigger_receipt', {})
        require(press.get('sequence') == motion['sequence'] and press.get('claimed') is True
                and press.get('control') == (16 if spec['trigger'] == 'lt' else 17)
                and type(press.get('at')) in (int, float) and type(motion.get('at')) in (int, float)
                and 0 <= motion['at']-press['at'] <= 150, 'motion lacks original owned trigger deadline')
        trigger_origin = press.get('origin', {})
        before = next((row for row in rows if row['context'].get('step') == trigger_origin.get('step')
            and row['context'].get('valid') is True and row['context'].get('airborne') is True
            and row['context'].get('owner_episode') == owner and row['at'] <= press['at']
            and row.get('motion', {}).get('known') is True and vector(row['motion'].get('velocity'))), None)
        require(before is not None, 'trigger lacks its original physical AIR observation')
        origins = [row for row in rows if row['at'] < press['at'] and destination_support(row, owner,
                    contract['source_region'], contract['source_normal'])]
        require(origins, 'missing original wheel-supported source fixture')
        clear = receipt.get('clearance_receipt', {})
        require(clear.get('ticket') == motion['ticket'] and clear.get('status') == 'clear'
                and clear.get('completed') == clear.get('count') == 72,
                'motion lacks complete owned footprint clearance')
        gravity = receipt.get('measured_gravity')
        require(type(gravity) in (int, float) and 3 <= gravity <= 60, 'missing measured native gravity')
        adopted = next((row for row in rows if row['at'] > motion.get('at', math.inf)
            and row['context'].get('valid') and row['context'].get('airborne') is True
            and row['context'].get('airborne_episode') == frame['airborne_episode']
            and row['context'].get('air_departure') == frame['air_departure']
            and row['at']-motion['at'] <= 2*row['seconds']*1000+1
            and row.get('motion', {}).get('known') and row['motion'].get('root_known')
            and vector(row['motion'].get('velocity'))
            and abs(row['motion']['velocity'][1]-(motion['velocity'][1]-gravity*(row['at']-motion['at'])/1000)) <= .3
            and all(abs(row['motion']['velocity'][i]-motion['velocity'][i]) <= .3 for i in (0, 2))), None)
        require(adopted is not None, 'submission lacks independent native body adoption')
        require(sum(a*b for a, b in zip(adopted['motion']['velocity'], contract['travel_direction'])) > 0,
                'native body travels opposite to reviewed direction')
        if spec['tail'].startswith('cancel-'):
            cancellation(spec, receipt, rows, owner, motion, adopted)
            result['alignment_cancelled'] = True
            result['accepted'] = True
            return result
        landed = [row for row in rows if row['at'] > adopted['at'] and destination_support(row, owner, region, normal)]
        distinct = []
        publications = set()
        for row in landed:
            if row['contacts']['publication'] not in publications:
                distinct.append(row)
                publications.add(row['contacts']['publication'])
        require(len(distinct) >= 2, 'no two original destination wheel-support publications')
        a, b = contract['source_normal'], normal
        horizontal = math.sqrt((a[0]**2+a[2]**2)*(b[0]**2+b[2]**2))
        alignment = (a[0]*b[0]+a[2]*b[2])/horizontal if horizontal > .0001 else 0
        drop = origins[-1]['motion']['board_position'][1]-landed[0]['motion']['board_position'][1]
        require(sum((landed[0]['motion']['board_position'][i]-origins[-1]['motion']['board_position'][i])
                    * contract['travel_direction'][i] for i in (0, 2)) > 0,
                'destination displacement opposes reviewed travel direction')
        expected = spec['action']
        observed_class = ('acid-drop' if before['motion']['velocity'][1] < -.5 and drop > .75 else
                          'spine' if alignment < -.7 else 'hip' if alignment < .7 else
                          'acid-drop' if drop > .75 else None)
        require(expected == observed_class, 'native source/destination geometry does not match transfer class')
        result['destination_landed'] = True
        if spec['tail'] == 'flip':
            require(any(adopted['at'] < row['at'] < landed[0]['at'] and row['context'].get('valid')
                        and row['context'].get('state') == 201 and row['context'].get('flip_known') is True
                        and row['context'].get('flip_id') == 2 for row in rows), 'no native Kickflip continuation before destination landing')
        continued = next((row for row in rows if row['at'] > distinct[1]['at']
            and row['context'].get('valid') is True and row['context'].get('airborne') is True
            and row['context'].get('state') == 201 and row['context'].get('flip_known') is True
            and row['context'].get('flip_id') == 2), None)
        returned = [row for row in distinct if continued is not None and row['at'] > continued['at']]
        require(continued is not None and len(returned) >= 2,
                'missing physical post-destination Kickflip and supported return')
        # Keep Linux monotonic bank clocks separate from native physics times.
        start, cut = receipt.get('trial_start_ns'), receipt.get('menu_reopened_ns')
        require(type(start) is int and type(cut) is int and 0 < start < cut, 'missing bank capture boundaries')
        scores = [s for s in receipt.get('native_scoring', []) if s.get('stable_root_bytes') is True and not s.get('error')]
        baseline_rows = [s for s in scores if type(s.get('ns')) is int and s['ns'] < start]
        require(baseline_rows, 'missing pretrial native bank baseline')
        baseline = {bank_identity(s.get('active', {}).get('0x2da1d43e', {})) for s in baseline_rows}
        landing_seen = max(captured_at[row['sequence']] for row in distinct[:2] + returned[:2])
        identities = {}
        for score in scores:
            identity = bank_identity(score.get('active', {}).get('0x2da1d43e', {}))
            if type(score.get('ns')) is int and start <= score['ns'] < cut and identity not in baseline | {None}:
                identities.setdefault(identity, []).append(score['ns'])
        require(any(len(times) >= 2 and min(times) > landing_seen for times in identities.values()),
                'no persistent new native bank after captured landing and before menu/OFF')
        result['native_bank'] = True
        result['accepted'] = True
    except (ValueError, TypeError, KeyError, AttributeError) as error:
        result['reason'] = str(error)
    return result


def main():
    """Read retained evidence only; this command cannot send controller input."""
    import argparse
    from transfer_sequences import recipe
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('evidence', help='JSON containing recipe parameters, receipt and fixture')
    args = parser.parse_args()
    with open(args.evidence, encoding='utf-8') as stream:
        document = json.load(stream)
    result = grade(recipe(**document['recipe']), document['receipt'], document['fixture'])
    print(json.dumps(result, sort_keys=True))
    return 0 if result['accepted'] else 1


if __name__ == '__main__':
    raise SystemExit(main())
