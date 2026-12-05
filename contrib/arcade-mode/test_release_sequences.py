"""Exercise compound plans through the real replay loop without hardware."""
import sys
import unittest
from pathlib import Path
from unittest.mock import Mock
sys.path.insert(0, str(Path(__file__).resolve().parent / 'lab'))
import robot
import release_sequences as sequences


class ReplaySession:
    def __init__(self):
        self.pad = Mock()
        self.now = 0
    def run(self, name, events, duration, **kwargs):
        kwargs.pop('capture_frames')
        def sleep(seconds):
            self.now += seconds
        return {'delivery_timing': robot.replay(self.pad, events, duration,
                lambda: True, clock=lambda: self.now, sleep=sleep, **kwargs)}


class SequenceTests(unittest.TestCase):
    def test_every_gate_timeout_withholds_that_edge_and_all_successors(self):
        for name in sequences.ORDER:
            spec = sequences.recipe(name)
            for index, (gate, _) in spec['gates'].items():
                with self.subTest(name=name, gate=gate):
                    session = ReplaySession()
                    waiters = {key: (lambda c, a: {'status': 'READY'})
                               for key, _ in spec['gates'].values()}
                    waiters[gate] = lambda c, a: {'status': 'TIMEOUT'}
                    result = sequences.run_trial(session, spec, waiters)['delivery_timing']
                    self.assertTrue(result['condition_failed'])
                    self.assertEqual(len(result['samples']), index)
                    self.assertEqual(session.pad.frame.call_count, index)

    def test_real_replay_preserves_all_edges_and_five_vert_gates(self):
        for name in sequences.ORDER:
            spec = sequences.recipe(name)
            session = ReplaySession()
            waiters = {key: (lambda c, a: {'status': 'READY'}) for key, _ in spec['gates'].values()}
            timing = sequences.run_trial(session, spec, waiters)['delivery_timing']
            self.assertFalse(timing.get('condition_failed', False))
            self.assertEqual(len(timing.get('conditions', [])), len(spec['gates']))
            self.assertEqual([call.args[0] for call in session.pad.frame.call_args_list],
                             [events for _, events in spec['events']])
        self.assertEqual(len(sequences.recipe('vert-revert-manual')['gates']), 5)

    def test_missing_gate_prevents_any_input(self):
        session = ReplaySession()
        with self.assertRaises(KeyError):
            sequences.run_trial(session, sequences.recipe('manual-pivot'), {})
        session.pad.frame.assert_not_called()

    def test_casper_flip_has_two_fresh_x_edges_and_feedback_reaches_ollie(self):
        spec = sequences.recipe('casper-flip')
        self.assertEqual(spec['events'][10][1], [(1, sequences.X, 1)])
        self.assertEqual(spec['events'][11][1], [(1, sequences.X, 0)])
        self.assertEqual(spec['events'][12][1], [(1, sequences.X, 1)])
        self.assertEqual(spec['feedback'][1], spec['events'][14][0])
        pivot = sequences.recipe('manual-pivot')
        self.assertEqual(pivot['feedback'][1], pivot['events'][8][0])

    def test_batch_stops_before_next_fixture_on_failed_native_acceptance(self):
        session, worker = ReplaySession(), Mock()
        worker.waiters = {key: (lambda c, a: {'status': 'READY'})
                          for name in sequences.ORDER for key, _ in sequences.recipe(name)['gates'].values()}
        worker.finish.return_value = {'accepted': False}
        self.assertEqual(sequences.run_batch(session, worker), [{'accepted': False}])
        self.assertEqual(worker.prepare.call_count, 1)
        worker.configure_feedback.assert_called_with(None)
        session.pad.neutral.assert_called()

    def test_prepare_failure_is_checkpointed_and_neutralized_without_next_fixture(self):
        session, worker = ReplaySession(), Mock()
        worker.waiters = {key: (lambda c, a: {'status': 'READY'})
                          for name in sequences.ORDER for key, _ in sequences.recipe(name)['gates'].values()}
        failure = RuntimeError('fixture owner changed during preparation')
        failure.partial_run = {'input_may_have_been_sent': False}
        worker.prepare.side_effect = failure
        with self.assertRaisesRegex(RuntimeError, 'fixture owner changed'):
            sequences.run_batch(session, worker)
        self.assertEqual(worker.prepare.call_count, 1)
        worker.finish.assert_not_called()
        session.pad.frame.assert_not_called()
        worker.configure_feedback.assert_called_once_with(None)
        session.pad.neutral.assert_called_once_with()
        failed = worker.checkpoint.call_args.args[0][-1]
        self.assertTrue(failed['interrupted'])
        self.assertFalse(failed['partial_run']['input_may_have_been_sent'])

    def test_gate_count_remains_bounded(self):
        with self.assertRaises(ValueError):
            robot.validate_phase_conditions([(0, [])] * 6,
                {i: {'condition': 'native-riding', 'timeout_ms': 100} for i in range(6)}, lambda: None)

    def test_interruption_is_checkpointed_without_replay_even_if_feedback_cleanup_fails(self):
        session, worker = ReplaySession(), Mock()
        worker.waiters = {key: (lambda c, a: {'status': 'READY'})
                          for key, _ in sequences.recipe('manual-pivot')['gates'].values()}
        failure = RuntimeError('observer lost')
        failure.partial_run = {'input_may_have_been_sent': True}
        worker.finish.side_effect = failure
        worker.configure_feedback.side_effect = [None, RuntimeError('feedback cleanup')]
        with self.assertRaises(RuntimeError):
            sequences.run_batch(session, worker, ('manual-pivot',))
        receipt = worker.checkpoint.call_args.args[0][-1]
        self.assertTrue(receipt['interrupted'])
        self.assertTrue(receipt['partial_run']['input_may_have_been_sent'])
        self.assertEqual(worker.prepare.call_count, 1)
        session.pad.neutral.assert_called()


if __name__ == '__main__':
    unittest.main()
