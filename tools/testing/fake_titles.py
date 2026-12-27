"""Writes invented 3DS titles into an emulator SD folder: fake_titles.py <sdmc>. Never point it at a real card."""
import os, struct, sys, colorsys
from PIL import Image, ImageDraw
if len(sys.argv) != 2: sys.exit(__doc__)
if os.path.realpath(sys.argv[1]).startswith('/Volumes/'): sys.exit('Recusado: isso parece um cartao de verdade.')
root = os.path.join(sys.argv[1], 'Nintendo 3DS', '0'*32, '0'*32, 'title')
def icon(size, hue, shape):
    S=8; rgb=lambda h,s,v: tuple(int(c*255) for c in colorsys.hsv_to_rgb(h,s,v))
    im=Image.new('RGB',(48*S,48*S),rgb(hue,.6,.45)); d=ImageDraw.Draw(im)
    d.polygon([(0,384),(384,384),(384,200),(0,300)],fill=rgb(hue,.65,.7))
    # assimetrico, para flagrar icone espelhado ou de cabeca para baixo
    if shape=='lua': d.ellipse([190,40,340,190],fill=rgb(hue,.15,1))
    if shape=='prisma': d.polygon([(130,40),(250,280),(30,280)],fill=rgb(hue,.2,1))
    if shape=='flor': [d.ellipse([200+a,60+b,280+a,140+b],fill=rgb(hue,.3,1)) for a,b in((0,0),(60,0),(0,60),(60,60))]
    im=im.resize((size,size),Image.LANCZOS); out=bytearray()
    for ty in range(0,size,8):
        for tx in range(0,size,8):
            for i in range(64):
                x=(i&1)|((i>>1)&2)|((i>>2)&4); y=((i>>1)&1)|((i>>2)&2)|((i>>3)&4)
                r,g,b=im.getpixel((tx+x,ty+y)); out+=struct.pack('<H',(r>>3)<<11|(g>>2)<<5|b>>3)
    return bytes(out)
def smdh(names,hue,shape):
    s=bytearray(0x36C0); s[:4]=b'SMDH'
    for lang,n in names.items(): e=n.encode('utf-16-le')[:128]; s[8+lang*0x200:8+lang*0x200+len(e)]=e
    s[0x2040:0x24C0]=icon(24,hue,shape); s[0x24C0:0x36C0]=icon(48,hue,shape); return bytes(s)
def install(tid,version,sm=None,code=b''):
    d=os.path.join(root,'%08x'%(tid>>32),'%08x'%(tid&0xffffffff),'content'); os.makedirs(d,exist_ok=True)
    ex=bytearray(0x200)
    if sm: ex[:16]=struct.pack('<8sII',b'icon',0,len(sm))
    ex+=sm or b''; ex+=bytes(-len(ex)%0x200)
    h=bytearray(0x200); h[0x100:0x104]=b'NCCH'; struct.pack_into('<I',h,0x104,1+len(ex)//0x200)
    struct.pack_into('<Q',h,0x108,tid); struct.pack_into('<Q',h,0x118,tid); h[0x150:0x150+len(code)]=code; h[0x18D]=3; h[0x18F]=4
    struct.pack_into('<II',h,0x1A0,1,len(ex)//0x200)
    open(d+'/00000000.app','wb').write(h+ex)
    b=bytearray(0x9C4); struct.pack_into('>Q',b,0x4C,tid); struct.pack_into('>HH',b,0x9C,version,1)
    open(d+'/00000000.tmd','wb').write(struct.pack('>I',0x10004)+bytes(0x13C)+b+struct.pack('>IHHQ32x',0,0,0,len(h+ex)))
install(0x0004000000F10100,1024,smdh({1:'Lunar Drift'},.62,'lua')); install(0x0004000E00F10100,2080); install(0x0004008C00F10100,16)
install(0x0004000000F10200,0,smdh({1:'Prism',9:'Prisma'},.45,'prisma'),b'CTR-P-ZZPE')
install(0x0004000200F10300,0,smdh({0:'花の庭'},.92,'flor'))
install(0x0004000000F10400,0)                      # sem nome nem icone
install(0x0004000E00F10900,16); install(0x0004001000F10500,0,smdh({1:'Sistema'},.1,'lua'))  # nao podem aparecer
