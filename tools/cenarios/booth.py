# Cabine de voz: espuma acústica de verdade, microfone de estúdio, janela da técnica e fitas de luz discretas.
import sys; sys.dont_write_bytecode=True
from rlib import *
from rlib import _m
sc=start(6); W,L,H=2.4,2.8,2.4; eye=camera(W,L,H,.7); rnd=random.random; k=preto(); c=cromo(); lat=latao()
def espuma(name,cor,ch):                            # espuma: poros finos, tom por placa e pó nas cristas
    m=mat(name,cor,.97); g=G(m); t=g.range(g.n.new('ShaderNodeObjectInfo').outputs['Random'],0,1,.72,1.28); p=g.co()
    b=g.mix(1,g('HueSaturation',Color=(*cor,1),Value=t),g.ramp(g('TexNoise',Vector=p,Scale=520,Detail=3),(.36,.40),(.60,1.0)),'MULTIPLY'); g.out(Base_Color=b,Sheen_Weight=.12,Normal=g.bump(g('TexNoise',Vector=p,Scale=620,Detail=3),.8,.0016)); return mark(m,ch)
ep=espuma('espuma parede',(.050,.050,.060),'R'); et=espuma('espuma teto',(.042,.042,.050),'B')
carp=mark(fabric('carpete',(.075,.072,.085),700),'G'); g=G(carp); P=g.pos(); g.out(Base_Color=g.mix(1,(.115,.108,.125,1),g.mix(.6,g.ramp(g('TexNoise',Vector=P,Scale=5,Detail=7),(.3,.55),(.65,1.0)),g.ramp(g('TexNoise',Vector=P,Scale=330,Detail=3),(.35,.30),(.65,1.0))),'MULTIPLY'),Normal=g.bump(g('TexNoise',Vector=P,Scale=420,Detail=3),1,.006))
S=.30
def cunha(m,n=5,h=.052,s=S):                        # placa de cunhas, cristas arredondadas, base em z=0
    pr=[]
    for i in range(n): a=i*s/n; q=s/n; pr+=[(a+.03*q,.010),(a+.40*q,h*.88),(a+.47*q,h),(a+.53*q,h),(a+.60*q,h*.88),(a+.97*q,.010)]
    pr=[(.001,0)]+pr+[(s-.001,0)]; N=6; V=[(a-s/2,-s/2+.001+(s-.002)*j/N,b+.0015*math.sin(j*2.1+a*40)) for j in range(N+1) for a,b in pr]; w=len(pr); F=[(j*w+i,j*w+i+1,(j+1)*w+i+1,(j+1)*w+i) for j in range(N) for i in range(w-1)]+[tuple(range(w-1,-1,-1)),tuple(range(N*w,(N+1)*w))]
    o=malha('cunha',V,F,m); o.location=(0,0,-9); return o
def piram(m,n=5,h=.052,s=S):                        # placa de pirâmides
    N=n*6; V=[(s*(i/N-.5)*.997,s*(j/N-.5)*.997,.010+(h-.010)*min(1-abs(2*((i/N*n)%1)-1),1-abs(2*((j/N*n)%1)-1))**.85) for j in range(N+1) for i in range(N+1)]
    F=[(j*(N+1)+i,j*(N+1)+i+1,(j+1)*(N+1)+i+1,(j+1)*(N+1)+i) for j in range(N) for i in range(N)]; o=malha('piram',V,F,m); o.location=(0,0,-9); return o
cw,ct,pw_=cunha(ep),cunha(et),piram(ep)
jx0,jx1,jz0,jz1=.60,1.80,1.05,1.80
def placa(o,p,nrm,gira,k_=1):
    q=Vector(nrm).to_track_quat('Z','Y').to_matrix().to_4x4()@Matrix.Rotation(math.pi/2*gira+(rnd()-.5)*.012,4,'Z'); r=copy(o,(0,0,0)); r.matrix_world=Matrix.Translation(Vector(p)+Vector(((rnd()-.5)*.002,)*3))@q@Matrix.Diagonal((k_,k_,.97+.06*rnd(),1)); return r
nz=8
for i in range(10):
    for j in range(nz):
        y,z=-.15-i*S,.15+j*S
        for x,n in ((0,(1,0,0)),(W,(-1,0,0))): placa(pw_ if j in (3,4) else cw,(x,y,z),n,(i+j)%2)
for i in range(8):
    for j in range(nz):
        x,z=.15+i*S,.15+j*S
        if jx0-.12<x<jx1+.12 and jz0-.10<z<jz1+.10: continue
        placa(cw,(x,0,z),(0,-1,0),(i+j)%2)
    for j in range(10):
        if not (2<=i<=5 and j==4): placa(ct,(.15+i*S,-.15-j*S,H),(0,0,-1),(i+j)%2)
box((-.3,-L-.4,-.2),(W+.3,.0,0),carp,0); fp,ft=(mark(mat(n,(.02,.02,.024),.95),q) for n,q in (('fundo p','R'),('fundo t','B')))
box((-.3,-L-.4,0),(0,.3,H),fp,0); box((W,-L-.4,0),(W+.3,.3,H),fp,0); box((-.3,-L-.4,H),(W+.3,.3,H+.2),ft,0); box((-.3,-L-.6,0),(W+.3,-L-.35,H),fp,0); plate(rect(-.2,0,W+.2,H+.1),[rect(jx0,jz0,jx1,jz1)],.28,fp,(0,.14,0))
# rodapé, perfis de alumínio e fitas nas quinas
alu=mat('aluminio',(.28,.28,.30),.38,.9); vio,azu=(.50,.20,1.0),(.10,.36,1.0)
for x,s,q in ((0,1,vio),(W,-1,azu)):
    m=mat('fita%.1f'%x,emit=[.03+.97*v for v in q],es=3.0); xa,xb=sorted((x+s*.055,x+s*.085)); box((xa,-.075,.10),(xb,-.050,H-.06),alu,.002); xa,xb=sorted((x+s*.060,x+s*.080)); box((xa,-.080,.12),(xb,-.074,H-.08),m,0); xa,xb=sorted((x+s*.05,x+s*.08)); box((xa,-L,H-.078),(xb,-.05,H-.052),alu,.002); box((xa+.004,-L,H-.084),(xb-.004,-.06,H-.077),m,0)
    area((x+s*.09,-.09,1.2),(W/2,-1.4,1.2),.03,2.2,20,q); area((x+s*.075,-L/2,H-.09),(W/2,-L/2,.6),2.6,.03,18,q)
    box((min(x,x+s*.012),-L,0),(max(x,x+s*.012),0,.09),k,.003)
# painel de luz no teto, grelha de ar
px,py=W/2,-.78; box((px-.52,py-.13,H-.075),(px+.52,py+.13,H-.0),alu,.006); box((px-.49,py-.10,H-.0765),(px+.49,py+.10,H-.0745),mat('painel luz',emit=(1,.90,.78),es=5),0); area((px,py,H-.085),(px,py,0),.98,.20,20,(1,.90,.78),150)
# janela da técnica com moldura, dois vidros e a sala atrás
fr=wood('moldura',(.055,.024,.011),(.15,.066,.030),.32,1.5,0,.35); frz=wood('moldura z',(.055,.024,.011),(.15,.066,.030),.32,1.5,2,.35)
for a,b,m in (((jx0-.09,-.075,jz0-.09),(jx1+.09,.28,jz0),fr),((jx0-.09,-.075,jz1),(jx1+.09,.28,jz1+.09),fr),((jx0-.09,-.075,jz0),(jx0,.28,jz1),frz),((jx1,-.075,jz0),(jx1+.09,.28,jz1),frz)): box(a,b,m,.008)
vd=vidro('vidro'); box((jx0,.03,jz0),(jx1,.034,jz1),vd,0); box((jx0,.22,jz0),(jx1,.224,jz1),vd,0,(math.radians(6),0,0))
tw=wood('ripa tec',(.12,.052,.022),(.30,.145,.062),.45,1.2,2,.1); esc=mat('escuro',(.02,.018,.018),.85)
box((-1.2,.3,-.1),(3.6,3.8,0),esc,0); box((-1.2,.3,2.6),(3.6,3.8,2.7),mat('teto tec',(.12,.10,.09),.9),0); box((-1.3,.3,0),(-1.2,3.8,2.6),esc,0); box((3.6,.3,0),(3.7,3.8,2.6),esc,0); box((-1.2,3.75,0),(3.6,3.8,2.6),esc,0); [box((-1.2+i*.09,3.68,0),(-1.145+i*.09,3.75,2.6),tw,.004) for i in range(53)]
for x in (.35,2.05): box((x-.32,3.60,.9),(x+.32,3.68,2.1),fabric('tecido tec%.1f'%x,(.05,.12,.115)),.02)
box((.25,.95,.72),(2.15,1.75,.78),fr,.01); box((.35,1.0,.78),(2.05,1.45,.86),k,.012); leds=[mat('l%d'%i,emit=e,es=5) for i,e in enumerate(((.1,1,.3),(1,.55,.1),(1,.12,.06)))]; fad=mat('fader',(.75,.75,.72),.4)
for i in range(30): u=.42+i*.054; box((u-.007,1.05+rnd()*.10,.86),(u+.007,1.08+rnd()*.03+.09,.874),fad,.002); [cyl((u,1.27+j*.045,.86),(u,1.27+j*.045,.878),.008,random.choice((k,fad,leds[1])) if rnd()<.5 else k,n=10) for j in range(4)]; [box((u-.008,1.449,.80+j*.012),(u+.008,1.452,.809+j*.012),leds[0 if j<3 else 1],0) for j in range(int(1+rnd()*4))]
def tela(x0,x1,y,z0,z1):
    box((x0-.015,y,z0-.015),(x1+.015,y+.03,z1+.015),k,.005); box((x0,y-.003,z0),(x1,y,z1),mat('tela',emit=(.055,.065,.085),es=1),0); h=(z1-z0)*.86/6
    for r,q in enumerate(((.95,.45,.15),(.25,.75,.45),(.80,.25,.35),(.30,.55,.90),(.90,.75,.25),(.55,.35,.85))):
        m=mat('faixa',emit=q,es=.6); m2=mat('onda',emit=[v*.5+.4 for v in q],es=1.1); u=x0+.07+rnd()*.05; z=z0+.015+r*h; box((x0+.004,y-.005,z),(x0+.06,y-.003,z+h*.86),mat('cab',emit=(.10,.11,.13),es=1),0)
        while u<x1-.03:
            l=min(.08+rnd()*.2,x1-.006-u); box((u,y-.005,z),(u+l,y-.003,z+h*.86),m,0)
            for i in range(int(l/.005)): a=h*.40*rnd()*(.35+.65*abs(math.sin(i*.35))); box((u+i*.005,y-.006,z+h*.43-a),(u+i*.005+.0025,y-.005,z+h*.43+a),m2,0)
            u+=l+.004+(.05*rnd() if rnd()<.4 else 0)
tela(.84,1.56,1.62,1.02,1.40); cyl((1.2,1.66,.78),(1.2,1.66,1.02),.02,k)
for x in (.58,1.82): box((x-.11,1.60,.98),(x+.11,1.82,1.36),k,.01); cyl((x,1.599,1.10),(x,1.588,1.10),.075,mat('cone%f'%x,(.70,.58,.15),.5),r2=.08); cyl((x,1.599,1.27),(x,1.592,1.27),.028,alu); box((x-.12,1.55,.78),(x+.12,1.85,.98),fr,.006)
area((1.2,2.0,2.5),(1.2,2.2,0),2.2,.5,22,(1,.70,.42)); area((1.2,3.2,2.55),(1.2,3.7,1),3.2,.15,18,(1,.60,.32)); luz((2.6,3.2,1.3),14,(1,.62,.30),.12)
soft((1.55,.62,.55),(2.05,.78,1.16),k,.25)
# aviso luminoso
box((.86,-.125,1.985),(1.54,-.05,2.215),k,.010); box((.875,-.128,2.0),(1.525,-.124,2.20),mat('acrilico',(.030,.004,.004),.12,emit=(1,.03,.015),es=.10),.002); text('ON AIR',(1.2,-.1295,2.10),.150,mat('letra',emit=(1,.12,.07),es=7),extrude=.001); area((1.2,-.17,2.1),(1.2,-1.5,1.7),.6,.18,1.3,(1,.08,.04))
# microfone em primeiro plano à direita, estante com letra à esquerda, banqueta, fones
o=microfone(2.0,-1.32,1.46,.38,math.pi-.20)
P=[*tripe(0,0,1.06,.25,.28,k,.010)]; Q=[box((-.24,-.008,-.02),(.24,.0,.32),k,.004),box((-.24,-.055,-.02),(.24,0,-.012),k,.002),box((-.20,-.0115,.0),(-.005,-.0085,.29),mat('papel',(.80,.77,.70),.8),0),box((.005,-.0115,.0),(.20,-.0085,.29),mat('papel2',(.77,.74,.67),.8),0)]; ink=mat('tinta',(.05,.05,.06),.8)
for x0 in (-.185,.022):
    for i in range(17):
        if i in (0,5,6,11,12): continue
        x=x0; z=.27-i*.0155
        while x<x0+.155*(1 if i%3 else .8): w_=.008+.022*rnd(); Q.append(box((x,-.0125,z-.0028),(x+w_,-.0112,z+.0022),ink,0)); x+=w_+.006
    Q.append(box((x0,-.0125,.266),(x0+.09,-.0112,.275),ink,0))
Q+=[cyl((-.0,.0,.32),(.0,-.02,.37),.005,k,n=10),cyl((-.075,-.055,.375),(.075,-.055,.375),.014,k,n=20),cyl((0,-.02,.37),(0,-.055,.375),.005,k,n=10),box((-.07,-.062,.3595),(.07,-.048,.3615),mat('luz estante',emit=(1,.88,.70),es=14),0)]
e=join(Q); e.location=(.52,-1.02,1.06); e.rotation_euler=(-.24,0,-.22); e=join(P); e.location=(.52,-1.0,0); area((.52,-1.10,1.42),(.52,-.98,1.18),.14,.02,.9,(1,.88,.70))
def fone(p,rot):
    P=[tubo([(.080*math.cos(a),0,.095*math.sin(a)) for a in [i*math.pi/10 for i in range(11)]],.009,k),tubo([(.072*math.cos(a),0,.086*math.sin(a)) for a in [math.pi*(.2+.06*i) for i in range(11)]],.014,mat('forro fone',(.03,.024,.022),.6))]
    for s in (-1,1):
        q=torno([(0,.024),(.030,.022),(.044,.012),(.046,.0),(.045,-.012),(.036,-.022),(.020,-.022),(.018,-.012),(0,-.010)],k,(0,0,0),36); q.rotation_euler=(0,s*math.pi/2,0); q.location=(s*.082,0,-.035); P.append(q); q=torno([(.0,.025),(.026,.024),(.030,.0225)],alu,(0,0,0),36); q.rotation_euler=(0,s*math.pi/2,0); q.location=(s*.0825,0,-.035); P.append(q)
    o=join(P); o.location=p; o.rotation_euler=rot
cyl((.0,-.62,1.62),(.15,-.62,1.62),.010,alu,n=16); cyl((.145,-.62,1.62),(.152,-.62,1.62),.018,alu,n=20); fone((.105,-.62,1.525),(0,0,math.pi/2+.1)); cb=mat('cabo',(.013,.013,.014),.5)
tubo([(.10,-.70,1.45),(.11,-.70,1.1),(.13,-.66,.6),(.14,-.55,.12),(.20,-.40,.006),(.6,-.22,.006),(.95,-.09,.05),(1.0,-.075,.28)],.0032,cb)
torno([(0,.60),(.15,.60),(.165,.62),(.16,.655),(.11,.675),(0,.677)],_m('couro',lambda:mat('couro',(.05,.022,.013),.38)),(.44,-.42,0),40); [cyl((.44+.10*math.cos(a),-.42+.10*math.sin(a),.60),(.44+.19*math.cos(a),-.42+.19*math.sin(a),0),.012,frz,n=14) for a in (.6,2.17,3.74,5.31)]; [cyl((.44+.16*math.cos(a),-.42+.16*math.sin(a),.22),(.44+.16*math.cos(a+math.pi/2),-.42+.16*math.sin(a+math.pi/2),.22),.007,c,n=10) for a in (.6,2.17,3.74,5.31)]
torno([(0,0),(.031,0),(.033,.01),(.033,.15),(.014,.185),(.013,.205),(0,.205)],mat('garrafa',(.75,.85,.92),.06,trans=.9),(.40,-.40,.677),28); torno([(.015,.19),(.015,.212),(0,.212)],mat('tampa',(.05,.18,.45),.4),(.40,-.40,.677),20)
tubo([(1.98,-1.30,1.2),(2.04,-1.30,.6),(1.99,-1.32,.03),(1.75,-1.15,.006),(1.55,-.75,.006),(1.75,-.35,.006),(1.52,-.14,.02),(1.45,-.075,.28)],.0036,cb)
box((.92,-.10,.20),(1.52,-.03,.36),k,.006); [(cyl((.98+i*.08,-.10,.28),(.98+i*.08,-.104,.28),.013,c,n=18),cyl((.98+i*.08,-.104,.28),(.98+i*.08,-.105,.28),.009,esc,n=14)) for i in range(7)]; box((1.7,-.075,.62),(1.78,-.05,.74),mat('interruptor',(.62,.60,.55),.4),.003)
area((W/2,-L+.05,2.0),(W/2,0,1.1),1.6,.5,6,(.86,.82,1.0))
deliver('booth',float(os.environ.get('EXPO',.9)),spp=40)
