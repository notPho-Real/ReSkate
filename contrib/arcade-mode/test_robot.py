"""No actual uinput, network, screenshots, or real HOME in these tests."""
import ast
import base64
import hashlib
import json
import os
from pathlib import Path
import signal
import stat
import struct
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import Mock, patch

sys.path.insert(0, str(Path(__file__).resolve().parent))
from lab import robot, controller


class FakeReadinessProc:
    """Count actual capabilities reads; costs are a model, not Deck timings."""
    def __init__(self, charge=lambda seconds: None):
        self.charge, self.reads, self.errors = charge, [], {}
        self.rows = {str(pid): dict(uid=os.getuid(), comm="helper", argv=b"helper\0",
                                   status="SigCgt:\t0\n") for pid in range(1, 101)}
        self.rows["1"].update(comm="gamescope", argv=b"/usr/bin/gamescope\0",
                             status="SigCgt:\t%x\n" % (1 << (signal.SIGUSR2 - 1)))
        self.rows["100"].update(comm="Skate.exe", argv=b"Z:\\game\\Skate.exe\0")

    def read(self, pid, field):
        self.reads.append((pid, field))
        self.charge(.00065 if field == "argv" else .00005)
        if (pid, field) in self.errors:
            raise self.errors[pid, field]
        return self.rows[pid][field]

    def glob(self, pattern):
        assert pattern == "[0-9]*"
        return [self.Entry(self, pid) for pid in self.rows]

    class Entry:
        def __init__(self, proc, pid, field=None):
            self.proc, self.name, self.field = proc, pid, field

        def __truediv__(self, field):
            return type(self)(self.proc, self.name, "argv" if field == "cmdline" else field)

        def stat(self):
            return Mock(st_uid=self.proc.read(self.name, "uid"))

        def read_text(self):
            return self.proc.read(self.name, self.field)

        def read_bytes(self):
            return self.proc.read(self.name, self.field)


class ReadinessScanTests(unittest.TestCase):
    def setUp(self):
        for patcher in (patch.object(robot.sys, "platform", "linux"),
                        patch.object(robot.platform, "machine", return_value="x86_64"),
                        patch.object(robot.os, "pidfd_open", create=True),
                        patch.object(robot.signal, "pidfd_send_signal", create=True)):
            patcher.start()
            self.addCleanup(patcher.stop)

    def check(self, proc):
        return robot.capabilities(proc, Path("/dev/null"))

    def test_all_owner_facts_but_only_two_argv_reads_for_known_game_hint(self):
        proc = FakeReadinessProc()
        self.assertTrue(self.check(proc)["ready"])
        self.assertEqual(sum(f == "uid" for _, f in proc.reads), 100)
        self.assertEqual(sum(f == "comm" for _, f in proc.reads), 100)
        self.assertEqual([p for p, f in proc.reads if f == "argv"], ["1", "100"])
        self.assertEqual([p for p, f in proc.reads if f == "status"], ["1"])

    def test_hint_is_not_authentication_and_nonhint_game_is_found(self):
        for false_hint in (False, True):
            proc = FakeReadinessProc()
            proc.rows["100"]["comm"] = "wine64"
            if false_hint:
                proc.rows["2"]["comm"] = "Skate.exe"
            self.assertTrue(self.check(proc)["ready"])
            self.assertEqual(sum(f == "argv" for _, f in proc.reads), 100)
        proc.rows["100"]["argv"] = b"helper\0"
        self.assertFalse(self.check(proc)["ready"])
        proc.rows["100"]["argv"] = b"wine64\0Z:\\game\\Skate.exe\0--argument\0"
        self.assertTrue(self.check(proc)["ready"])  # An interior argv token, not raw cmdline text.

    def test_compositor_after_game_is_still_checked(self):
        proc = FakeReadinessProc()
        proc.rows["101"] = dict(proc.rows["1"])
        self.assertEqual(self.check(proc)["gamescope_pids"], [1, 101])
        self.assertFalse(self.check(proc)["ready"])
        for field in ("comm", "argv", "status"):
            with self.subTest(field=field):
                proc.errors = {("101", field): PermissionError("required fact unreadable")}
                self.assertEqual(self.check(proc), {"ready": False, "reason": "Process inspection incomplete"})

    def test_required_failures_and_irrelevant_argv_after_witness(self):
        for pid, field in (("2", "comm"), ("2", "uid"), ("1", "argv"),
                           ("1", "status"), ("100", "argv")):
            proc = FakeReadinessProc()
            proc.errors[pid, field] = PermissionError("required fact unreadable")
            with self.subTest(pid=pid, field=field):
                self.assertEqual(self.check(proc), {"ready": False, "reason": "Process inspection incomplete"})
        proc = FakeReadinessProc()
        proc.errors["2", "argv"] = PermissionError("irrelevant after witness")
        self.assertTrue(self.check(proc)["ready"])
        self.assertNotIn(("2", "argv"), proc.reads)
        proc.rows["100"]["comm"] = "wine64"
        self.assertFalse(self.check(proc)["ready"])  # Before any witness, fail closed.

    def test_disappearance_foreign_uid_and_handler_failure(self):
        for field in ("uid", "comm", "argv"):
            proc = FakeReadinessProc()
            proc.rows["100"]["comm"] = "wine64"
            proc.errors["2", field] = FileNotFoundError("exited")
            with self.subTest(field=field):
                self.assertTrue(self.check(proc)["ready"])
        proc = FakeReadinessProc()
        proc.rows["2"]["uid"] += 1
        proc.errors["2", "comm"] = PermissionError("foreign owner")
        self.assertTrue(self.check(proc)["ready"])
        for status in ("SigCgt:\t0\n", "no handler record", "SigCgt:\tbadvalue\n"):
            proc = FakeReadinessProc()
            proc.rows["1"]["status"] = status
            self.assertFalse(self.check(proc)["ready"])
        for field in ("argv", "status"):
            proc = FakeReadinessProc()
            proc.errors["1", field] = FileNotFoundError("compositor exited")
            self.assertFalse(self.check(proc)["ready"])

    def test_actual_session_can_handoff_after_bounded_native_work(self):
        # Actual capabilities, monitor predicate/refresh and session/replay.
        # A deterministic scheduler delivers one scan on start/neutral refresh.
        # Per-read cost and 40ms native work model the observed liveness failure;
        # neither is a measured Deck scan duration or proof of native acceptance.
        now, watches, jobs, active_writes = [1.0], [], [], []
        def advance(seconds):
            now[0] += seconds
        proc = FakeReadinessProc(advance)
        actual_check, actual_monitor, actual_replay = robot.capabilities, robot.ReadinessMonitor, robot.replay
        scan_durations = []
        self.handoff_evidence = dict(jobs=jobs, active_writes=active_writes,
                                     scan_durations=scan_durations, watches=watches)
        def check():
            began = now[0]
            result = actual_check(proc, Path("/dev/null"))
            scan_durations.append(now[0] - began)
            return result
        def monitor(*args, **kwargs):
            watch = actual_monitor(*args, **kwargs)
            watches.append(watch)
            running, loop_count = [False], [0]
            def is_set():
                loop_count[0] += 1
                return loop_count[0] > 1
            def scan():
                loop_count[0] = 0
                running[0] = True
                watch._run()
                running[0] = False
            def wait(seconds):
                if not running[0]:
                    advance(seconds)
                    scan()
            watch.stop = Mock(is_set=is_set, wait=wait)
            watch.start, watch.close = scan, lambda: None
            return watch
        def waiter(spec, alive):
            alive()
            if len(jobs) == 4:
                raise RuntimeError("bounded native admission exhausted")
            jobs.append(17 + len(jobs))
            advance(.040)
            return {"status": "READY", "job": jobs[-1]}
        pad = Mock(kernel_pad={"samples": []}, sdl_observation={"samples": []})
        pad.frame.side_effect = active_writes.append
        future = Mock()
        future.done.return_value = False
        future.result.return_value = []
        pool = Mock()
        pool.__enter__ = Mock(return_value=pool)
        pool.__exit__ = Mock(return_value=False)
        pool.submit.return_value = future
        session = robot.ExperimentSession(max_seconds=55, max_trials=1)
        session.pad, session.pid, session.deadline = pad, 1, 56.0
        session.manager = Mock(__exit__=Mock())
        session._arm = Mock()
        def run_replay(*args, **kwargs):
            return actual_replay(*args, **kwargs, clock=lambda: now[0], sleep=lambda seconds: advance(max(seconds, 1e-9)))
        with patch.object(robot, "capabilities", side_effect=check), \
             patch.object(robot, "ReadinessMonitor", side_effect=monitor), \
             patch.object(robot, "replay", side_effect=run_replay), \
             patch.object(robot.time, "monotonic", side_effect=lambda: now[0]), \
             patch.object(robot.concurrent.futures, "ThreadPoolExecutor", return_value=pool):
            try:
                result = session.run("modeled-handoff", [(0, [(1, robot.BUTTONS["X"], 1)])], .001,
                    capture_frames=0, phase_conditions={0: {"condition": "native-riding", "timeout_ms": 1500}},
                    condition_waiter=waiter)
            except RuntimeError as error:
                self.handoff_evidence["partial_run"] = getattr(error, "partial_run", None)
                raise
        self.assertEqual(jobs, [17])
        self.assertEqual(active_writes, [[(1, robot.BUTTONS["X"], 1)]])
        self.assertEqual(result["delivery_timing"]["conditions"][0]["rejected_handoffs"], [])
        self.assertTrue(all(abs(cost - .01135) < 1e-9 for cost in scan_durations))
        self.assertLessEqual(watches[0].last_check["age_ms"], 100)
        self.assertEqual(result["game_response"], "UNVERIFIED")


class RobotTests(unittest.TestCase):
    def test_stale_readiness_stops_input_without_claiming_process_exit(self):
        status = {'ready': True, 'gamescope_pids': [17]}
        watch = robot.ReadinessMonitor(status, 17, 10.0, clock=lambda: 10.101)
        pad = Mock()
        with self.assertRaisesRegex(RuntimeError, '^Input readiness unavailable; test stopped$'):
            robot.replay(pad, [(0, [(1, 304, 1)])], 0, watch.ready, clock=lambda: 0)
        pad.frame.assert_not_called()
        self.assertEqual(watch.last_check, dict(age_ms=101, failed=False,
                         context_ready=True, owner_matches=True))

    def test_interrupted_replay_retains_completed_writes_and_uncertain_attempt(self):
        for failure in ('before', 'partial-write', 'after'):
            pad = Mock()
            alive = Mock(side_effect=[failure != 'before', False])
            if failure == 'partial-write':
                pad.frame.side_effect = RuntimeError('Incomplete uinput write')
            with self.subTest(failure=failure), self.assertRaises(RuntimeError) as caught:
                robot.replay(pad, [(0, [(3, 0, 1)]), (0, [(3, 0, 2)])], 0, alive, clock=lambda: 0)
            error = caught.exception
            self.assertEqual(len(error.delivery_timing['samples']), int(failure == 'after'))
            self.assertEqual(error.input_may_have_been_sent, failure != 'before')
            self.assertTrue(error.delivery_timing['interrupted'])
            self.assertEqual(pad.frame.call_count, int(failure != 'before'))

    def test_interrupted_condition_preserves_prior_phase_and_condition_evidence(self):
        pad = Mock()
        waiter = Mock(side_effect=[{'status': 'READY', 'cause': 'fresh_native_riding'},
                                   RuntimeError('condition_owner_changed')])
        with self.assertRaises(RuntimeError) as caught:
            robot.replay(pad, [(0, [(3, 0, 1)]), (0, [(3, 0, 2)])], 0,
                lambda: True, clock=lambda: 0,
                phase_conditions={i: {'condition': 'native-riding', 'timeout_ms': 100} for i in (0, 1)},
                condition_waiter=waiter)
        timing = caught.exception.delivery_timing
        self.assertEqual(len(timing['samples']), 1)
        self.assertEqual(len(timing['conditions']), 1)
        self.assertEqual(timing['interrupted_phase'], 1)
        pad.frame.assert_called_once()

    def test_condition_completion_shifts_all_later_phases(self):
        now = [0.0]
        pad = Mock()
        writes = []
        pad.frame.side_effect = lambda value: writes.append((now[0], value))
        def wait(spec, alive):
            self.assertTrue(alive())
            self.assertEqual(pad.neutral.call_count, 1)
            now[0] += .3
            return {'status': 'READY', 'cause': 'fresh_native_riding', 'last_native': {'heartbeat_seq': 9}}
        result = robot.replay(pad, [(0, [('first',)]), (1, [('RT',)]), (1.1, [('release',)]), (2, [('manual',)])],
            3, lambda: True, clock=lambda: now[0], sleep=lambda dt: now.__setitem__(0, now[0] + dt),
            phase_conditions={1: {'condition': 'native-riding', 'timeout_ms': 1000}}, condition_waiter=wait)
        self.assertEqual([round(t, 3) for t, _ in writes], [0, 1.3, 1.4, 2.3])
        self.assertAlmostEqual(now[0], 3.3)
        self.assertEqual(result['conditions'][0]['wait_ms'], 300)
        self.assertEqual(result['conditions'][0]['shift_ms'], 300)
        self.assertEqual([r['effective_scheduled_ms'] for r in result['samples']], [0, 1300, 1400, 2300])
        self.assertFalse(result['condition_failed'])

    def test_condition_timeout_neutralizes_and_skips_remaining_actions(self):
        now = [0.0]
        pad = Mock()
        def wait(spec, alive):
            now[0] += .1
            return {'status': 'TIMEOUT', 'cause': 'native_not_riding', 'last_native': {'state': 201}}
        result = robot.replay(pad, [(0, [('first',)]), (.2, [('RT',)]), (.3, [('release',)])], 1,
            lambda: True, clock=lambda: now[0], sleep=lambda dt: now.__setitem__(0, now[0] + dt),
            phase_conditions={1: {'condition': 'native-riding', 'timeout_ms': 100}}, condition_waiter=wait)
        self.assertTrue(result['condition_failed'])
        pad.neutral.assert_called_once()
        self.assertEqual(pad.frame.call_count, 1)
        self.assertEqual(result['conditions'][0]['last_native']['state'], 201)

    def test_two_condition_delays_accumulate_with_relative_spacing(self):
        now = [0.0]
        def wait(spec, alive):
            now[0] += .1
            return {'status': 'READY'}
        result = robot.replay(Mock(), [(0, [('a',)]), (.2, [('b',)]), (.4, [('c',)])], .6,
            lambda: True, clock=lambda: now[0], sleep=lambda dt: now.__setitem__(0, now[0] + dt),
            phase_conditions={0: {'condition': 'native-riding', 'timeout_ms': 200},
                              1: {'condition': 'native-riding', 'timeout_ms': 200}}, condition_waiter=wait)
        self.assertEqual([r['write_ms'] for r in result['samples']], [100, 400, 600])
        self.assertAlmostEqual(now[0], .8)

    def test_untrusted_condition_shapes_cannot_reach_waiter_or_pad(self):
        for conditions in ({0: {'condition': 'eval', 'timeout_ms': 100}},
                           {0: {'condition': 'native-riding', 'timeout_ms': True}},
                           {1: {'condition': 'native-riding', 'timeout_ms': 100}},
                           {0: {'condition': 'native-riding', 'timeout_ms': 100, 'code': 'x'}}):
            pad, waiter = Mock(), Mock()
            with self.subTest(conditions=conditions), self.assertRaises(ValueError):
                robot.replay(pad, [(0, [('a',)])], 1, lambda: True,
                             phase_conditions=conditions, condition_waiter=waiter)
            pad.frame.assert_not_called()
            waiter.assert_not_called()

    def test_speed_window_conditions_validate_before_any_input(self):
        for window in ({'min_speed_mm_s': True}, {'min_speed_mm_s': -1}, {'min_speed_mm_s': 20001},
                       {'min_speed_mm_s': 4.5}, {'min_speed_mm_s': '4500'},
                       {'min_speed_mm_s': 4501, 'max_speed_mm_s': 4500}):
            pad, waiter = Mock(), Mock()
            with self.subTest(window=window), self.assertRaises(ValueError):
                robot.replay(pad, [(0, [('a',)])], 1, lambda: True,
                    phase_conditions={0: dict(condition='native-riding', timeout_ms=100, **window)},
                    condition_waiter=waiter)
            pad.frame.assert_not_called(); pad.neutral.assert_not_called(); waiter.assert_not_called()
        for bounds in ({'min_speed_mm_s': 4500}, {'min_speed_mm_s': 4500, 'max_speed_mm_s': 4500}):
            pad, waiter = Mock(), Mock(return_value={'status': 'TIMEOUT', 'cause': 'speed_below_bound'})
            condition = dict(condition='native-riding', timeout_ms=100, **bounds)
            result = robot.replay(pad, [(0, [('a',)])], 1, lambda: True,
                phase_conditions={0: condition}, condition_waiter=waiter, clock=lambda: 0)
            self.assertTrue(result['condition_failed'])
            self.assertEqual(result['conditions'][0]['cause'], 'speed_below_bound')
            self.assertEqual(waiter.call_args.args[0], condition)
            pad.neutral.assert_called_once(); pad.frame.assert_not_called()

    def test_single_capture_waits_until_trial_end_and_keeps_full_image_hash(self):
        stop = Mock()
        stop.wait.return_value = False
        with patch.object(robot, "screenshot", return_value=("avif", b"image")) as shot:
            rows = robot.periodic(12, 5, stop, 1)
        shot.assert_called_once_with(12)
        self.assertEqual(len(rows), 1)
        self.assertGreater(stop.wait.call_args.args[0], 4.9)
        self.assertEqual(rows[0]["sha256"], hashlib.sha256(b"image").hexdigest())
        self.assertEqual(base64.b64decode(rows[0]["image_base64"]), b"image")
        with patch.object(robot, "screenshot") as shot:
            self.assertEqual(robot.periodic(12, 5, stop, 0), [])
            shot.assert_not_called()
        for count in (2, True, "1"):
            with self.assertRaises(ValueError):
                robot.periodic(12, 5, stop, count)

    def pad(self):
        self.calls = []
        self.closed = []
        self.writes = []
        def write(fd, payload):
            self.writes.append(payload)
            return len(payload)
        return robot.Gamepad(open_fd=Mock(return_value=7),
                             ioctl=lambda *args: self.calls.append(args), write=write,
                             close=self.closed.append, lock=Mock(),
                             fstat=Mock(return_value=Mock(st_mode=stat.S_IFCHR)))

    def test_abi_setup_and_button_mapping(self):
        with self.pad() as pad:
            pad.frame([(1, robot.BUTTONS["X"], 1)])
        self.assertEqual(robot.EVENT.size, 24)
        setup = next(c[2] for c in self.calls if c[1] == robot.SETUP)
        self.assertEqual(len(setup), 92)
        self.assertEqual(struct.unpack("<HHHH", setup[:8]), (3, 0x45e, 0x28e, 0x0114))
        axes = [c[2] for c in self.calls if c[1] == robot.ABS_SETUP]
        self.assertEqual(len(axes), 8)
        self.assertTrue(all(len(a) == 28 for a in axes))
        self.assertEqual(robot.EVENT.unpack(self.writes[1][:24])[2:], (1, 0x133, 1))
        self.assertEqual(self.closed, [7])
        self.assertEqual(self.calls[-1][1], robot.DESTROY)

    def test_release_after_exception(self):
        with self.assertRaisesRegex(RuntimeError, "interrupted"):
            with self.pad() as pad:
                pad.frame([(1, robot.BUTTONS["A"], 1), (3, 4, 32767)])
                raise RuntimeError("interrupted")
        last = list(robot.EVENT.iter_unpack(self.writes[-1]))
        self.assertTrue(all(event[-1] == 0 for event in last))
        self.assertEqual(self.closed, [7])

    def test_kernel_observer_rejects_unrelated_or_path_shaped_identity(self):
        with self.pad() as pad:
            original = pad.ioctl
            for identity in (b'../event0', b'/dev/input/event0', b'event0', b'input1/../../event0'):
                def ioctl(fd, request, data=None, mutate=False):
                    if request == 0x8040552c:
                        data[:len(identity)] = identity
                    else:
                        return original(fd, request, data)
                pad.ioctl = ioctl
                pad.attach_observer()
                self.assertIsNone(pad.observer_fd)
                self.assertFalse(pad.kernel_pad['available'])
            pad.open_fd.assert_called_once()  # Only our /dev/uinput; no event device was opened.

    def test_kernel_trigger_observation_is_numeric_bounded_and_closed(self):
        with self.pad() as pad:
            original = pad.ioctl
            pad.observer_fd = 8
            pad.kernel_pad['available'] = True
            def ioctl(fd, request, data=None, mutate=False):
                if request in (0x80184542, 0x80184545):
                    data[:] = struct.pack('<iiiiii', 255 if request == 0x80184542 else 64, 0, 255, 0, 0, 0)
                else:
                    return original(fd, request, data)
            pad.ioctl = ioctl
            for _ in range(140):
                pad.observe()
            self.assertEqual(len(pad.kernel_pad['samples']), 128)
            row = pad.kernel_pad['samples'][0]
            self.assertEqual(set(row), {'ns', 'lt', 'rt'})
            self.assertEqual((row['lt'], row['rt']), (255, 64))
        self.assertEqual(self.closed, [8, 7])

    def test_trigger_plan_values_match_declared_device_range(self):
        with self.pad() as pad:
            pad.frame([(3, 2, 64), (3, 5, 255)])
            events = list(robot.EVENT.iter_unpack(self.writes[-1]))
            self.assertEqual([event[2:] for event in events[:2]], [(3, 2, 64), (3, 5, 255)])
            with self.assertRaises(ValueError):
                pad.frame([(3, 2, 256)])

    def test_kernel_observer_checks_owned_device_and_retries_hotplug_permission(self):
        with self.pad() as pad:
            original = pad.ioctl
            def ioctl(fd, request, data=None, mutate=False):
                if request == 0x8040552c:
                    data[:8] = b'input123'
                elif request == 0x80504506:
                    name = b'Microsoft X-Box 360 pad'
                    data[:len(name)] = name
                else:
                    return original(fd, request, data)
            pad.ioctl = ioctl
            pad.open_fd = Mock(side_effect=[PermissionError(13, 'pending'), 8])
            pad.fstat = Mock(return_value=Mock(st_mode=stat.S_IFCHR, st_rdev=os.makedev(13, 77)))
            with patch.object(Path, 'glob', return_value=[Path('/sys/devices/virtual/input/input123/event13')]), \
                 patch.object(Path, 'read_text', return_value='13:77'):
                pad.attach_observer()
                self.assertFalse(pad.kernel_pad['available'])
                self.assertEqual((pad.kernel_pad['stage'], pad.kernel_pad['errno']), (4, 13))
                pad.attach_observer()
            self.assertTrue(pad.kernel_pad['available'])
            self.assertEqual(pad.kernel_pad['errno'], 0)
            self.assertEqual([c.args[0] for c in pad.open_fd.call_args_list], ['/dev/input/event13'] * 2)
        self.assertEqual(self.closed, [8, 7])

    def test_kernel_observer_rejects_replaced_event_node(self):
        with self.pad() as pad:
            original = pad.ioctl
            def ioctl(fd, request, data=None, mutate=False):
                if request == 0x8040552c:
                    data[:8] = b'input123'
                else:
                    return original(fd, request, data)
            pad.ioctl = ioctl
            pad.open_fd = Mock(return_value=8)
            pad.fstat = Mock(return_value=Mock(st_mode=stat.S_IFCHR, st_rdev=os.makedev(13, 78)))
            with patch.object(Path, 'glob', return_value=[Path('/sys/devices/virtual/input/input123/event13')]), \
                 patch.object(Path, 'read_text', return_value='13:77'):
                pad.attach_observer()
            self.assertIsNone(pad.observer_fd)
            self.assertFalse(pad.kernel_pad['available'])
            self.assertEqual(self.closed, [8])

    def test_sdl_observer_opens_only_own_validated_event_path(self):
        sdl = Mock()
        sdl.SDL_InitSubSystem.return_value = 0
        sdl.SDL_NumJoysticks.return_value = 3
        sdl.SDL_JoystickPathForIndex.side_effect = [b'/dev/input/event1', b'/dev/input/event13', b'/dev/input/event2']
        sdl.SDL_IsGameController.return_value = 1
        sdl.SDL_GameControllerOpen.return_value = 123
        sdl.SDL_GameControllerGetAxis.side_effect = [32767, 0, 0, 0]
        with self.pad() as pad:
            pad.event_path, pad.observer_fd = '/dev/input/event13', 8
            with patch.object(robot.ctypes, 'CDLL', return_value=sdl) as library:
                pad.attach_sdl_observer()
            library.assert_called_once_with('/usr/lib/libSDL2-2.0.so.0')
            sdl.SDL_GameControllerOpen.assert_called_once_with(1)
            pad.observe_sdl()
            self.assertEqual(pad.sdl_observation['samples'][0]['lt'], 32767)
        sdl.SDL_GameControllerClose.assert_called_once_with(123)
        sdl.SDL_QuitSubSystem.assert_called_once_with(0x2000)

    def test_sdl_observer_refuses_other_paths(self):
        sdl = Mock()
        sdl.SDL_InitSubSystem.return_value = 0
        sdl.SDL_NumJoysticks.return_value = 1
        sdl.SDL_JoystickPathForIndex.return_value = b'/dev/input/event14'
        with self.pad() as pad:
            pad.event_path, pad.observer_fd = '/dev/input/event13', 8
            with patch.object(robot.ctypes, 'CDLL', return_value=sdl):
                pad.attach_sdl_observer()
            self.assertFalse(pad.sdl_observation['available'])
            sdl.SDL_GameControllerOpen.assert_not_called()

    def test_setup_failure_closes_device(self):
        pad = self.pad()
        pad.ioctl = Mock(side_effect=OSError("denied"))
        with self.assertRaises(OSError):
            with pad:
                self.fail("unreachable")
        self.assertEqual(self.closed, [7])

    def test_lock_conflict_does_not_create_device(self):
        pad = self.pad()
        pad.lock = Mock(side_effect=BlockingIOError())
        with self.assertRaises(BlockingIOError):
            with pad:
                self.fail("unreachable")
        self.assertEqual(self.calls, [])
        self.assertEqual(self.closed, [7])

    def test_cleanup_write_failure_still_destroys(self):
        with self.assertRaises(OSError):
            with self.pad() as pad:
                pad.write = Mock(side_effect=OSError())
        self.assertEqual(self.calls[-1][1], robot.DESTROY)
        self.assertEqual(self.closed, [7])

    def test_regular_file_and_invalid_events_refused(self):
        pad = self.pad()
        pad.fstat = Mock(return_value=Mock(st_mode=stat.S_IFREG))
        with self.assertRaises(RuntimeError):
            pad.__enter__()
        self.assertFalse(self.calls)
        with self.pad() as pad:
            for event in ((1, 9999, 1), (3, 4, 40000), (2, 0, 1)):
                with self.assertRaises(ValueError):
                    pad.frame([event])

    def test_short_write_refused(self):
        with self.pad() as pad:
            original = pad.write
            pad.write = Mock(return_value=1)
            with self.assertRaises(RuntimeError):
                pad.frame([(1, 0x130, 1)])
            pad.write = original

    def test_replay_holds_once_and_stops_on_exit(self):
        now = [0.0]
        events, duration = robot.recipe("observer")
        pad = Mock()
        robot.replay(pad, events, duration, lambda: True,
                     sleep=lambda sec: now.__setitem__(0, now[0] + sec), clock=lambda: now[0])
        self.assertEqual(pad.frame.call_count, 8)
        self.assertEqual(now[0], 16)
        with self.assertRaises(RuntimeError):
            robot.replay(pad, events, duration, lambda: False, clock=lambda: 0)
        self.assertEqual(pad.frame.call_count, 8)

    def test_delivery_timing_exposes_readiness_stretch_and_observer_cost(self):
        now = [0.0]
        def ready():
            now[0] += 0.010
            return True
        pad = Mock()
        pad.frame.side_effect = lambda changes: now.__setitem__(0, now[0] + 0.002)
        report = robot.replay(pad, [(i * 0.005, [(3, 0, i)]) for i in range(4)], .030,
                              ready, clock=lambda: now[0],
                              sleep=lambda dt: now.__setitem__(0, now[0] + dt))
        self.assertEqual(report['scope'], 'uinput_write_not_game_poll')
        self.assertEqual([r['write_ms'] for r in report['samples']], [10, 22, 34, 46])
        self.assertTrue(all(r['ready_check_ms'] == 10 and r['write_and_observe_ms'] == 2
                            for r in report['samples']))
        self.assertEqual(report['dropped'], 0)

    def test_delivery_timing_storage_is_bounded(self):
        report = robot.replay(Mock(), [(0, [(3, 0, 0)])] * 140, 0, lambda: True, clock=lambda: 0)
        self.assertEqual(len(report['samples']), 128)
        self.assertEqual(report['dropped'], 12)

    def test_readiness_monitor_never_blocks_writer_and_expires_slow_checks(self):
        entered, release = robot.threading.Event(), robot.threading.Event()
        ready = {'ready': True, 'gamescope_pids': [12]}
        def slow():
            entered.set()
            release.wait(1)
            return ready
        monitor = robot.ReadinessMonitor(ready, 12, 0, check=slow, clock=lambda: 0)
        monitor.start()
        try:
            self.assertTrue(entered.wait(1))
            self.assertTrue(monitor.ready(.099))
            self.assertFalse(monitor.ready(.101))
            self.assertFalse(monitor.ready(-.001))
        finally:
            release.set()
            monitor.close()

    def test_readiness_clock_is_sampled_after_the_selected_snapshot(self):
        ready = {'ready': True, 'gamescope_pids': [12]}
        monitor = robot.ReadinessMonitor(ready, 12, .002, clock=lambda: .003)
        self.assertFalse(monitor.ready(.001))  # Old caller timestamp predates publication.
        self.assertTrue(monitor.ready())
        def publish_during_clock_read():
            monitor.snapshot = (.004, ready)
            return .003
        monitor.clock = publish_during_clock_read
        self.assertTrue(monitor.ready())  # Uses the snapshot selected before the clock read.
        monitor.clock = lambda: .105
        self.assertFalse(monitor.ready())  # The same 100ms freshness bound still applies.

    def test_readiness_monitor_latches_failure_and_rejects_wrong_capture_owner(self):
        ready = {'ready': True, 'gamescope_pids': [12]}
        monitor = robot.ReadinessMonitor(ready, 12, 0,
                    check=lambda: {'ready': True, 'gamescope_pids': [13]}, clock=lambda: 0)
        monitor.start()
        try:
            self.assertTrue(monitor.failed.wait(1))
            self.assertFalse(monitor.ready(.01))
            monitor.snapshot = (0, ready)
            self.assertFalse(monitor.ready(.01))
        finally:
            monitor.close()

    def test_readiness_startup_refresh_preserves_check_start_freshness(self):
        ready = {'ready': True, 'gamescope_pids': [12]}
        now = [.109]
        monitor = robot.ReadinessMonitor(ready, 12, 0, clock=lambda: now[0])
        def fresh_check(delay):
            began = now[0]
            now[0] += delay
            monitor.snapshot = (began, ready)
        monitor.stop.wait = Mock(side_effect=fresh_check)
        alive = Mock()
        self.assertTrue(monitor.wait_initial_ready(alive))
        self.assertGreaterEqual(alive.call_count, 2)
        self.assertEqual(monitor.snapshot[0], .109)
        self.assertEqual(monitor.last_check['age_ms'], 5)
        # Refresh changes the evidence, never its maximum accepted age.
        now[0] = monitor.snapshot[0] + .101
        self.assertFalse(monitor.ready())

    def test_readiness_startup_refresh_is_bounded_and_rejects_integrity_loss(self):
        ready = {'ready': True, 'gamescope_pids': [12]}
        for failure in ('stale', 'failed', 'context', 'owner', 'backwards'):
            now = [.109]
            monitor = robot.ReadinessMonitor(ready, 12, 0, clock=lambda: now[0])
            if failure == 'failed': monitor.failed.set()
            elif failure == 'context': monitor.snapshot = (0, {'ready': False, 'gamescope_pids': [12]})
            elif failure == 'owner': monitor.snapshot = (0, {'ready': True, 'gamescope_pids': [13]})
            def wait(delay):
                now[0] += -delay if failure == 'backwards' else delay
            monitor.stop.wait = Mock(side_effect=wait)
            with self.subTest(failure=failure):
                self.assertFalse(monitor.wait_initial_ready(lambda: None))
                self.assertLessEqual(now[0], .359001)
                if failure in ('failed', 'context', 'owner'):
                    monitor.stop.wait.assert_not_called()

    def test_neutral_refresh_cannot_extend_the_phase_deadline(self):
        now = [.101]
        monitor = robot.ReadinessMonitor({'ready': True, 'gamescope_pids': [12]},
                                        12, 0, clock=lambda: now[0])
        monitor.stop.wait = Mock(side_effect=lambda delay: now.__setitem__(0, now[0] + delay))
        self.assertFalse(monitor.wait_initial_ready(lambda: None, phase_deadline=.121))
        self.assertLessEqual(now[0], .121001)
        self.assertFalse(monitor.ready())

    def test_condition_refreshes_stale_readiness_before_sending_input(self):
        ready = {'ready': True, 'gamescope_pids': [12]}
        now = [0.0]
        pad = self.pad()
        pad.frame = Mock(wraps=pad.frame)
        pad.neutral = Mock(wraps=pad.neutral)
        def active_writes():
            return [call.args[0] for call in pad.frame.call_args_list
                    if any(change[2] for change in call.args[0])]
        monitor = robot.ReadinessMonitor(ready, 12, 0, clock=lambda: now[0])
        monitor.start = Mock()
        monitor.close = Mock()
        def publish_fresh(delay):
            self.assertEqual(active_writes(), [])
            began = now[0]
            now[0] += delay
            monitor.snapshot = (began, ready)
        monitor.stop.wait = Mock(side_effect=publish_fresh)
        original_replay = robot.replay
        def replay(device, events, duration, alive, **kwargs):
            now[0] = .101
            pad.neutral.reset_mock()
            # The active writer still refuses the exact captured stale sample.
            with self.assertRaisesRegex(RuntimeError, 'Input readiness unavailable'):
                alive()
            return original_replay(device, events, 0, alive, clock=lambda: now[0], **kwargs)
        def condition(spec, alive):
            pad.neutral.assert_called_once()
            self.assertEqual(active_writes(), [])
            self.assertTrue(alive())
            self.assertEqual(monitor.snapshot[0], .101)
            self.assertLessEqual(monitor.last_check['age_ms'], 5)
            return {'status': 'READY'}
        with patch.object(robot, 'capabilities', return_value=ready), \
             patch.object(robot, 'Gamepad', return_value=pad), patch.object(robot.time, 'sleep'), \
             patch.object(robot.time, 'monotonic', side_effect=lambda: now[0]), \
             patch.object(robot, 'ReadinessMonitor', return_value=monitor), \
             patch.object(robot, 'screenshot'), patch.object(robot, 'periodic', return_value=[]), \
             patch.object(robot, 'replay', side_effect=replay), \
             patch.object(robot.signal, 'alarm'), patch.object(robot.signal, 'signal'):
            with robot.ExperimentSession() as session:
                result = session.run('neutral-refresh', [(0, [(1, 304, 1)])], 3, capture_frames=0,
                    phase_conditions={0: {'condition': 'native-riding', 'timeout_ms': 500}},
                    condition_waiter=condition)
                self.assertEqual(result['delivery_timing']['conditions'][0]['status'], 'READY')
                self.assertEqual(active_writes(), [[(1, 304, 1)]])

    def run_condition_handoff(self, outcome='ready', timeout_ms=1500):
        ready = {'ready': True, 'gamescope_pids': [12]}
        now = [0.0]
        pad = self.pad()
        pad.frame = Mock(wraps=pad.frame)
        monitor = robot.ReadinessMonitor(ready, 12, 0, clock=lambda: now[0])
        monitor.start = Mock()
        monitor.close = Mock()
        calls = []
        def active_writes():
            return [c.args[0] for c in pad.frame.call_args_list if any(x[2] for x in c.args[0])]
        def refresh(delay):
            self.assertEqual(active_writes(), [])
            now[0] += delay
            if outcome == 'owner':
                monitor.snapshot = (now[0], dict(ready, gamescope_pids=[13]))
            elif outcome == 'backwards':
                now[0] = -.01
            elif outcome == 'failed':
                monitor.failed.set()
            elif outcome != 'no-refresh':
                monitor.snapshot = (now[0], ready)
        monitor.stop.wait = Mock(side_effect=refresh)
        def condition(spec, alive):
            self.assertEqual(active_writes(), [])
            self.assertTrue(alive())
            calls.append(dict(spec))
            if (len(calls) == 1 and outcome != 'fresh') or outcome == 'always-stale':
                now[0] += .103  # Exact S45 READY -> stale writer handoff.
            elif outcome == 'deadline':
                now[0] = 1.501
            elif outcome == 'session':
                now[0] = 600.01
            return {'status': 'TIMEOUT' if len(calls) > 1 and outcome == 'changed' else 'READY',
                    'native_job': 19 + len(calls) - 1}
        future = Mock()
        future.done.return_value = True
        def capture_result():
            if outcome == 'capture' and len(calls) >= 2:
                raise RuntimeError('capture failed during revalidation')
            return []
        future.result.side_effect = capture_result
        original_replay = robot.replay
        def replay(device, events, duration, alive, **kwargs):
            if outcome == 'neutral-deadline':
                original_neutral = device.neutral
                def slow_neutral():
                    original_neutral()
                    now[0] += 1.501
                device.neutral = slow_neutral
            return original_replay(device, events, 0, alive, clock=lambda: now[0], **kwargs)
        result = error = None
        with patch.object(robot, 'capabilities', return_value=ready), \
             patch.object(robot, 'Gamepad', return_value=pad), patch.object(robot.time, 'sleep'), \
             patch.object(robot.time, 'monotonic', side_effect=lambda: now[0]), \
             patch.object(robot, 'ReadinessMonitor', return_value=monitor), \
             patch.object(robot, 'screenshot'), patch.object(robot, 'periodic', return_value=[]), \
             patch.object(robot, 'replay', side_effect=replay), \
             patch.object(robot.signal, 'alarm'), patch.object(robot.signal, 'signal'), \
             patch.object(robot.concurrent.futures, 'ThreadPoolExecutor') as executor:
            executor.return_value.__enter__.return_value.submit.return_value = future
            with robot.ExperimentSession() as session:
                try:
                    result = session.run('handoff', [(0, [(1, 307, 1)])], .85, capture_frames=0,
                        phase_conditions={0: {'condition': 'native-riding', 'timeout_ms': timeout_ms}},
                        condition_waiter=condition)
                except RuntimeError as caught:
                    error = caught
        return result, error, calls, active_writes(), now[0]

    def test_ready_age103_handoff_refreshes_and_rechecks_native_condition(self):
        result, error, calls, writes, _ = self.run_condition_handoff()
        self.assertIsNone(error)
        self.assertEqual(writes, [[(1, 307, 1)]])
        self.assertEqual(len(calls), 2)
        self.assertLess(calls[1]['timeout_ms'], calls[0]['timeout_ms'])
        condition = result['delivery_timing']['conditions'][0]
        self.assertEqual(condition['native_job'], 20)
        self.assertEqual(condition['rejected_handoffs'][0]['condition']['native_job'], 19)
        self.assertEqual(condition['rejected_handoffs'][0]['readiness']['age_ms'], 103)

    def test_handoff_never_reuses_ready_after_refresh_or_extends_deadline(self):
        for mode in ('changed', 'deadline', 'owner', 'failed', 'backwards', 'capture', 'session', 'no-refresh', 'always-stale'):
            with self.subTest(mode=mode):
                result, error, calls, writes, now = self.run_condition_handoff(mode)
                self.assertEqual(writes, [])
                self.assertLessEqual(len(calls), 8)
                if error:
                    evidence = error.delivery_timing['rejected_handoffs']
                else:
                    self.assertTrue(result['delivery_timing']['condition_failed'])
                    evidence = result['delivery_timing']['conditions'][0]['rejected_handoffs']
                self.assertEqual(evidence[0]['condition']['native_job'], 19)
                if mode in ('capture', 'session'):
                    self.assertEqual(evidence[-1]['condition']['native_job'], 20)
                    self.assertEqual(evidence[-1]['reason'], 'context_failure')
                if mode not in ('deadline', 'session'):
                    self.assertLess(now, 1.5)

    def test_neutral_write_time_does_not_renew_condition_deadline(self):
        result, error, calls, writes, _ = self.run_condition_handoff('neutral-deadline')
        self.assertIsNone(result)
        self.assertIn('deadline', str(error))
        self.assertEqual(calls, [])
        self.assertEqual(writes, [])

    def test_fresh_handoff_preserves_native_waiter_minimum_specification(self):
        result, error, calls, writes, _ = self.run_condition_handoff('fresh', timeout_ms=100)
        self.assertIsNone(error)
        self.assertEqual([c['timeout_ms'] for c in calls], [100])
        self.assertEqual(writes, [[(1, 307, 1)]])
        self.assertEqual(result['delivery_timing']['conditions'][0]['rejected_handoffs'], [])

    def test_slow_worker_check_keeps_start_timestamp(self):
        ready = {'ready': True, 'gamescope_pids': [12]}
        now = [0.0]
        def slow_check():
            now[0] = .109
            monitor.stop.set()
            return ready
        monitor = robot.ReadinessMonitor(ready, 12, 0, check=slow_check, clock=lambda: now[0])
        monitor._run()
        self.assertEqual(monitor.snapshot[0], 0)
        self.assertFalse(monitor.ready())

    def test_session_refreshes_slow_preflight_before_starting_replay(self):
        ready = {'ready': True, 'gamescope_pids': [12]}
        now, checks = [0.0], [0]
        def check():
            checks[0] += 1
            if checks[0] == 2: now[0] += .109  # Trial preflight was slow.
            return ready
        def replay(pad, events, duration, alive):
            self.assertTrue(alive())
            self.assertGreaterEqual(checks[0], 3)  # New evidence preceded timeline/input.
            return {'samples': []}
        with patch.object(robot, 'capabilities', side_effect=check), \
             patch.object(robot, 'Gamepad', return_value=self.pad()), patch.object(robot.time, 'sleep'), \
             patch.object(robot.time, 'monotonic', side_effect=lambda: now[0]), \
             patch.object(robot, 'screenshot'), patch.object(robot, 'periodic', return_value=[]), \
             patch.object(robot, 'replay', side_effect=replay) as run, \
             patch.object(robot.signal, 'alarm'), patch.object(robot.signal, 'signal'):
            with robot.ExperimentSession() as session:
                session.run('fresh-start', [], 3, capture_frames=0)
                run.assert_called_once()

    def test_interrupted_session_retains_neutral_receipt_and_closes(self):
        original_replay = robot.replay
        for neutral_failure in (False, True):
            pad = self.pad()
            def interrupted(device, events, duration, alive):
                return original_replay(device, [(0, [(3, 0, 1)]), (0, [(3, 0, 2)])], 0,
                    Mock(side_effect=[True, False]), clock=lambda: 0)
            with self.subTest(neutral_failure=neutral_failure), \
                 patch.object(robot, 'capabilities', return_value={'ready': True, 'gamescope_pids': [12]}), \
                 patch.object(robot, 'Gamepad', return_value=pad), patch.object(robot.time, 'sleep'), \
                 patch.object(robot, 'screenshot'), patch.object(robot, 'periodic', return_value=[]), \
                 patch.object(robot, 'replay', side_effect=interrupted), \
                 patch.object(robot.signal, 'alarm'), patch.object(robot.signal, 'signal'):
                with robot.ExperimentSession() as session:
                    if neutral_failure:
                        pad.neutral = Mock(side_effect=RuntimeError('Incomplete uinput write'))
                    with self.assertRaises(RuntimeError) as caught:
                        session.run('interrupted', [], 3, capture_frames=0)
                    partial = caught.exception.partial_run
                    self.assertEqual(partial['outcome'], 'INTERRUPTED')
                    self.assertEqual(partial['game_response'], 'UNVERIFIED')
                    self.assertTrue(partial['input_sent'])
                    self.assertTrue(partial['input_may_have_been_sent'])
                    self.assertEqual(len(partial['delivery_timing']['samples']), 1)
                    self.assertEqual(partial['neutralized'], not neutral_failure)
                    self.assertTrue(partial['neutralization']['attempted'])
                    self.assertEqual(partial['neutralization']['write_completed'], not neutral_failure)
                    self.assertIsNone(session.pad)
                    with self.assertRaisesRegex(RuntimeError, 'not active'):
                        session.run('no-replay', [], 3)

    def test_fixed_recipes_and_preflight_refusal(self):
        with patch.object(robot, "capabilities", return_value={"ready": False}), patch.object(robot, "Gamepad") as pad:
            with self.assertRaises(RuntimeError):
                robot.experiment("idle")
            pad.assert_not_called()
        for name in ("idle", "stick-ollie", "observer", "exit-hub", "mount-board",
                     "candidate-flip-left", "candidate-flip-right"):
            events, duration = robot.recipe(name)
            self.assertLessEqual(duration, 16)
            self.assertEqual(events, sorted(events, key=lambda event: event[0]))
        left, duration = robot.recipe("candidate-flip-left")
        right, other_duration = robot.recipe("candidate-flip-right")
        self.assertEqual((duration, other_duration), (6, 6))
        self.assertEqual(left[1][1], [(3, 3, -28000), (3, 4, -28000)])
        self.assertEqual(right[1][1], [(3, 3, 28000), (3, 4, -28000)])
        self.assertEqual(robot.recipe("exit-hub")[0][0][1], [(1, robot.BUTTONS["B"], 1)])
        self.assertEqual(robot.recipe("mount-board")[0][0][1], [(1, robot.BUTTONS["Y"], 1)])
        self.assertEqual(robot.recipe("open-menu")[0][0][1], [(1, 0x13b, 1)])
        self.assertEqual(robot.recipe("candidate-side-left")[0][1][1], [(3, 3, -32768), (3, 4, 0)])
        self.assertEqual(robot.recipe("candidate-side-right")[0][1][1], [(3, 3, 32767), (3, 4, 0)])
        self.assertEqual(robot.recipe("candidate-arc-left")[0][1][1], [(3, 3, -23000), (3, 4, 23000)])
        self.assertEqual(robot.recipe("candidate-arc-right")[0][1][1], [(3, 3, 23000), (3, 4, 23000)])
        for direction in ("left", "right"):
            events, duration = robot.recipe("candidate-half-" + direction)
            self.assertEqual((len(events), duration), (6, 6))
            self.assertEqual(events[-1][1], [(3, 4, 0)])
        self.assertEqual(robot.recipe("candidate-scoop-left")[0][1][1], [(3, 3, -28000), (3, 4, 14000)])
        self.assertEqual(robot.recipe("candidate-scoop-right")[0][1][1], [(3, 3, 28000), (3, 4, 14000)])
        with self.assertRaises(ValueError):
            robot.recipe("arbitrary-command")

    def test_experiment_orchestration_and_alarm_cleanup(self):
        ready = {"ready": True, "gamescope_pids": [12], "skate_running": True}
        pad = self.pad()
        with patch.object(robot, "capabilities", return_value=ready), \
             patch.object(robot, "Gamepad", return_value=pad), \
             patch.object(robot.time, "sleep"), \
             patch.object(robot, "screenshot", return_value=b"png") as screenshot, \
             patch.object(robot, "periodic", return_value=[{"test": True}] * 4), \
             patch.object(robot, "replay") as replay, \
             patch.object(robot.signal, "alarm") as alarm, \
             patch.object(robot.signal, "signal") as handlers:
            result = robot.experiment("idle")
        self.assertTrue(result["input_sent"])
        self.assertEqual(result["game_response"], "UNVERIFIED")
        self.assertEqual(len(result["frames"]), 4)
        screenshot.assert_called_once_with(12)
        replay.assert_called_once()
        self.assertEqual([c.args[0] for c in alarm.call_args_list], [25, 0])
        self.assertEqual(handlers.call_count, 8)
        self.assertEqual(self.closed, [7])

    def test_capture_failure_prevents_gameplay_and_cleans_up(self):
        with patch.object(robot, "capabilities", return_value={"ready": True, "gamescope_pids": [12]}), \
             patch.object(robot, "Gamepad", return_value=self.pad()), \
             patch.object(robot.time, "sleep"), \
             patch.object(robot, "screenshot", side_effect=RuntimeError("capture unavailable")), \
             patch.object(robot, "replay") as replay, \
             patch.object(robot.signal, "alarm"), patch.object(robot.signal, "signal"):
            with self.assertRaisesRegex(RuntimeError, "capture unavailable"):
                robot.experiment("observer")
        replay.assert_not_called()
        self.assertEqual(self.closed, [7])
        self.assertTrue(all(event[-1] == 0 for payload in self.writes for event in robot.EVENT.iter_unpack(payload)))

    def test_failed_replay_cancels_capture_before_join(self):
        sequence = []
        future = Mock()
        pad = Mock()
        pad.__enter__ = Mock(return_value=pad)
        pad.__exit__ = Mock(return_value=False)
        pad.neutral.side_effect = lambda: sequence.append("neutral")
        pool = Mock()
        pool.__enter__ = Mock(return_value=pool)
        pool.__exit__ = Mock(side_effect=lambda *args: sequence.append("join"))
        pool.submit.return_value = future
        with patch.object(robot, "capabilities", return_value={"ready": True, "gamescope_pids": [12]}), \
             patch.object(robot, "Gamepad", return_value=pad), patch.object(robot.time, "sleep"), \
             patch.object(robot, "screenshot"), patch.object(robot, "replay", side_effect=RuntimeError("exit")), \
             patch.object(robot.concurrent.futures, "ThreadPoolExecutor", return_value=pool), \
             patch.object(robot.signal, "alarm"), patch.object(robot.signal, "signal"):
            with self.assertRaises(RuntimeError):
                robot.experiment("observer")
        self.assertEqual(sequence, ["neutral", "join"])
        self.assertTrue(pool.submit.call_args.args[-2].is_set())

    def test_cancelled_periodic_capture_sends_no_signal(self):
        stop = robot.threading.Event()
        stop.set()
        with patch.object(robot, "screenshot") as shot:
            self.assertEqual(robot.periodic(12, 16, stop), [])
        shot.assert_not_called()

    def test_persistent_session_reuses_device_and_neutralizes_between_trials(self):
        ready = {"ready": True, "gamescope_pids": [12]}
        pad = self.pad()
        pad.attach_sdl_observer = Mock()
        def replay(device, events, duration, alive):
            device.frame([(1, robot.BUTTONS['A'], 1)])
        with patch.object(robot, 'capabilities', return_value=ready), \
             patch.object(robot, 'Gamepad', return_value=pad) as create, \
             patch.object(robot.time, 'sleep') as sleep, patch.object(robot, 'screenshot') as shot, \
             patch.object(robot, 'periodic', return_value=[{}] * 4), patch.object(robot, 'replay', side_effect=replay), \
             patch.object(robot.signal, 'alarm'), patch.object(robot.signal, 'signal'):
            with robot.ExperimentSession(max_seconds=1100) as session:
                for name in ('ordinary-miss', 'next-attempt'):
                    result = session.run(name, [], 3)
                    self.assertEqual(result['game_response'], 'UNVERIFIED')
                    self.assertEqual(self.closed, [])
                    self.assertTrue(all(row[-1] == 0 for row in robot.EVENT.iter_unpack(self.writes[-1])))
            create.assert_called_once_with(observe_kernel=True)
            sleep.assert_called_once_with(2)
            shot.assert_called_once_with(12)
            pad.attach_sdl_observer.assert_called_once()
        self.assertEqual(sum(call[1] == robot.CREATE for call in self.calls), 1)
        self.assertEqual(sum(call[1] == robot.DESTROY for call in self.calls), 1)
        self.assertEqual(self.closed, [7])

    def test_session_observer_samples_reset_and_results_are_independent_snapshots(self):
        pad = self.pad()
        trial = [0]
        def replay(device, *unused):
            trial[0] += 1
            device.kernel_pad['samples'].append({'ns': trial[0], 'lt': 0, 'rt': 0})
            device.sdl_observation['samples'].append({'ns': trial[0], 'lt': 0, 'rt': 0})
        with patch.object(robot, 'capabilities', return_value={'ready': True, 'gamescope_pids': [12]}), \
             patch.object(robot, 'Gamepad', return_value=pad), patch.object(robot.time, 'sleep'), \
             patch.object(robot, 'screenshot'), patch.object(robot, 'periodic', return_value=[{}] * 4), \
             patch.object(robot, 'replay', side_effect=replay), \
             patch.object(robot.signal, 'alarm'), patch.object(robot.signal, 'signal'):
            with robot.ExperimentSession() as session:
                first = session.run('first', [], 3)
                second = session.run('second', [], 3)
                for key in ('kernel_pad', 'sdl_pad'):
                    self.assertEqual([row['ns'] for row in first[key]['samples']], [1])
                    self.assertEqual([row['ns'] for row in second[key]['samples']], [2])
                pad.kernel_pad['samples'][0]['ns'] = 999
                self.assertEqual(second['kernel_pad']['samples'][0]['ns'], 2)

    def test_session_capture_failure_neutralizes_closes_and_cannot_retry(self):
        pad = self.pad()
        with patch.object(robot, 'capabilities', return_value={'ready': True, 'gamescope_pids': [12]}), \
             patch.object(robot, 'Gamepad', return_value=pad), patch.object(robot.time, 'sleep'), \
             patch.object(robot, 'screenshot'), patch.object(robot, 'periodic', side_effect=RuntimeError('capture failed')), \
             patch.object(robot, 'replay') as replay, \
             patch.object(robot.signal, 'alarm'), patch.object(robot.signal, 'signal'):
            with robot.ExperimentSession() as session:
                with self.assertRaisesRegex(RuntimeError, 'capture failed'):
                    session.run('first', [], 3)
                self.assertEqual(self.closed, [7])
                self.assertTrue(all(row[-1] == 0 for row in robot.EVENT.iter_unpack(self.writes[-1])))
                with self.assertRaisesRegex(RuntimeError, 'not active'):
                    session.run('second', [], 3)
                replay.assert_not_called()
        self.assertEqual(self.closed, [7])

    def test_session_safety_failure_stops_before_next_trial(self):
        pad = self.pad()
        ready = {'ready': True, 'gamescope_pids': [12]}
        with patch.object(robot, 'capabilities', side_effect=lambda: dict(ready)), \
             patch.object(robot, 'Gamepad', return_value=pad), patch.object(robot.time, 'sleep'), \
             patch.object(robot, 'screenshot'), patch.object(robot, 'periodic', return_value=[{}] * 4), \
             patch.object(robot, 'replay') as replay, \
             patch.object(robot.signal, 'alarm'), patch.object(robot.signal, 'signal'):
            with robot.ExperimentSession() as session:
                session.run('first', [], 3)
                ready['ready'] = False
                with self.assertRaisesRegex(RuntimeError, 'context changed'):
                    session.run('second', [], 3)
                self.assertEqual(self.closed, [7])
                replay.assert_called_once()

    def test_condition_timeout_reuses_the_same_neutral_controller(self):
        pad = self.pad()
        ready = {'ready': True, 'gamescope_pids': [12]}
        missed = {'samples': [], 'condition_failed': True, 'conditions': [{'status': 'TIMEOUT'}]}
        with patch.object(robot, 'capabilities', return_value=ready), \
             patch.object(robot, 'Gamepad', return_value=pad) as factory, patch.object(robot.time, 'sleep'), \
             patch.object(robot, 'screenshot'), \
             patch.object(robot, 'periodic', return_value=[]), \
             patch.object(robot, 'replay', side_effect=[missed, {'samples': []}]), \
             patch.object(robot.signal, 'alarm'), patch.object(robot.signal, 'signal'):
            with robot.ExperimentSession() as session:
                first = session.run('condition-miss', [(0, [(3, 5, 255)])], 3, capture_frames=0,
                    phase_conditions={0: {'condition': 'native-riding', 'timeout_ms': 100}},
                    condition_waiter=lambda spec, alive: {})
                self.assertFalse(first['input_sent'])
                self.assertTrue(first['delivery_timing']['condition_failed'])
                self.assertIsNotNone(session.pad)
                self.assertEqual(self.closed, [])
                session.run('next-fixed-trial', [], 3, capture_frames=0)
                factory.assert_called_once()
        self.assertEqual(self.closed, [7])

    def test_condition_budget_is_reserved_before_any_replay(self):
        pad = self.pad()
        ready = {'ready': True, 'gamescope_pids': [12]}
        now = [0]
        with patch.object(robot, 'capabilities', return_value=ready), \
             patch.object(robot, 'Gamepad', return_value=pad), patch.object(robot.time, 'sleep'), \
             patch.object(robot, 'screenshot'), \
             patch.object(robot.time, 'monotonic', side_effect=lambda: now[0]), \
             patch.object(robot, 'replay') as replay, patch.object(robot.signal, 'alarm'), patch.object(robot.signal, 'signal'):
            with robot.ExperimentSession(max_seconds=10) as session:
                now[0] = 6
                with self.assertRaisesRegex(RuntimeError, 'Insufficient session time'):
                    session.run('bounded-wait', [(0, [(3, 5, 255)])], 3, capture_frames=0,
                        phase_conditions={0: {'condition': 'native-riding', 'timeout_ms': 2000}},
                        condition_waiter=lambda spec, alive: {})
                replay.assert_not_called()
        self.assertEqual(self.closed, [7])

    def test_session_idle_alarm_closes_neutral_device_and_restores_handlers(self):
        pad = self.pad()
        with patch.object(robot, 'capabilities', return_value={'ready': True, 'gamescope_pids': [12]}), \
             patch.object(robot, 'Gamepad', return_value=pad), patch.object(robot.time, 'sleep'), \
             patch.object(robot, 'screenshot'), patch.object(robot, 'periodic', return_value=[{}] * 4), \
             patch.object(robot, 'replay'), patch.object(robot.time, 'monotonic', return_value=0), \
             patch.object(robot.signal, 'alarm') as alarm, patch.object(robot.signal, 'signal') as handlers:
            with robot.ExperimentSession(max_seconds=1100) as session:
                session.run('first', [], 3)
                self.assertEqual(alarm.call_args.args, (1100,))
                with self.assertRaisesRegex(RuntimeError, 'interrupted'):
                    session._interrupted(signal.SIGALRM, None)
                self.assertEqual(self.closed, [7])
                self.assertEqual(alarm.call_args.args, (0,))
                self.assertEqual(handlers.call_count, 8)
                with self.assertRaises(RuntimeError):
                    session.run('after-deadline', [], 3)
        self.assertEqual(self.closed, [7])

    def test_session_deadline_and_trial_limits_remain_bounded(self):
        for seconds in (0, 1101, True, 2.5):
            with self.assertRaises(ValueError):
                robot.ExperimentSession(max_seconds=seconds)
        for count in (0, 25, True):
            with self.assertRaises(ValueError):
                robot.ExperimentSession(max_trials=count)
        for exhausted in ('time', 'trials', 'insufficient_time'):
            now = [0]
            pad = self.pad()
            with patch.object(robot, 'capabilities', return_value={'ready': True, 'gamescope_pids': [12]}), \
                 patch.object(robot, 'Gamepad', return_value=pad), patch.object(robot.time, 'sleep'), \
                 patch.object(robot, 'screenshot'), patch.object(robot, 'periodic', return_value=[{}] * 4), \
                 patch.object(robot, 'replay') as replay, patch.object(robot.time, 'monotonic', side_effect=lambda: now[0]), \
                 patch.object(robot.signal, 'alarm'), patch.object(robot.signal, 'signal'):
                with robot.ExperimentSession(max_seconds=1100, max_trials=1 if exhausted == 'trials' else 24) as session:
                    session.run('first', [], 3)
                    if exhausted == 'time':
                        now[0] = 1100
                    elif exhausted == 'insufficient_time':
                        now[0] = 1099
                    with self.assertRaises((ValueError, RuntimeError)):
                        session.run('over-limit', [], 3)
                    replay.assert_called_once()
                    self.assertEqual(self.closed, [7])
                with self.assertRaises(RuntimeError):
                    session.__enter__()

    def test_session_neutral_write_failure_still_destroys_device(self):
        pad = self.pad()
        with patch.object(robot, 'capabilities', return_value={'ready': True, 'gamescope_pids': [12]}), \
             patch.object(robot, 'Gamepad', return_value=pad), patch.object(robot.time, 'sleep'), \
             patch.object(robot, 'screenshot'), patch.object(robot, 'periodic', return_value=[{}] * 4), \
             patch.object(robot, 'replay'), patch.object(robot.signal, 'alarm') as alarm, \
             patch.object(robot.signal, 'signal'):
            with robot.ExperimentSession() as session:
                pad.neutral = Mock(side_effect=RuntimeError('neutral failed'))
                with self.assertRaisesRegex(RuntimeError, 'neutral failed'):
                    session.run('broken-device', [], 3)
                self.assertEqual(self.closed, [7])
                self.assertEqual(self.calls[-1][1], robot.DESTROY)
                self.assertEqual(alarm.call_args.args, (0,))

    def test_capabilities_fake_proc_handler_and_ambiguity(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            def process(pid, comm, argv, handler=0):
                folder = root / str(pid)
                folder.mkdir()
                (folder / "comm").write_text(comm)
                (folder / "cmdline").write_bytes(argv)
                (folder / "status").write_text("SigCgt:\t%x\n" % handler)
            process(1, "gamescope", b"gamescope\0", 1 << (signal.SIGUSR2 - 1))
            process(2, "Skate.exe", b"Z:\\game\\Skate.exe\0")
            with patch.object(robot.sys, "platform", "linux"), \
                 patch.object(robot.platform, "machine", return_value="x86_64"), \
                 patch.object(robot.os, "pidfd_open", create=True), \
                 patch.object(robot.signal, "pidfd_send_signal", create=True):
                self.assertTrue(robot.capabilities(root, Path("/dev/null"))["ready"])
                (root / "1/comm").write_text("gamescope-wl")
                self.assertTrue(robot.capabilities(root, Path("/dev/null"))["ready"])
                (root / "1/cmdline").write_bytes(b"unrelated\0")
                self.assertFalse(robot.capabilities(root, Path("/dev/null"))["ready"])
                (root / "1/cmdline").write_bytes(b"/usr/bin/gamescope\0")
                (root / "1/status").write_text("SigCgt:\t0\n")
                self.assertFalse(robot.capabilities(root, Path("/dev/null"))["ready"])
                (root / "1/status").write_text("SigCgt:\t%x\n" % (1 << (signal.SIGUSR2 - 1)))
                process(3, "gamescope", b"gamescope\0", 1 << (signal.SIGUSR2 - 1))
                self.assertFalse(robot.capabilities(root, Path("/dev/null"))["ready"])

    def test_preflight_serialization_is_read_only(self):
        source = robot.remote_source("preflight", "idle")
        module = ast.parse(source)
        function = next(n for n in module.body if isinstance(n, ast.FunctionDef) and n.name == "capabilities")
        forbidden = {"open", "open_fd", "write", "write_text", "mkdir", "kill", "pidfd_send_signal", "ioctl", "unlink"}
        calls = [n.func.attr if isinstance(n.func, ast.Attribute) else n.func.id
                 for n in ast.walk(function) if isinstance(n, ast.Call) and isinstance(n.func, (ast.Attribute, ast.Name))]
        self.assertFalse(forbidden.intersection(calls))
        result = subprocess.run([sys.executable, "-B", "-c", source], capture_output=True, text=True, check=True)
        self.assertIn("ready", json.loads(result.stdout))
        self.assertTrue(source.endswith("print(json.dumps(capabilities()))\n"))
        args = controller.ssh_arguments("deck@steamdeck.local", Path("/fake"))
        self.assertIn("StrictHostKeyChecking=yes", args)
        self.assertIn("BatchMode=yes", args)

    def test_png_symlink_stale_and_size_refusal(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "gamescope.png"
            path.write_bytes(b"not a png" * 8)
            with self.assertRaises(ValueError):
                robot.read_image(path)
            link = Path(temp) / "gamescope-link.png"
            link.symlink_to(path)
            with self.assertRaises(OSError):
                robot.read_image(link)

    def test_screenshot_refuses_changed_process(self):
        with patch.object(robot.os, "pidfd_open", create=True, return_value=7), \
             patch.object(robot.os, "close") as close, \
             patch.object(robot, "capabilities", return_value={"gamescope_pids": [99], "skate_running": True}), \
             patch.object(robot.signal, "pidfd_send_signal", create=True) as send:
            with self.assertRaises(RuntimeError):
                robot.screenshot(12)
            send.assert_not_called()
            close.assert_called_once_with(7)

    def test_capture_without_game_never_creates_controller(self):
        with patch.object(robot, "capabilities", return_value={"gamescope_pids": [12], "skate_running": False}), \
             patch.object(robot, "Gamepad") as pad, patch.object(robot, "screenshot", return_value=("png", b"png")):
            result = robot.capture()
        pad.assert_not_called()
        self.assertFalse(result["input_sent"])
        self.assertEqual(len(result["frames"]), 1)
        self.assertEqual(result["recipe"], "capture")

    def test_screenshot_rejects_old_accepts_fresh(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "gamescope_test.png"
            png = b"\x89PNG\r\n\x1a\n" + b"0" * 20 + b"\0\0\0\0IEND\xaeB`\x82"
            path.write_bytes(png)
            now = [0.0]
            def sleep(sec):
                now[0] += sec
            with patch.object(robot.os, "pidfd_open", create=True, return_value=7), \
                 patch.object(robot.os, "close"), \
                 patch.object(robot, "capabilities", return_value={"gamescope_pids": [12], "skate_running": True}), \
                 patch.object(robot.signal, "pidfd_send_signal", create=True) as send:
                with self.assertRaises(RuntimeError):
                    robot.screenshot(12, Path(temp), sleep, lambda: now[0])
                send.assert_called_once_with(7, signal.SIGUSR2)
                stamp = path.stat().st_mtime_ns
                send.side_effect = lambda *unused: os.utime(path, ns=(stamp + 1, stamp + 1))
                self.assertEqual(robot.screenshot(12, Path(temp), sleep, lambda: now[0]), ("png", png))

    def test_local_frames_hash_verified_no_publish(self):
        png = b"\x89PNG\r\n\x1a\n" + b"0" * 20 + b"\0\0\0\0IEND\xaeB`\x82"
        def result():
            return {"schema": 1, "frames": [{"image_base64": base64.b64encode(png).decode(), "format": "png",
                    "sha256": hashlib.sha256(png).hexdigest()} for _ in range(4)]}
        with tempfile.TemporaryDirectory() as temp:
            output = Path(temp).resolve() / "run"
            robot.save_run(result(), output)
            self.assertEqual(len(list(output.glob("*.png"))), 4)
            self.assertNotIn('"image_base64"', (output / "run.json").read_text())
            with self.assertRaises(FileExistsError):
                robot.save_run(result(), output)
            broken = result()
            broken["frames"][0]["sha256"] = "0" * 64
            with self.assertRaises(ValueError):
                robot.save_run(broken, Path(temp).resolve() / "bad")
            self.assertFalse((Path(temp) / "bad").exists())

    def test_avif_complete_boxes_and_truncation(self):
        avif = struct.pack(">I4s4sI4s", 20, b"ftyp", b"avif", 0, b"avif")
        avif += struct.pack(">I4sI", 12, b"meta", 0) + struct.pack(">I4sI", 12, b"mdat", 0)
        self.assertEqual(robot.image_format(avif), "avif")
        for bad in (avif[:-1], avif.replace(b"avif", b"junk"), b"random"):
            with self.assertRaises(ValueError):
                robot.image_format(bad)
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "gamescope.avif"
            path.write_bytes(avif)
            self.assertEqual(robot.read_image(path), ("avif", avif))


if __name__ == "__main__":
    unittest.main()
