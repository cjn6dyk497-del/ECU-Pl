# Tracking Room: sala de gravação de madeira, com janela da técnica, painéis de tecido e instrumentos.
import sys; sys.dont_write_bytecode=True
from rlib import *
from rlib import _m
sc=start(4); W,L,H=7.5,10.0,4.2; camera(W,L,H,.7); rnd=random.random
floorw=mark(wood('piso',(.26,.125,.052),(.50,.29,.135),.30,1,1,.25),'G'); wallw=mark(wood('parede',(.17,.075,.030),(.40,.20,.085),.45,1,2,.1),'R'); slat=mark(wood('ripa',(.10,.042,.017),(.24,.105,.042),.42,1,2,.1),'R'); back=mark(mat('fundo ripa',(.012,.011,.010),.9),'R')
ceil=fabric('teto',(.085,.018,.016),200); mark(ceil,'B')
dark=mat('escuro',(.012,.012,.013),.8); k=preto(); c=cromo(); teal=fabric('tecido',(.05,.135,.125)); areia=fabric('areia',(.30,.25,.18)); trim=wood('rodape',(.05,.022,.010),(.12,.05,.022),.35,1,1,.3); cloudw=wood('nuvem',(.24,.125,.055),(.46,.28,.135),.4,1,0)
warm=(1,.74,.48)
# casca
box((-.3,-L-.2,-.2),(W+.3,.3,-.012),mark(mat('contrapiso',(.02,.01,.006),.9),'G'),0); box((-.4,-L-.2,0),(-.06,.3,H),back,0); box((W+.06,-L-.2,0),(W+.4,.3,H),back,0); box((-.3,-L-.3,0),(W+.3,-L-.0,H),back,0)
# piso de tábuas
x=0
while x<W:
    y=-L-rnd()*1.5
    while y<0:
        l=1.2+rnd()*1.4
        if y+l>-L: box((x+.0008,max(y,-L)+.0008,-.03),(min(x+.125,W)-.0008,min(y+l,0)-.0008,rnd()*.0006),floorw,.0016)
        y+=l
    x+=.125
# parede da frente: tábuas e janela
wx0,wx1,wz0,wz1=2.05,5.45,1.02,2.42
x=0
while x<W-.01:
    a,b=x+.002,min(x+.14,W)-.002; dz=rnd()*.006
    for z0,z1 in (((0,wz0),(wz1,H)) if b>wx0 and a<wx1 else ((0,H),)): box((a,-dz,z0),(b,.03,z1),wallw,.004)
    x+=.14
for a,b in (((-.3,.03,0),(wx0,.35,H)),((wx1,.03,0),(W+.3,.35,H)),((wx0,.03,0),(wx1,.35,wz0)),((wx0,.03,wz1),(wx1,.35,H))): box(a,b,back,0)
# laterais: tábuas com painéis de tecido pendurados e trechos de ripas
paineis=((-9.7,-7.95),(-6.9,-5.15),(-4.1,-2.35)); ripas=((-7.75,-7.1),(-4.95,-4.3),(-2.15,-.0))
for sd in (0,1):
    X=lambda d:d if sd==0 else W-d
    y=-L
    while y<0:
        y1=min(y+.14,0); mid=(y+y1)/2
        if not any(a<mid<b for a,b in ripas): box((X(-.05),y+.002,0),(X(rnd()*.006),y1-.002,H),wallw,.004)
        y+=.14
    for a,b in ripas:
        n=int((b-a)/.085)
        for i in range(n): u=a+(i+.5)*(b-a)/n; d=.085 if i%3 else .05; box((X(-.05),u-.021,.14),(X(d),u+.021,H-.02),slat,.003)
    for a,b in paineis:
        for z0,z1 in ((.55,1.95),(2.03,3.43)):
            box((X(.028),a,z0),(X(.085),b,z1),teal,.016); box((X(0),a+.05,z0+.05),(X(.03),b-.05,z1-.05),k,0)
    box((X(0),-L,0),(X(.022),0,.14),trim,.004); box((X(.0),-L,3.98),(X(.12),0,4.06),trim,.006)
    s=mat('fita%d'%sd,emit=warm,es=9); box((X(.02),-L,4.065),(X(.09),0,4.075),s,0)
    for yy in (-7.42,-4.62): box((X(0),yy-.06,.30),(X(.10),yy+.06,.38),k,.004)
box((0,-.022,0),(W,0,.14),trim,.004)
# teto: tecido plissado, vigas e nuvens de madeira com refletores embutidos
grid(lambda u,v:(W*u,.05-(L+.2)*v,H-.004-.012*abs(math.sin(u*W/.30*math.pi))),800,2,ceil); box((-.3,-L-.3,H+.02),(W+.3,.35,H+.2),dark,0)
bulb=mat('lampada',emit=(1,.80,.56),es=55)
for cy in (-2.0,-4.9,-7.8):
    P=[]
    for i in range(34): u=1.55+i*(W-3.1)/34; P.append(box((u+.012,cy-.95,H-.44),(u+(W-3.1)/34-.012,cy+.95,H-.40),cloudw,.003))
    for yy in (cy-.8,cy,cy+.8): box((1.5,yy-.03,H-.40),(W-1.5,yy+.03,H-.35),k,0)
    box((1.5,cy-.98,H-.46),(W-1.5,cy-.95,H-.34),cloudw,.004); box((1.5,cy+.95,H-.46),(W-1.5,cy+.98,H-.34),cloudw,.004)
    box((1.53,cy-.94,H-.335),(W-1.53,cy+.94,H-.30),k,0)
    for u in (1.75,W-1.75):
        for yy in (cy-.7,cy+.7): cyl((u,yy,H-.36),(u,yy,H),.004,c,n=8)
    for u in (2.25,W/2,W-2.25):
        cyl((u,cy,H-.445),(u,cy,H-.47),.062,k,n=32); cyl((u,cy,H-.4701),(u,cy,H-.472),.042,bulb,n=24); spot((u,cy,H-.48),(u,cy,0),150,(1,.80,.57),82,.75,.035)
# trilhos com refletores dirigidos às paredes e à bateria
for u in (.95,W-.95):
    box((u-.018,-9.2,H-.12),(u+.018,-.5,H-.085),k,.002)
    for yy in (-1.1,-3.2,-6.0,-8.7):
        t=(0 if u<3 else W,yy-.1,1.9); p=Vector((u,yy,H-.24)); d=(Vector(t)-p).normalized(); cyl((u,yy,H-.12),p,.010,k,n=12); cyl(p-d*.06,p+d*.08,.042,k,n=28,bv=.004); cyl(p+d*.081,p+d*.082,.034,bulb,n=24); spot(p+d*.10,t,95,warm,58,.6,.03)
for u,t in ((1.3,(1.3,0,1.6)),(2.9,(2.6,0,.6)),(5.0,(5.6,-2.2,.5)),(6.2,(6.3,0,1.8))): spot((u,-1.35 if t[1]==0 else -3.6,H-.2),t,120,warm,60,.8,.04)
# técnica atrás do vidro
fr=wood('moldura',(.045,.020,.010),(.11,.048,.022),.3,1,0,.4)
for a,b in (((wx0-.10,-.05,wz0-.10),(wx1+.10,.30,wz0)),((wx0-.10,-.05,wz1),(wx1+.10,.30,wz1+.10)),((wx0-.10,-.05,wz0),(wx0,.30,wz1)),((wx1,-.05,wz0),(wx1+.10,.30,wz1))): box(a,b,fr,.012)
g=vidro('vidro'); box((wx0,.06,wz0),(wx1,.062,wz1),g,0); box((wx0,.25,wz0),(wx1,.252,wz1),g,0,(math.radians(5),0,0))
tw=wood('parede tec',(.10,.045,.02),(.25,.12,.05),.5,1,2); box((.6,.35,-.1),(6.9,4.3,0),dark,0); box((.6,.35,3),(6.9,4.3,3.1),mat('teto tec',(.1,.09,.08),.9),0); box((.5,.35,0),(.6,4.3,3),dark,0); box((6.9,.35,0),(7,4.3,3),dark,0)
for i in range(42): box((.6+i*.15,4.2,0),(.72+i*.15,4.28+.0,3),tw,.004)
box((.6,4.29,0),(6.9,4.35,3),dark,0)
con=join([box((2.3,1.1,.72),(5.2,2.0,.80),k,.02),box((2.25,1.05,.0),(2.33,2.05,.90),fr,.02),box((5.17,1.05,0),(5.25,2.05,.90),fr,.02),box((2.33,1.75,.80),(5.17,2.0,1.10),k,.02)])
leds=[mat('l%d'%i,emit=e,es=5) for i,e in enumerate(((.1,1,.3),(1,.55,.1),(1,.12,.06)))]; fad=mat('fader',(.75,.75,.72),.4); alu=mat('aluminio',(.35,.36,.38),.4,.8)
for i in range(46):
    u=2.40+i*.0605; box((u-.026,1.14,.80),(u+.026,1.74,.806),alu,.001)
    box((u-.008,1.2+rnd()*.12,.806),(u+.008,1.235+rnd()*.12,.822),fad,.002)
    for j in range(5): cyl((u,1.42+j*.06,.806),(u,1.42+j*.06,.824),.009,(k,fad,leds[1])[0 if rnd()<.7 else 1],n=10)
    h=int(2+rnd()*5)
    for j in range(h): box((u-.010,1.742,.86+j*.028),(u+.010,1.749,.88+j*.028),leds[0 if j<4 else 1 if j<5 else 2],0)
for u in (2.62,4.88):
    box((u-.15,2.35,1.12),(u+.15,2.62,1.62),k,.015); cyl((u,2.349,1.29),(u,2.335,1.29),.095,mat('cone%f'%u,(.72,.60,.16),.5),r2=.10); cyl((u,2.334,1.29),(u,2.33,1.29),.03,dark); cyl((u,2.349,1.50),(u,2.34,1.50),.035,alu); cyl((u,2.48,0),(u,2.48,1.12),.03,k)
def monitor(x0,x1,y,z0,z1):
    box((x0-.02,y,z0-.02),(x1+.02,y+.03,z1+.02),k,.006); box((x0,y-.004,z0),(x1,y,z1),mat('tela',emit=(.055,.065,.085),es=1),0); cols=((.95,.45,.15),(.25,.75,.45),(.80,.25,.35),(.30,.55,.90),(.90,.75,.25),(.55,.35,.85),(.30,.80,.80)); h=(z1-z0)*.86/7
    for r in range(7):
        m=mat('faixa',emit=cols[r],es=.55); m2=mat('onda',emit=[q*.5+.4 for q in cols[r]],es=1.0); u=x0+.10+rnd()*.05
        while u<x1-.03:
            l=min(.08+rnd()*.2,x1-.01-u); z=z0+.02+r*h; box((u,y-.006,z),(u+l,y-.004,z+h*.86),m,0)
            for q in range(int(l/.006)): a=h*.40*rnd()*(.35+.65*abs(math.sin(q*.35))); box((u+q*.006,y-.007,z+h*.43-a),(u+q*.006+.003,y-.006,z+h*.43+a),m2,0)
            u+=l+.004+(.05*rnd() if rnd()<.4 else 0)
        box((x0+.005,y-.006,z0+.02+r*h),(x0+.085,y-.004,z0+.02+r*h+h*.86),mat('cab',emit=(.10,.11,.13),es=1),0)
monitor(3.02,3.72,2.3,1.22,1.66); monitor(3.78,4.48,2.3,1.22,1.66)
for i in range(3):                                  # racks laterais
    box((6.0,3.4,.1+i*.5),(6.6,4.1,.56+i*.5),k,.01)
    for j in range(6): box((6.05,3.392,.13+i*.5+j*.07),(6.55,3.40,.19+i*.5+j*.07),alu if rnd()<.5 else k,.002); cyl((6.1+rnd()*.4,3.392,.16+i*.5+j*.07),(6.1+rnd()*.4,3.385,.16+i*.5+j*.07),.006,leds[int(rnd()*3)],n=8)
area((3.75,2.6,2.95),(3.75,2.6,0),3.2,.5,32,(1,.72,.45)); area((3.75,3.6,2.9),(3.75,4.2,1.2),4,.2,26,(1,.62,.34))
cad=soft((3.45,.55,.62),(4.05,.72,1.18),k,.2); cyl((3.75,.8,.1),(3.75,.8,.5),.03,c)
# aviso de gravação
box((3.36,-.11,2.72),(4.14,-.0,3.02),k,.012); red=mat('rec',emit=(1,.045,.025),es=7); text('REC',(3.84,-.114,2.87),.215,red); cyl((3.50,-.11,2.87),(3.50,-.116,2.87),.034,red,n=32); box((3.385,-.114,2.745),(4.115,-.112,2.995),mat('acrilico',(.05,.006,.005),.15),0); area((3.75,-.25,2.87),(3.75,-2,2.6),.7,.25,3,(1,.08,.04))
# tapete persa com bateria
rug=mat('tapete',rough=1); g=G(rug); P=g.co('Object'); s=g.n.new('ShaderNodeSeparateXYZ'); g.t.links.new(P,s.inputs[0]); ax=g.math('ABSOLUTE',s.outputs[0]); ay=g.math('ABSOLUTE',s.outputs[1])
borda=g.math('MAXIMUM',g.math('SUBTRACT',ax,1.35),g.math('SUBTRACT',ay,1.10)) # <0 no miolo; borda de 0 a 0.25
v1=g('TexVoronoi',Vector=g('CombineXYZ',X=ax,Y=ay),Scale=7,distance='MANHATTAN'); campo=g.ramp(v1,(0,(.36,.24,.12)),(.16,(.24,.025,.020)),(.34,(.30,.035,.025)),(.42,(.025,.030,.075)),(.50,(.26,.028,.022)),interp='CONSTANT')
v2=g('TexVoronoi',Vector=g('CombineXYZ',X=ax,Y=ay),Scale=11,distance='CHEBYCHEV'); fx=g.ramp(v2,(0,(.40,.29,.16)),(.2,(.20,.022,.020)),(.36,(.020,.026,.062)),interp='CONSTANT')
m1=g.mix(g.math('GREATER_THAN',borda,0),campo,fx); lin=g.math('LESS_THAN',g.math('ABSOLUTE',g.math('SUBTRACT',borda,.02)),.018); lin2=g.math('LESS_THAN',g.math('ABSOLUTE',g.math('SUBTRACT',borda,.225)),.02)
m1=g.mix(g.math('MAXIMUM',lin,lin2),m1,(.42,.31,.18,1)); m1=g.mix(.6,m1,g.ramp(g('TexNoise',Vector=P,Scale=2.4,Detail=8),(.3,.45),(.62,1.0)),'MULTIPLY'); g.out(Base_Color=m1,Normal=g.bump(g('TexNoise',Vector=P,Scale=330),.7,.005),Sheen_Weight=.3)
o=box((-1.6,-1.35,0),(1.6,1.35,.011),rug,.004); o.location=(5.62,-1.78,.006); fj=fabric('franja',(.42,.35,.24))
for i in range(130):
    for sd in (-1,1): u=-3.10+i*.0206; box((5.62+sd*1.60,u,0),(5.62+sd*(1.66+rnd()*.02),u+.011,.005),fj,0)
bateria(at=(5.62,-2.02,.012),rot=-.12)
microfone(4.55,-2.75,1.55,.62,.55,'din'); microfone(6.95,-1.0,1.95,.75,2.6)
# amplificadores, violões, piano vertical, biombos
ampli(.70,.54,.27,at=(1.72,-.62,0),rot=.05); ampli(.60,.36,.30,(.05,.035,.022),(.30,.26,.18),(2.62,-.70,0),-.05,cab=.62); microfone(2.35,-1.35,.42,.30,.7,'din')
violao((.62,-1.25,0),.42,False,((.50,.27,.09),(.74,.49,.22))); violao((1.18,-1.0,0),.15,True,((.32,.030,.018),(.48,.07,.03)),((.05,.02,.01),(.12,.04,.02)))
def piano(x,y):
    v=wood('piano',(.035,.014,.007),(.095,.038,.017),.16,1.2,2,.9); br=mat('marfim',(.72,.68,.58),.25,coat=.5); P=[box((x,y-.76,.06),(x+.36,y+.76,1.24),v,.01),box((x-.02,y-.80,1.24),(x+.40,y+.80,1.275),v,.008),box((x+.30,y-.76,.60),(x+.66,y+.76,.68),v,.01),box((x,y-.80,0),(x+.64,y-.75,.94),v,.012),box((x,y+.75,0),(x+.64,y+.80,.94),v,.012),box((x+.36,y-.75,.68),(x+.44,y+.75,.80),v,.006),box((x+.36,y-.70,.12),(x+.375,y+.70,.56),v,.006),box((x+.36,y-.35,1.0),(x+.375,y+.35,1.02),v,.003)]
    for i in range(52): a=y-.735+i*.02825; P.append(box((x+.45,a+.0006,.68),(x+.62,a+.0276,.702),br,.001))
    for i in range(51):
        if i%7 in (0,1,3,4,5): a=y-.735+(i+1)*.02825; P.append(box((x+.45,a-.006,.70),(x+.55,a+.006,.714),k,.002))
    for i in range(3): P.append(box((x+.36,y-.08+i*.08,.10),(x+.45,y-.05+i*.08,.115),latao(),.004))
    P+=[box((x+.375,y-.21,1.02),(x+.38,y,1.30),br,0),box((x+.375,y+.004,1.02),(x+.38,y+.21,1.30),br,0)]
    b=[box((x+.85,y-.42,.42),(x+1.17,y+.42,.47),v,.01),soft((x+.84,y-.42,.46),(x+1.18,y+.42,.53),k,.25)]+[box((x+.87+a*.24,y-.39+q*.74,0),(x+.92+a*.24,y-.34+q*.74,.42),v,.005) for a in (0,1) for q in (0,1)]
    join(P); join(b)
piano(.10,-4.75)
def biombo(x,y,rot,w=1.15,h=1.55):
    P=[soft((-w/2+.05,-.045,.16),(w/2-.05,.045,h-.05),areia,.08)]
    for a,b in (((-w/2,-.06,.10),(w/2,.06,.16)),((-w/2,-.06,h-.05),(w/2,.06,h)),((-w/2,-.06,.10),(-w/2+.05,.06,h)),((w/2-.05,-.06,.10),(w/2,.06,h))): P.append(box(a,b,cloudw,.005))
    for u in (-w/2+.12,w/2-.12): P+=[box((u-.03,-.25,.045),(u+.03,.25,.10),cloudw,.006)]+[cyl((u-.012,v_,.024),(u+.012,v_,.024),.024,k,n=16) for v_ in (-.21,.21)]
    o=join(P); o.location=(x,y,0); o.rotation_euler=(0,0,rot)
biombo(6.72,-3.85,math.radians(-68)); biombo(6.85,-5.1,math.radians(-84))
# microfone de voz com estante de partitura e fones
microfone(1.55,-2.75,1.62,.55,.25); S=[*tripe(0,0,1.12,.26,.28,k),box((-.25,-.01,-.17),(.25,.0,.17),k,.004),box((-.25,-.06,-.17),(.25,0,-.16),k,.002)]
pap=mat('papel',(.80,.78,.72),.8); ink=mat('tinta',(.05,.05,.05),.8); [setattr(o_,'location',Vector(o_.location)+Vector((0,0,1.25))) for o_ in S[5:]]
S+=[box((-.21,-.014,1.10),(-.005,-.011,1.39),pap,0),box((.005,-.014,1.10),(.21,-.011,1.39),pap,0)]
for i in range(8):
    for q in range(3):
        S+=[box((a,-.0155,1.36-i*.031-q*.005),(a+.17,-.0145,1.3606-i*.031-q*.005),ink,0) for a in (-.19,.025)]
o=join(S); o.location=(2.55,-3.2,0); o.rotation_euler=(-.06,0,-.5)
f=join([tubo([(.075*math.cos(a),0,.09*math.sin(a)) for a in [i*math.pi/8 for i in range(9)]],.008,k)]+[cyl((s*.062,0,-.015),(s*.092,0,-.015),.042,k,n=28,bv=.012) for s in (-1,1)]); f.location=(1.55,-2.79,1.44); f.rotation_euler=(0,0,.5)
# banqueta e cabos no chão
torno([(0,.66),(.16,.66),(.175,.68),(.17,.72),(.12,.74),(0,.742)],_m('couro preto',lambda:mat('couro',(.05,.022,.012),.4)),(1.05,-3.35,0))
for i in range(4): a=i*math.pi/2+.4; cyl((1.05+.11*math.cos(a),-3.35+.11*math.sin(a),.66),(1.05+.21*math.cos(a),-3.35+.21*math.sin(a),0),.013,trim,n=12); b=a+math.pi/2; cyl((1.05+.18*math.cos(a),-3.35+.18*math.sin(a),.25),(1.05+.18*math.cos(b),-3.35+.18*math.sin(b),.25),.008,c,n=8)
cab=mat('cabo',(.014,.014,.015),.5)
def cabo(pts,r=.0042): tubo([(a,b,r+.001) for a,b in pts],r,cab)
def rolo(x,y,r,n=4): return [(x+(r+.006*i)*math.cos(i*.7),y+(r*.8+.005*i)*math.sin(i*.7)) for i in range(n*9)]
cabo([(1.62,-2.8),(1.75,-3.1),(1.5,-3.6),(.95,-3.9)]+rolo(.75,-3.75,.13)); cabo([(1.72,-.9),(1.6,-1.3),(1.1,-1.5),(.9,-1.35)]); cabo([(2.35,-1.4),(2.7,-1.7),(3.0,-1.2),(3.1,-.5),(3.05,-.05)]); cabo([(4.55,-2.8),(4.2,-2.6),(4.1,-1.4),(4.25,-.4),(4.2,-.05)]); cabo([(6.95,-1.0),(6.9,-.5),(5.9,-.25),(4.6,-.2),(4.3,-.05)])
box((4.05,-.09,.24),(4.45,0,.46),k,.006)
for i in range(8): cyl((4.10+i*.043,-.09,.35 if i%2 else .40),(4.10+i*.043,-.094,.35 if i%2 else .40),.013,c,n=16)
# luz geral fraca, vinda de trás da câmera
area((W/2,-L+.15,3.5),(W/2,-4,1.0),5,.8,75,(1,.86,.70))
for o in sc.objects:                                 # luz de apoio não aparece como retângulo no reflexo do piso
    if o.type=='LIGHT' and o.data.type=='AREA': o.visible_glossy=False
deliver('studio',float(os.environ.get('EXPO',1.3)),spp=64)
