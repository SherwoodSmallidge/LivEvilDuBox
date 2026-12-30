"""Check actual generated TUI (not just ui.json) and all MIDI row handles."""
import json, pathlib, sys
build=pathlib.Path(sys.argv[1])
skin=build/'KingDubby FXs - VST - LivEvil DuBox'/'Plugin Skins'
params=json.loads((build/'params.json').read_text())['params']
idx={p['name']:p['index'] for p in params}
data=json.loads((skin/'TUI.json').read_text())['pageData']
defs={x['key']:x['value'] for x in data['componentDefinitions']['localComponentDefinitions']}
def walk(comp):
    for item in comp['componentsData']:
        c=item['componentData']
        handles=[x['value'] for x in item['handle remapping']['map']]
        yield c,handles,item['bounds']
        if c['type'] in defs:yield from walk(defs[c['type']])
tabs=data['tabs']
assert len(tabs)==7
for tab in tabs:
    entries=list(walk(tab['componentDefinition']))
    lamp=[x for x in entries if x[0]['name']=='BPM pulse']
    assert len(lamp)==1 and lamp[0][1]==[f"Parameter {idx['BPM Lamp']}"]
    assert lamp[0][0]['data']['image']=='bpm-lamp.png'
    assert lamp[0][2]['acceptsHWFocus']=='No'
    assert any(c['name']=='BPM Display' and f"Parameter {idx['BPM Display']}" in h for c,h,b in entries)
    # The two meter faces share one tempo parameter, while each transparent
    # needle uses an independent audio channel. Check layering and bounds.
    faces=[(i,c,h,b) for i,(c,h,b) in enumerate(entries) if c.get('data',{}).get('image')=='vu-backlight.png']
    needles=[(i,c,h,b) for i,(c,h,b) in enumerate(entries) if c.get('data',{}).get('image')=='vu-needle.png']
    assert len(faces)==len(needles)==2
    for face,needle,name in zip(faces,needles,('VU L','VU R')):
        fi,fc,fh,fb=face;ni,nc,nh,nb=needle
        assert fi<ni and fb==nb and fb['acceptsHWFocus']=='No'
        assert fh==[f"Parameter {idx['VU Backlight']}"] and nh==[f"Parameter {idx[name]}"]
        assert fc['data']['numFrames']==17 and nc['data']['numFrames']==34
    print('PASS: BPM display, amber lamp, independent needles and dual pulsing VU faces on',tab['tabName'])
loop=list(walk(tabs[0]['componentDefinition']))
assert any(c['name']=='Scratch platter touch' and f"Parameter {idx['Scratch Wheel']}" in h for c,h,b in loop)
assert not any(c.get('data',{}).get('image')=='vinyl-motion.png' for c,h,b in loop)
midi=list(walk(tabs[-1]['componentDefinition']))
for row in range(1,8):
    for name in ('CH','Type','Num','Min','Max','Rev','Cut','Pick'):
        target=f"Parameter {idx[f'Row {row} {name}']}"
        assert any(target in h for c,h,b in midi),(row,name)
    for c,h,b in midi:
        if c['name'] in (f'Row {row} Cut touch',f'Row {row} Rev touch',f'Row {row} Pick touch'):
            assert min(map(int,b['bounds'].split()[2:]))>=48
print('PASS: stationary scratch wheel and live handle; seven MIDI rows, all binding fields and touch target sizes')
mod=list(walk(tabs[3]['componentDefinition']))
assert idx['Wave Shape']==24 and 'Trem Depth' not in idx
assert any(c['name']=='Wave Shape' and c['type']=='Knob' and f"Parameter {idx['Wave Shape']}" in h for c,h,b in mod)
assert any(c['name']=='Sine – square symbols' and c['type']=='Image' and c['data']['image']=='trem-wave-symbols.png' for c,h,b in mod)
assert not any(c['name']=='Reserved' for c,h,b in mod)
notes=[(c,h,b) for c,h,b in mod if c['name']=='Quarter note timing symbol']
assert len(notes)==3 and all(c['data']['image']=='quarter-note.png' and b['acceptsHWFocus']=='No' for c,h,b in notes)
for name in ('Phase Timing','Trem Rate','Chorus Time'):
    assert any(c['name']==name and c['type']=='Knob' and f"Parameter {idx[name]}" in h for c,h,b in mod)
assert len({b['bounds'] for c,h,b in notes})==3
for (c,h,b),cx,name in zip(notes,(200,777,1347),('Phase Timing','Trem Rate','Chorus Time')):
    x,y,w,height=map(int,b['bounds'].split())
    assert y+height<=round(225*628/878)
    target=f"Parameter {idx[name]}"
    # The upper readout is a top-level plate containing a bound Value label.
    rect=f"{round((cx-70)*1280/1792)} {round(225*628/878)} {round(140*1280/1792)} {round(36*628/878)}"
    plates=[c for c,h,b in mod if b['bounds']==rect and c['type'] in defs]
    assert len(plates)==1
    assert any(c['name']==name and c['type']=='Label' and target in h for c,h,b in walk(defs[plates[0]['type']]))
print('PASS: live MOD FX timing readouts correctly bound above all three knobs')
print('PASS: quarter-note labels on Phaser, Tremolo and Chorus/Flange timing knobs; original live parameter handles unchanged')
print('PASS: Wave Shape replaces Depth on Mod FX, live knob and native label, no reserved control')

timefx=list(walk(tabs[2]['componentDefinition']))
timing_notes=[(c,h,b) for c,h,b in timefx if c['name']=='Quarter note timing symbol']
assert len(timing_notes)==2 and all(c['data']['image']=='quarter-note.png' and b['acceptsHWFocus']=='No' for c,h,b in timing_notes)
for (c,h,b),cx in zip(timing_notes,(200,777)):
    x,y,w,height=map(int,b['bounds'].split())
    assert (x,y,w,height)==(round((cx-70)*1280/1792),round(185*628/878),round(140*1280/1792),round(34*628/878))
    assert y+height<=round(225*628/878)
for name in ('Echo Timing','Reverse Timing'):
    target=f"Parameter {idx[name]}"
    assert any(c['name']==name and c['type']=='Knob' and target in h for c,h,b in timefx)
    assert any(c['name']==name and c['type']=='Label' and target in h for c,h,b in timefx)
assert any(c['name']=='Verb Decay' and c['type']=='Knob' and f"Parameter {idx['Verb Decay']}" in h for c,h,b in timefx)
print('PASS: Time FX quarter-note labels, live Echo and Reverse Echo timing knobs/readouts, unchanged reverb decay')
