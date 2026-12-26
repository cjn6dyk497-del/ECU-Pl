# Capela de aldeia: reboco caiado, telhado de madeira com tesouras, piso de barro e sol da tarde.
import sys; sys.dont_write_bytecode=True
from rlib import *
from rlib import _m
sc=start(11); W,L,H=8.0,16.0,7.0; eye=camera(W,L,H,.6); rnd=random.random
cal=mark(plaster('cal',(.66,.59,.47),.36,.9,1.7),'R'); vao=plaster('cal vao',(.66,.59,.47),.36,.9,1.7); piso=mark(ladrilho('barro',(.36,.165,.085),(.25,.115,.062),(.20,.165,.13),.30,None,.007,rough=.42,vein=.25,bump=1.6),'G')
forro=mark(wood('forro',(.13,.055,.022),(.32,.155,.065),.55,1.2,1,0),'B'); viga=wood('viga',(.045,.020,.009),(.125,.058,.026),.6,.8,0,0); vigay=wood('viga y',(.045,.020,.009),(.125,.058,.026),.6,.8,1,0); vigaz=wood('viga z',(.045,.020,.009),(.125,.058,.026),.6,.8,2,0)
mad=wood('banco',(.075,.030,.012),(.21,.095,.040),.36,1.2,0,.35); pedra=plaster('pedra',(.42,.37,.29),.45,.85,1.4,2); ferro=mat('ferro',(.02,.018,.016),.55,.7); lat=latao(); k=preto()
EV=4.35; RG=H-.02                                     # beiral e cumeeira
box((-1,-L-.5,-.3),(W+1,3,0),piso,0)
# paredes laterais grossas com janelas de arco em chanfro
ys=(-2.6,-6.2,-9.8,-13.4); jw,jz,js=.86,1.75,3.05
def losango():                                       # vidro em losangos com fio de chumbo, levemente tingido
    m=mat('losango'); g=G(m); s=g.n.new('ShaderNodeSeparateXYZ'); g.t.links.new(g.pos(),s.inputs[0]); y,z=s.outputs[1],s.outputs[2]; a=g.math('DIVIDE',g.math('ADD',y,g.math('MULTIPLY',z,.62)),.17); b=g.math('DIVIDE',g.math('SUBTRACT',y,g.math('MULTIPLY',z,.62)),.17)
    f=lambda q:g.math('LESS_THAN',g.math('ABSOLUTE',g.math('SUBTRACT',g.math('FRACT',q),.5)),.055); ln=g.math('MAXIMUM',f(a),f(b)); cel=g('CombineXYZ',X=g.math('FLOOR',g.math('ADD',a,.5)),Y=g.math('FLOOR',g.math('ADD',b,.5))); r=g('TexWhiteNoise',Vector=cel)
    c=g.ramp(r,(0,(.86,.78,.55)),(.3,(.80,.84,.74)),(.55,(.92,.90,.82)),(.75,(.82,.66,.36)),(.88,(.70,.82,.80)),interp='CONSTANT'); em=g('AddShader',I0=g('BsdfTransparent',Color=c),I1=g('BsdfGlossy',Color=(.05,.05,.05,1),Roughness=.1))
    g.set(g.n['Material Output'],'Surface',g('MixShader',Fac=ln,I1=em,I2=g('BsdfDiffuse',Color=(.03,.03,.032,1)))); return m
lo=losango()
for x,s in ((0,1),(W,-1)):
    plate(rect(-L-.5,0,3,EV+.35),[arch(y,jz,jw,js) for y in ys],.55,vao,(x-s*.275,0,0),'yz',.0)
    for y in ys:
        a=arch(y,jz,jw,js); b=arch(y,jz-.16,jw+.34,js); n=len(a)
        malha('chanfro',[(x+s*.004,p,q) for p,q in b]+[(x-s*.30,p,q) for p,q in a],[(i,(i+1)%n,n+(i+1)%n,n+i) for i in range(n)],vao)
        plate(arch(y,jz,jw,js),[],.006,lo,(x-s*.40,0,0),'yz'); tubo([(x-s*.40,p,q) for p,q in arch(y,jz,jw,js)],.022,ferro,True,False)
        for z in (2.2,2.75): cyl((x-s*.385,y-jw/2,z),(x-s*.385,y+jw/2,z),.009,ferro,n=8)
        box((x-.34 if s>0 else x-.05,y-jw/2-.24,jz-.24),(x+.05 if s>0 else x+.34,y+jw/2+.24,jz-.17),pedra,.012)
    # recorte do reboco em volta do chanfro: chapa fina à frente da parede
    plate(rect(-L-.5,0,3,EV+.35),[arch(y,jz-.16,jw+.34,js) for y in ys],.012,cal,(x+s*.004,0,0),'yz')
    box((x-.03,-L-.5,0),(x+.03,0,.20),pedra,.01)
# parede do fundo do altar: arco triunfal e nicho
aw,asp=2.9,2.75
plate([(-.4,0),(W+.4,0),(W+.4,EV+.2),(W/2,RG+.2),(-.4,EV+.2)],[arch(W/2,.0,aw,asp),ring(W/2,5.75,.42,40)],.45,cal,(0,.225,0))
abs_=mark(plaster('abside',(.40,.46,.47),.35,.9,.9),'R'); R0=aw/2
grid(lambda u,v:(W/2-R0*1.02*math.cos(u*math.pi),.42+1.25*math.sin(u*math.pi),v*asp),48,8,abs_); grid(lambda u,v:(W/2-R0*1.02*math.cos(u*math.pi)*math.cos(v*math.pi/2),.42+1.25*math.sin(u*math.pi)*math.cos(v*math.pi/2),asp+R0*1.02*math.sin(v*math.pi/2)),48,16,abs_)
tubo([(p,-.015,q) for p,q in arch(W/2,0,aw+.10,asp)[1:]+arch(W/2,0,aw+.10,asp)[:1]],.075,pedra,False,False,8); tubo([(p,-.02,q) for p,q in arch(W/2,.0,aw+.42,asp)[1:]+arch(W/2,.0,aw+.42,asp)[:1]],.028,pedra,False,False)
for s in (-1,1): box((W/2+s*(aw/2+.10)-.14,-.10,asp-.10),(W/2+s*(aw/2+.10)+.14,.2,asp+.04),pedra,.02)
cv=vitral('oculo',((.05,.12,.55),(.65,.05,.03),(.85,.55,.10),(.06,.35,.18),(.75,.70,.5)),9,1.2,.05); plate(ring(W/2,5.75,.42,40),[],.006,cv,(0,.3,0)); tubo([(p,-.01,q) for p,q in ring(W/2,5.75,.46,40)],.05,pedra,True,False); box((W/2-.02,.27,5.33),(W/2+.02,.29,6.17),ferro,0); box((W/2-.42,.27,5.73),(W/2+.42,.29,5.77),ferro,0)
# telhado: tábuas ao longo da nave, caibros, terças e tesouras
sl=Vector((W/2,0,RG-EV)); ln=sl.length; ang=math.atan2(RG-EV,W/2)
for s in (-1,1):
    n=int(ln/.17)
    for i in range(n):
        u=(i+.5)/n; c=Vector((W/2+s*(W/2)*(1-u),0,EV+(RG-EV)*u)); y=-L-.5-rnd()*2
        while y<.1:
            l=3+rnd()*2.5; a,b=max(y,-L-.5),min(y+l,.2); y+=l
            if b-a>.05: o=box((c.x-ln/n/2+.002,a+.002,c.z+.04),(c.x+ln/n/2-.002,b-.002,c.z+.07),forro,.003); o.rotation_euler=(0,s*ang,0)
    for j in range(27): y=-j*.62-.3; p=Vector((W/2+s*(W/2+.1),y,EV-.07)); q=Vector((W/2,y,RG)); d=q-p; o=box((-.035,-.03,-d.length/2),(.035,.03,d.length/2),vigaz,.006); o.location=(p+q)/2-Vector((0,0,.03)); o.rotation_euler=(0,math.atan2(d.x,d.z),0)
    for u in (.33,.68): box((W/2+s*(W/2)*(1-u)-.07,-L-.5,EV+(RG-EV)*u-.22),(W/2+s*(W/2)*(1-u)+.07,.05,EV+(RG-EV)*u-.05),vigay,.012)
box((W/2-.06,-L-.5,RG-.25),(W/2+.06,.05,RG-.05),vigay,.012); box((-1,-L-.6,H+.6),(W+1,3,H+.7),k,0); box((-1.2,-L-.7,-.3),(W+1.2,-L-.5,H+.6),k,0)
for s in (-1,1): o=box((W/2+s*W/4-2.9,-L-.5,EV+(RG-EV)/2+.14),(W/2+s*W/4+2.9,.6,EV+(RG-EV)/2+.18),k,0); o.rotation_euler=(0,s*ang,0)
def barra(p,q,t,w,m=None):
    p,q=Vector(p),Vector(q); d=q-p; o=box((-t/2,-w/2,-d.length/2),(t/2,w/2,d.length/2),m or vigaz,.012); o.location=(p+q)/2; o.rotation_euler=(0,math.atan2(d.x,d.z),0); return o
for y in (-1.9,-5.4,-8.9,-12.4):
    z=EV-.02; box((-.2,y-.10,z-.13),(W+.2,y+.10,z+.13),viga,.018)
    barra((W/2,y,z),(W/2,y,RG-.12),.20,.16)
    for s in (-1,1):
        P=lambda u,dz=0:(W/2+s*W/2*(1-u),y,EV+(RG-EV)*u-.20+dz); barra(P(.0),P(.99),.19,.15); barra((W/2+s*.08,y,z+.35),P(.52),.14,.12)
        arco=lambda d:[(W/2+s*(W/2-1.12+(1.0+d)*math.cos(t)),z-1.12+(1.02+d)*math.sin(t)) for t in [q*math.pi/2/14 for q in range(15)]]
        plate(arco(.085)+arco(-.085)[::-1],[],.14,vigaz,(0,y,0),bv=.010)               # mão-francesa curva
        box((W/2+s*(W/2-.0)-.14,y-.11,z-1.25),(W/2+s*(W/2-.0)+.14,y+.11,z-1.02),pedra,.02)
        for a in (.10,.24): cyl((W/2+s*(W/2-.3-a),y-.115,z),(W/2+s*(W/2-.3-a),y-.10,z),.018,ferro,n=12)
    box((W/2-.05,y-.115,z-.17),(W/2+.05,y+.115,z+.30),ferro,.004)
# lampiões pendurados nas tesouras
vl=vidro('vidro lampiao',(1,.92,.78),.05); bul=mat('lamp',emit=(1,.62,.26),es=45)
def lampiao(x,y,z):
    P=[torno([(.0,.36),(.03,.35),(.05,.30),(.13,.24),(.135,.225),(.12,.22)],ferro,n=6),torno([(.0,-.02),(.09,-.02),(.10,0),(.10,.015),(.0,.015)],ferro,n=6),cyl((0,0,.36),(0,0,EV-z-.13),.006,ferro,n=8),ball((0,0,.12),.024,bul,16,(1,1,1.7)),cyl((0,0,.0),(0,0,.09),.014,_m('cera2',lambda:mat('cera2',(.7,.62,.45),.5)),n=12)]
    for i in range(6): a=i*math.pi/3; P.append(cyl((.095*math.cos(a),.095*math.sin(a),0),(.12*math.cos(a),.12*math.sin(a),.23),.005,ferro,n=6)); b=a+math.pi/3; P.append(malha('v',[(.093*math.cos(a),.093*math.sin(a),.01),(.093*math.cos(b),.093*math.sin(b),.01),(.118*math.cos(b),.118*math.sin(b),.225),(.118*math.cos(a),.118*math.sin(a),.225)],[(0,1,2,3)],vl))
    o=join(P); o.location=(x,y,z); luz((x,y,z+.13),42,(1,.66,.34),.05)
for y in (-1.9,-5.4,-8.9): lampiao(1.75,y,3.15); lampiao(W-1.75,y,3.15)
# altar: degraus, mesa, toalha, cruz, velas, flores
box((1.4,-2.3,0),(W-1.4,1.7,.16),pedra,.02); box((1.9,-1.85,.16),(W-1.9,1.7,.32),pedra,.02); z0=.32
box((W/2-1.0,-.45,z0),(W/2+1.0,.25,z0+.88),mad,.015); [plate(arch(W/2-.66+i*.66,z0+.12,.5,z0+.5,.5),[],.03,vigaz,(0,-.455,0),bv=.01) for i in range(3)]
lin=fabric('linho',(.74,.71,.64),260); box((W/2-1.1,-.52,z0+.88),(W/2+1.1,.32,z0+.93),mad,.01); box((W/2-1.12,-.54,z0+.931),(W/2+1.12,.32,z0+.937),lin,.002); grid(lambda u,v:(W/2-1.12+2.24*u,-.545-.012*math.sin(u*70+2*math.sin(u*9))*v,z0+.936-(.24+.012*abs(math.sin(u*56)))*v),160,8,lin)
cz=wood('cruz',(.09,.035,.014),(.24,.11,.045),.35,1.5,2,.4); box((W/2-.055,1.45,1.55),(W/2+.055,1.55,3.55),cz,.01); box((W/2-.50,1.44,2.75),(W/2+.50,1.555,2.86),cz,.01)
def cast(x,y,z,h,v=.26): torno([(.08,0),(.08,.015),(.03,.04),(.016,.08),(.024,h*.45),(.013,h*.55),(.02,h*.88),(.05,h*.96),(.052,h)],lat,(x,y,z),24); vela(x,y,z+h,v)
for q in (-.85,-.62,.62,.85): cast(W/2+q,-.10,z0+.937,.26 if abs(q)<.7 else .36)
luz((W/2-.75,-.35,z0+1.55),9,(1,.55,.22),.08); luz((W/2+.75,-.35,z0+1.55),9,(1,.55,.22),.08)
for q in (-1.55,1.55): cast(W/2+q,-.9,z0,1.15,.45)
folh=mat('folha',(.045,.10,.03),.6); flo=[mat('flor%d'%i,c_,.6) for i,c_ in enumerate(((.80,.75,.66),(.72,.40,.36),(.75,.58,.20)))]
def vaso(x,y,z,s=1):
    P=[torno([(.09,0),(.10,.02),(.05,.08),(.12,.26),(.13,.34),(.09,.42),(.11,.45)],lat)]
    for i in range(60):
        a,t=rnd()*6.283,rnd(); r_=.26*math.sqrt(rnd()); c_=Vector((r_*math.cos(a),r_*math.sin(a),.52+.38*t*(1-r_))); P.append(ball(c_,.022+.022*rnd(),random.choice(flo),8,(1,1,.75)))
        if i<34: q=Vector((1.25*r_*math.cos(a+1),1.25*r_*math.sin(a+1),.50+.42*rnd())); P.append(malha('f',[(0,0,.42),tuple(q*.55+Vector((.02,.02,.2))),tuple(q),tuple(q*.55+Vector((-.02,-.02,.2)))],[(0,1,2,3)],folh))
    o=join(P); o.location=(x,y,z); o.scale=(s,s,s)
vaso(W/2-1.95,-.55,z0,1.1); vaso(W/2+1.95,-.55,z0,1.1); vaso(W/2,.12,z0+.937,.55)
# ambão, cadeira, quadro de hinos, imagens nas paredes, pia
P=[box((-.24,-.2,0),(.24,.2,.06),mad,.01),box((-.09,-.08,.06),(.09,.08,1.0),mad,.01),box((-.28,-.22,-.02),(.28,.22,.02),mad,.008,(.45,0,0))]; P[2].location=(0,0,1.08); P.append(box((-.2,-.17,1.115),(.2,.13,1.13),lin,.002,(.45,0,0))); o=join(P); o.location=(W/2-2.0,-1.75,.16); o.rotation_euler=(0,0,.4)
P=[box((-.27,-.25,.40),(.27,.25,.45),mad,.01),box((-.27,.21,.45),(.27,.26,1.25),mad,.01),plate(arch(0,1.24,.50,1.26,0),[],.05,mad,(0,.235,0),bv=.006),soft((-.25,-.23,.44),(.25,.20,.51),fabric('verm',(.20,.02,.018)),.3)]+[box((a-.025,b-.025,0),(a+.025,b+.025,.72 if b<0 else .45),mad,.006) for a in (-.25,.25) for b in (-.22,.22)]+[box((a-.03,-.25,.70),(a+.03,.24,.74),mad,.008) for a in (-.25,.25)]; o=join(P); o.location=(W/2+2.05,-.75,.16); o.rotation_euler=(0,0,-.35)
box((.95,-.04,2.0),(1.55,-.0,2.95),mad,.01); num=mat('numero',(.75,.72,.64),.6)
for i,t in enumerate(('214','87','356')): text(t,(1.25,-.045,2.72-i*.26),.20,num)
box((W-1.55,-.05,2.05),(W-.95,0,2.9),mad,.01); plate(arch(W-1.25,2.12,.42,2.5),[],.01,mat('fundo quadro',(.30,.20,.08),.5,.4),(0,-.055,0)); torno([(.07,0),(.08,.05),(.06,.18),(.075,.32),(.045,.42),(.045,.47),(.0,.52)],pedra,(W-1.25,-.07,2.17),20,(1,.6,1))
for x,s in ((0,1),(W,-1)):
    for y in (-4.4,-8.0,-11.6): # cruzes da via-sacra
        box((x-.03,y-.17,1.95),(x+.035,y+.17,2.42),mad,.008); box((x-.03,y-.12,2.0),(x+.045,y+.12,2.37),pedra,.01); box((x-.03,y-.015,2.42),(x+.03,y+.015,2.62),mad,.003); box((x-.03,y-.06,2.53),(x+.03,y+.06,2.56),mad,.003)
# bancos e passadeira
liv=[mat('livro%d'%i,c_,.6) for i,c_ in enumerate(((.13,.018,.014),(.022,.030,.055),(.085,.045,.022)))]
bl=[banco_igreja(2.45,mad,.90,livros=liv) for _ in range(4)]
for i in range(12):
    y=-3.6-i*.98
    for x in (.42,W-.42-2.45): o=copy(bl[int(rnd()*4)],(x+rnd()*.02,y+rnd()*.03,0),(0,0,(rnd()-.5)*.012))
for o in bl: bpy.data.objects.remove(o)
pas=fabric('passadeira',(.235,.022,.018),240); g=G(pas); g.out(Base_Color=g.mix(.75,(.27,.026,.02,1),g.ramp(g('TexNoise',Vector=g.pos((1,.35,1)),Scale=2.5,Detail=8),(.32,.45),(.62,1.0)),'MULTIPLY'))
grid(lambda u,v:(W/2-.55+1.1*u+.008*math.sin(v*17),-2.3-(L-2.2)*v,.010+.004*math.sin(v*61+u*3)*math.sin(u*math.pi)),14,200,pas,True,.008)
for q in (-.50,.50): grid(lambda u,v:(W/2+q-.018+.036*u+.008*math.sin(v*17),-2.3-(L-2.2)*v,.0185+.003*math.sin(v*61)),2,200,mat('galao',(.42,.27,.08),.6))
# luz: sol baixo pela direita, céu nas janelas
sd=Vector((-.74,.20,-.46)).normalized(); sol(sd,150,(1,.70,.38),.6); ceu((.72,.84,1.0),3.0); box((-60,-60,-1),(60,60,-.9),mat('grama',(.10,.13,.05),.9),0)
for y in ys: area((.12,y,2.6),(W/2,y,1),.8,1.6,30,(.80,.88,1.0)); area((W-.12,y,2.6),(W/2,y,1),.8,1.6,34,(1,.90,.74))
area((W/2,-L+.4,4.0),(W/2,-6,2),4,1.5,46,(1,.86,.68)); spot((W/2,-2.2,4.1),(W/2,1.4,2.6),130,(1,.74,.44),70,.8,.1)
jan=[('x',W+.40,y,jw,jz,js,jw/2,(1.0,.72,.42)) for y in ys]
def post(img,z,pos): return raios(img,pos,eye,sd,jan,.062,lim=lambda p:(p[...,0]>0)&(p[...,0]<W))
deliver('chapel',float(os.environ.get('EXPO',.7)),post=post,spp=36)
