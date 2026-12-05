import copy
import hashlib
import json
from pathlib import Path
import sys
import tempfile
import time
import unittest
sys.path.insert(0, str(Path(__file__).resolve().parent / 'lab'))
from release_worker_adapter import CoreWorkerAdapter, Job, jobs, checked_receipt, MEGA_PARK, RELEASE_PREREQUISITES, preflight_loaders
from release_predicates import level_out_ready

SOURCE, DLL = 'a'*40, 'b'*64


def receipt(job):
    value = {'source': SOURCE, 'map': {'sublevel': MEGA_PARK}, 'errors': []}
    if job.kind in ('plugins', 'page'):
        value.update(frame={'sha256': 'f'*64}, loaded={'sha256': DLL})
    if job.kind == 'trial':
        value.update(menu_reopened_ns=20, final_logs=['Controls enabled.', 'Controls stopped: focus'],
            trial={'input_sent': True, 'neutralized': True, 'delivery_timing': {'dropped': 0, 'samples': [1]}},
            samples=[{'state': 100}], native_scoring=[{'stable_root_bytes': True, 'active': {'owner': 1}}],
            controller_capture={'expected': 3, 'retained': 3, 'drained': 3, 'dropped': 0,
                                'producer_complete': 'true', 'overflow': 'false', 'ordinal_complete': True})
    if job.kind == 'lifecycle':
        names = (['user_OFF_stock_controller', 'host_unload_reload_stock_controller']
                 if job.scenario == 'stock_off_unload' else ['same_map_reload_stock_controller'])
        value.update(stock_checks=[{'name': name, 'raw_equals_returned': True, 'qualified_packets': 3,
                                    'fields': ['buttons', 'lx', 'ly', 'rx', 'ry', 'lt', 'rt']} for name in names],
            controller_captures=[{'complete': True, 'retained': 3, 'footer': {
                'complete': 'true', 'overflow': 'false', 'dropped': '0', 'expected': '3', 'drained': '3'}}],
            camera_captures=[{'retained': 3, 'owned_then_restored': job.scenario == 'stock_off_unload',
                'footer': dict.fromkeys(('lost', 'uninspected', 'pending', 'late', 'nested', 'truncated'), '0')
                | {'attempted': '3', 'queued': '3', 'client_drop_begin': '0', 'client_drop_end': '0'}}])
        if job.scenario == 'stock_off_unload':
            value.update(focus_withdrawal_receipt='stopped', host_off_ns=10, host_on_ns=11, camera_restored_native_ms=9)
        else:
            value.update(map_requested_ns=12, after_map={'owner': 'new'}, after_reset={'state': 100})
    return value


class AdapterTests(unittest.TestCase):
    def test_compressed_mode_is_limited_to_selected_fixed_trials(self):
        with self.assertRaises(ValueError):
            CoreWorkerAdapter(None, Path('.'), None, SOURCE, DLL,
                              compressed_receipts=['ac25_vert_combo_setup'])
        adapter = CoreWorkerAdapter(None, Path('.'), None, SOURCE, DLL,
                                    compressed_receipts=['ac25_vert_combo_trial'])
        with self.assertRaises(ValueError):
            adapter.run(jobs(['manual_pivot']), lambda rows: None)

    def test_entry_point_executes_complete_offline_transport_and_checkpoint(self):
        from run_release_workers import run
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            _, authority, _ = self.fixture(root, jobs())
            authority['slot_started'] = time.time()
            transport = root/'transport.py'
            values = {job.name: receipt(job) for job in jobs()}
            transport.write_text('from pathlib import Path\nimport json\nROOT=AUTHORITY_ROOT=Path('+repr(tmp)+')\n'
                +'receipts='+repr(values)+'\n'
                +'def execute(name,pin,timeout=None,compressed_receipt=False):\n'
                +' assert compressed_receipt == (name=="ac25_vert_combo_trial")\n'
                +' (ROOT/(name+"-started.json")).write_text("{}")\n'
                +' (ROOT/(name+".json")).write_text(json.dumps(receipts[name]))\n')
            authority['transport_sha256'] = hashlib.sha256(transport.read_bytes()).hexdigest()
            path = root/'handoff-authority.json';path.write_text(json.dumps(authority))
            checkpoint = root/'checkpoint.json'
            result = run(transport, path, checkpoint, [j.scenario for j in jobs() if j.kind=='trial'], ['ac25_vert_combo_trial'])
            self.assertEqual(len(result), 49)
            self.assertEqual(json.loads(checkpoint.read_text())['operations'], result)
            with self.assertRaises(RuntimeError):run(transport, path, checkpoint, ['manual_pivot'])

    def test_entry_point_failure_writes_explicit_core_cleanup_handoff(self):
        from run_release_workers import run
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp);plan = jobs(['manual_pivot'])
            _, authority, _ = self.fixture(root, plan)
            authority['slot_started'] = time.time()
            transport = root/'transport.py'
            transport.write_text('from pathlib import Path\nimport subprocess\n'
                +'ROOT=AUTHORITY_ROOT=Path('+repr(tmp)+')\n'
                +'def execute(name,pin,timeout=None,compressed_receipt=False):\n'
                +' assert compressed_receipt is False\n'
                +' (ROOT/(name+"-started.json")).write_text("{}")\n'
                +' raise subprocess.TimeoutExpired("inert transport",timeout)\n')
            authority['transport_sha256'] = hashlib.sha256(transport.read_bytes()).hexdigest()
            path = root/'handoff-authority.json';path.write_text(json.dumps(authority))
            checkpoint = root/'checkpoint.json'
            with self.assertRaises(Exception):run(transport, path, checkpoint, ['manual_pivot'])
            result = json.loads(checkpoint.read_text())
            self.assertTrue(result['cleanup_required'])
            self.assertTrue(result['remote_completion_unknown'])
            self.assertFalse(result['automatic_retry_allowed'])
            self.assertEqual(result['cleanup_owner'], 'Core')
            self.assertEqual(len(result['operations']), 1)
            self.assertIn('previous remote worker has finished', result['next_action'])
            self.assertEqual(len(list(root.glob('*-started.json'))), 1)

    def fixture(self, root, plan, mutate=None):
        authority = dict(source=SOURCE, dll_sha256=DLL, operation_owner='Core-AC25', exclusive_release=True,
            transport_revoked=False, queued_actions=[], slot_started=1, slot_seconds=1800, session='one',
            transport_sha256='c'*64, workers={}, release_prerequisites=dict(RELEASE_PREREQUISITES))
        lookup = {job.name: job for job in plan}
        for job in plan:
            path = root/(job.name+'-payload.py')
            path.write_text('# offline inert worker\n')
            authority['workers'][path.name] = hashlib.sha256(path.read_bytes()).hexdigest()
        calls=[]
        def execute(name, pin, **kwargs):
            calls.append(name)
            (root/(name+'-started.json')).write_text('{}')
            data=receipt(lookup[name])
            if mutate:mutate(data, authority, len(calls))
            (root/(name+'.json')).write_text(json.dumps(data))
        adapter=CoreWorkerAdapter(execute,root,lambda:authority,SOURCE,DLL,clock=lambda:0,wall_clock=lambda:2)
        return adapter,authority,calls

    def test_complete_49_operation_execution_and_lifecycle_order(self):
        plan=jobs()
        with tempfile.TemporaryDirectory() as tmp:
            adapter,_,calls=self.fixture(Path(tmp),plan)
            checkpoints=[]
            result=adapter.run(plan,lambda rows:checkpoints.append(copy.deepcopy(rows)))
            self.assertEqual(len(result),49)
            self.assertEqual(calls,[job.name for job in plan])
            self.assertTrue(all(r['native_acceptance']=='unverified' for r in result))
            self.assertEqual(result[-1]['job'],'ac25_same_map_reset')
            self.assertEqual(len(checkpoints),98)

    def test_source_map_capture_and_worker_failures_stop_without_retry(self):
        for fault in ('source','map','capture','condition','native','scoring'):
            def mutate(data,authority,count):
                if count!=4:return
                if fault=='source':data['source']='d'*40
                elif fault=='map':data['map']['sublevel']='wrong'
                elif fault=='capture':data['controller_capture']['ordinal_complete']=False
                elif fault=='condition':data['trial']['delivery_timing']['condition_failed']=True
                elif fault=='native':data['gameplay_error']='physical continuity lost'
                else:data['native_scoring']=[]
            with self.subTest(fault=fault),tempfile.TemporaryDirectory() as tmp:
                adapter,_,calls=self.fixture(Path(tmp),jobs(),mutate)
                history=[]
                with self.assertRaises(RuntimeError):adapter.run(jobs(),lambda rows:history.append(copy.deepcopy(rows)))
                self.assertEqual(len(calls),4)
                self.assertEqual(history[-1][-1]['status'],'stopped_no_retry')
                with self.assertRaises(RuntimeError):adapter.run(jobs(),lambda _:None)
                self.assertEqual(len(calls),4)

    def test_native_and_observation_failures_withhold_next_reset(self):
        for fault in ('bail', 'offboard', 'score_owner', 'observer', 'neutralization', 'native_fail', 'video'):
            def mutate(data, authority, count):
                if count != 4:return
                if fault == 'bail':data['samples'] = [{'state': 500}]
                elif fault == 'offboard':data['samples'] = [{'state': 504}]
                elif fault == 'score_owner':data['native_scoring'] = [{'error': 'owner lost'}]
                elif fault == 'observer':data['observer_error'] = 'owner lost'
                elif fault == 'neutralization':data['trial']['neutralized'] = False
                elif fault == 'native_fail':data['native_acceptance'] = {'status': 'FAIL'}
                else:data['video'] = {'error': 'capture interrupted'}
            with self.subTest(fault=fault), tempfile.TemporaryDirectory() as tmp:
                adapter, _, calls = self.fixture(Path(tmp), jobs(), mutate)
                checkpoints = []
                with self.assertRaises(RuntimeError):
                    adapter.run(jobs(), lambda rows: checkpoints.append(copy.deepcopy(rows)))
                self.assertEqual(len(calls), 4)
                failed = checkpoints[-1][-1]
                self.assertTrue(failed['cleanup_required'])
                self.assertEqual(failed['cleanup_owner'], 'Core')
                self.assertFalse(failed['automatic_retry_allowed'])
                self.assertFalse(failed['remote_completion_unknown'])

    def test_missing_or_stale_rate64_and_feedback_pins_refuse_before_input(self):
        for key in RELEASE_PREREQUISITES:
            with tempfile.TemporaryDirectory() as tmp:
                adapter, authority, calls = self.fixture(Path(tmp), jobs())
                authority['release_prerequisites'][key] = '0'*64
                with self.assertRaises(RuntimeError):adapter.run(jobs(), lambda _:None)
                self.assertEqual(calls, [])

    def test_oversized_final_worker_refuses_entire_batch_before_input(self):
        import random
        randomizer = random.Random(47)
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp);adapter, authority, calls = self.fixture(root, jobs())
            path = root/(jobs()[-1].name+'-payload.py')
            path.write_text('#'+''.join(randomizer.choice('abcdefghijklmnopqrstuvwxyz0123456789') for _ in range(120000))+'\n')
            authority['workers'][path.name] = hashlib.sha256(path.read_bytes()).hexdigest()
            with self.assertRaisesRegex(RuntimeError, 'loader limit'):
                adapter.run(jobs(), lambda _:None)
            self.assertEqual(calls, [])

    def test_execute_timeout_records_unknown_completion_and_never_runs_cleanup(self):
        import subprocess
        with tempfile.TemporaryDirectory() as tmp:
            adapter, _, calls = self.fixture(Path(tmp), jobs())
            def timed_out(name, pin, **kwargs):
                calls.append(name)
                raise subprocess.TimeoutExpired('inert transport', kwargs['timeout'])
            adapter.execute = timed_out
            history = []
            with self.assertRaises(subprocess.TimeoutExpired):
                adapter.run(jobs(), lambda rows:history.append(copy.deepcopy(rows)))
            self.assertEqual(len(calls), 1)
            self.assertTrue(history[-1][-1]['remote_completion_unknown'])
            self.assertTrue(history[-1][-1]['cleanup_required'])
            self.assertFalse(history[-1][-1]['automatic_retry_allowed'])

    def test_all_worker_pins_and_prior_attempts_preflight_before_input(self):
        for fault in ('pin','attempt','authority'):
            with tempfile.TemporaryDirectory() as tmp:
                root=Path(tmp);adapter,authority,calls=self.fixture(root,jobs())
                if fault=='pin':(root/(jobs()[-1].name+'-payload.py')).write_text('changed')
                elif fault=='attempt':(root/(jobs()[-1].name+'-started.json')).write_text('{}')
                else:authority['transport_revoked']=True
                with self.assertRaises(RuntimeError):adapter.run(jobs(),lambda _:None)
                self.assertEqual(calls,[])

    def test_authority_change_between_operations_cancels(self):
        with tempfile.TemporaryDirectory() as tmp:
            def mutate(data,authority,count):authority['session']='replacement'
            adapter,_,calls=self.fixture(Path(tmp),jobs(),mutate)
            with self.assertRaises(RuntimeError):adapter.run(jobs(),lambda _:None)
            self.assertEqual(len(calls),1)

    def test_lifecycle_failure_never_becomes_restoration_pass(self):
        for job in jobs()[-2:]:
            for field in ('stock_checks','camera_captures','controller_captures'):
                data=receipt(job);data[field]=[]
                with self.assertRaises(RuntimeError):checked_receipt(data,job,SOURCE)

    def test_map_reload_cannot_run_before_off_or_mid_combo(self):
        with tempfile.TemporaryDirectory() as tmp:
            adapter,_,calls=self.fixture(Path(tmp),jobs())
            for plan in ((jobs()[-1],), (jobs()[1],), (jobs()[-2],)+jobs()[:2]):
                with self.assertRaises(ValueError):adapter.run(plan,lambda _:None)
            self.assertEqual(calls,[])


class LevelOutTests(unittest.TestCase):
    def test_signed_native_gate_with_owner_contact_freshness_negative_controls(self):
        origin={'owner':[1,2], 'state':100, 'ns':100, 'velocity':[0,4,0],
                'board_raw_contact':{'repeated_bytes_stable':True,
                                     'raw_contacts':[{'body_index':0,'normal':[.8,.6,0]}]}}
        row={'owner':[1,2],'state':201,'ns':200,'velocity':[3,1,0],'request_words':[0,0]}
        self.assertTrue(level_out_ready(row,201,[1,2],'ascent',origin))
        self.assertFalse(level_out_ready(row,201,[1,2],'descent',origin))
        row['velocity'][1]=-1
        self.assertTrue(level_out_ready(row,201,[1,2],'descent',origin))
        for fault in ('owner','ground','contacts','bail','stale','future','apex','nan','no-origin','bad-origin'):
            r,o=copy.deepcopy(row),copy.deepcopy(origin);now=201
            if fault=='owner':r['owner']=[9,9]
            elif fault=='ground':r['state']=100
            elif fault=='contacts':r['request_words'][1]=0x4000
            elif fault=='bail':r['request_words'][0]=0x40
            elif fault=='stale':now=r['ns']+150000000
            elif fault=='future':now=r['ns']-1
            elif fault=='apex':r['velocity'][1]=0
            elif fault=='nan':r['velocity'][1]=float('nan')
            elif fault=='no-origin':o=None
            else:o['board_raw_contact']['repeated_bytes_stable']=False
            self.assertFalse(level_out_ready(r,now,[1,2],'descent',o),fault)


if __name__=='__main__':unittest.main()
