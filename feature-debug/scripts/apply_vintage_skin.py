#!/usr/bin/env python3
"""Build the seven-page vintage TUI from the actual SDK-generated skin.
Preserves duplicate SDK JSON keys. No image manipulation: approved PNGs are
copied verbatim, and the mock-up controls are replaced by native TUI handles.
The MIDI table has seven real editable rows and a page/scroll selector.
Original parameter-driven animation strips replace the painted example displays.
"""
import sys,json,shutil,pathlib,re,subprocess
root=pathlib.Path(__file__).resolve().parents[1]
sdk=pathlib.Path(sys.argv[1]).resolve()
build=pathlib.Path(sys.argv[2]).resolve()
sys.path.insert(0,str(sdk/'tools'))
import gen_ui as g
skin=build/'KingDubby FXs - VST - LivEvil DuBox'/'Plugin Skins'
tui=skin/'TUI.json'
params=json.loads((build/'params.json').read_text())['params']
indices={p['name']:p['index'] for p in params}
if not (skin/'hit_area.png').exists():
    # Use SDK's own transparent target asset. Generate in a temporary directory
    # so the generated kit manifest does not overwrite the plugin's skin.
    import tempfile
    with tempfile.TemporaryDirectory() as temp:
        subprocess.run([sys.executable,str(sdk/'tools'/'make_ui_kit.py'),'--theme','amber','--only','hit_area','--out',temp,'--quiet'],check=True)
        shutil.copy2(pathlib.Path(temp)/'hit_area.png',skin/'hit_area.png')
def handle(n):return 'Parameter '+str(indices[n])
def get(o,k):return next(v for a,v in o if a==k)
def put(o,k,v):
    for i,(a,_) in enumerate(o):
        if a==k:o[i]=(k,v);return
    o.append((k,v))
def bounds(x,y,w,h):return '%d %d %d %d'%(round(x*1280/1792),round(y*628/878),max(1,round(w*1280/1792)),max(1,round(h*628/878)))
def local(x,y,w,h):return f'{int(x)} {int(y)} {int(w)} {int(h)}'
def entry(name,kind,data,box,param=None,focus='No'):
    return g.entry(name,kind,data,box,focus,'Show','Always',remap=[('Data',handle(param))] if param else [])
def label(text,box,param=None,colour='ffffcc33',height=26):
    return entry(text or param,'Label',g.label_data('Value' if param else 'Text',colour,max(22,height),'horizontallyCentred verticallyCentred',None if param else text,'SemiBold'),box,param or 'Output')
doc=json.loads(tui.read_text(),object_pairs_hook=g.Obj)
data=get(doc,'pageData');defs=get(get(data,'componentDefinitions'),'localComponentDefinitions')
tabs=get(data,'tabs')
# Idempotent re-skin: old custom definitions are not referenced after replacing tabs.
defs[:]=[d for d in defs if not get(d,'key').startswith('LVplate')]
# The SDK simulator classifies very long choice lists as floats. Preserve
# the actual names for the menu from the shared registry, in exact order.
reg=(root/'src'/'PageLayout.hpp').read_text()
function_names=[num+' '+name for num,name in re.findall(r'\{([1-6]),Control::\w+,"([^"]+)"\}',reg)]
assert len(function_names)>70
replacements=get(data,'replacementStrings')
replacements[:]=[r for r in replacements if get(r,'key')!=handle('Function')]
replacements.append(g.obj(('key',handle('Function')),('value',function_names)))
def replace_strings(name,strings):
    key=handle(name)
    replacements[:]=[r for r in replacements if get(r,'key')!=key]
    replacements.append(g.obj(('key',key),('value',strings)))
reg_names=[name.split(' ',1)[1] for name in function_names]
replace_strings('Learn Target',['—']+reg_names)
replace_strings('Map Scroll',[str(i+1) for i in range(14)])
for r in range(1,8):
    replace_strings(f'Row {r} Name',['—']+reg_names)
    replace_strings(f'Row {r} CH',['—']+[str(i) for i in range(1,17)])
    replace_strings(f'Row {r} Type',['CC','NOTE','REL CC'])
    for k in ('Num','Min','Max'):replace_strings(f'Row {r} {k}',[str(i) for i in range(128)])
    replace_strings(f'Row {r} Rev',['OFF','ON'])
for name in ('MIDI Channel','Note / CC','MIN','MAX'):
    replace_strings(name,[str(i) for i in (range(1,17) if name=='MIDI Channel' else range(128))])
# Plates have real native component backgrounds, so the example values and lit
# lamps baked into the design artwork cannot be mistaken for live state.
counter=0
def plate(children,box,color='ff100e0b',param=None,actions=(),focus='No'):
    global counter
    counter+=1;name='LVplate'+str(counter)
    defs.append(g.obj(('key',name),('value',g.component_definition(list(actions),children,color))))
    return entry(name,name,g.obj(('version',1),('handleName','Data')),box,param,focus)
def readout(n,x,y,w,h,height=24):
    box=bounds(x,y,w,h);_,_,ww,hh=map(int,box.split())
    if n=='BPM Display':
        led=entry('BPM pulse','Image',g.obj(('version',2),('imageType','FilmStrip'),('colour','0'),
            ('image','bpm-lamp.png'),('numFrames',2),('handleName','Data')),local(5,(hh-16)//2,16,16),'BPM Lamp')
        return plate([label('',local(25,0,ww-25,hh),n,height=height),led],box)
    return plate([label('',local(0,0,ww,hh),n,height=height)],box)
def textplate(text,x,y,w,h,height=23,color='ff12100e'):
    box=bounds(x,y,w,h);_,_,ww,hh=map(int,box.split())
    return plate([label(text,local(0,0,ww,hh),height=height)],box,color)
def btn(n,x,y,w,h,title=None,moment=True):
    box=bounds(x,y,w,h);_,_,ww,hh=map(int,box.split())
    dot=64
    # The SDK paints Button image assets at their own native dimensions.
    # Momentary controls use the art plate with text; persistent switches
    # use the native 64x32 pill where the available space permits.
    hit=g.button_data('hit_area.png','hit_area.png',1,1)
    if moment:put(hit,'gestureBehaviour','ResetOnGestureEnd')
    if not moment and ww>=130 and hh>=40:
        bd=g.button_data('toggle_on.png','toggle_off.png',1,1)
        children=[entry(n,'Button',bd,local(4,(hh-32)//2,64,32),n),
                  label(title or n,local(72,0,ww-72,hh),colour='fff4f2ee',height=23)]
    else:
        children=[label(title or n,local(0,0,ww,hh),colour='fff4f2ee',height=24)]
    children.append(entry(n+' touch','Button',hit,local(0,0,ww,hh),n))
    return plate(children,box,param=n,actions=[g.action('Mouse Down','Q-Link','Data','')],focus='Yes')
def knob(n,cx,cy,diam,label_text=None,menu=False,bi=False):
    # actual SDK knob filmstrip takes the place of the painted knob center.
    box=bounds(cx-diam/2,cy-diam/2,diam,diam);_,_,ww,hh=map(int,box.split())
    im='knob_bi.png' if bi else 'knob_uni.png'
    overlay='menu overlay' if menu else 'knob overlay bipolar' if bi else 'knob overlay'
    frames=127
    # Derive the frame count from generated control definitions, not a guess.
    for d in defs:
        if get(d,'key')==('knobBi' if bi else 'knobUni'):
            for ch in get(get(d,'value'),'componentsData'):
                c=get(ch,'componentData')
                if get(c,'type')=='Knob':
                    kd=get(c,'data');frames=get(kd,'numFrames');im=get(kd,'filmStrip')
    if ww>=90 and hh>=90:
        kd=g.knob_filmstrip_data(im,frames);rect=local((ww-90)//2,(hh-90)//2,90,90)
    else:
        kd=g.obj(('version',5),('knobType','GenericLegacy'),('polarity','BiPolar' if bi else 'UniPolar'),('dragOrientation','Vertical'),('handleName','Data'))
        rect=local(0,0,ww,hh)
    k=entry(n,'Knob',kd,rect,n,'Yes')
    actions=g.control_actions(overlay)
    return [plate([k],box,'00000000',n,actions,'Yes'),
            readout(n,cx-diam*.45,cy+diam*.43,diam*.90,30,18)]
def field(n,x,y,w,h,title=None,menu=False):
    box=bounds(x,y,w,h);_,_,ww,hh=map(int,box.split())
    children=[label(title or n,local(0,0,ww,hh*.36),height=20,colour='fff3f1ed'),
              label('',local(4,hh*.37,ww-8,hh*.62),n,height=24)]
    # A themed knob or menu overlay opens on double tap. For direct edits
    # use the hardware Q-Link, or the host's overlay.
    return plate(children,box,param=n,actions=g.control_actions('menu overlay' if menu else 'knob overlay'),focus='Yes')
def film(name,param,cx,cy,w,h,frames):
    # SDK image filmstrip frames must be exact pixel dimensions of the widget.
    x=round(cx*1280/1792-w/2);y=round(cy*628/878-h/2)
    return entry(param,'Image',g.obj(('version',2),('imageType','FilmStrip'),('colour','0'),
        ('image',name),('numFrames',frames),('handleName','Data')),local(x,y,w,h),param)
def film_px(name,param,x,y,w,h,frames):
    return entry(param,'Image',g.obj(('version',2),('imageType','FilmStrip'),('colour','0'),
        ('image',name),('numFrames',frames),('handleName','Data')),local(x,y,w,h),param)
def vu_pair(lx,rx,y):
    # Opaque face animates with tempo; transparent needle layer stays
    # independently driven by the audio peak, drawn above the face.
    return [film('vu-backlight.png','VU Backlight',lx,y,164,82,17),
            film('vu-needle.png','VU L',lx,y,164,82,34),
            film('vu-backlight.png','VU Backlight',rx,y,164,82,17),
            film('vu-needle.png','VU R',rx,y,164,82,34)]
def cell(name,x,y,w,h,menu=True,pick=None,cut=False,toggle=False):
    box=bounds(x,y,w,h);_,_,ww,hh=map(int,box.split())
    children=[label('✕' if cut else '',local(0,0,ww,hh),None if cut else name,
               colour='ffff5b3c' if cut else 'ffffd98b',height=22)]
    if pick or cut or toggle:
        dest=pick or name
        hit=g.button_data('hit_area.png','hit_area.png',1,1)
        if not toggle:put(hit,'gestureBehaviour','ResetOnGestureEnd')
        children.append(entry(dest+' touch','Button',hit,local(0,0,ww,hh),dest))
        return plate(children,box,'ff17120c',dest,focus='Yes')
    return plate(children,box,'ff17120c',name,actions=g.control_actions('menu overlay' if menu else 'knob overlay'),focus='Yes')
def page_button(index,x,y,w,h,title):
    box=bounds(x,y,w,h);_,_,ww,hh=map(int,box.split())
    children=[label(title,local(0,0,ww,hh),colour='fff4f2ee',height=22)]
    hit=g.button_data('hit_area.png','hit_area.png',index,6)
    children.append(entry(title+' touch','Button',hit,local(0,0,ww,hh),'Map Page'))
    return plate(children,box,'ff211708','Map Page',focus='Yes')
for motion in (root/'artwork'/'motion').glob('*.png'):shutil.copy2(motion,skin/motion.name)
art=sorted((root/'artwork'/'seven-pages').glob('*.png'))
assert len(tabs)==len(art)==7
for i,(tab,im) in enumerate(zip(tabs,art)):
    shutil.copy2(im,skin/im.name)
    comp=get(tab,'componentDefinition');put(comp,'backgroundData',g.background_data('ff100b07',im.name))
    # replace SDK-generated grid with original panel geometry; all controls
    # are handle-backed. Art is a background, not a clickable screenshot.
    children=[]
    def add(*x):children.extend(x)
    def k(n,x,y,d=150,**kw):add(*knob(n,x,y,d,**kw))
    def b(n,x,y,w,h,title=None,moment=True):add(btn(n,x,y,w,h,title,moment))
    if i==0:
        add(readout('BPM Display',785,450,220,58,30),readout('Loop Bars',690,325,410,47,32),
            readout('Loop Seconds',690,374,200,44,28),readout('Loop Status',895,374,205,44,28),
            *vu_pair(747,1040,110),
            film('tape-motion.png','Tape Angle',1340,267,286,286,24),
            film('led-short.png','Input LED L',194,222,20,112,13),film('led-short.png','Input LED R',220,222,20,112,13),
            film('led-short.png','Output LED L',1719,222,20,112,13),film('led-short.png','Output LED R',1747,222,20,112,13))
        k('Input',107,218,120);k('Output',1637,218,120)
        b('Input Mute',44,348,188,80,'MUTE');b('Output Mute',1558,348,190,80,'MUTE')
        # Invisible native horizontal-drag knob covers the whole stationary
        # vinyl. Its position is spring-reset by the DSP wheel idle timeout.
        x=round(450*1280/1792-143);y=round(267*628/878-143)
        add(entry('Scratch platter touch','Knob',g.knob_filmstrip_data('vinyl-touch.png',2,'Horizontal'),local(x,y,286,286),'Scratch Wheel','Yes'))
        b('Vinyl Scratch Fwd',280,398,148,70,'FWD',True)
        b('Vinyl Scratch Back',474,398,148,70,'BACK',True)
        for j,(n,title) in enumerate([('REC','REC'),('PLAY','PLAY'),('OVERDUB','ODUB'),('Stop/Clear','STOP'),('Reverse','REV'),('2x Length','2× LOOP'),('Undo','UNDO'),('Redo','REDO'),('Clear Loop','CLEAR')]):
            b(n,65+187*j,590,165,198,title)
    elif i==1:
        add(readout('BPM Display',118,119,178,32,24),*vu_pair(1288,1605,83))
        for n,x,w,t,m in [('AUTO / FREE',52,284,'AUTO / FREE',False),('Sync to MPC',365,250,'SYNC',True),('Pitch Lock',645,240,'PITCH LOCK',False),('Scratch Link',942,215,'SCRATCH LINK',False),('Looper Link',1218,215,'LOOPER LINK',False),('FX Link',1505,208,'FX LINK',False)]:
            b(n,x,174,w,130,t,m)
        add(plate([],bounds(39,344,1711,114)))
        for col in range(60):add(film_px('wave-column.png',f'Wave {col+1}',40+20*col,252,20,42,24))
        add(film_px('loop-progress.png','Loop Position',40,298,1200,5,61),readout('Loop Bars',760,426,270,31))
        for j,n in enumerate(['Quarter 1','Quarter 2','Quarter 3','Quarter 4']):b(n,49+429*j,494,400,137,str(25*(j+1))+'%')
        for n,x,w,t in [('Keep 1st',68,351,'KEEP 1ST HALF'),('Keep 2nd',464,350,'KEEP 2ND HALF'),('Half Time',863,240,'½× HALF'),('Normal',1153,253,'1× NORMAL'),('Double Time',1453,266,'2× DOUBLE')]:b(n,x,696,w,119,t)
    elif i in (2,3):
        add(readout('BPM Display',112,125,182,30,23),*vu_pair(1372,1630,87))
        groups=([('Echo','Echo Timing','Echo Tone','Echo Mix','Echo Feedback'),('Reverse Echo','Reverse Timing','Reverse Tone','Reverse Mix','Reverse Feedback'),('Verb','Verb Tone','Verb Decay','Verb Mix','Verb Pan')] if i==2 else
                [('Phaser','Phase Timing','Phase Res','Phase Mix','Phase Pan'),('Tremolo','Trem Rate','Wave Shape','Trem Mix','Trem Pan'),('Chorus/Flange','Chorus Time','Chorus Res','Chorus Mix','Chorus Pan')])
        for j,(on,*names) in enumerate(groups):
            x1=[200,777,1347][j];x2=[452,1022,1598][j]
            for a,(n,x,y) in enumerate(zip(names,[x1,x2,x1,x2],[337,337,582,582])):
                k(n,x,y,145,menu='Timing' in n or n=='Trem Rate',bi=n.endswith('Pan'))
            b(on,[45,641,1211][j],727,530,92,on.upper())
        if i==2:
            add(readout('Echo Timing',153,225,100,36,22),readout('Reverse Timing',716,225,120,36,22))
            # These two labels sit above the separate timing readouts: use
            # a shorter plate so neither readout nor the knob is covered.
            for cx in (200,777):
                add(entry('Quarter note timing symbol','Image',g.obj(('version',2),('imageType','FilmStrip'),('colour','0'),('image','quarter-note.png'),('numFrames',1),('handleName','Data')),bounds(cx-70,185,140,34),'Output'))
        else:
            # Native text plate covers only the baked DEPTH label. Keep all
            # approved artwork, knob positions, and other text unchanged.
            box=bounds(910,185,220,48);_,_,ww,hh=map(int,box.split())
            add(entry('Sine – square symbols','Image',g.obj(('version',2),('imageType','FilmStrip'),('colour','0'),('image','trem-wave-symbols.png'),('numFrames',1),('handleName','Data')),box,'Output'))
            # Match Time FX: a note above a live amber-on-black timing box.
            # Make the note short enough to clear the box and knob.
            for cx,n in ((200,'Phase Timing'),(777,'Trem Rate'),(1347,'Chorus Time')):
                add(plate([],bounds(cx-70,185,140,48),'ffe5d8d4'))
                add(entry('Quarter note timing symbol','Image',g.obj(('version',2),('imageType','FilmStrip'),('colour','0'),('image','quarter-note.png'),('numFrames',1),('handleName','Data')),bounds(cx-70,185,140,34),'Output'))
                add(readout(n,cx-70,225,140,36,22))
    elif i==4:
        add(readout('BPM Display',113,125,179,31,23),*vu_pair(1425,1650,89),film('hpf-motion.png','HPF Graph',237,510,256,108,65),film('lpf-motion.png','LPF Graph',674,510,256,108,65))
        for n,x,y,d in [('HPF',150,322,125),('HPF Res',341,322,125),('LPF',584,318,125),('LPF Res',776,318,125),('Pitch Drop',1108,325,140),('Tube Gain',1465,310,112),('Bit',1648,310,112),('Tube Tone',1473,512,112),('Tube Pan',1646,512,112)]:k(n,x,y,d,bi=n=='Tube Pan')
        add(readout('Pitch Drop',1014,427,192,44,28))
        for j,n in enumerate(['-2 st','-5 st','-7 st']):b(n,930+j*130,500,116,69,n)
        for n,x,w,t,m in [('HPF On',46,382,'HPF',False),('LPF On',491,368,'LPF',False),('Pitch On',922,380,'PITCH DROP',True),('Tube/Bit',1360,374,'TUBE/BIT',True)]:b(n,x,651,w,73,t,m)
        for n,x,w in [('RND',65,390),('SET 1',494,385),('SET 2',917,378),('UNLATCH ALL',1337,388)]:b(n,x,767,w,72,n)
    elif i==5:
        add(*vu_pair(1460,1660,90),
            film('led-motion.png','Input LED L',354,368,20,154,13),film('led-motion.png','Input LED R',403,368,20,154,13),
            film('led-motion.png','Record LED L',778,368,20,154,13),film('led-motion.png','Record LED R',826,368,20,154,13),
            film('led-motion.png','Output LED L',1665,368,20,154,13),film('led-motion.png','Output LED R',1714,368,20,154,13))
        for n,x,y,d in [('Input',194,385,165),('Record',616,385,165),('Loop Vol',1013,386,155),('Loop Pan',1223,385,115),('Output',1495,385,165),('Tempo',160,763,134)]:k(n,x,y,d,bi=n=='Loop Pan')
        for n,x,w,t,m in [('Input Mute',83,318,'MUTE',True),('Rec Mute',509,307,'REC MUTE',False),('Loop Mute',937,344,'LOOP MUTE',True),('Output Mute',1395,331,'MUTE',True)]:b(n,x,532,w,70,t,m)
        add(readout('BPM Display',265,750,217,63,34),readout('Tempo Source',265,816,217,33,22))
        b('Follow MPC BPM',255,670,227,72,'MPC FOLLOW',False)
        for n,x,w,t in [('Monitor',512,280,'MONITOR'),('Auto Pan',829,272,'AUTO PAN'),('FX Pre',1134,291,'FX PRE/POST'),('MIDI Learn',1457,285,'MIDI LEARN')]:b(n,x,712,w,83,t,False)
    else:
        add(readout('BPM Display',98,102,227,51,29),*vu_pair(1460,1660,90))
        add(textplate('LEARN TARGET',505,123,265,43,23),readout('Learn Target',774,123,515,43,24))
        add(plate([],bounds(60,174,1670,576)))
        for j,title in enumerate(['1 LOOPER','2 BOBBITT','3 TIME FX','4 MOD FX','5 TONE','6 MASTER']):
            add(page_button(j,69+j*231,177,224,69,title))
        add(field('Map Scroll',1463,177,253,69,'SCROLL',True))
        cols=[(70,438,'FUNCTION / LEARN'),(513,114,'CH'),(632,194,'TYPE'),(831,169,'NUMBER'),(1005,147,'MIN'),(1157,147,'MAX'),(1309,193,'REVERSE'),(1507,208,'CUT')]
        for x,w,title in cols:add(textplate(title,x,246,w,29,23,'ff37240f'))
        for r in range(1,8):
            y=276+(r-1)*67.5
            names=[f'Row {r} {f}' for f in ('Name','CH','Type','Num','Min','Max','Rev','Cut')]
            for j,((x,w,_),name) in enumerate(zip(cols,names)):
                add(cell(name,x,y,w,67.5,pick=f'Row {r} Pick' if j==0 else None,cut=j==7,toggle=j==6))
        add(readout('MIDI In',89,764,191,52,23))
        for n,x,w,t,m in [('MIDI Learn',320,315,'MIDI LEARN',False),('Clear Map',692,311,'CLEAR MAP',True),('Save Map',1053,302,'SAVE MAP',True),('Load Map',1404,325,'LOAD MAP',True)]:b(n,x,750,w,77,t,m)
    put(comp,'componentsData',children)
    # custom geometry is not the generic SDK grid; retain the SDK Q-Link
    # parameter mapping but suppress its incorrect row rectangles.
    put(tab,'qlinkBoundsData',[])
tui.write_text(g.dump_json(doc)+'\n')
# The 16 fixed Q-Links edit the selected row's existing binding controls,
# rather than binding only the original SDK placeholder grid.
qpath=skin/'Q-Links.json'
q=json.loads(qpath.read_text())
qm=q['Screen Mode Q-Links']['map'][-1]['Q-Links']
for i,n in enumerate(['Map Page','Map Scroll','Function','MIDI Channel','MIDI Type','Note / CC','MIN','MAX','Reverse MIDI','Mapped','MIDI Learn','CUT','Clear Map','Save Map','Load Map'],1):
    qm[f'Q-Link {i}']=indices[n]
qm['Q-Link 16']=-1
qpath.write_text(json.dumps(q,indent=2)+'\n')
print('Vintage TUI: 7 editable MIDI rows, stationary scratch platter, live VU/filter/waveform, BPM lamp and tempo-synced VU backlight on all pages')
