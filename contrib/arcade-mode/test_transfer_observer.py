"""Execute the real dev wrapper and production PhysicsInput in the pinned VM.

The test services model existing JSON/files/log APIs; this is not a native
filesystem permission test or a claim of installed instrumentation.
"""
import argparse
import copy
import hashlib
import json
import re
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
sys.path.insert(0, str(Path(__file__).resolve().parent))
from test_transfer_sequences import evidence

sys.path.insert(0, str(Path(__file__).parent/'lab'))
import transfer_capture
RUNNER = None
PLUGIN_ROOT = None


def complete_native_schema(receipt):
    """Include SDK fields unused by the grader in the recorder volume test."""
    for page in receipt['physics_pages']:
        for row in page['rows']:
            frame = row['context']
            frame.update(contact_revision='123456789012345', action_revision='123456789012345',
                mode_revision='123456789012345', flip_wait_revision='123456789012345',
                selection_revision='123456789012345', airborne_started_known=True,
                airborne_started_at=900, sampled_at=row['at'], mode=1, request_flags=0, rail_family=False)
            row['input'] = dict(known=True, push_permitted=False, at=row['at'], buttons=0,
                left_x=0, left_y=0, right_x=0, right_y=0, left_trigger=0, right_trigger=0,
                context=copy.deepcopy(frame), controls=dict(available=True, buttons=0,
                    stick_buttons=0, pad_buttons=0, triggers=0, direction=0))
            row['motion'].update(board_up=[0.0000123456789, .9999999876543, .0000123456789],
                                 board_forward=[.9999999876543, .0000123456789, .0000123456789])
            contacts = row['contacts']
            contacts.update(velocity_before=[4.1234567890123, -3.1234567890123, .1234567890123],
                velocity_after=[4.1234567890123, -3.1234567890123, .1234567890123],
                support_material='concrete')
            for contact in contacts['records']:
                contact.update(kind=0, categories=32768, packed_material=65535, categories_known=True,
                    world_group=12345, shape_group=12345, body_group=12345, owner_group=12345)
            row['balance'] = dict(input_sequence='0', episode='0', integration_step=frame['step'],
                direction=0, holding=False, pending=False, releasing=False, supported=False,
                turn=dict(status='inactive', rejection='none', transition='0', episode='0',
                    completed_step='0', started_at=0, completed_at=0, board_radians=0, body_radians=0))
            row['publication'] = dict(known=True, at=row['at'], state=frame['state'], mode=1,
                contacts=frame['contacts'], request_flags=0, mismatches=0,
                motion=copy.deepcopy(row['motion']), support=copy.deepcopy(contacts))


def lua(value):
    if value is None: return 'nil'
    if value is True: return 'true'
    if value is False: return 'false'
    if isinstance(value, str): return json.dumps(value)
    if isinstance(value, (int, float)): return repr(value)
    if isinstance(value, list): return '{'+','.join(map(lua, value))+'}'
    return '{'+','.join('['+lua(k)+']='+lua(v) for k, v in value.items())+'}'


ENCODER = '''
local function encode(v)
    if v==nil then return "null" end
    if type(v)=="boolean" or type(v)=="number" then return tostring(v) end
    if type(v)=="string" then return string.format("%q",v) end
    local values={}
    if #v>0 then
        for _,item in v do table.insert(values,encode(item)) end
        return "["..table.concat(values,",").."]"
    end
    for key,item in v do table.insert(values,encode(key)..":"..encode(item)) end
    table.sort(values)
    return "{"..table.concat(values,",").."}"
end
'''


class ObserverTests(unittest.TestCase):
    def test_services_are_installed_existing_sdk_apis(self):
        root = Path(__file__).resolve().parents[2]
        installer = (root/'Extension/Plugins/plugin_api.cpp').read_text()
        files = (root/'Extension/Plugins/plugin_api_files.cpp').read_text()
        basic = (root/'Extension/Plugins/plugin_api_throwdowns.cpp').read_text()
        self.assertIn('install_files_api(plugin, L)', installer)
        self.assertIn('{"info", F::info}', files)
        self.assertIn('{"write", files_write}', basic)
        self.assertIn('{"encode", F::encode}', installer)

    def test_actual_wrapper_to_file_to_worker_grader(self):
        if RUNNER is None:
            self.skipTest('run this module with --luau-runner for the production VM checks')
        root = Path(__file__).resolve().parent
        wrapper = (root/'lab/transfer_observer.lua').read_text()
        physics = (root.parent/'arcade-controls/mod/plugin/physics_input.lua').read_text()
        plugin = PLUGIN_ROOT or root.parent/'arcade-controls/mod/plugin'
        loaded = set()
        modules = 'local modules={}\nlocal function require(name) return assert(modules[name],name) end\n'
        def module(name):
            nonlocal modules
            if name in loaded: return
            source = (plugin/(name+'.lua')).read_text()
            for dependency in re.findall(r'require\("([^\"]+)"\)', source): module(dependency)
            loaded.add(name)
            modules += 'modules['+lua(name)+']=(function()\n'+source+'\nend)()\n'
        module('native_program')
        animation = (plugin.parent/'Test/native_program.lua').read_text().split('local calls, reads, accepted')[0]
        for hz in (30, 60, 120):
            spec, base, fixture = evidence(hz)
            complete_native_schema(base)
            pins = dict(capture='offline-'+str(hz), source=base['source'], dll_sha256=base['dll_sha256'],
                        session='1', epoch='2', owner_episode='3')
            code = ENCODER+'\nlocal Capture=(function()\n'+wrapper+'\nend)()\n'
            code += modules+animation+'\nlocal Program=modules.native_program\n'
            code += 'local Physics=(function()\n'+physics+'\nend)()\n'
            code += 'local data='+lua(base)+'\nlocal pins='+lua(pins)+'\n'
            code += '''
local index,clock=0,0
local files={}
local services={json={encode=encode},time={now=function() return clock end},
    files={info=function(path) return files[path] end,
        write=function(path,text) assert(not files[path]);files[path]=text;print("EXPORT "..text);return true end},
    log=function(text) print("MARKER "..text) end}
local calls,native_clock=0,1000
local api={program_steps=function(cursor)
    calls+=1;index+=1;clock+=1000;return data.physics_pages[index]
end, program_press=function()
    local value=table.clone(data.trigger_receipt);value.observed_at=native_clock;native_clock+=5;return value
end,
program_clearance=function() return data.clearance_receipt end,
program_air_motion=function() return data.motion_receipt end,
program=function() return true,"kept second result" end,program_status=function() return nil end}
local proxy,capture=Capture.new(api,services,pins,"transfer-offline.json")
local ok,why=proxy.program({});assert(ok and why=="kept second result")
assert(proxy.program_status()==nil)
proxy.program_press(17,"7");proxy.program_clearance({operation="poll"});proxy.program_air_motion({operation="poll",ticket="1"})
-- Read-only alignment probes use native press brackets, not the unrelated
-- steady-clock epoch used to rate-limit this existing observer callback.
clock=100000;native_clock=1035;data.motion_receipt.alignment_expires=3500
capture:observe_alignment()
clock+=64;native_clock=1075;data.motion_receipt.alignment_expires=0
capture:observe_alignment()
for _,row in data.physics_pages[1].rows do
    if row.at>=1040 and row.at<=1075 and row.context.airborne then
        row.input.controls.buttons=0x1000;break
    end
end
local consumer=Physics.new(proxy.program_steps,{session="1",epoch="2",after="0"})
local rows,why=consumer:poll();assert(#rows==42 and why==nil and calls==2)
-- Consumer mutation cannot alter the already-captured native result.
rows[1].context.owner_episode="999"
capture:finish()
assert(not pcall(function() capture:finish() end))
assert(not pcall(function() Capture.new(api,services,pins,"transfer-offline.json") end))
-- Twenty seconds at 120 Hz with four authenticated contact records per row.
-- Consumers reread identical pages: wrapper retains them once, without polling.
local volume_rows,volume_calls,volume_logs,export_bytes=0,0,0,0
services.log=function(text) volume_logs+=1;assert(#text<2000) end
services.files.write=function(path,text)
    assert(#text<14*1024*1024);export_bytes=#text;files[path]=true;return true
end
api.program_steps=function(cursor)
    volume_calls+=1
    local out={status="ready",lost="0",cursor={session="1",epoch="2",after=cursor.after},rows={}}
    for i=tonumber(cursor.after)+1,math.min(tonumber(cursor.after)+32,2400) do
        local row=table.clone(data.physics_pages[2].rows[1])
        row.context=table.clone(row.context);row.context.step=tostring(i)
        row.sequence=tostring(i);row.at=i*1000/120;row.seconds=1/120
        table.insert(out.rows,row);out.cursor.after=row.sequence
    end
    clock=tonumber(out.cursor.after)*1000/120
    return out
end
local wrapped,volume=Capture.new(api,services,pins,"transfer-volume.json")
wrapped.program_steps({session="1",epoch="2",after="0"})
local consumer2=Physics.new(wrapped.program_steps,{session="1",epoch="2",after="0"})
while volume_rows<2400 do
    local batch,why=consumer2:poll();assert(batch and not why)
    volume_rows+=#batch
end
local document=volume:finish()
assert(volume_rows==2400 and volume_calls==77 and document.complete and document.count==75)
assert(volume_logs<=21 and document.bytes<12*1024*1024)
print("VOLUME "..encode({rows=volume_rows,bytes=document.bytes,markers=volume_logs,calls=volume_calls}))
local balance={input_sequence="42",episode="1",direction=-1,holding=true,supported=true,pending=false,releasing=false}
local live={enabled=true,activation_cursor="0",physics_cursor={session="1",epoch="2",after="0"},balance=balance}
local tick,press_calls,status_calls=0,0,0
local native={program=function() return true end,
    program_status=function() status_calls+=1;return live end,
    program_press=function(control) press_calls+=1;return {control=control,capture={known=false},observed_at=clock} end,
    program_decide=function() error("no launch selected") end,
    program_hold=function() return true end,
    program_end_balance=function() return true end,
    program_turn=function() error("no landing input") end,
    program_contact_motion=function() return {status="none",phase="none"} end,
    program_resistance=function() return true end,
    program_clearance=function() return nil end,
    program_air_motion=function() return data.motion_receipt end,
    program_steps=function(cursor)
        local row=table.clone(data.physics_pages[2].rows[1])
        row.context=table.clone(row.context);row.context.step=tostring(tick);row.context.sampled_at=clock
        row.sequence=tostring(tick);row.at=clock;row.seconds=1/120;row.balance=balance
        row.input=table.clone(row.input);row.input.known=true;row.input.at=clock
        row.input.context=table.clone(row.context)
        row.input.controls={available=true,buttons=0,stick_buttons=0,pad_buttons=0,triggers=0,direction=0}
        return {status="ready",lost="0",rows={row},cursor={session="1",epoch="2",after=tostring(tick)}}
    end}
local owned,traffic=Capture.new(native,services,pins,"transfer-program.json")
local game=Program.new(owned,{motion=function() return nil end},nil,animation,{frame=function() return nil end})
assert(game:start(0))
traffic.motion_control=17;traffic.motion_ticket="1"
for i=1,4320 do
    tick=i;clock=i*1000/120
    local selection,why=game:poll()
    assert(selection=="normal" and game.active,tostring(i)..":"..tostring(selection)..":"..tostring(why))
    traffic:observe_alignment()
end
assert(game:stop())
local composed=traffic:finish()
assert(composed.complete and composed.count<8192 and press_calls+status_calls>=18000,
    tostring(composed.failure)..":"..tostring(composed.count)..":"..tostring(press_calls)..":"..tostring(status_calls))
print("PROGRAM "..encode({events=composed.count,bytes=composed.bytes,export_bytes=export_bytes,press_calls=press_calls,status_calls=status_calls}))
for _,fault in {"empty-lost","duplicate-lost","duplicate-changed","sample-lost","overflow","reset"} do
    local page=table.clone(data.physics_pages[1])
    local broken=table.clone(api)
    broken.program_steps=function() return page end
    broken.program_press=function() return {lost=true} end
    local wrapped,bad=Capture.new(broken,services,pins,"transfer-"..fault..".json")
    if fault=="overflow" then
        bad.bytes=12*1024*1024;wrapped.program({})
    elseif fault=="sample-lost" then
        bad.sampling=true;wrapped.program_press(17)
    else
        wrapped.program_steps({})
        if fault=="reset" then page.status="reset"
        elseif fault=="empty-lost" then page.rows={};page.lost="5"
        elseif fault=="duplicate-lost" then page.lost="5"
        else page.rows=table.clone(page.rows);page.rows[1]=table.clone(page.rows[1]);page.rows[1].at=-1 end
        wrapped.program_steps({})
    end
    assert(bad.failure and not bad:finish().complete,fault)
end
'''
            with tempfile.TemporaryDirectory() as directory:
                path = Path(directory)/'observer.luau'; path.write_text(code)
                result = subprocess.run([str(RUNNER), str(path)], text=True, capture_output=True)
                self.assertEqual(result.returncode, 0, result.stdout[-1000:]+result.stderr)
                volume = json.loads(next(line[7:] for line in result.stdout.splitlines() if line.startswith('VOLUME ')))
                self.assertEqual(volume['rows'], 2400)
                self.assertLess(volume['bytes'], 12*1024*1024)
                if hz == 120:
                    print('20-second 120 Hz VM capture:', json.dumps(volume, sort_keys=True))
                    print(next(line for line in result.stdout.splitlines() if line.startswith('PROGRAM ')))
                exported = [line[7:] for line in result.stdout.splitlines() if line.startswith('EXPORT ')]
                self.assertEqual(len(exported), 1)
                artifact = Path(directory)/'capture.json'; artifact.write_text(exported[0])
                collected = {}
                for i, line in enumerate(line for line in result.stdout.splitlines() if line.startswith('MARKER ')):
                    transfer_capture.record_log_batch(collected, ['unrelated phase log', line[7:]],
                                                      clock=lambda i=i: 2000+i*1000)
                markers = collected['transfer_capture_markers']
                digest = hashlib.sha256(artifact.read_bytes()).hexdigest()
                receipt = transfer_capture.finish(spec, base, fixture, artifact, digest, pins, markers)
                self.assertTrue(receipt['transfer_acceptance']['accepted'], receipt['transfer_acceptance'])
                cancellation_spec = dict(spec, tail='cancel-input')
                cancelled = transfer_capture.grade(cancellation_spec, receipt, fixture)
                self.assertTrue(cancelled['accepted'], cancelled)
                self.assertEqual(receipt['alignment_polls'][-1]['observed_before'], 1075)
                self.assertEqual(receipt['alignment_polls'][-1]['observed_at'], 1080)
                projected = receipt['physics_pages'][0]['rows'][0]
                original = base['physics_pages'][0]['rows'][0]
                for field in ('context', 'motion'):
                    self.assertEqual(projected[field], original[field])
                self.assertEqual(projected['input']['context'], original['input']['context'])
                self.assertEqual(projected['input']['controls'], original['input']['controls'])
                self.assertNotIn('publication', projected)
                self.assertNotIn('balance', projected)
                for retained, full in zip(projected['contacts']['records'], original['contacts']['records']):
                    self.assertEqual(retained, {key: full[key] for key in (
                        'bone', 'point', 'normal', 'identity_valid', 'static_body', 'owner_known', 'surface_revision')})
                for fault in ('missing', 'duplicate', 'foreign', 'tamper', 'overflow'):
                    changed = json.loads(exported[0]); logs = list(markers); expected = digest
                    if fault == 'missing': logs = []
                    elif fault == 'duplicate': logs.append(logs[0])
                    elif fault == 'foreign': changed['pins']['session'] = '99'
                    elif fault == 'tamper': changed['count'] += 1
                    else: changed['complete'] = False; changed['failure'] = 'capture overflow'
                    artifact.write_text(json.dumps(changed))
                    if fault != 'tamper': expected = hashlib.sha256(artifact.read_bytes()).hexdigest()
                    with self.assertRaises(ValueError, msg=fault):
                        transfer_capture.bind(artifact, expected, pins, logs, base)


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--luau-runner', required=True, type=Path)
    parser.add_argument('--plugin-root', type=Path)
    args, remaining = parser.parse_known_args()
    RUNNER = args.luau_runner
    PLUGIN_ROOT = args.plugin_root
    unittest.main(argv=[sys.argv[0]]+remaining)
