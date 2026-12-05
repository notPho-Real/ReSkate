"""Compound trials for the existing ExperimentSession; no transport or deployment.

Events are evdev deltas (unlike trick_batch JSON full states). Physical waiters,
feedback and observers come from the reviewed AC24/AC01 worker. This module never
opens a controller, runs console commands, or turns delivery into acceptance.
"""
from copy import deepcopy
from robot import validate_phase_conditions

A, X, Y = 304, 307, 308


def edge(at, kind, code, value):
    return (at, [(kind, code, value)])


MANUAL = [edge(0, 3, 1, -24000), edge(1.2, 3, 1, 0),
          edge(1.4, 3, 1, -28000), edge(1.48, 3, 1, 0),
          edge(1.56, 3, 1, 28000), edge(1.72, 3, 1, 0)]


def flip_tail(at):
    return [edge(at, 1, A, 1), edge(at + .25, 1, A, 0),
            edge(at + .28, 1, X, 1), edge(at + .36, 1, X, 0)]


def pair(at, terminal):
    return [edge(at, 1, X, 1), edge(at + .08, 1, X, 0),
            edge(at + .16, 1, terminal, 1), edge(at + .24, 1, terminal, 0)]


def recipe(name):
    """Fresh objects prevent an earlier trial mutating subsequent input/gates."""
    common = dict(name=name, fixture='flat-manual', bank_tail_seconds=14,
                  capture_frames=0, feedback=(1.75, 9.2))
    if name == 'manual-pivot':
        common.update(events=MANUAL + [edge(5.2, 3, 5, 255), edge(5.28, 3, 5, 0)]
                      + flip_tail(9.2), duration=14,
                      gates={6: ('manual-entry', 700), 8: ('manual-continuation', 700)})
    elif name in ('casper-flip', 'casper-return'):
        # X/Y enters; X/X is Casper Flip; X/Y returns directly to Manual.
        common.update(events=MANUAL + pair(2, Y) + pair(6.2, X if name == 'casper-flip' else Y)
                      + flip_tail(7.2), duration=12, feedback=(1.75, 7.2),
                      gates={6: ('manual-entry', 700), 10: ('casper-hold', 700),
                             14: ('manual-continuation', 700)})
    elif name == 'vert-revert-manual':
        common.update(fixture='p50-vert', duration=10.2, feedback=(4.3, 7.7),
            events=[edge(0, 3, 1, -28000), edge(1, 3, 1, 0),
                    edge(2.8, 3, 5, 255), edge(2.88, 3, 5, 0),
                    (3.05, [(3, 0, -21000), (3, 1, -24000)]),
                    (3.13, [(3, 0, 0), (3, 1, 0)]),
                    (3.21, [(3, 0, -21000), (3, 1, 24000)]),
                    (4.3, [(3, 0, 0), (3, 1, 0), (3, 17, 0)]),
                    edge(7.6, 3, 17, 0), edge(7.7, 1, A, 1),
                    (8, [(1, A, 0), (1, X, 1)]), edge(8.034, 1, X, 0)],
            gates={1: ('approach-release', 1200), 2: ('vert-landing', 1500),
                   4: ('landing-revert-entry', 700), 7: ('manual-lifetime-entry', 700),
                   9: ('manual-lifetime-exit', 700)})
    elif name in ('level-out-ascending-lt', 'level-out-ascending-rt',
                  'level-out-descending-lt', 'level-out-descending-rt'):
        control = 2 if name.endswith('-lt') else 5
        phase = 'descending' if '-descending-' in name else 'ascending'
        at = 2.35 if phase == 'descending' else 1.05
        common.update(fixture='p50-vert', duration=8, feedback=None,
            events=[edge(0, 3, 1, -28000), edge(1, 3, 1, 0),
                    edge(at, 3, control, 255), edge(round(at+.1, 2), 3, control, 0)],
            gates={1: ('approach-release', 1200), 2: ('qualified-vert-' + phase, 700)})
    elif name == 'vert-no-trigger':
        common.update(fixture='p50-vert', duration=8, feedback=None,
            events=[edge(0, 3, 1, -28000), edge(1, 3, 1, 0)],
            gates={1: ('approach-release', 1200)})
    elif name == 'grind-pop-flip':
        common.update(fixture='ac25-owned-megapark-rail', duration=6, feedback=None,
            events=[edge(0, 3, 1, 0), edge(.1, 3, 1, -28000), edge(.5, 3, 1, 0),
                    edge(.9, 1, A, 1), edge(1.2, 1, A, 0), edge(1.25, 1, Y, 1),
                    (1.6, [(1, A, 1), (1, Y, 0)]), edge(1.85, 1, A, 0),
                    edge(1.884, 1, X, 1), edge(1.984, 1, X, 0)],
            gates={5: ('native-rail-entry-air', 600), 6: ('native-grind', 1500)})
    elif name in ('ordinary-180-lb', 'ordinary-180-rb'):
        shoulder = 310 if name.endswith('lb') else 311
        common.update(fixture='flat-manual', duration=6.8, feedback=None,
            events=[(0, [(3, 0, 0), (3, 1, 0), (3, 16, 0), (3, 17, 0)]),
                    edge(.1, 3, 1, -28000), edge(.5, 3, 1, 0),
                    edge(.9, 1, A, 1), edge(1.2, 1, A, 0),
                    edge(1.36, 1, shoulder, 1), edge(1.65, 1, shoulder, 0),
                    edge(2.6, 3, 0, 16000), edge(2.95, 3, 0, -16000), edge(3.3, 3, 0, 0),
                    edge(3.5, 1, A, 1), edge(3.8, 1, A, 0),
                    edge(3.834, 1, X, 1), edge(3.934, 1, X, 0)],
            gates={7: ('supported-after-ordinary-air', 1500)})
    elif name == 'stock-packet-restoration':
        common.update(fixture='plugin-off-stock', duration=1.5, feedback=None, bank_tail_seconds=0,
            events=[(0, [(3, 0, 28000), (3, 2, 255)]),
                    (.35, [(3, 0, -28000), (3, 2, 0), (3, 5, 255)]),
                    (.7, [(3, 0, 0), (3, 5, 0), (1, A, 1)]),
                    (.85, [(1, A, 0), (1, X, 1)]), edge(1, 1, X, 0)], gates={})
    else:
        raise ValueError('Unknown reviewed release sequence')
    conditions = {i: {'condition': 'native-riding', 'timeout_ms': timeout}
                  for i, (_, timeout) in common['gates'].items()}
    extra = validate_phase_conditions(common['events'], conditions, lambda *_: None)
    if common['duration'] + extra > 20:
        raise ValueError('Trial exceeds existing session watchdog')
    return deepcopy(common)


ORDER = ('manual-pivot', 'casper-flip', 'vert-no-trigger',
         'level-out-ascending-lt', 'level-out-ascending-rt',
         'level-out-descending-lt', 'level-out-descending-rt', 'vert-revert-manual',
         'grind-pop-flip', 'ordinary-180-lb', 'ordinary-180-rb', 'stock-packet-restoration')


def run_trial(session, spec, waiters):
    """Use existing neutral-condition shift and failure withholding unchanged."""
    # Resolve every dependency before any input; never fall back to riding-only.
    resolved = {i: waiters[name] for i, (name, _) in spec['gates'].items()}
    conditions = {i: {'condition': 'native-riding', 'timeout_ms': timeout}
                  for i, (_, timeout) in spec['gates'].items()}
    by_identity = {id(conditions[i]): resolved[i] for i in conditions}

    def wait(condition, alive):
        return by_identity[id(condition)](condition, alive)

    return session.run(spec['name'], deepcopy(spec['events']), spec['duration'],
                       capture_frames=0, phase_conditions=conditions, condition_waiter=wait)


def run_batch(session, worker, names=ORDER):
    """One already authenticated session, serial fixtures and bank tails.

    worker is the existing reviewed native worker adapter: prepare verifies map,
    candidate and fixture and arms observation; configure_feedback sets the retained
    nominal interval; finish drains capture and grades independent native evidence.
    No install, launch, rollback or authority operation is part of this dispatcher.
    """
    specs = [recipe(name) for name in names]
    if not specs or len(specs) > 24 or len(set(names)) != len(names):
        raise ValueError('Invalid release batch')
    for spec in specs:
        for name, _ in spec['gates'].values():
            if not callable(worker.waiters.get(name)):
                raise ValueError('Missing physical gate: ' + name)
    receipts = []
    for spec in specs:
        try:
            worker.prepare(spec)
            worker.configure_feedback(spec['feedback'])
            delivery = run_trial(session, spec, worker.waiters)
            # finish must retain evidence even when a prerequisite times out.
            receipt = worker.finish(spec, delivery)
            receipts.append(receipt)
            worker.checkpoint(receipts)
            if delivery.get('delivery_timing', {}).get('condition_failed') or receipt.get('accepted') is not True:
                break
        except BaseException as error:
            # A lost acknowledgement is never a reason to replay. Preserve the
            # existing session's partial receipt before abandoning this batch.
            worker.checkpoint(receipts + [{'name': spec['name'], 'accepted': False,
                'interrupted': True, 'partial_run': getattr(error, 'partial_run', None),
                'delivery_timing': getattr(error, 'delivery_timing', None)}])
            raise
        finally:
            try:
                worker.configure_feedback(None)
            finally:
                session.pad.neutral()
    return receipts
