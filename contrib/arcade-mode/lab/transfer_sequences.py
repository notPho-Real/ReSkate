"""Transfer trials for the existing release runner, not a hardware transport.

Core supplies reviewed Mega Park fixtures and physical waiters. Direction is a
fixture travel direction, never an unverified stick-based scene rotation.
"""
from copy import deepcopy
from release_sequences import edge, flip_tail, run_trial
from robot import validate_phase_conditions

A, X = 304, 307
ACTIONS = ('spine', 'hip', 'acid-drop')
DIRECTIONS = ('forward', 'reverse')
GEOMETRIES = ('open', 'narrow')
TAILS = ('land', 'flip', 'cancel-input', 'cancel-off', 'cancel-unload', 'cancel-map')
REQUIRED = ('candidate', 'map', 'fixture', 'original-physics', 'native-input',
            'motion-receipt', 'native-scoring', 'destination-contacts')


def recipe(action, direction, geometry, tail='flip', trigger='rt', hz=30):
    if (action not in ACTIONS or direction not in DIRECTIONS or geometry not in GEOMETRIES
            or tail not in TAILS or trigger not in ('lt', 'rt') or hz not in (30, 60, 120)):
        raise ValueError('Unknown transfer acceptance case')
    name = '-'.join(('transfer', action, direction, geometry, tail, trigger, str(hz)))
    axis = 2 if trigger == 'lt' else 5
    events = [edge(0, 3, 1, -28000), edge(1, 3, 1, 0),
              edge(1.3, 3, axis, 255), edge(1.4, 3, axis, 0)]
    gates = {1: ('approach-release', 1200), 2: ('transfer-discovery-ready', 700)}
    if tail == 'flip':
        events += [edge(1.7, 1, X, 1), edge(1.8, 1, X, 0)]
        gates[4] = ('transfer-body-adopted', 700)
    elif tail == 'cancel-input':
        events += [edge(1.7, 1, A, 1), edge(1.8, 1, A, 0)]
        gates[4] = ('transfer-body-adopted', 700)
    # A neutral phase lets the existing condition runner wait without replaying
    # the trigger. Lifecycle operations belong to Core's existing worker finish.
    lifecycle = tail in ('cancel-off', 'cancel-unload', 'cancel-map')
    gates[len(events)] = ('transfer-body-adopted' if lifecycle else
                         'transfer-cancellation-ready' if tail == 'cancel-input'
                         else 'destination-wheel-support', 700 if lifecycle else 1500)
    events += [edge(1.5 if lifecycle else 2 if tail == 'cancel-input' else 3.5, 3, 1, 0)]
    if not tail.startswith('cancel-'):
        # A fresh native trick after destination landing provides an independent
        # continuation and bank; a transfer label or submission cannot score it.
        events += flip_tail(4.2)
    conditions = {i: {'condition': 'native-riding', 'timeout_ms': timeout}
                  for i, (_, timeout) in gates.items()}
    extra = validate_phase_conditions(events, conditions, lambda *_: None)
    duration = 1.5 if lifecycle else 2.5 if tail == 'cancel-input' else 8
    if duration + extra > 20:
        raise ValueError('Transfer trial exceeds existing watchdog')
    return deepcopy(dict(name=name, action=action, direction=direction, geometry=geometry,
        tail=tail, trigger=trigger, hz=hz, fixture='-'.join((action, direction, geometry)),
        events=events, gates=gates, duration=duration, capture_frames=0, feedback=None,
        bank_tail_seconds=0 if tail.startswith('cancel-') else 14,
        required=REQUIRED + (('alignment-receipt',) if tail.startswith('cancel-') else ())
            + (('native-lifecycle',) if lifecycle else ())))


def matrix():
    # Every geometry/direction gets physical landing and airborne continuation.
    # Cancellation applies to every mechanic; Core batches by fixture to reuse
    # the same installed candidate and active session.
    return tuple(recipe(a, d, g, t) for a in ACTIONS for d in DIRECTIONS
                 for g in GEOMETRIES for t in ('land', 'flip')) + tuple(
        recipe(a, 'forward', 'open', t) for a in ACTIONS for t in TAILS[2:])


def run(session, worker, spec):
    """One existing-session trial; missing capture prerequisites withhold input.

    prepare/finish/checkpoint are a transfer facade around Core's worker. prepare must
    return the names of capabilities actually bound for this exact fixture;
    a capability name is only permission to collect, never native acceptance.
    """
    checked = recipe(spec['action'], spec['direction'], spec['geometry'], spec['tail'], spec['trigger'], spec['hz'])
    if checked != spec:
        raise ValueError('Transfer schedule differs from reviewed recipe')
    for name, _ in spec['gates'].values():
        if not callable(worker.waiters.get(name)):
            raise ValueError('Missing physical gate: ' + name)
    try:
        bound = worker.prepare(spec)
        missing = sorted(set(spec['required']) - set(bound or ()))
        if missing:
            receipt = {'name': spec['name'], 'accepted': False, 'input_sent': False,
                       'missing_prerequisites': missing}
        else:
            worker.configure_feedback(None)
            delivery = run_trial(session, spec, worker.waiters)
            receipt = worker.finish(spec, delivery)
        worker.checkpoint([receipt])
        return receipt
    except BaseException as error:
        worker.checkpoint([{'name': spec['name'], 'accepted': False, 'interrupted': True,
                            'partial_run': getattr(error, 'partial_run', None)}])
        raise
    finally:
        try:
            worker.configure_feedback(None)
        finally:
            session.pad.neutral()
