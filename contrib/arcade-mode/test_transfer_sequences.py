"""Real replay-loop schedules and fail-closed native-data grader contracts.

Synthetic records test the grader, never claim an in-game transfer acceptance.
"""
import copy
from pathlib import Path
import sys
import unittest
from unittest.mock import Mock

sys.path.insert(0, str(Path(__file__).resolve().parent / 'lab'))
import robot
import transfer_sequences as sequences
import transfer_acceptance as acceptance


class ReplaySession:
    def __init__(self):
        self.pad, self.now = Mock(), 0

    def run(self, name, events, duration, **kwargs):
        kwargs.pop('capture_frames')
        def sleep(seconds):
            self.now += seconds
        return {'delivery_timing': robot.replay(self.pad, events, duration,
            lambda: True, clock=lambda: self.now, sleep=sleep, **kwargs)}


def evidence(hz=30):
    spec = sequences.recipe('spine', 'forward', 'open', hz=hz)
    contract = dict(source='a'*40, dll_sha256='b'*64, review_sha256='c'*64,
        map=acceptance.MEGA_PARK, fixture=spec['fixture'], action='spine', direction='forward',
        exclusive=True, ambiguous_surfaces=0, geometry_current=True,
        source_region={'min': [-2, -2, -2], 'max': [2, 8, 2]},
        destination_region={'min': [4, -2, -2], 'max': [8, 8, 2]},
        source_normal=[-.8, .6, 0], destination_normal=[.8, .6, 0], travel_direction=[1, 0, 0])
    rows = []
    for i in range(-1, 41):
        at = 1000+i*1000/hz
        airborne = 0 <= i < 8 or i == 20
        point, normal = ([0, 1, 0], [-.8, .6, 0]) if i < 0 else ([5, 1, 0], [.8, .6, 0])
        context = dict(valid=True, owner_episode='3', step=str(i+2), state=201 if airborne else 100,
            contacts=0 if airborne else 0xc000, airborne=airborne, airborne_episode='1', air_departure='1',
            flip_known=True, flip_id=2 if i in (5, 20) else -1)
        contacts = dict(known=True, publication=str(i), sampled_at=at, seconds=1/hz,
            state=context['state'], state_after=context['state'], records=[dict(
                bone=bone, identity_valid=True, static_body=True, owner_known=True, surface_revision='7',
                point=point, normal=normal) for bone in range(4)])
        contacts['publication'] = str(i+2)
        rows.append(dict(sequence=str(i+2), context=context, contacts=contacts, at=at, seconds=1/hz,
            motion=dict(known=True, root_known=True, root_position=point, board_position=point,
                        velocity=[4, 5-9.81*(at-1000)/1000, 0])))
    def scalar(value):
        return {'kind': 1, 'bits': value.to_bytes(4, 'little').hex()}
    def line(points):
        return {'0x40bff667': scalar(points), '0x369babfe': scalar(1), '0x43c9cad6': scalar(2),
            '0xbcc10735': [{'0x8c2ce177': scalar(points), '0x7d1e237c': scalar(points),
                           '0x16c8ee36': [scalar(2)]}]}
    scores = [dict(ns=stamp, stable_root_bytes=True, active={'0x2da1d43e': line(points)})
              for stamp, points in ((50, 10), (150, 10), (5000, 20), (5100, 20))]
    receipt = dict(source='a'*40, dll_sha256='b'*64, session='1', epoch='2', owner_episode='3',
        measured_gravity=9.81, trial_start_ns=100, menu_reopened_ns=6000,
        trial=dict(neutralized=True, input_sent=True, delivery_timing={'dropped': 0}),
        controller_capture=dict(expected=10, retained=10, drained=10, dropped=0,
            ordinal_complete=True, producer_complete='true', overflow='false'),
        physics_pages=[dict(status='ready', lost='0', cursor=dict(session='1', epoch='2', after='32'), rows=rows[:32]),
                       dict(status='ready', lost='0', cursor=dict(session='1', epoch='2', after='42'), rows=rows[32:])],
        physics_page_ns=[2000, 3000], native_scoring=scores,
        trigger_receipt=dict(sequence='7', claimed=True, control=17, at=1000, origin={'step': '2'}),
        clearance_receipt=dict(ticket='1', status='clear', completed=72, count=72),
        motion_receipt=dict(status='submitted', ticket='1', sequence='7', at=1000, velocity=[4, 5, 0],
            frame=dict(valid=True, owner_episode='3', airborne_episode='1', air_departure='1')))
    return spec, receipt, contract


class TransferTests(unittest.TestCase):
    def test_matrix_and_actual_replay_preserve_edges(self):
        matrix = sequences.matrix()
        self.assertEqual(len(matrix), 36)
        self.assertEqual(len({s['name'] for s in matrix}), 36)
        for spec in matrix:
            session = ReplaySession()
            waiters = {name: (lambda *_: {'status': 'READY'}) for name, _ in spec['gates'].values()}
            result = sequences.run_trial(session, spec, waiters)
            self.assertFalse(result['delivery_timing'].get('condition_failed'))
            self.assertEqual([c.args[0] for c in session.pad.frame.call_args_list], [e for _, e in spec['events']])

    def test_each_gate_failure_withholds_edge_and_all_successors(self):
        for spec in sequences.matrix():
            for index, (failed, _) in spec['gates'].items():
                session = ReplaySession()
                waiters = {name: (lambda *_: {'status': 'READY'}) for name, _ in spec['gates'].values()}
                waiters[failed] = lambda *_: {'status': 'TIMEOUT'}
                delivery = sequences.run_trial(session, spec, waiters)['delivery_timing']
                self.assertTrue(delivery['condition_failed'])
                self.assertEqual(session.pad.frame.call_count, index)

    def test_missing_capture_prevents_first_input(self):
        spec = sequences.matrix()[0]
        session, worker = ReplaySession(), Mock()
        worker.waiters = {name: (lambda *_: {'status': 'READY'}) for name, _ in spec['gates'].values()}
        worker.prepare.return_value = set(sequences.REQUIRED)-{'destination-contacts'}
        receipt = sequences.run(session, worker, spec)
        self.assertFalse(receipt['accepted'])
        self.assertEqual(receipt['missing_prerequisites'], ['destination-contacts'])
        session.pad.frame.assert_not_called()
        session.pad.neutral.assert_called_once()
        worker.finish.assert_not_called()
        worker.checkpoint.assert_called_once()

    def test_worker_exception_retains_partial_evidence_and_neutralizes(self):
        spec = sequences.matrix()[0]
        session, worker = ReplaySession(), Mock()
        worker.waiters = {name: (lambda *_: {'status': 'READY'}) for name, _ in spec['gates'].values()}
        failure = RuntimeError('fixture changed')
        failure.partial_run = {'input_sent': False}
        worker.prepare.side_effect = failure
        with self.assertRaisesRegex(RuntimeError, 'fixture changed'):
            sequences.run(session, worker, spec)
        self.assertEqual(worker.checkpoint.call_args.args[0][0]['partial_run'], failure.partial_run)
        session.pad.neutral.assert_called_once()

    def test_synthetic_original_contact_and_bank_contract(self):
        for hz in (30, 60, 120):
            spec, receipt, contract = evidence(hz)
            grade = acceptance.grade(spec, receipt, contract)
            self.assertTrue(grade['accepted'], grade)

    def test_all_transfer_fixture_classes_and_directions(self):
        for action in sequences.ACTIONS:
            for direction in sequences.DIRECTIONS:
                for geometry in sequences.GEOMETRIES:
                    for hz in (30, 60, 120):
                        spec, receipt, contract = evidence(hz)
                        spec = sequences.recipe(action, direction, geometry, hz=hz)
                        contract.update(action=action, direction=direction, fixture=spec['fixture'])
                        source_normal = {'spine': [-.8, .6, 0], 'hip': [0, .6, .8],
                                         'acid-drop': [.8, .6, 0]}[action]
                        contract['source_normal'] = source_normal
                        source = receipt['physics_pages'][0]['rows'][0]
                        for record in source['contacts']['records']:
                            record['normal'] = source_normal
                        if action == 'acid-drop':
                            source['motion']['root_position'] = [0, 3, 0]
                            source['motion']['board_position'] = [0, 3, 0]
                            for record in source['contacts']['records']:
                                record['point'] = [0, 3, 0]
                        if direction == 'reverse':
                            contract['travel_direction'] = [-1, 0, 0]
                            contract['destination_region']['min'][0] = -8
                            contract['destination_region']['max'][0] = -4
                            receipt['motion_receipt']['velocity'][0] *= -1
                            for page in receipt['physics_pages']:
                                for row in page['rows']:
                                    row['motion']['velocity'][0] *= -1
                                    # Vectors may share references in the synthetic fixture.
                                    row['motion']['root_position'] = [-abs(row['motion']['root_position'][0]), *row['motion']['root_position'][1:]]
                                    row['motion']['board_position'] = [-abs(row['motion']['board_position'][0]), *row['motion']['board_position'][1:]]
                                    for record in row['contacts']['records']:
                                        record['point'] = [-abs(record['point'][0]), *record['point'][1:]]
                        result = acceptance.grade(spec, receipt, contract)
                        self.assertTrue(result['accepted'], (spec['name'], result))

    def test_bounded_original_pages_keep_every_row_and_reject_gaps(self):
        _, receipt, _ = evidence()
        rows = acceptance.physics_rows(receipt['physics_pages'], '1', '2')
        self.assertEqual([r['sequence'] for r in rows], [str(i) for i in range(1, 43)])
        for field in ('sequence', 'step'):
            pages = copy.deepcopy(receipt['physics_pages'])
            row = pages[0]['rows'][5]
            (row if field == 'sequence' else row['context'])[field] = '7'
            with self.assertRaises(ValueError):
                acceptance.physics_rows(pages, '1', '2')

    def test_continuation_needs_two_distinct_contacts_before_and_after(self):
        for before in (True, False):
            spec, receipt, contract = evidence()
            for page in receipt['physics_pages']:
                for row in page['rows']:
                    i = int(row['sequence'])-2
                    if (before and 8 <= i < 20) or (not before and i > 20):
                        row['contacts']['publication'] = '1000'
            self.assertFalse(acceptance.grade(spec, receipt, contract)['accepted'])

    def test_flat_original_source_is_valid_for_descending_acid_drop(self):
        spec, receipt, contract = evidence()
        spec = sequences.recipe('acid-drop', 'forward', 'open')
        contract.update(action='acid-drop', fixture=spec['fixture'], source_normal=[0, 1, 0])
        source = receipt['physics_pages'][0]['rows'][0]
        source['motion']['board_position'] = source['motion']['root_position'] = [0, 3, 0]
        for contact in source['contacts']['records']:
            contact.update(point=[0, 3, 0], normal=[0, 1, 0])
        receipt['physics_pages'][0]['rows'][1]['motion']['velocity'][1] = -1
        result = acceptance.grade(spec, receipt, contract)
        self.assertTrue(result['accepted'], result)

    def test_each_missing_contact_identity_or_support_fails(self):
        for fault in ('identity_valid', 'static_body', 'owner_known', 'surface_revision',
                      'known', 'publication', 'root_known', 'wrong-region', 'wrong-normal',
                      'one-truck', 'stale', 'same-publication', 'raw-only'):
            spec, receipt, contract = evidence()
            for page in receipt['physics_pages']:
                for row in page['rows']:
                    if row['at'] < 1000:
                        continue
                    c = row['contacts']
                    if fault in ('known', 'publication'):
                        c[fault] = False if fault == 'known' else '0'
                    elif fault == 'root_known': row['motion']['root_known'] = False
                    elif fault == 'stale': c['sampled_at'] -= 100
                    elif fault == 'same-publication': c['publication'] = '1'
                    elif fault == 'raw-only': row['board_raw_contact'] = c; row['contacts'] = {}
                    elif fault == 'one-truck': c['records'] = c['records'][:2]
                    else:
                        for record in c['records']:
                            if fault == 'wrong-region': record['point'] = [0, 1, 0]
                            elif fault == 'wrong-normal': record['normal'] = [-.8, .6, 0]
                            else: record[fault] = '0' if fault == 'surface_revision' else False
            with self.subTest(fault=fault):
                self.assertFalse(acceptance.grade(spec, receipt, contract)['accepted'])

    def test_submission_and_labels_cannot_replace_motion_landing_or_bank(self):
        for fault in ('adoption', 'owner', 'input-loss', 'page-loss', 'wrong-cadence', 'no-bank',
                      'inherited-bank', 'early-bank', 'no-baseline', 'ambiguous', 'overlap', 'no-flip',
                      'input-deadline', 'unclaimed', 'incomplete-clearance', 'observation-not-clearance'):
            spec, receipt, contract = evidence()
            if fault == 'adoption': receipt['motion_receipt']['velocity'][0] = 99
            elif fault == 'owner': receipt['owner_episode'] = '99'
            elif fault == 'input-loss': receipt['controller_capture']['dropped'] = 1
            elif fault == 'page-loss': receipt['physics_pages'][0]['lost'] = '1'
            elif fault == 'wrong-cadence': spec['hz'] = 120
            elif fault == 'no-bank': receipt['native_scoring'] = receipt['native_scoring'][:2]
            elif fault == 'inherited-bank': receipt['native_scoring'][0]['active'] = copy.deepcopy(receipt['native_scoring'][-1]['active'])
            elif fault == 'early-bank': receipt['native_scoring'][1]['active'] = copy.deepcopy(receipt['native_scoring'][-1]['active'])
            elif fault == 'no-baseline': receipt['native_scoring'] = receipt['native_scoring'][1:]
            elif fault == 'ambiguous': contract['ambiguous_surfaces'] = 1
            elif fault == 'overlap': contract['source_region'] = copy.deepcopy(contract['destination_region'])
            elif fault == 'no-flip':
                for row in receipt['physics_pages'][0]['rows']: row['context']['flip_id'] = -1
            elif fault == 'input-deadline': receipt['trigger_receipt']['at'] = 849
            elif fault == 'unclaimed': receipt['trigger_receipt']['claimed'] = False
            elif fault == 'incomplete-clearance': receipt['clearance_receipt']['completed'] = 71
            elif fault == 'observation-not-clearance': receipt['clearance_receipt']['status'] = 'observed'
            with self.subTest(fault=fault):
                self.assertFalse(acceptance.grade(spec, receipt, contract)['accepted'])

    def test_lifecycle_receipt_and_landing_do_not_prove_alignment_cancellation(self):
        spec, receipt, contract = evidence()
        spec['tail'] = 'cancel-off'
        receipt['stock_checks'] = [{'raw_equals_returned': True}]
        result = acceptance.grade(spec, receipt, contract)
        self.assertFalse(result['accepted'])
        self.assertIn('installed alignment', result['reason'])

    def test_actual_poll_schema_cancellation_contract_requires_prior_installed_lease(self):
        for tail in sequences.TAILS[2:]:
            spec, receipt, contract = evidence()
            spec['tail'] = tail
            before = dict(observed_before=1035, observed_at=1040, receipt=dict(receipt['motion_receipt'], alignment_expires=3500))
            after = dict(observed_before=1075, observed_at=1080, receipt=dict(receipt['motion_receipt'], alignment_expires=0))
            receipt['alignment_polls'] = [before, after]
            if tail == 'cancel-input':
                row = receipt['physics_pages'][0]['rows'][3]
                row['input'] = dict(known=True, at=row['at'], controls=dict(available=True, buttons=0x1000))
            else:
                cause = {'cancel-off': 'user_OFF', 'cancel-unload': 'host_unload', 'cancel-map': 'level_unloading'}[tail]
                stock = {'cancel-off': 'user_OFF_stock_controller', 'cancel-unload': 'host_unload_reload_stock_controller',
                         'cancel-map': 'same_map_reload_stock_controller'}[tail]
                receipt['program_release'] = dict(ok=True, session='1', cause=cause, observed_at=1070)
                receipt['program_status_after_release'] = dict(read_completed=True, value=None, observed_at=1080)
                receipt['stock_checks'] = [dict(name=stock, raw_equals_returned=True, qualified_packets=10,
                    fields=['buttons', 'lx', 'ly', 'rx', 'ry', 'lt', 'rt'])]
            grade = acceptance.grade(spec, receipt, contract)
            self.assertTrue(grade['accepted'], grade)
            self.assertTrue(grade['alignment_cancelled'])
            if tail == 'cancel-input':
                ambiguous = copy.deepcopy(receipt)
                ambiguous['alignment_polls'][1]['observed_before'] = 1050
                self.assertFalse(acceptance.grade(spec, ambiguous, contract)['accepted'])
            self.assertFalse(grade['destination_landed'])
            for fault in ('never-installed', 'already-expired', 'wrong-sequence', 'not-withdrawn'):
                changed = copy.deepcopy(receipt)
                if fault == 'never-installed': changed['alignment_polls'][0]['receipt']['alignment_expires'] = 0
                elif fault == 'already-expired': changed['alignment_polls'][0]['receipt']['alignment_expires'] = 1050
                elif fault == 'wrong-sequence': changed['alignment_polls'][0]['receipt']['sequence'] = '99'
                elif tail == 'cancel-input': changed['alignment_polls'][1]['receipt']['alignment_expires'] = 3500
                else: changed['program_status_after_release']['value'] = {'enabled': True}
                self.assertFalse(acceptance.grade(spec, changed, contract)['accepted'], (tail, fault))


if __name__ == '__main__':
    unittest.main()
