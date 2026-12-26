# Greenhouse: 6 x 14 x 4 m. Estufa de ferro e vidro no fim da tarde, canteiros altos, samambaias e piso de tijolo com musgo.
from rlib import *
import rlib as R; box=folgada
W,L,H=6.0,14.0,4.0
R.start(14); eye=camera(W,L,H,.7); rng=random.Random(8)
S=Vector((-.60,.62,.42)).normalized(); mundo((.22,.36,.66),(1.0,.70,.42),1.0,cobertura=.50,nuvens=.8,luz_nuvem=(1,.80,.60),sombra_nuvem=(.50,.44,.50),sol=S,brilho=(1,.62,.28),semente=5); sol(-S,17,(1,.66,.36),.8)
ZE,ZR=2.95,4.35; zr=lambda x: ZR-(ZR-ZE)*abs(x-W/2)/(W/2)
iron=mat('ferro pintado',(.10,.155,.12),.42); g=G(iron); n=g('TexNoise',Vector=g.pos(),Scale=6,Detail=11,Roughness=.72); ru=g.range(n,.585,.63); g.out(Base_Color=g.mix(ru,g.mix(g.range(n,.3,.58),(.13,.20,.155),(.07,.115,.085)),(.16,.065,.022)),Roughness=g.mix(ru,.40,.9),Normal=g.bump(n,.35,.005))
def vidro_sujo(name,ch,suj,tinta=(.42,.42,.36),baixo=None):
    # vidraça fina: reflexo de Fresnel, poeira e marcas de água; baixo=(z0,z1) põe limo perto do chão
    m=bpy.data.materials.new(name); m.use_nodes=True; g=G(m); g.n.remove(g.b); d=g('TexNoise',Vector=g.pos((1,1,.45)),Scale=1.8,Detail=9,Roughness=.66); f=g.range(d,.46,.80,.012,suj)
    if baixo: s=g.n.new('ShaderNodeSeparateXYZ'); g.t.links.new(g.pos(),s.inputs[0]); f=g.math('ADD',f,g.math('MULTIPLY',g.range(s.outputs[2],baixo[0],baixo[1],.6,0),d),clamp=True)
    a=g('MixShader',I0=g.math('MULTIPLY',fresnel(g),.9),I1=g('BsdfTransparent',Color=(.86,.95,.92)),I2=g('BsdfGlossy',Color=(.92,.95,.95),Roughness=.03)); b=g('MixShader',I0=.6,I1=g('BsdfDiffuse',Color=tinta),I2=g('BsdfTranslucent',Color=tinta))
    g.t.links.new(g('MixShader',I0=f,I1=a,I2=b),g.n['Material Output'].inputs[0]); return mark(m,ch)
gw=vidro_sujo('vidro parede','R',.30,(.34,.37,.24),(.5,1.5)); gt=vidro_sujo('vidro teto','B',.22)
# mureta de tijolo, montantes, caibros e vidros
def tijolo(name,ch):
    m=mat(name,(.3,.1,.06),.9); g=G(m); p=g.pos(); r=g('NewGeometry','Random Per Island'); a=g('TexNoise',Vector=p,Scale=2.2,Detail=8); b=g('TexNoise',Vector=p,Scale=34,Detail=7,Roughness=.7)
    c=g.ramp(r,(0,(.17,.060,.035)),(.4,(.27,.105,.055)),(.75,(.22,.115,.075)),(1,(.11,.060,.048))); c=g.mix(g.range(a,.46,.64,0,.75),c,(.055,.085,.022)); c=g.mix(g.range(b,.45,.7,0,.6),c,(.06,.042,.032)); g.out(Base_Color=c,Normal=g.bump(b,.6,.008))
    if ch=='G': g.out(Roughness=g.range(g('TexNoise',Vector=p,Scale=.8,Detail=5),.42,.60,.85,.22))
    return mark(m,ch)
mR=tijolo('mureta','R'); piso=tijolo('piso tijolo','G'); arg=mat('argamassa',(.23,.21,.17),.95); peit=concreto('peitoril',(.40,.38,.33),streak=0); zb=.52
for lado,o,u,n in ((0,(0,-L,0),(0,1,0),59),(0,(W,0,0),(0,-1,0),59),(1,(0,0,0),(1,0,0),25)): pecas(o,u,(0,0,1),n,7,(6/25 if lado else 14/59),.0743,mR,.010,.006,.012,.004,bond=.5,jitter=.002,keep=(lambda a,b:not 2.45<a<3.55) if lado else None)
for a,b in (((-.16,-L-1,-.1),(-.004,.16,zb-.01)),((W+.004,-L-1,-.1),(W+.16,.16,zb-.01)),((-.16,.004,-.1),(2.45,.16,zb-.01)),((3.55,.004,-.1),(W+.16,.16,zb-.01))): box(a,b,arg,0)
for a,b in (((-.18,-L-1,zb-.01),(.045,.18,zb+.05)),((W-.045,-L-1,zb-.01),(W+.18,.18,zb+.05)),((-.18,-.045,zb-.01),(2.45,.18,zb+.05)),((3.55,-.045,zb-.01),(W+.18,.18,zb+.05))): box(a,b,peit,.012)
def caibro(y,s,l,h):
    A=Vector((0 if s==0 else W,y,ZE)); B=Vector((W/2,y,ZR)); d=B-A; o=box((-d.length/2,-l,-h),(d.length/2,l,h),iron,.003); o.location=(A+B)/2; o.rotation_euler=(0,-math.atan2(d.z,d.x),0)
for k in range(15):
    y=-k*1.0
    for s in (0,1):
        x0=0 if s==0 else W; e=1 if s==0 else -1; box((x0-.022,y-.03,zb),(x0+.022,y+.03,ZE),iron,.004); caibro(y,s,.022,.035); caibro(y-.5,s,.011,.014); box((x0-.012,y-.512,zb),(x0+.012,y-.488,ZE),iron,.002)
        if k%2==0: tubo([(x0+e*.02,y,ZE-.75),(x0+e*.10,y,ZE-.30),(x0+e*.42,y,ZE+.02),(x0+e*.85,y,zr(.85)-.03)],.014,iron)
        folha(lambda u,v:(x0,y-u,zb+.05+(ZE-zb-.05)*v),1,1,gw,smooth=False); folha(lambda u,v:(x0+(W/2-x0)*v,y-u,ZE+(ZR-ZE)*v),1,1,gt,smooth=False)
    if k%2==0: box((0,y-.012,ZE-.02),(W,y+.012,ZE+.02),iron,.003); cyl((W/2,y,ZE),(W/2,y,ZR),.010,iron,n=12)
for z in (1.30,2.12): [box((x-.014,-L-1,z-.012),(x+.014,0,z+.012),iron,.002) for x in (0,W)]
for x in (0,W): box((x-.05,-L-1,ZE-.04),(x+.05,.03,ZE+.04),iron,.006)
box((W/2-.035,-L-1,ZR-.05),(W/2+.035,.03,ZR+.05),iron,.006)
for x in (.95,1.95,W-1.95,W-.95): box((x-.018,-L-1,zr(x)-.018),(x+.018,0,zr(x)+.012),iron,.002)
# oitão da frente com porta dupla
for i in range(13): x=i*.5; box((x-.018,-.022,2.25 if 2.4<x<3.6 else zb),(x+.018,.022,zr(x)),iron,.003)
for z in (2.25,ZE): box((0,-.016,z-.016),(W,.016,z+.016),iron,.002)
for x0,x1 in ((0,2.5),(3.5,W)): box((x0,-.016,1.284),(x1,.016,1.316),iron,.002)
malha('oitao',[(0,.005,zb),(2.48,.005,zb),(2.48,.005,2.25),(3.52,.005,2.25),(3.52,.005,zb),(W,.005,zb),(W,.005,ZE),(W/2,.005,ZR),(0,.005,ZE)],[(0,1,2,8),(2,3,7,8),(3,4,5,6),(3,6,7)],gw)
lat=mat('puxador',(.6,.38,.14),.3,1)
for x0,x1,x in ((2.5,2.995,2.965),(3.005,3.5,3.035)):
    for a,b in (((x0,-.03,.02),(x0+.06,.03,2.23)),((x1-.06,-.03,.02),(x1,.03,2.23)),((x0,-.03,.02),(x1,.03,.62)),((x0,-.03,2.15),(x1,.03,2.23)),((x0,-.03,1.36),(x1,.03,1.41))): box(a,b,iron,.006)
    malha('v',[(x0,0,.6),(x1,0,.6),(x1,0,2.2),(x0,0,2.2)],[(0,1,2,3)],gw); tubo([(x,-.03,1.0),(x,-.075,1.02),(x,-.075,1.16),(x,-.03,1.18)],.008,lat)
# piso de tijolo com terra e musgo nas juntas
terra=mat('terra',(.055,.036,.022),.95); g=G(terra); n=g('TexNoise',Vector=g.pos(),Scale=24,Detail=9,Roughness=.72); g.out(Base_Color=g.mix(g.range(n,.35,.65),(.030,.020,.013),(.085,.058,.036)),Normal=g.bump(n,1,.03))
musgo=mat('musgo',(.05,.09,.015),.95); g=G(musgo); n=g('TexNoise',Vector=g.pos(),Scale=1.6,Detail=9); q=g('TexNoise',Vector=g.pos(),Scale=90,Detail=5); g.out(Base_Color=g.mix(g.range(n,.40,.58),(.060,.045,.028),g.mix(g.range(q,.35,.65),(.030,.060,.010),(.105,.150,.030))),Normal=g.bump(q,1,.02)); mark(musgo,'G')
folha(lambda u,v:(W*u,-(L+1)*v,-.004+.004*math.sin(u*40)*math.sin(v*90)),60,140,musgo)
pecas((1.40,-L-.4,-.005),(1,0,0),(0,1,0),14,131,3.2/14,.11,piso,.010,.012,.010,.006,bond=.5,jitter=.0028)
grama=mat('grama',(.035,.065,.015),.95); g=G(grama); n=g('TexNoise',Vector=g.pos(),Scale=.5,Detail=9); q=g('TexNoise',Vector=g.pos((22,22,1)),Scale=1.6,Detail=5); g.out(Base_Color=g.mix(g.range(g.math('ADD',n,g.math('MULTIPLY',q,.8)),.6,1.15),(.022,.042,.010),(.085,.105,.028)),Normal=g.bump(q,1,.10))
box((-30,-45,-.4),(36,45,-.12),grama,0)
# canteiros de madeira
prancha=wood('prancha',(.075,.050,.032),(.25,.17,.105),.8,1.1,1,0)
for x0,x1 in ((.06,1.36),(W-1.36,W-.06)):
    xf,e=(x1,1) if x0<1 else (x0,-1)
    for j in range(4):
        for k in range(6): box((xf-.022,-14.6+2.4*k+.004,.02+.135*j),(xf+.022,-14.6+2.4*(k+1)-.004,.15+.135*j),prancha,.006)
    for k in range(13): a,b=sorted((xf+e*.022,xf+e*.062)); box((a,-14.4+1.2*k-.04,0),(b,-14.4+1.2*k+.04,.58),prancha,.006)
    box((xf-.06,-14.6,.56),(xf+.06,-.25,.592),prancha,.008)
    folha(lambda u,v:(x0+(x1-x0)*u,-.22-14.4*v,.50+.05*math.sin(u*3.1)+.025*math.sin(v*150+u*5)*math.sin(u*9+v*31)),24,260,terra)
# folhas grandes de alta resolução
def viva(name,c1,c2,veia,fv,rough=.34,tr=.35):
    m=mat(name,c1,rough); g=G(m); s=g.n.new('ShaderNodeSeparateXYZ'); g.t.links.new(g.co(),s.inputs[0]); x=s.outputs[0]; ay=g.math('ABSOLUTE',s.outputs[1]); r=g('ObjectInfo','Random')
    side=g.math('PINGPONG',g.math('MULTIPLY',g.math('SUBTRACT',x,g.math('MULTIPLY',ay,.75)),fv),.5); v=g.math('MAXIMUM',g.range(side,0,.09,.55,0),g.range(ay,.004,.012,1,0)); n=g('TexNoise',Vector=g.co('Object',7),Scale=1,Detail=6)
    c=g.mix(r,c1,c2); c=g.mix(g.range(n,.4,.75,0,.45),c,tuple(k*.45 for k in c1)); c=g.mix(g.math('MULTIPLY',v,.7),c,veia); c=g.mix(g.math('GREATER_THAN',r,.955),c,(.36,.28,.05))
    nm=g.bump(g.math('MULTIPLY',v,-1),.35,.006); g.out(Base_Color=c,Normal=nm,Roughness=g.range(n,.3,.7,rough*.75,rough*1.5)); t=g('BsdfTranslucent',Color=g.mix(.55,c,(.30,.48,.05)),Normal=nm); g.t.links.new(g('MixShader',I0=tr,I1=g.b.outputs[0],I2=t),g.n['Material Output'].inputs[0]); return m
def lamina(shape,curva,dobra,onda,m):
    def fn(u,v): w=shape(u)*(v*2-1); return (u,w,-curva*u**2+dobra*abs(w)+onda*math.sin(u*23+v*3)*abs(v*2-1)**2)
    o=folha(fn,26,10,m); o.location=(0,0,-20); return o
ban=lamina(lambda u:.155*math.sin(math.pi*min(1,u**.75))**.55+.004,.42,.35,.012,viva('bananeira',(.045,.125,.022),(.095,.19,.035),(.20,.30,.08),34))
fil=lamina(lambda u:.40*(1-u)**.75*(1-math.exp(-u*16))+.003,.30,.22,.012,viva('filodendro',(.022,.085,.022),(.055,.14,.030),(.13,.23,.07),14,.22,.25))
cal=lamina(lambda u:.24*math.sin(math.pi*u**.85)**.8+.003,.35,.30,.008,viva('calatea',(.03,.095,.03),(.09,.17,.04),(.28,.36,.14),20))
talo=mat('talo',(.09,.16,.035),.45)
def planta(x,y,z,tipo,n,alt,tam):
    a0=rng.random()*6.28
    for i in range(n):
        a=a0+i*2.399+rng.gauss(0,.25); f=(i+.5)/n; h=alt*(.35+.75*f)*rng.uniform(.8,1.15); ab=(1-f)*.55+.10; bx,by=math.cos(a),math.sin(a); s=tam*rng.uniform(.65,1.15)*(1 if f<.8 else .7)
        p=Vector((x+bx*h*ab*.75,y+by*h*ab*.75,z+h)); p.x=min(max(p.x,.12),W-.12); tubo([(x,y,z),(x+bx*h*ab*.22,y+by*h*ab*.22,z+h*.6),tuple(p)],.0055,talo,res=4)
        up=.95*f+.05+rng.gauss(0,.14) if tipo is ban else .35*f-.35+rng.gauss(0,.2)
        copy(tipo,p,(rng.gauss(0,.25),-up,a),(s,s*rng.uniform(.85,1.1),s))
# samambaias, forração e flores: malhas únicas repetidas
sam=folhagem('samambaia',(.035,.105,.018),(.13,.24,.045),.45,.38); mi=folhagem('miuda',(.03,.085,.02),(.10,.18,.035),.4,.3); az=folhagem('prata',(.10,.15,.10),(.20,.26,.17),.5,.25)
def longe(o): o.location=(0,0,-20); return o
def fern(seed,nf=30,l=.62):
    k=np.random.default_rng(seed); P=[];D=[];T=[]
    for i in range(nf):
        a=i*2.4+k.normal(0,.2); ln=l*k.uniform(.6,1.1); up=k.uniform(.45,1.25); c_,s_=math.cos(a),math.sin(a)
        for j in range(4,34):
            t=j/33; r=ln*t*.92; p=(c_*r,s_*r,ln*(up*t-1.05*up*t*t-.12*t**3)+.02); sz=.115*l/.62*math.sin(math.pi*min(1,t*.94+.06))**.8*(1.1-.45*t)
            for q in (-1,1): P.append(p); D.append((-s_*q+c_*.35,c_*q+s_*.35,-.12)); T.append(sz)
    return longe(folhas(P,D,T,sam,.24,.08,.12,seed,.10))
ferns=[fern(1),fern(2),fern(3),fern(4,38,.95)]
def tufo(seed,m,n,r,h,tam,larg):
    k=np.random.default_rng(seed); P=k.normal(0,r*.5,(n,3)); P[:,2]=k.uniform(0,h,n); D=np.stack([P[:,0],P[:,1],np.full(n,r*.35)],1)+k.normal(0,r*.35,(n,3)); return longe(folhas(P,D,tam,m,larg,.3,.2,seed))
tf=[tufo(5,mi,260,.17,.20,.07,.55),tufo(6,mi,320,.20,.16,.055,.7),tufo(7,az,240,.17,.15,.08,.4),tufo(8,mi,380,.22,.34,.085,.45)]
def flor(m,seed):
    k=np.random.default_rng(seed); P=[];D=[]
    for i in range(16):
        c=(k.normal(0,.11),k.normal(0,.11),k.uniform(.22,.36))
        for j in range(16): a=j*.3927; P.append(c); D.append((math.cos(a),math.sin(a),.35+.5*(j%2)))
    return longe(folhas(P,D,.034,m,.5,.12,.2,seed,.2))
fl=[flor(mat('petala%d'%i,c,.6),i) for i,c in enumerate(((.72,.20,.02),(.62,.10,.22),(.78,.76,.68),(.75,.48,.04)))]
def inst(o,x,y,z,s=1): copy(o,(x,y,z),(rng.gauss(0,.08),rng.gauss(0,.08),rng.random()*6.28),(s,)*3)
for side in (0,1):
    X=lambda d:.06+d if side==0 else W-.06-d
    y=-.5
    while y>-14.2:
        t=rng.random()
        if t<.22 and y>-10.6: planta(X(.45),y,.52,ban,7,rng.uniform(.5,.85),rng.uniform(.75,1.1)); dy=.75
        elif t<.44: planta(X(.50),y,.52,fil,rng.randint(9,13),rng.uniform(.38,.62),rng.uniform(.26,.36)); dy=.6
        elif t<.60: planta(X(.55),y,.52,cal,rng.randint(12,18),rng.uniform(.32,.5),rng.uniform(.26,.36)); dy=.5
        elif t<.88: inst(ferns[rng.randint(0,2)],X(.55),y,.62,rng.uniform(.8,1.25)); dy=.55
        else: inst(tf[3],X(.5),y,.52,rng.uniform(1.2,1.9)); dy=.45
        for _ in range(3): inst(tf[rng.randint(0,2)],X(rng.uniform(.85,1.18)),y-rng.uniform(0,.6),.53,rng.uniform(.7,1.2))
        if rng.random()<.62: q=X(rng.uniform(.75,1.1)); yy=y-rng.uniform(0,.5); inst(tf[0],q,yy,.53,1.2); inst(fl[rng.randint(0,3)],q,yy,.55,rng.uniform(.8,1.2))
        if rng.random()<.5: inst(ferns[rng.randint(0,2)],X(1.12),y-.2,.60,.62)
        y-=dy
# palmeiras em vaso ao fundo, vasos de barro no chão, cestos pendurados
barro=mat('barro',(.36,.15,.075),.85); g=G(barro); n=g('TexNoise',Vector=g.pos(),Scale=7,Detail=9,Roughness=.65); g.out(Base_Color=g.mix(g.range(n,.45,.7),(.38,.155,.075),(.42,.33,.24)))
def vaso(x,y,r,h): torno([(0,0),(r*.68,0),(r*.92,h*.80),(r*1.03,h*.80),(r*1.05,h),(r*.93,h),(r*.88,h*.86),(0,h*.86)],barro,(x,y,.012),48); return h*.88
for x,y in ((1.85,-.75),(4.15,-.75)): planta(x,y,vaso(x,y,.26,.45),ban,9,1.35,.95)
for x,y,r,h,o,s in ((1.68,-5.2,.15,.24,tf[3],.9),(4.33,-7.1,.17,.28,ferns[0],.8),(4.36,-7.6,.11,.17,tf[1],.7),(1.66,-9.0,.18,.30,ferns[2],.8),(1.70,-8.55,.10,.16,tf[2],.7),(4.34,-3.4,.16,.26,tf[0],1.2)): inst(o,x,y,vaso(x,y,r,h),s)
arame=mat('arame',(.05,.05,.045),.5,.8); coco=fabric('coco',(.13,.08,.045),90)
for x,y in ((1.55,-4.6),(4.5,-6.6),(1.5,-8.7),(4.45,-2.6)):
    z=2.42; torno([(0,0),(.09,.015),(.17,.08),(.20,.17),(.19,.17),(0,.15)],coco,(x,y,z),32); inst(ferns[3],x,y,z+.14,.62); inst(ferns[1],x,y,z+.12,.6); cyl((x,y,z+.62),(x,y,zr(x)-.02),.003,arame,n=6)
    for i in range(3): a=i*2.094+.5; cyl((x+.2*math.cos(a),y+.2*math.sin(a),z+.17),(x,y,z+.62),.0025,arame,n=6)
    P=[];D=[]
    for i in range(9):
        a=rng.random()*6.28; l=rng.uniform(.3,.8)
        for j in range(16): t=j/15; P.append((x+(.2+.05*t)*math.cos(a+.3*t),y+(.2+.05*t)*math.sin(a+.3*t),z+.16-l*t)); D.append((math.cos(a)+rng.gauss(0,.8),math.sin(a)+rng.gauss(0,.8),-.5))
    folhas(P,D,.07,mi,.7,.25,.2,3)
# trepadeiras na cumeeira
P=[];D=[]
for cam in ([(.05,-6.0,.6),(.06,-6.02,1.6),(.08,-6.1,2.6),(.5,-6.0,3.12),(1.4,-6.05,3.55),(2.4,-5.7,4.0),(3.0,-5.0,4.28),(3.1,-4.0,4.28)],[(W-.05,-3,.6),(W-.06,-3.02,1.8),(W-.1,-3.1,2.7),(W-.9,-3.0,3.3),(W-2,-3.1,3.85),(3.0,-3.0,4.26),(2.9,-2,4.26)]):
    q=[]
    for a,b in zip(cam,cam[1:]):
        for j in range(22):
            t=j/22; c=np.array(a)*(1-t)+np.array(b)*t+np.array([rng.gauss(0,.025) for _ in range(3)]); q.append(tuple(c))
            for _ in range(5): P.append(c+np.array([rng.gauss(0,.05),rng.gauss(0,.07),rng.gauss(-.02,.05)])); D.append((rng.gauss(0,1),rng.gauss(0,1),rng.gauss(-.6,.4)))
    tubo(q[::3],.008,talo,res=4)
folhas(P,D,.095,mi,.75,.3,.2,6)
# cordão de lâmpadas, regador e mangueira
bulbo=mat('lampadinha',emit=(1,.60,.26),es=26); fio=mat('fio',(.015,.015,.015),.6)
for k in range(4):
    ya,yb=-1-3*k,-4-3*k; xa,xb=(.3,W-.3) if k%2==0 else (W-.3,.3); pt=lambda t:Vector((xa+(xb-xa)*t,ya+(yb-ya)*t,ZE-.02-1.68*t*(1-t))); tubo([pt(i/16) for i in range(17)],.0035,fio,res=4)
    for i in range(1,12): c=pt(i/12); cyl(c,c-Vector((0,0,.045)),.012,fio,n=10); ball(c-Vector((0,0,.072)),.030,bulbo,14)
zn=mat('zinco',(.55,.56,.56),.32,1); g=G(zn); n=g('TexNoise',Vector=g.pos(),Scale=14,Detail=8); g.out(Base_Color=g.mix(g.range(n,.4,.7),(.60,.61,.61),(.30,.30,.29)),Roughness=g.range(n,.3,.7,.22,.55))
wx,wy=4.22,-9.7; torno([(0,0),(.115,0),(.115,.25),(.10,.27),(.06,.275),(0,.275)],zn,(wx,wy,.012),40); tubo([(wx-.10,wy,.07),(wx-.24,wy,.17),(wx-.36,wy,.33)],.017,zn); cyl((wx-.355,wy,.325),(wx-.40,wy,.375),.022,zn,.048,24); tubo([(wx+.11,wy,.08),(wx+.22,wy,.18),(wx+.15,wy,.33),(wx-.02,wy,.36),(wx-.06,wy,.27)],.009,zn)
tubo([(1.75+(.24+.004*(i%5))*math.cos(i*.45)+rng.gauss(0,.006),-11.2+.26*math.sin(i*.45)+rng.gauss(0,.006),.025+.0022*i) for i in range(44)]+[(1.62,-10.6,.03),(1.55,-9.8,.025)],.011,mat('mangueira',(.03,.10,.035),.4))
k=np.random.default_rng(9); n=150; P=np.stack([k.uniform(1.45,4.55,n),-k.uniform(.4,13,n),np.full(n,.016)],1); D=k.normal(0,1,(n,3)); D[:,2]*=.08; folhas(P,D,.055,folhagem('caida',(.17,.09,.02),(.30,.20,.05),.7,.1),.55,curva=.12)
# árvores e sebe do lado de fora
lf=folhagem('arvore',(.022,.052,.012),(.085,.12,.022),.5,.4)
tr=mat('tronco',(.10,.070,.045),.95)
for i,(x,y,h,r) in enumerate(((-7.0,-4.5,1.9,1.5),(-8.5,-10.5,2.3,1.8),(-11.5,1,2.0,2.0),(10.4,-1.5,3.4,1.9),(11.6,-6.6,3.9,2.4),(10.2,-11.6,3.2,1.8),(14.5,4,4.4,3.0),(.6,8.5,2.9,1.8),(5.4,10,3.6,2.3),(9.6,7,3.4,2.2),(-3,11,2.4,1.8),(3.2,17,4.2,3.0))): arvore(x,y,h,r,lf,tr,i,15000,.105,-.12)
for i,q in enumerate(((-5.2,-17,-5.2,5.5),(12.8,5.5,12.8,-20),(-5.5,6,13,6))): sebe(*q,1.35 if i!=1 else 1.75,1.0,lf,26000,.085,i,-.12)
def post(img,z,pos):
    d=np.minimum(z,16)[...,None]; t=np.exp(-d*.006); img=img*t+np.array([.85,.62,.36])*.5*(1-t)
    return raios(img,pos,eye,-S,[('x',0,-k-off,.40,zb+.1,ZE-.05,0,(1,.70,.38)) for k in range(14) for off in (.25,.75)],.006,alcance=14)
if __name__=='__main__': deliver('greenhouse',exposure=.4,post=post,spp=40,luz_branca=True)
