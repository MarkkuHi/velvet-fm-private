# Packs the pictures of Velvet FM for the FM-1: 32 (or 16) colours a set, raw deflate, each picture as the XOR with its parent
import re,json,zlib,zopfli.zlib,base64,io,glob,sys,numpy as np,cv2
from PIL import Image,ImageFont,ImageDraw
V='/home/claude/v/';OUT='/home/claude/fw/velvet-fm/src/art_data.h'
cv2.setRNGSeed(7)
def J(f):return open(V+f).read()
def sheet(f,key):
    m=re.search(r'\b'+key+r'\s*:\s*"data:image/webp;base64,([^"]+)"',J(f));return np.array(Image.open(io.BytesIO(base64.b64decode(m[1]))).convert('RGB'))
def tl(im,w,h,n=None):
    a=im.shape[1]//w;n=n or a*(im.shape[0]//h);return [im[(i//a)*h:(i//a)*h+h,(i%a)*w:(i%a)*w+w] for i in range(n)]
def at(f):return json.loads(re.search(r'\w+AT=(\{.*?\})',J(f))[1])
def put(b,p,x,y):b=b.copy();b[y:y+p.shape[0],x:x+p.shape[1]]=p;return b
def dn(t,s=160):return cv2.resize(t,(s,s),interpolation=cv2.INTER_AREA)
blob=bytearray();sets=[];frames=[];report={}
M=np.array([[.299,.587,.114],[-.27,-.53,.80],[.80,-.67,-.13]],np.float32);MI=np.linalg.inv(M)# light, blue, red: colour counts for more than light
def pal(ts,k):
    px=np.concatenate([t.reshape(-1,3) for t in ts]);rs=np.random.RandomState(1);s=px[rs.randint(0,len(px),60000)].astype(np.float32)@M.T.astype(np.float32);s=np.ascontiguousarray(s,np.float32)
    c=cv2.kmeans(s,k,None,(3,30,.3),2,cv2.KMEANS_PP_CENTERS)[2];c=np.clip(c@MI.T,0,255);return c[np.argsort(c.sum(1))].round().astype(np.int32)
def idx(t,c):
    p=t.reshape(-1,3).astype(np.float32)@M.T;d=((p[:,None]-(c.astype(np.float32)@M.T)[None])**2).sum(2);return d.argmin(1).astype(np.uint8).reshape(t.shape[:2])
def pack(b):
    z=zopfli.zlib.compress(bytes(b),numiterations=15);r=z[2:-4];o=len(blob);blob.extend(r);return o,len(r)
def add(name,ts,k,x=0,y=0,parents=None):
    c=pal(ts,k);I=[idx(t,c) for t in ts];f0=len(frames);h,w=I[0].shape;tot=0
    for i,a in enumerate(I):
        p=parents[i] if parents else i-1
        if p>=0:
            n=len(blob);o1,l1=pack((a^I[p]).tobytes())
            o,l=o1,l1
        else:o,l=pack(a.tobytes())
        frames.append((o,p));tot+=l
    sets.append((name,w,h,x,y,len(c),f0,len(I),c));report[name]=(len(I),w,h,tot)
def bbox(ts,th=9):
    m=np.zeros(ts[0].shape[:2],bool)
    for t in ts[1:]:m|=np.abs(t.astype(int)-ts[0]).max(2)>th
    y,x=np.where(m);return x.min(),y.min(),x.max()+1,y.max()+1
T17=list(range(0,49,2));LID=[50,52,54,56,58,60];LIDP=[0,1,3,4,6,24]# lids stand on turns 0 3 6 9 12 48
def head(name,hs,x,y,ex,k=32):# 25 turns, six shut lids, extra looks that stand on turn 24
    add(name,[hs[i] for i in T17+LID+ex],k,x,y,[-1]+list(range(24))+LIDP+[24]*len(ex))
# the man
m=tl(sheet('man-art.js','close'),160,160,66);x0,y0,x1,y1=30,0,118,98
add('MAN_BODY',[m[0]],32);head('MAN_HEAD',[t[y0:y1,x0:x1] for t in m],x0,y0,[62,64,65])
s=[dn(t) for t in tl(sheet('man-art.js','stage'),240,240,20)];add('MAN_STAGE',[s[i] for i in(0,1,5,9,13,17)],24,0,0,[-1,-1,1,2,3,4]);add('MAN_END',[s[18],s[19]],24,0,0,[-1,-1])
# the waitress
f='waitress-art.js';A=at(f);b=sheet(f,'body');add('WAIT_BODY',[b],32);hs=tl(sheet(f,'head'),*A['head'][2:4]);head('WAIT_HEAD',hs,A['head'][0],A['head'][1],[62,64,65])
S=tl(sheet(f,'stage'),240,240,10);nh=tl(sheet(f,'nhead'),*A['nhead'][2:4],17);ar=tl(sheet(f,'arm'),*A['arm'][2:4],6)
near=put(put(S[1],nh[0],*A['nhead'][:2]),ar[0],*A['arm'][:2])
add('WAIT_STAGE',[dn(t) for t in[S[0],near]+S[2:10]],22,0,0,[-1,-1,-1,2,3,4,5,6,-1,8])
q=[dn(put(near,nh[i],*A['nhead'][:2])) for i in(0,4,8,12,16)];a,bb,c,d=bbox(q);add('WAIT_NHEAD',[t[bb:d,a:c] for t in q],16,a,bb)
q=[dn(put(near,t,*A['arm'][:2])) for t in ar];a,bb,c,d=bbox(q);add('WAIT_ARM',[t[bb:d,a:c] for t in q],16,a,bb)
# the singer
f='understudy-art.js';A=at(f);add('SING_BODY',[sheet(f,'body')],32);hs=tl(sheet(f,'head'),*A['head'][2:4],61);head('SING_HEAD',hs,A['head'][0],A['head'][1],[])
mo=tl(sheet(f,'mouth'),*A['mouth'][2:4],32);add('SING_MOUTH',mo,32,A['mouth'][0],A['mouth'][1],[-1 if i%4==0 else i-1 for i in range(32)])
S=tl(sheet(f,'stage'),240,240,4);fh=tl(sheet(f,'fhead'),*A['fhead'][2:4],9)
q=[dn(put(S[0],fh[i],*A['fhead'][:2])) for i in(0,2,4,6,8)];add('SING_STAGE',q+[dn(t) for t in S[1:]],22,0,0,[-1,0,1,2,3,-1,-1,-1])
fl=sheet(f,'floor');add('SING_FLOOR',[cv2.resize(fl,(300,120),interpolation=cv2.INTER_AREA)],16)
# the porter
f='porter-art.js';A=at(f);add('PORT_BODY',[sheet(f,'body')],32);hs=tl(sheet(f,'head'),*A['head'][2:4],66);head('PORT_HEAD',hs,A['head'][0],A['head'][1],[61,63,65])
ar=tl(sheet(f,'arm'),*A['arm'][2:4],20);add('PORT_ARM',ar[1::2],32,A['arm'][0],A['arm'][1])
add('PORT_SWING',tl(sheet(f,'swing'),*A['swing'][2:4],7),16,A['swing'][0],A['swing'][1])
S=tl(sheet(f,'stage'),240,240,3);fh=tl(sheet(f,'fhead'),*A['fhead'][2:4],9);q=[dn(put(S[0],fh[i],*A['fhead'][:2])) for i in(0,2,4,6,8)]
add('PORT_STAGE',q+[dn(t) for t in S[1:]],16,0,0,[-1,0,1,2,3,-1,-1])
# the two landings the lift passes, seen straight out from the lift
land=sheet(f,'land')
def look(n):
    im=np.zeros((160,160,3),np.uint8);h=n*3.15+1.5;back=1.55
    for y in range(160):
        for x in range(160):
            dx=(x-80)/118;dz=(78-y)/118;X=dx*back;q=h+dz*back-n*3.15
            if abs(X)>.8 or q>2.42 or q<0:continue
            tb=1.7;ts=(1.3-abs(X))/abs(dx) if dx else 99;tv=q/-dz if dz<0 else (2.7-q)/dz if dz>0 else 99;mm=min(tb,ts,tv);R=(2-n)*162
            if mm==tb:u=(X+dx*tb+1.3)*60;v=(2.7-(q+dz*tb))*60
            elif mm==tv:u=(X+dx*tv+1.3)*60+156+(0 if dz<0 else 156);v=(1.7-tv)*60 if dz<0 else tv*60
            else:u=468+ts*60 if dx<0 else 570+(1.7-ts)*60;v=(2.7-(q+dz*ts))*60
            v=max(0,min(v,100.9 if mm==tv else 160.9));im[y,x]=land[min(int(v)+R,land.shape[0]-1),min(int(u),land.shape[1]-1)]
    return im
add('PORT_LAND',[look(2),look(1)],16,0,0,[-1,-1])
# the walkers: colour 0 is nothing
w=re.findall(r'data:image/webp;base64,([A-Za-z0-9+/=]+)',J('walk-art.js'));f_=len(sets)
for n,d in enumerate(w):
    a=np.array(Image.open(io.BytesIO(base64.b64decode(d))).convert('RGBA'));ts=tl(a,80,80);op=np.concatenate([t[t[:,:,3]>127][:,:3] for t in ts])
    c=pal([op.reshape(-1,1,3)],15);I=[np.where(t[:,:,3]>127,idx(t[:,:,:3],c)+1,0).astype(np.uint8) for t in ts]
    al=np.max([i>0 for i in I],0);ys,xs=np.where(al);xa,xb,ya,yb=xs.min(),xs.max()+1,ys.min(),ys.max()+1;I=[i[ya:yb,xa:xb] for i in I];f0=len(frames);tot=0
    for i,q in enumerate(I):
        p=-1 if i in(0,6) else i-1;o,l=pack((q^I[p]).tobytes() if p>=0 else q.tobytes());frames.append((o,p));tot+=l
    c=np.concatenate([[[0,0,0]],c]);sets.append(('WALK%d'%n,xb-xa,yb-ya,xa-40,ya-77,16,f0,len(I),c));report['WALK%d'%n]=(len(I),xb-xa,yb-ya,tot)
# eight places, whole maps of 256 x 160
js=J('art.js');N=re.findall(r'"n":"([^"]*)","p":"([0-9a-f]*)"',js);D=re.findall(r'"d":"([A-Za-z0-9+/=]+)"',js);AA=[json.loads(x) for x in re.findall(r'"a":(\{.*?\}),"d"',js)];LL=[json.loads(x) for x in re.findall(r'"l":(\[.*?\]),"a"',js)]
PL=[0,1,4,7,9,11,13,15];lamps=[];plc=[]
info=re.search(r'const INFO=(\[.*?\]);',J('scenes.js'),re.S)[1];info=re.findall(r"\[(?:'([^']*)'|\"([^\"]*)\"),'([^']*)'\]",info)
for k in PL:
    a=np.array(Image.open(io.BytesIO(base64.b64decode(D[k]))).convert('RGB'))[:,:,0];o,l=pack(a.tobytes());p=N[k][1];c=np.array([[int(p[i+j:i+j+2],16) for j in(0,2,4)] for i in range(0,len(p),6)]);c=np.concatenate([c,np.zeros((64-len(c),3),int)])
    sets.append(('PLACE%d'%k,256,160,0,0,64,len(frames),1,c));frames.append((o,-1));report['PLACE%d'%k]=(1,256,160,l)
    plc.append((k,len(lamps),len(LL[k])));
    for x,y,r,h,s,g in LL[k]:lamps.append((int(x),int(y),int(r),int(h[1:3],16),int(h[3:5],16),int(h[5:7],16),int(round(s*64)),int(g)))
# the letters: Barlow Condensed (SIL Open Font License 1.1), four levels of grey
from fontTools.ttLib import TTFont
F=[]
for nm,size,wt,chars in(('F_S',13,600,range(32,127)),('F_M',18,700,range(32,127)),('F_L',36,700,range(32,127))):
    t=TTFont('/home/claude/fw/package/files/barlow-condensed-latin-%d-normal.woff2'%wt);t.flavor=None;p='/tmp/%s.ttf'%nm;t.save(p);f=ImageFont.truetype(p,size);asc,des=f.getmetrics();top=asc-int(size*.74);H=int(size*1.0)+1;g=[];data=bytearray()
    for ch in chars:
        c=chr(ch);adv=max(1,round(f.getlength(c)));W=adv+2;im=Image.new('L',(W,H),0);ImageDraw.Draw(im).text((1,-top),c,font=f,fill=255);a=(np.array(im).astype(int)*3+127)//255;o=len(data);bits=a.ravel();bits=np.concatenate([bits,np.zeros(-len(bits)%4,int)]).reshape(-1,4)
        data.extend((bits[:,0]|bits[:,1]<<2|bits[:,2]<<4|bits[:,3]<<6).astype(np.uint8).tobytes());g.append((o,adv))
    F.append((nm,H,g,data))
def arr(t,n,v,per=40):return'static const %s %s[%d] = {\n'%(t,n,len(v))+''.join(','.join(map(str,v[i:i+per]))+',\n' for i in range(0,len(v),per))+'};\n'
with open(OUT,'w') as o:
    o.write('/* Made by tools/assets.py from the web version of Velvet FM. Pictures: modelled and rendered for it. Letters: Barlow Condensed,\n * Copyright 2017 The Barlow Project Authors, SIL Open Font License 1.1 */\n')
    o.write('enum {'+','.join('S_'+s[0] for s in sets)+',S_COUNT};\n');cols=[];rows=[]
    for n,wd,h,x,y,k,f0,nf,c in sets:rows.append('{%d,%d,%d,%d,%d,%d,%d,%d}'%(wd,h,x,y,k,nf,f0,len(cols)//3));cols+=[int(v) for v in c.ravel()]
    o.write('typedef struct { int16_t w, h, x, y; uint8_t colors, frames; uint16_t first, pal; } set_t;\nstatic const set_t SETS[] = {\n'+',\n'.join(rows)+'};\n');o.write(arr('uint8_t','PALETTE',cols))
    o.write(arr('uint32_t','FRAME_AT',[f[0] for f in frames]));o.write(arr('int8_t','FRAME_UP',[f[1] for f in frames]))
    o.write('typedef struct { uint8_t x, y, r, cr, cg, cb, s, group; } lamp_t;\nstatic const lamp_t LAMPS[] = {'+','.join('{%d,%d,%d,%d,%d,%d,%d,%d}'%l for l in lamps)+'};\n')
    o.write('typedef struct { const char *name, *where; uint8_t id, lamp, lamps; } place_t;\nstatic const place_t PLACES[] = {'+','.join('{"%s","%s",%d,%d,%d}'%((info[k][0] or info[k][1]),info[k][2],k,a,b) for k,a,b in plc)+'};\n')
    for nm,H,g,d in F:o.write(arr('uint16_t',nm+'_AT',[a for a,_ in g]));o.write(arr('uint8_t',nm+'_ADV',[a for _,a in g]));o.write(arr('uint8_t',nm+'_BITS',list(d)));o.write('#define %s_H %d\n'%(nm,H))
    o.write(arr('uint8_t','ART',list(blob),64))
for k,v in report.items():print(k,v)
print('art KiB',len(blob)//1024,'fonts',[len(f[3]) for f in F])
