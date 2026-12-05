import json,math,sys
import numpy as np
from PIL import Image,ImageDraw,ImageFont
R='C:/Users/Simon/Documents/Airport-Dynasty-Pro-Unreal/'
F=json.load(open(R+'Data/airfield.json',encoding='utf-8'))
ap=json.load(open(R+'Data/Sites/chablais/site.json',encoding='utf-8'))['airport']
rw=F['runway'];H=math.radians(ap['hdg']);mx,my=(rw['x0']+rw['x1'])/2,rw['y']
def en(X,Y): return X*math.sin(H)+Y*math.sin(H-math.pi/2), X*math.cos(H)+Y*math.cos(H-math.pi/2)
e0,n0=en(-mx,-my);lat0=ap['lat']+n0/111320.0;lon0=ap['lon']+e0/(111320.0*math.cos(math.radians(ap['lat'])))
L=6;z=L+10;n=1<<z;W,S=6.328125,46.07323062540836
x0t=int((W+180)/360*n);ysT=lambda la:(1-np.arcsinh(np.tan(np.radians(la)))/np.pi)/2*n;ynorth=int(round(float(ysT(46.8000594467873))))
X0,X1,Y0,Y1,MPP=-2700,2900,-1300,3300,1.5
gx=np.arange(X0,X1,MPP);gy=np.arange(Y0,Y1,MPP);GX,GY=np.meshgrid(gx,gy)
E,N=en(GX,GY);lat=lat0+N/111320.0;lon=lon0+E/(111320.0*math.cos(math.radians(lat0)))
px=(lon+180)/360*n*256;py=ysT(lat)*256
tx0,tx1=int(px.min()//256),int(px.max()//256);ty0,ty1=int(py.min()//256),int(py.max()//256)
mos=np.zeros(((ty1-ty0+1)*256,(tx1-tx0+1)*256,3),np.uint8)
for tx in range(tx0,tx1+1):
  for ty in range(ty0,ty1+1):
    p=f'F:/ADP-Terrain/chablais/imagery/{L}/{tx-x0t}/{ty-ynorth}.jpg'
    try: mos[(ty-ty0)*256:(ty-ty0+1)*256,(tx-tx0)*256:(tx-tx0+1)*256]=np.array(Image.open(p).convert('RGB'))
    except Exception: pass
ix=np.clip((px-tx0*256).astype(int),0,mos.shape[1]-1);iy=np.clip((py-ty0*256).astype(int),0,mos.shape[0]-1)
img=(mos[iy,ix]*0.62).astype(np.uint8)
im=Image.fromarray(img[::-1]) # y up on paper? keep plan y downwards = towards cargo
im=Image.fromarray(img)
d=ImageDraw.Draw(im,'RGBA')
P=lambda x,y:((x-X0)/MPP,(y-Y0)/MPP)
try: fb=ImageFont.truetype('arialbd.ttf',34);fs=ImageFont.truetype('arial.ttf',26)
except: fb=fs=ImageFont.load_default()
def rect(x0,y0,x1,y1,fill,out=None,w=2): d.rectangle([P(x0,y0),P(x1,y1)],fill=fill,outline=out,width=w)
def line(pts,col,w): d.line([P(*p) for p in pts],fill=col,width=max(1,int(w/MPP)))
def text(x,y,s,col=(255,255,255),f=None): d.text(P(x,y),s,fill=col,font=f or fs)
KEEP=(120,170,255,200);MOVE=(255,150,60,110);NEW=(80,230,120,230)
# current: runway 1
rect(rw['x0'],rw['y']-30,rw['x1'],rw['y']+30,(235,235,235,255))
text(rw['x0']+40,rw['y']-75,'RWY 15/33 (stays)  4,000 x 60 m',(255,255,255),fb)
for t in F['taxiways']:
  c=(255,210,60,230)
  ys=[p[1] for p in t['pts']]
  if min(ys)>=906 and t['id']!='B': c=(255,150,60,230)
  line(t['pts'],c,25)
for a in F['aprons']:
  rect(a['x0'],a['y0'],a['x1'],a['y1'],KEEP if a['id']=='APRON-T' else MOVE,(255,255,255),2)
c=F['cargoBuilding'];rect(c['x0'],c['y0'],c['x1'],c['y1'],(255,120,40,200),(255,255,255),2)
for h in F['hangars']: rect(h['x']-60,h['y'],h['x']+60,h['y']+70,(255,120,40,200),(255,255,255),2)
rect(190,1301,675,1445,MOVE,(255,255,255),1)
text(-600,1110,'CARGO, HANGARS + TRUCK COURT (today)',(255,190,120),fb)
text(-600,1150,'all of this moves (orange)',(255,190,120))
rect(-265,-30,570,82,(120,170,255,160),(255,255,255),2);text(-250,-90,'PASSENGER TERMINAL + APRON (stay)',(170,200,255),fb)
# proposal
SEP=int(sys.argv[2]);RX0=float(sys.argv[3]);RX1=float(sys.argv[4]);CDX=float(sys.argv[5]);OUT=sys.argv[1];y2=rw['y']+SEP;STRIP=140
rect(RX0-60,y2-STRIP,RX1+60,y2+STRIP,(80,230,120,40),(80,230,120,160),2)
rect(RX0,y2-30,RX1,y2+30,NEW)
text(RX0+40,y2-80,'NEW RWY 2: %s x 60 m, code F (A380 / 747-8)'%format(int(RX1-RX0),','),(140,255,170),fb)
yC=y2-180;line([[RX0+75,yC],[RX1-75,yC]],(140,255,170,230),25);text(RX0+300,yC-60,'new twy C (180 m from RWY 2)',(140,255,170))
yD=y2+180;line([[RX0+75,yD],[RX1-75,yD]],(140,255,170,230),25);text(RX0+300,yD+20,'new twy D',(140,255,170))
WL=float(sys.argv[10]) if len(sys.argv)>10 else max(RX0+20,-1899)
for xl in (WL,81,min(RX1-20,2061)): line([[xl,906],[xl,yC]],(140,255,170,200),25)
for xl in (RX0+20,81,min(RX1-20,2061)): line([[xl,yC],[xl,yD]],(140,255,170,200),25)
if len(sys.argv)>10: text(WL+30,(906+yC)/2,'new link (owner 12-05)',(140,255,170))
off=yD+85-1066  # cargo block moved: apron starts 85 m past twy D
for a in F['aprons']:
  if a['id']!='APRON-T': rect(a['x0']+CDX,a['y0']+off,a['x1']+CDX,a['y1']+off,(80,230,120,90),(140,255,170),2)
rect(c['x0']+CDX,c['y0']+off,c['x1']+CDX,c['y1']+off,(80,230,120,200),(255,255,255),2)
for h in F['hangars']: rect(h['x']-60+CDX,h['y']+off,h['x']+60+CDX,h['y']+70+off,(80,230,120,200),(255,255,255),2)
rect(190+CDX,1301+off,675+CDX,1445+off,(80,230,120,70),(140,255,170),1)
text(-600+CDX,1110+off,'CARGO + HANGARS (new place)',(140,255,170),fb)
# taxi routes to the moved cargo + hangar aprons: Q0/Q1/Q2 from twy D down to lane K (moved with the block)
for t in F['taxiways']:
  if t['id'] in ('Q0','Q1','Q2'):
    xq=t['pts'][0][0]+CDX;line([[xq,yD],[xq,1086+off]],(140,255,170,230),25);text(xq+20,yD+30,t['id'],(140,255,170))
  if t['id']=='K':
    line([[q[0]+CDX,q[1]+off] for q in t['pts']],(140,255,170,230),25)
text(650+CDX,1086+off-15,'lane K (cargo + hangar fronts)',(140,255,170))
text(1300,2050,'RHONE (stays where it is)',(120,200,255),fb)
# dimension
xd=2350;line([[xd,rw['y']],[xd,y2]],(255,255,255,255),4)
text(xd+25,(rw['y']+y2)/2-20,format(SEP,',')+' m',(255,255,255),fb);[text(xd+25,(rw['y']+y2)/2+20+30*i,t,(255,255,255)) for i,t in enumerate(sys.argv[6].split('|'))]
# legend panel
d.rectangle([0,0,1250,330],fill=(0,0,0,235))
d.text((25,20),'CHABLAIS AIRPORT - PARALLEL RUNWAY, '+sys.argv[7],fill=(255,255,255),font=fb)
L1=['Aerial photo: swisstopo SWISSIMAGE. Scale: 1 px = 1.5 m. Up = towards the terminal.',
    'White/blue: stays. Orange: moves. Green: new runway, taxiways, cargo + hangars.',
    sys.argv[8],sys.argv[9],
    'Code F (A380/747-8): 60 m runway, 280 m strip, taxiway 180 m from runway centre.']
for i,s in enumerate(L1): d.text((25,80+i*44),s,fill=(220,220,220),font=fs)
# scale bar
sx,sy=im.width-760,im.height-80;d.rectangle([sx-20,sy-50,im.width-20,im.height-20],fill=(0,0,0,220))
d.line([(sx,sy),(sx+1000/MPP,sy)],fill=(255,255,255),width=6);d.text((sx,sy-42),'0          500 m         1 km',fill=(255,255,255),font=fs)
im.save(OUT);print(im.size,'off',off,'cargo far edge y',1445+off)
