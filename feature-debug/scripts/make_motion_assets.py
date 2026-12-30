#!/usr/bin/env python3
"""Build original live mechanical-display film strips.
Requires Pillow only to rasterize newly drawn graphics. No input file images
are modified or reconstructed. The original seven art backgrounds stay intact.
Generated strips are committed to artwork/motion; build needs no Pillow.
"""
from PIL import Image,ImageDraw,ImageFont
import math,pathlib
out=pathlib.Path(__file__).resolve().parents[1]/"artwork/motion"
out.mkdir(exist_ok=True)
def font(size):
    try: return ImageFont.truetype("DejaVuSans-Bold.ttf",size)
    except OSError: return ImageFont.load_default()
def strip(name,w,h,n,draw):
    im=Image.new("RGBA",(w,h*n))
    for i in range(n):
        fr=Image.new("RGBA",(w,h),(0,0,0,0));draw(fr,i,n);im.paste(fr,(0,i*h))
    im.save(out/name,optimize=True)
def disc(fr,i,n,tape):
    d=ImageDraw.Draw(fr);w,h=fr.size;c=w/2;rad=c-2;a=2*math.pi*i/n
    def circle(r,fill,outline=None,width=1):
        d.ellipse((c-r,c-r,c+r,c+r),fill=fill,outline=outline,width=width)
    circle(rad,(10,7,4,255),(190,147,87,255),3)
    if tape:
        # Copper winding beneath rotating bright metal spokes.
        for r in range(int(rad)-4,19,-2):
            shade=100+(r*13)%70
            circle(r,(shade+55,shade//2+25,11,255))
        for j in range(3):
            th=a+2*math.pi*j/3
            pts=[(c+math.cos(th+t)*r,c+math.sin(th+t)*r) for r,t in [(28,-.25),(rad-4,-.28),(rad-4,.28),(28,.25)]]
            d.polygon(pts,fill=(208,208,205,255),outline=(255,250,229,255))
        d.ellipse((4,4,w-4,h-4),outline=(225,216,198,255),width=13)
        d.ellipse((14,14,w-14,h-14),outline=(120,115,109,255),width=2)
        circle(30,(205,201,195,255),(255,243,218,255),3)
    else:
        for r in range(int(rad)-4,39,-2):
            q=18+(r*13)%16
            circle(r,(q,q,q+1,255),outline=(q+11,q+10,q+9,255))
        for j in range(4):
            theta=a+j*math.pi/2
            d.arc((9,9,w-9,h-9),math.degrees(theta)-18,math.degrees(theta)+18,fill=(115,112,106,255),width=2)
        circle(44,(25,21,18,255),(247,122,13,255),3)
        circle(34,(49,42,34,255),(111,79,41,255),1)
        # Label mark makes physical forward/reverse motion obvious.
        d.line((c+22*math.cos(a),c+22*math.sin(a),c+35*math.cos(a),c+35*math.sin(a)),fill=(255,153,45,255),width=4)
    circle(9,(45,43,40,255),(212,204,185,255),2)
    circle(3,(234,226,208,255))
strip("vinyl-motion.png",286,286,24,lambda f,i,n:disc(f,i,n,False))
strip("tape-motion.png",286,286,24,lambda f,i,n:disc(f,i,n,True))
# Transparent two-frame artwork for an invisible SDK knob over the rotating vinyl.
Image.new("RGBA",(286,572),(0,0,0,0)).save(out/"vinyl-touch.png",optimize=True)
def vu_face(fr,i,n):
    d=ImageDraw.Draw(fr);w,h=fr.size
    d.rounded_rectangle((0,0,w-1,h-1),radius=9,fill="#4a433c",outline="#e3d6bf",width=2)
    d.rounded_rectangle((5,5,w-6,h-6),radius=6,fill="#d9a14d",outline="#20150c",width=2)
    for y in range(8,h-8):
        # A warm incandescent-style amber glow, not a flashing overlay.
        glow=i/(n-1)
        shade=int(172+64*glow+14*math.sin(math.pi*(y-8)/(h-16)))
        d.line((9,y,w-10,y),fill=(min(255,shade),int(115+63*glow)+(y%9),int(36+48*glow),255))
    cx,cy=w/2,h-10;radius=h-18
    # Scale -30 to +3 relative to -12 dBFS reference, analog-style peak meter.
    def point(v,r):
        a=math.radians(-142+104*v)
        return cx+r*math.cos(a),cy+r*math.sin(a)
    for db in (-30,-20,-10,-5,0,3):
        v=(db+30)/33;p=point(v,radius);q=point(v,radius-7)
        d.line((*p,*q),fill="#b12016" if db>=0 else "#302114",width=2)
        x,y=point(v,radius+7);d.text((x,y),str(db),font=font(9),anchor="mm",fill="#381b0a")
    d.text((w/2,h*.45),"VU",font=font(13),anchor="mm",fill="#784e24")
strip("vu-backlight.png",164,82,17,vu_face)
def vu_needle(fr,i,n):
    d=ImageDraw.Draw(fr);w,h=fr.size
    cx,cy=w/2,h-10;radius=h-18
    a=math.radians(-142+104*i/(n-1))
    x,y=cx+(radius-1)*math.cos(a),cy+(radius-1)*math.sin(a)
    d.line((cx,cy,x,y),fill="#16110e",width=3)
    d.ellipse((cx-5,cy-5,cx+5,cy+5),fill="#32221b",outline="#f0d499",width=1)
strip("vu-needle.png",164,82,34,vu_needle)
def led(fr,i,n):
    d=ImageDraw.Draw(fr);w,h=fr.size
    d.rounded_rectangle((0,0,w-1,h-1),radius=3,fill="#14110e",outline="#b1a597",width=1)
    for j in range(12):
        y=h-4-(j+1)*(h-8)/12
        active=j<i
        clr=("#3bd75b" if j<7 else "#ffc322" if j<10 else "#ff492d") if active else "#342b1f"
        d.rounded_rectangle((3,y+1,w-4,y+(h-8)/12-1),radius=2,fill=clr)
strip("led-motion.png",20,154,13,led)
strip("led-short.png",20,112,13,led)
def filter_graph(fr,i,n,high):
    d=ImageDraw.Draw(fr);w,h=fr.size
    d.rounded_rectangle((0,0,w-1,h-1),radius=4,fill="#15110a",outline="#b1843b",width=1)
    for j in range(1,10):d.line((j*w/10,3,j*w/10,h-4),fill="#48320e")
    for j in range(1,5):d.line((3,j*h/5,w-4,j*h/5),fill="#48320e")
    fc=(i//4)/15;res=(i%4)/3;k=2-1.8*res
    pts=[]
    for x in range(3,w-3):
        t=(x-3)/(w-7)
        ratio=1000**(t-fc);den=math.sqrt((1-ratio*ratio)**2+(k*ratio)**2)
        mag=(ratio*ratio if high else 1)/max(.001,den)
        db=0 if i==64 else min(12,max(-38,20*math.log10(max(.0001,mag))))
        y=4+(12-db)/50*(h-9)
        pts.append((x,y))
    d.line(pts,fill="#ffd04b",width=3)
strip("hpf-motion.png",256,108,65,lambda f,i,n:filter_graph(f,i,n,True))
strip("lpf-motion.png",256,108,65,lambda f,i,n:filter_graph(f,i,n,False))
def wave(fr,i,n):
    d=ImageDraw.Draw(fr);w,h=fr.size;mid=h/2
    d.rectangle((0,0,w-1,h-1),fill="#120d06")
    d.line((0,mid,w,mid),fill="#63431a",width=1)
    amp=i/(n-1)*(mid-3)
    d.rectangle((2,mid-amp,w-3,mid+amp),fill="#fabc33")
strip("wave-column.png",20,42,24,wave)
def progress(fr,i,n):
    d=ImageDraw.Draw(fr);w,h=fr.size
    d.rectangle((0,0,w-1,h-1),fill="#3c2b13")
    x=round((w-3)*i/(n-1));d.rectangle((0,0,x,h-1),fill="#b7791d")
    d.rectangle((x,0,min(w-1,x+2),h-1),fill="#fff1ac")
strip("loop-progress.png",1200,5,61,progress)
print("Generated",len(list(out.glob("*.png"))),"original animation assets")

# Original two-frame amber UI indicator (unlit, lit).
def bpm_lamp(fr,i,n):
    d=ImageDraw.Draw(fr)
    d.ellipse((1,1,14,14),fill="#342410",outline="#805221",width=1)
    d.ellipse((3,3,12,12),fill="#ffc04a" if i else "#2a1b0a")
    if i:d.ellipse((5,4,8,7),fill="#fff4b2")
strip("bpm-lamp.png",16,16,2,bpm_lamp)

# Original printed sine — square pictograms, sized for the former DEPTH plate.
def waveform_label(fr,i,n):
    d=ImageDraw.Draw(fr)
    d.rectangle((0,0,fr.width,fr.height),fill="#e5d8d4")
    ink="#151210"
    pts=[(5+x,17-12*math.sin(2*math.pi*x/48)) for x in range(49)]
    d.line(pts,fill=ink,width=4,joint="curve")
    d.line((65,17,86,17),fill=ink,width=4)
    d.line([(98,29),(98,5),(121,5),(121,29),(145,29),(145,5)],fill=ink,width=4,joint="curve")
strip("trem-wave-symbols.png",157,34,1,waveform_label)

# A printed quarter note: filled oval head and stem, no flag.
def quarter_note(fr,i,n):
    d=ImageDraw.Draw(fr)
    d.rectangle((0,0,fr.width,fr.height),fill="#e5d8d4")
    ink="#151210"
    cx=fr.width//2
    d.ellipse((cx-10,19,cx+4,29),fill=ink)
    d.rectangle((cx+1,3,cx+4,25),fill=ink)
strip("quarter-note.png",100,34,1,quarter_note)
