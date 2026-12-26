# Catedral gótica de pedra: nave com arcadas, clerestório, abóbada de nervuras, vitrais e sol da manhã.
import sys; sys.dont_write_bytecode=True
from rlib import *
from rlib import _m
sc=start(7); W,L,H=28.0,60.0,20.0; eye=camera(W,L,H,.45); rnd=random.random
c1,c2,mo=(.40,.315,.22),(.28,.225,.165),(.20,.165,.125)
par=mark(stone('cantaria',c1,c2,mo,.95,.42,.010,rough=.82,wob=.02,dirty=.45),'R'); pil=stone('pilar',(.47,.385,.285),(.38,.31,.23),mo,1.3,.55,.008,rough=.75,wob=.01,dirty=.35); mold=plaster('moldura',(.47,.39,.29),.4,.8,.8,1.5)
abob=mark(stone('abobada',(.52,.47,.385),(.46,.415,.34),(.36,.33,.28),.60,.30,.006,'xy',.85,.01,.6,.45),'B')
piso=mark(ladrilho('marmore',(.50,.465,.40),(.050,.048,.047),(.10,.09,.08),.70,None,.004,rough=.16,checker=True,vein=.7),'G')
lat=latao(); ferro=mat('ferro',(.022,.020,.018),.5,.8); mad=wood('banco',(.055,.022,.009),(.17,.075,.030),.30,1.2,0,.5); k=preto()
xa,xb=7.2,W-7.2; B=6.0; YB=-39.0; SP,RI=12.6,7.1   # arcadas, vão entre pilares, nascença e subida da abóbada
def perf(t,p=.55):                                  # arco ogival normalizado: 1 no topo, 0 na nascença
    R=1+p; return math.sqrt(max(0,R*R-(abs(t)+p)**2))/math.sqrt(R*R-p*p)
# piso, degraus e paredes externas com janelas
box((-1,YB,-.3),(W+1,1,0),piso,0)
cores=((.03,.09,.55),(.62,.03,.03),(.02,.20,.62),(.85,.55,.06),(.03,.32,.14),(.40,.04,.38),(.05,.35,.70),(.80,.20,.03),(.75,.70,.50))
vt=vitral('vitral',cores,4.2,.9); vr=vitral('rosa',cores,3.4,1.5); claro=vitral('grisalha',((.75,.62,.40),(.80,.72,.55),(.55,.20,.05),(.70,.66,.58),(.20,.30,.60),(.85,.70,.35)),4.2,.8)
def caixilho(o,plane,cx,z0,w,sp,pt):                # montantes e travessas de pedra, com barras de ferro
    n=2 if w<2.6 else 3; ax=lambda a,z,d=0:((o[0]+d,a,z) if plane=='yz' else (a,o[1]+d,z)); top=sp+w/2*math.sqrt((1+pt)**2-pt**2)
    for i in range(1,n): a=cx-w/2+i*w/n; tubo([ax(a,z0),ax(a,sp+.05)],.055,mold,smooth=False,res=6)
    for i in range(n): a=cx-w/2+(i+.5)*w/n; tubo([ax(p,q) for p,q in arch(a,sp-.2,w/n,sp,.8)[2:]],.05,mold,smooth=False)
    tubo([ax(p,q) for p,q in ring(cx,sp+w*.52,w*.20,24)],.055,mold,True,False); tubo([ax(p,q) for p,q in arch(cx,z0,w,sp,pt)],.10,mold,True,False)
    z=z0+.55
    while z<sp: tubo([ax(cx-w/2,z),ax(cx+w/2,z)],.012,ferro,smooth=False); z+=.55
def janela(plane,o,cx,z0,w,sp,pt,m): plate(arch(cx,z0,w,sp,pt),[],.01,m,o,plane); caixilho(o,plane,cx,z0,w,sp,pt)
bays=[-B*(i+.5) for i in range(6)]
for x,s in ((0,1),(W,-1)):
    plate(rect(YB,0,.5,10.5),[arch(y,2.6,2.3,5.9,.8) for y in bays],1.0,par,(x-s*.5,0,0),'yz')
    for y in bays: janela('yz',(x-s*.55,0,0),y,2.6,2.3,5.9,.8,vt)
    for y in [-B*i for i in range(7)]: cyl((x,y,0),(x,y,6.2),.32,pil,n=24); torno([(.42,0),(.42,.25),(.34,.40),(.32,.42)],mold,(x,y,0),32); torno([(.32,0),(.36,.10),(.46,.30),(.50,.34),(.50,.42)],mold,(x,y,5.9),32)
    box((x-.18,YB,2.15),(x+.18,0,2.35),mold,.03); box((x-.30,YB,0),(x+.30,0,.45),mold,.04)
# paredes da nave: arcada, trifório e clerestório
for x,s in ((xa,1),(xb,-1)):
    hol=[]
    for y in bays:
        hol+=[arch(y,-.5,4.3,5.6,.62,20),arch(y,13.1,2.7,15.6,.7)]
        hol+=[arch(y+q*.95,10.3,.62,11.2,.6,8) for q in (-1.5,-.5,.5,1.5)]
    plate(rect(YB,0,.5,H+.3),hol,1.05,par,(x-s*.25,0,0),'yz')
    box((x-s*1.4-.3,YB,9.9),(x-s*1.4+.3,0,12.2),par,0) # fundo do trifório
    for y in bays:
        janela('yz',(x-s*.45,0,0),y,13.1,2.7,15.6,.7,claro if s>0 else vt)
        for r_,d in ((.13,.28),(.10,.05)): tubo([(x+s*d,p,q) for p,q in arch(y,0,4.3-(.28-d)*1.6,5.6,.62,20)[2:]],r_,mold,smooth=False,res=8)
        for q in (-1.5,-.5,.5,1.5): tubo([(x+s*.28,p,z) for p,z in arch(y+q*.95,10.3,.70,11.2,.6,8)[2:]],.05,mold,smooth=False)
        for q in (-1,0,1): cyl((x+s*.22,y+q*.95,10.3),(x+s*.22,y+q*.95,11.25),.06,mold,n=16)
    for z,r_ in ((9.65,.13),(12.35,.16)): box((x+s*.20,YB,z-r_),(x+s*(.30+r_),0,z+r_),mold,.05)
# pilares em feixe, com colunelos que sobem até a abóbada
def pilar():
    P=[cyl((0,0,.7),(0,0,5.6),.56,pil,n=40)]
    P.append(torno([(1.0,0),(1.0,.30),(.94,.34),(.92,.52),(.80,.56),(.82,.64),(.74,.74),(.70,.76)],mold,n=8)); P[-1].rotation_euler=(0,0,math.pi/8)
    for i in range(8): a=i*math.pi/4; u,v=.60*math.cos(a),.60*math.sin(a); P+=[cyl((u,v,.7),(u,v,5.35),.13,pil,n=20),torno([(.13,0),(.20,.03),(.21,.08),(.17,.12),(.13,.16)],mold,(u,v,.70),20),torno([(.13,0),(.17,.03),(.14,.06),(.17,.22),(.25,.40),(.27,.44)],mold,(u,v,5.10),20)]
    from mathutils import noise
    for j in range(2):                               # folhas do capitel
        for i in range(16): a=(i+j*.5)*math.pi/8; r_=.74+.06*j; P.append(ball((r_*math.cos(a),r_*math.sin(a),5.24+j*.16),.10,mold,8,(.7,.7,1.2)))
    P.append(torno([(.72,0),(.98,.10),(1.0,.14),(1.0,.30),(.94,.34)],mold,(0,0,5.42),8)); P[-1].rotation_euler=(0,0,math.pi/8)
    return join(P)
base=pilar(); base.location=(xa,0,0)
for i in range(7):
    for x,s in ((xa,1),(xb,-1)):
        if i or x!=xa: copy(base,(x,-B*i,0),(0,0,0))
        for q,r_ in ((-.24,.10),(0,.16),(.24,.10)):
            y=-B*i+q; cyl((x+s*.40,y,5.7),(x+s*.40,y,SP),r_,pil,n=20); torno([(r_,0),(r_*1.4,.05),(r_*1.1,.12),(r_*1.6,.42),(r_*1.8,.5)],mold,(x+s*.40,y,SP-.5),20)
        box((x-.45,-B*i-.45,SP-.02),(x+.55 if s>0 else x+.45,-B*i+.45,SP+.12),mold,.04)
# abóbadas da nave e das naves laterais
def abobada(x0,x1,y0,sp,ri,t=.17):
    xm,ym,hx,hy=(x0+x1)/2,y0-B/2,(x1-x0)/2,B/2
    grid(lambda u,v:(x0+(x1-x0)*u,y0-B*v,sp+ri*max(perf(2*u-1),perf(2*v-1))),48,36,abob)
    for s in (-1,1): tubo([(xm+hx*q/20,ym+s*hy*q/20,sp+ri*perf(q/20)-.03) for q in range(-20,21)],t,mold,smooth=False,res=8)
    tubo([(xm+hx*q/20,y0,sp+ri*perf(q/20)-.04) for q in range(-20,21)],t*1.5,mold,smooth=False,res=8)
    tubo([(xm,ym+hy*q/10,sp+ri-.02) for q in range(-10,11)],t*.7,mold,smooth=False); torno([(0,0),(.35,.03),(.42,.12),(.38,.25),(.3,.3)],mold,(xm,ym,sp+ri-.32),24)
    for x in (x0,x1): tubo([(x,ym+hy*q/16,sp+ri*perf(q/16)-.02) for q in range(-16,17)],t*.7,mold,smooth=False)
for i in range(6):
    abobada(xa+.25,xb-.25,-B*i,SP,RI)
    for a,b in ((0,xa-.4),(xb+.4,W)): abobada(a,b,-B*i,5.9,3.7,.13)
box((xa-.7,YB,H+.2),(xb+.7,1,H+.5),k,0); [box((a,YB,10.9),(b,1,11.1),k,0) for a,b in ((-1,xa-1.6),(xb+1.6,W+1))]
# parede do altar: cinco lancetas e rosácea
lan=[(W/2+q*2.15,4.9 if abs(q)>1 else 5.6 if q else 6.3) for q in (-2,-1,0,1,2)]
rz=(W/2,14.2,3.15)
plate(rect(-.5,0,W+.5,H+.3),[arch(x,3.3,1.45,3.3+h*.8,.9) for x,h in lan]+[ring(*rz,64)]+[arch(x,2.8,2.0,6.0,.8) for x in (3.6,W-3.6)],1.0,par,(0,.5,0))
for x,h in lan: plate(arch(x,3.3,1.45,3.3+h*.8,.9),[],.01,vt,(0,.55,0)); tubo([(a,-.02,b) for a,b in arch(x,3.3,1.55,3.3+h*.8,.9)],.11,mold,True,False); [tubo([(x-.7,.5,z),(x+.7,.5,z)],.014,ferro,smooth=False) for z in [3.8+.5*i for i in range(9)]]; tubo([(x,.5,3.3),(x,.5,3.3+h*.8+1)],.02,ferro,smooth=False)
for x in (3.6,W-3.6): janela('xz',(0,.55,0),x,2.8,2.0,6.0,.8,vt)
plate(ring(*rz,64),[],.01,vr,(0,.62,0))
hol=[ring(rz[0],rz[1],.42,24)]
for i in range(12):
    a=(i+.5)*math.pi/6; ca,sa=math.cos(a),math.sin(a); loc=lambda r_,t:(rz[0]+r_*ca-t*sa,rz[1]+r_*sa+t*ca)
    hol.append([loc(.62,-.09),loc(1.5,-.30)]+[loc(1.62+.34*math.sin(q*math.pi/8),-.34*math.cos(q*math.pi/8)) for q in range(9)]+[loc(1.5,.30),loc(.62,.09)])
    b=i*math.pi/6; hol.append(ring(rz[0]+2.42*math.cos(b),rz[1]+2.42*math.sin(b),.40,20)); hol.append(ring(rz[0]+2.62*math.cos(a),rz[1]+2.62*math.sin(a),.28,16))
plate(ring(*rz,64),hol,.34,mold,(0,.30,0),bv=.04)
for r_,t,y in ((3.25,.20,-.03),(3.6,.10,-.02),(2.0,.05,.13),(.52,.05,.13)): tubo([(a,y,b) for a,b in ring(rz[0],rz[1],r_,64)],t,mold,True,False,8)
box((0,-.18,2.9),(W,.0,3.1),mold,.05); box((xa,-.25,10.3),(xb,0,10.55),mold,.06)
# presbitério: degraus, altar com toalha, retábulo, cruz, castiçais
marb=ladrilho('marmore altar',(.58,.54,.47),(.54,.50,.43),(.30,.27,.24),1.4,None,.004,rough=.2,vein=.6)
for i in range(4): box((xa+1.0+i*.0,-7.2+i*.42,i*.16),(xb-1.0,0,(i+1)*.16),marb,.012)
z0=.64; al=ladrilho('pedra altar',(.62,.57,.48),(.6,.55,.46),(.4,.36,.3),2,None,.002,'xz',.3,vein=.8)
box((W/2-1.7,-3.9,z0),(W/2+1.7,-2.9,z0+.92),al,.02); box((W/2-1.9,-4.05,z0+.92),(W/2+1.9,-2.75,z0+1.04),al,.02)
for i in range(5): plate(arch(W/2-1.3+i*.65,z0+.14,.46,z0+.52,.6),[],.05,mold,(0,-3.92,0)); tubo([(a,-3.95,b) for a,b in arch(W/2-1.3+i*.65,z0+.14,.46,z0+.52,.6)],.022,lat,True,False)
lin=fabric('linho',(.72,.70,.64),300); grid(lambda u,v:(W/2-1.0+2.0*u,-4.065-.012*math.sin(u*40)*max(0,v-.3),z0+1.05-.42*v),60,10,lin); box((W/2-1.0,-4.06,z0+1.042),(W/2+1.0,-2.75,z0+1.05),lin,0)
our=mat('dourado',(.72,.47,.16),.30,1); g=G(our); g.out(Normal=g.bump(g('TexNoise',Vector=g.pos(),Scale=22,Detail=6),.6,.02),Roughness=g.range(g('TexNoise',Vector=g.pos(),Scale=5,Detail=6),.3,.7,.2,.5))
rt=lambda cx,w,z,sp:arch(cx,z,w,sp,.9)               # retábulo dourado com nichos
for i,(w,sp) in enumerate(((.95,2.3),(.95,2.7),(1.15,3.05),(.95,2.7),(.95,2.3))):
    cx=W/2+(i-2)*1.12; plate(rt(cx,w+.16,z0,sp),[rt(cx,w-.18,z0+.75,sp-.05)],.30,our,(0,-.95,0),bv=.02); plate(rt(cx,w,z0+.7,sp),[],.02,mat('nicho',(.10,.02,.02),.6),(0,-.82,0)); torno([(.05,0),(.03,.1),(.06,.2),(0,.55)],our,(cx,-.95,sp+.75),12)
    torno([(.15,0),(.17,.03),(.13,.10),(.15,.35),(.12,.62),(.14,.78),(.075,.86),(.085,.93),(.082,1.02),(.05,1.09),(0,1.11)],our,(cx,-.92,z0+.86),24,(1,.7,1))
box((W/2-2.95,-1.15,z0),(W/2+2.95,-.7,z0+.7),our,.03)
def cast(x,y,z,h): torno([(.12,0),(.12,.02),(.05,.05),(.025,.10),(.035,h*.4),(.02,h*.5),(.03,h*.85),(.07,h*.95),(.075,h)],lat,(x,y,z),24); vela(x,y,z+h,.32+.12*rnd())
for q in (-1.6,-1.2,-.85,.85,1.2,1.6): cast(W/2+q,-3.0,z0+1.05,.45)
for q in (-2.7,2.7): cast(W/2+q,-4.3,z0,1.35)
box((W/2-.035,-3.0,z0+1.05),(W/2+.035,-2.95,z0+2.35),lat,.006); box((W/2-.36,-3.0,z0+1.88),(W/2+.36,-2.95,z0+1.95),lat,.006); torno([(.16,0),(.14,.05),(.06,.10),(.04,.16)],lat,(W/2,-2.975,z0+1.05),24)
# ambão, cadeiras do coro
box((W/2+3.3,-5.2,z0-.16),(W/2+3.9,-4.7,z0+.95),mad,.02); box((W/2+3.2,-5.4,z0+.98),(W/2+4.0,-4.7,z0+1.03),mad,.01,(.35,0,0))
for s in (-1,1):
    for i in range(6): x=W/2+s*5.0; y=-6.0+i*.78; box((x-.3,y,z0-.1),(x+.3,y+.72,z0+.42),mad,.015); box((x+s*.25,y,z0),(x+s*.33,y+.74,z0+1.7),mad,.02); box((x-.28,y+.72,z0),(x+.33,y+.78,z0+1.0),mad,.015); plate(arch(y+.37,z0+1.0,.6,z0+1.3,.5),[],.03,mad,(x+s*.22,0,0),'yz',.008)
# bancos (madeira) dos dois lados, corredor central livre
liv=[mat('livro%d'%i,c_,.6) for i,c_ in enumerate(((.12,.018,.014),(.020,.028,.052),(.080,.042,.020)))]
bl=[banco_igreja(4.35,mad,.96,livros=liv) for _ in range(3)]
for o in bl: o.location=(0,50,-50)
n=0
for i in range(24):
    y=-9.0-i*1.02
    for x in (W/2-1.75-4.35,W/2+1.75): copy(bl[int(rnd()*3)],(x+rnd()*.03,y+rnd()*.03,0),(0,0,(rnd()-.5)*.008))
for o in bl: bpy.data.objects.remove(o)
for s in (-1,1):                                     # arranjos de velas nas naves laterais
    x=W/2+s*(W/2-1.6); y=-12.4
    box((x-.6,y-.25,.75),(x+.6,y+.25,.80),ferro,.005); [cyl((x+a,y+b,0),(x+a,y+b,.75),.018,ferro,n=8) for a in (-.55,.55) for b in (-.2,.2)]
    for i in range(16): vela(x-.52+(i%8)*.15,y-.12+(i//8)*.22,.80+(i//8)*.06,.05+.12*rnd(),.018)
    luz((x,y-.1,1.25),14,(1,.58,.24),.12)
# lustres de ferro em coroa, com correntes
def lustre(x,y,z,R=1.05):
    P=[torno([(R-.02,-.05),(R+.02,-.05),(R+.02,.05),(R-.02,.05),(R-.02,-.05)],ferro),torno([(R*.5-.015,.30),(R*.5+.015,.30),(R*.5+.015,.36),(R*.5-.015,.36),(R*.5-.015,.30)],ferro)]; bul=_m('bulbo',lambda:mat('bulbo',emit=(1,.66,.30),es=38)); cr=_m('cera2',lambda:mat('cera2',(.72,.66,.5),.5))
    for i in range(6): a=i*math.pi/3; P.append(cyl((R*math.cos(a),R*math.sin(a),.03),(0,0,1.15),.012,ferro,n=8)); P.append(cyl((R*math.cos(a),R*math.sin(a),0),(R*math.cos(a+math.pi),R*math.sin(a+math.pi),0),.012,ferro,n=8))
    for i in range(12): a=(i+.5)*math.pi/6; u,v=R*math.cos(a),R*math.sin(a); P+=[torno([(.02,0),(.07,.02),(.075,.04)],ferro,(u,v,.05),16),cyl((u,v,.06),(u,v,.24),.019,cr,n=14),ball((u,v,.275),.017,bul,10,(1,1,2.0))]
    for i in range(30):                              # corrente
        t=tubo([(.032*math.cos(a),0,.058*math.sin(a)) for a in [q*math.pi/5 for q in range(10)]],.007,ferro,True); t.location=(0,0,1.2+i*.092); t.rotation_euler=(0,0,(i%2)*math.pi/2); P.append(t)
    P.append(cyl((0,0,3.9),(0,0,13),.010,ferro,n=6)); o=join(P); o.location=(x,y,z); o.rotation_euler=(0,0,rnd()); luz((x,y,z+.28),120,(1,.68,.36),.5)
for y in (-9.0,-17.5): lustre(W/2-4.1,y,6.4); lustre(W/2+4.1,y,6.4)
# cruz processional e flores
folh=mat('folha',(.05,.10,.03),.6); flo=[mat('flor%d'%i,c_,.6) for i,c_ in enumerate(((.80,.76,.68),(.70,.55,.50),(.72,.62,.30)))]
for q in (-3.6,3.6):
    P=[torno([(.16,0),(.10,.06),(.20,.35),(.24,.55),(.19,.72),(.22,.76)],lat,(0,0,0),28)]
    for i in range(70): a,b=rnd()*6.28,rnd(); r_=.36*math.sqrt(rnd()); P.append(ball((r_*math.cos(a),r_*math.sin(a),.85+.42*b*(1-r_)),.045+.03*rnd(),random.choice(flo+[folh]),8,(1,1,.7)))
    o=join(P); o.location=(W/2+q,-5.6,z0-.16)
# luz: sol pela esquerda pelo clerestório, céu nas janelas, quentes escondidas
sd=Vector((.55,-.20,-.80)).normalized(); sol(sd,330,(1,.80,.54),.8); ceu((.62,.78,1.0),2.6)
for y in bays:
    area((xa+1.0,y,14.8),(W/2+2,y-1,3),2.4,3.2,90,(.72,.84,1.0)); area((xb-1.0,y,14.8),(W/2-2,y-1,3),2.4,3.2,60,(.68,.82,1.0))
    area((.6,y,5.0),(6,y,1),1.9,3.8,55,(.80,.86,1.0)); area((W-.6,y,5.0),(W-6,y,1),1.9,3.8,45,(.76,.86,1.0))
area((W/2,-.5,14.2),(W/2,-14,3),5,5,170,(.80,.84,1.0)); area((W/2,-.6,6.6),(W/2,-12,1),9,4,120,(.9,.88,.95))
for i in range(6):
    for x,s in ((xa,1),(xb,-1)): spot((x+s*.9,-B*i-.1,9.95),(W/2,-B*i-3,19.4),330,(1,.68,.36),95,.9,.15)
spot((W/2-4,-8,9),(W/2,-2.4,2.2),520,(1,.78,.50),34,.7,.1); spot((W/2+4,-8,9),(W/2,-2.4,2.2),520,(1,.78,.50),34,.7,.1)
area((W/2,-37,9),(W/2,-20,2),12,6,110,(.95,.90,.86))
jan=[('x',xa-.45,y,2.5,13.1,15.6,2.0,(1.0,.80,.58)) for y in (bays[0],bays[2])]
def post(img,z,pos):
    img=raios(img,pos,eye,sd,jan,.052,lim=lambda p:(p[...,0]>xa)&(p[...,0]<xb)); d=np.clip(np.where(z>1e4,60,z),0,60)[...,None]; f=1-np.exp(-d*.0022); return img*(1-f)+f*np.array((.50,.50,.56))*.55
deliver('cathedral',float(os.environ.get('EXPO',.32)),post=post,spp=36)
