# Casa de shows pequena: palco baixo pronto para a noite, bar iluminado, tijolo e fumaça. Sala vazia, antes de abrir.
import sys; sys.dont_write_bytecode=True
from rlib import *
from rlib import _m,_obj
sc=start(9); W,L,H=9.0,14.0,3.6; eye=camera(W,L,H,.7); rnd=random.random; k=preto(); c=cromo(); lat=latao()
tij=mark(stone('tijolo',(.27,.095,.055),(.15,.052,.034),(.17,.15,.125),.225,.075,.011,'auto',.80,.006,1.3,.55),'R')
piso=mark(ilha(wood('piso',(.060,.026,.012),(.165,.080,.038),.26,1,1,.35)),'G'); teto=mark(fabric('teto',(.045,.036,.046),200),'B')
jois=wood('barrote',(.040,.024,.018),(.085,.052,.036),.75,1,0,0); mad=wood('madeira',(.050,.021,.009),(.15,.065,.027),.30,1.2,1,.5); madx=wood('madeira x',(.050,.021,.009),(.15,.065,.027),.30,1.2,0,.4); couro=mat('couro',(.10,.014,.012),.36); g=G(couro); g.out(Normal=g.bump(g('TexVoronoi',Vector=g.co(),Scale=160),.25,.002)); aco=mat('aco',(.30,.31,.33),.38,.9); vel=fabric('veludo',(.105,.014,.030),300)
# casca
pecas((W,-L-.4,-.012),(0,1,0),(-1,0,0),10,72,1.47,W/72,piso,gap=.002,tilt=.0006,thick=.012,ch=.0012,bond=.37); box((-.2,-L-.5,-.3),(W+.2,.3,-.013),mark(mat('contrapiso',(.02,.012,.008),.9),'G'),0)
box((-.3,-L-.5,0),(0,.3,H),tij,0); box((W,-L-.5,0),(W+.3,.3,H),tij,0); box((-.3,0,0),(W+.3,.3,H),tij,0); box((-.3,-L-.6,0),(W+.3,-L-.4,H),k,0)
grid(lambda u,v:(W*u,-(L+.4)*v,H-.004-.02*abs(math.sin(v*math.pi*16))),2,320,teto); box((-.3,-L-.5,H+.01),(W+.3,.3,H+.2),k,0)
for i in range(13): y=-3.9-i*.82; box((0,y-.03,H-.20),(W,y+.03,H),jois,.004)
for x in (0,W): box((x-.018,-L-.4,0),(x+.018,0,.16),k,.004)
# duto de ar, eletrodutos e grade de iluminação
zinco=mat('zinco',(.42,.43,.45),.34,.95); g=G(zinco); g.out(Roughness=g.range(g('TexNoise',Vector=g.co(),Scale=5,Detail=6),.3,.7,.22,.5))
cyl((.62,-L-.4,H-.52),(.62,-3.6,H-.52),.21,zinco,n=48); [torno([(.212,-.03),(.226,-.02),(.226,.02),(.212,.03)],zinco,(.62,-3.7-i*1.18,H-.52)).__setattr__('rotation_euler',(math.pi/2,0,0)) for i in range(9)]; tubo([(.62,-3.62,H-.52),(.62,-3.45,H-.52),(.80,-3.35,H-.55)],.205,zinco)
for i in range(4): box((.45,-4.6-i*2.4,H-.76),(.79,-4.2-i*2.4,H-.72),aco,.004)
for x in (1.25,1.32,7.9): cyl((x,-L-.4,H-.23),(x,-.2,H-.23),.014,aco,n=12)
def trelica(p,q,s=.24):
    p,q=Vector(p),Vector(q); d=(q-p); n=int(d.length/s); u=d.normalized(); a=u.orthogonal().normalized(); a=Vector((0,0,1)); b=u.cross(a); P=[]; cs=[p+a*(s/2*i)+b*(s/2*j) for i in (-1,1) for j in (-1,1)]
    for q_ in cs: P.append(cyl(q_,q_+d,.021,aco,n=14))
    for i in range(n):
        for a_,b_ in ((0,1),(2,3),(0,2),(1,3)): e=u*(d.length/n); P.append(cyl(cs[a_]+e*i,cs[b_]+e*(i+1),.009,aco,n=8))
    return join(P)
ty,tz=-3.55,H-.42; trelica((.9,ty,tz),(W-.9,ty,tz)); trelica((1.1,-1.0,H-.36),(W-1.1,-1.0,H-.36))
for x in (.95,W-.95): cyl((x,ty,tz),(x,ty,H),.012,aco,n=8)
# palco
sx0,sx1,sy,sh=.95,W-.95,-3.35,.58
pal=ilha(wood('palco',(.016,.013,.012),(.040,.032,.028),.42,1,0,.1)); pecas((sx0,sy,sh),(1,0,0),(0,1,0),6,24,(sx1-sx0)/6,-sy/24,pal,gap=.002,tilt=.0005,thick=.012,bond=.43); box((sx0,sy,0),(sx1,0,sh-.012),k,0)
box((sx0,sy-.03,0),(sx1,sy,sh+.004),madx,.006); box((sx0,sy-.045,sh-.05),(sx1,sy-.0,sh+.012),aco,.004); [box((sx0+.15+i*.86,sy-.040,.07),(sx0+.90+i*.86,sy-.028,sh-.10),k,.006) for i in range(8)]
for i in range(2): box((1.25,sy-.36+i*.0-.30*i,0),(2.05,sy-.03-.30*i,sh*(2-i)/3),k,.008); box((1.25,sy-.36-.30*i,sh*(2-i)/3),(2.05,sy-.33-.30*i,sh*(2-i)/3+.004),aco,.001)
cortina(sx0+.0,sx1,-.16,sh,H-.16,vel,34,.075,n=700)
# letreiro de neon
ros,azu,amb=(1,.07,.32),(.10,.42,1),(1,.50,.10); X=lambda x:W/2+x; Z=lambda z:2.62+z; Y=-.36
box((X(-1.02),-.34,Z(-.43)),(X(1.02),-.27,Z(.43)),k,.01)
def let(ps,dx,cor=amb): neon([(X(dx+a),Y,Z(b)) for a,b in ps],.0125,cor,5)
let([(0,.24),(0,-.20),(.02,-.22),(.26,-.22)],-.76); let([(0,.24),(0,-.22)],-.30); let([(0,.24),(.15,-.20),(.17,-.20),(.32,.24)],-.10); let([(.27,.24),(.02,.24),(0,.22),(0,-.20),(.02,-.22),(.27,-.22)],.42); let([(0,0),(.22,0)],.42)
rr=lambda w,h,r_:[(sx*(w-r_)+r_*math.cos(a+b),sz*(h-r_)+r_*math.sin(a+b)) for sx,sz,a in ((1,1,0),(-1,1,math.pi/2),(-1,-1,math.pi),(1,-1,1.5*math.pi)) for b in (0,.52,1.05,1.57)]
neon([(X(a),Y,Z(b)) for a,b in rr(.95,.37,.16)],.0125,ros,5,True); neon([(X(a),Y,Z(b)) for a,b in rr(1.0,.42,.18)],.009,azu,5,True)
area((W/2,-.5,2.62),(W/2,-4,1.5),2,.8,26,(1,.20,.42))
# instrumentos no palco
import instrumentos as I
box((W/2-1.32,-2.30,sh),(W/2+1.32,-.28,sh+.18),k,.01); I.drums((W/2,-1.27,sh+.18),0,((.075,.010,.008),(.30,.040,.024)),(.34,.31,.27))
I.E.caixa('original',(1.75,-.85,sh),.08); I.E.cabecote('original',(1.75,-.80,sh+.762),.08); I.amp((2.70,-1.55,sh),.10,'tweed'); I.E.caixa('modern',(6.95,-.85,sh),-.08); I.E.cabecote('modern',(6.95,-.80,sh+.762),-.08); I.amp((6.30,-1.65,sh),-.12,'preto',I.explosao((.10,.30,.34),(.02,.09,.12),(.006,.012,.016)))
# piano de cauda no salão, à esquerda, tampa para a pista
I.piano((1.82,-7.0,0),1.14)
for p,t,e in (((3.3,-9.0,H-.35),(1.8,-7.1,.8),4200),((1.0,-4.4,H-.35),(1.9,-6.7,1.1),1500)): spot(p,t,e,(1,.72,.46) if e>999 else (.45,.35,1),38,.7,.07); q=Vector(p); d=(Vector(t)-q).normalized(); cyl(q-d*.30,q-d*.02,.085,k,r2=.105,n=28,bv=.004)
for x,y,h,a in ((W/2,-2.75,1.50,-math.pi/2),(2.6,-2.6,1.48,-1.5),(6.45,-2.6,1.50,-1.65)): o=microfone(x,y,h,.30,a,'din'); o.location.z=sh
def retorno(x,y,rot):
    P=[malha('w',[(-.30,0,0),(.30,0,0),(.30,.42,0),(-.30,.42,0),(-.30,.05,.16),(.30,.05,.16),(.30,.40,.36),(-.30,.40,.36)],[(0,1,2,3),(4,7,6,5),(0,4,5,1),(1,5,6,2),(2,6,7,3),(3,7,4,0)],k)]; g_=_m('tela metal',lambda:mat('telametal',(.03,.03,.033),.5,.6)); o=box((-.28,-.20,0),(.28,.20,.012),g_,.004); o.location=(0,.225,.268); o.rotation_euler=(.52,0,0); P.append(o)
    o=join(P); o.location=(x,y,sh); o.rotation_euler=(0,0,rot)
for x,r_ in ((2.55,.12),(4.1,.05),(5.0,-.05),(6.5,-.12)): retorno(x,-3.25,r_)
# caixas do som principal
gr=fabric('grade pa',(.022,.022,.024),500)
for x in (.48,W-.48):
    for z0,z1,w_ in ((0,.62,.72),(.62,1.24,.72),(1.26,2.35,.56)):
        box((x-w_/2,-3.75,z0+.01),(x+w_/2,-3.05,z1),k,.014); box((x-w_/2+.03,-3.765,z0+.04),(x+w_/2-.03,-3.74,z1-.03),gr,.004)
        if z1<2: cyl((x,-3.768,(z0+z1)/2),(x,-3.7,(z0+z1)/2),.235,mat('falante',(.02,.02,.021),.55),n=48)
    [box((x+s_*.36-.012,-3.4,z_-.05),(x+s_*.36+.012,-3.3,z_+.05),aco,.003) for s_ in (-1,1) for z_ in (.33,.95)]
# refletores PAR com cores; feixes ficam para o post
cor={'r':(1,.06,.20),'m':(1,.10,.62),'b':(.10,.28,1),'c':(.12,.72,1),'a':(1,.52,.16),'v':(.42,.14,1)}; F=[]
def par(p,t,q,e=260,ang=17,feixe=1):
    p,t=Vector(p),Vector(t); d=(t-p).normalized(); cyl(p-d*.18,p+d*.06,.075,k,r2=.095,n=28,bv=.003); lm=_m('lente'+q,lambda:mat('lente',emit=[.25+.75*z for z in cor[q]],es=26)); cyl(p+d*.061,p+d*.063,.082,lm,n=28); s_=(d.cross(Vector((0,0,1)))).normalized()
    tubo([p-d*.05+s_*.105,p-d*.05+s_*.105+Vector((0,0,.13)),p-d*.05-s_*.105+Vector((0,0,.13)),p-d*.05-s_*.105],.006,aco,smooth=False); spot(p+d*.09,t,e,cor[q],ang*2.1,.6,.05)
    if feixe: F.append((tuple(p+d*.08),tuple(d),ang*.62,[z*feixe for z in cor[q]],4.0))
for x,t,q in ((1.6,(3.0,-1.0,sh),'b'),(2.45,(4.3,-1.6,sh),'m'),(3.35,(2.4,-.8,sh+.8),'a'),(4.1,(W/2,-2.6,sh),'c'),(4.95,(W/2,-1.4,sh+.6),'a'),(5.7,(6.7,-.8,sh+.6),'m'),(6.55,(4.8,-1.6,sh),'v'),(7.4,(6.0,-1.0,sh),'b')): par((x,ty-.02,tz-.24),t,q,2000)
for x,t,q in ((2.0,(3.1,-5.6,0),'v'),(3.6,(3.9,-5.4,0),'b'),(5.4,(5.1,-5.4,0),'m'),(7.0,(5.9,-5.6,0),'c')): par((x,-1.0,H-.58),t,q,520,13,.8)
# bar à direita
by0,by1=-11.2,-4.9; bx=W-1.72; mar=ladrilho('tampo bar',(.035,.028,.026),(.03,.024,.022),(.03,.024,.022),3,None,.0005,'xy',.12,vein=.5)
box((bx,by0,0),(bx+.10,by1,1.06),mad,.006); box((bx+.1,by0,0),(bx+.62,by0+.06,1.06),madx,.006); box((bx+.1,by1-.06,0),(bx+.62,by1,1.06),madx,.006); box((bx-.12,by0-.05,1.06),(bx+.66,by1+.05,1.115),mar,.010)
n=9; pit=(by1-by0)/n
for i in range(n): y=by0+i*pit; [box((bx-.018,y+a,.16+b),(bx+.01,y+c_,.16+d),mad,.006) for a,b,c_,d in ((.06,0,.13,.80),(pit-.13,0,pit-.06,.80),(.13,0,pit-.13,.08),(.13,.72,pit-.13,.80))]
cyl((bx-.17,by0+.05,.20),(bx-.17,by1-.05,.20),.022,lat,n=20); [cyl((bx-.17,by0+.4+i*1.1,.20),(bx,by0+.4+i*1.1,.20),.014,lat,n=12) for i in range(6)]; box((bx-.03,by0,.0),(bx,by1,.10),k,.003)
fl=mat('fita bar',emit=(1,.42,.12),es=11); box((bx-.085,by0,1.045),(bx-.07,by1,1.055),fl,0); area((bx-.09,(by0+by1)/2,1.03),(bx-.05,(by0+by1)/2,0),by1-by0,.03,40,(1,.46,.16),150)
espel=mat('espelho',(.55,.52,.48),.06,1); box((W-.03,by0+.2,1.12),(W-.02,by1-.2,2.62),espel,0); box((W-.42,by0,0),(W-.0,by1,.95),mad,.01); box((W-.45,by0,.95),(W,by1,1.0),mar,.006); box((W-.30,by0+.1,2.62),(W,by1-.1,2.74),mad,.01)
for y in (by0+.12,(by0+by1)/2,by1-.18): box((W-.28,y,1.0),(W,y+.06,2.62),mad,.006)
cg=((.015,.055,.020),(.16,.055,.010),(.55,.42,.22),(.75,.80,.78),(.10,.16,.35),(.30,.02,.02),(.62,.30,.05)); gm=[]
for i,q in enumerate(cg): m=mat('garrafa%d'%i,q,.05,trans=.82,coat=.3); m.node_tree.nodes['Principled BSDF'].inputs['IOR'].default_value=1.3; gm.append(m)
rot=[mat('rotulo%d'%i,q,.7) for i,q in enumerate(((.60,.54,.42),(.05,.05,.055),(.45,.10,.05),(.55,.42,.12)))]; caps=(k,lat,mat('capsula',(.35,.03,.03),.4)); gs=[]
for i in range(16):
    r_=.034+.012*rnd(); h=.20+.07*rnd(); t=.27+.08*rnd(); P=[torno([(0,0),(r_,.004),(r_,h*.80),(r_*.75,h*.95),(.013,h*1.12),(.012,t),(.0,t)],gm[i%7],n=24),torno([(r_+.0008,h*.18),(r_+.0008,h*.62)],rot[int(rnd()*4)],n=24),torno([(.0145,t-.03),(.0145,t+.012),(0,t+.012)],caps[int(rnd()*3)],n=16)]; gs.append(join(P,(0,0,0)))
for z in (1.12,1.60,2.08):
    if z>1.2: box((W-.26,by0+.15,z-.03),(W-.03,by1-.15,z),vidro('prateleira',(.8,.95,.9)),0); box((W-.27,by0+.15,z-.034),(W-.262,by1-.15,z+.004),lat,0)
    for fila,x in ((0,W-.10),(1,W-.19)):
        y=by0+.24+fila*.05
        while y<by1-.22:
            if abs(y-(by0+by1)/2)>.09 and rnd()<.93: o=copy(gs[int(rnd()*16)],(x+.02*rnd(),y,z),(0,0,rnd()*6)); 
            y+=.105+.03*rnd()
    q=box((W-.03,by0+.2,z-.01),(W-.012,by1-.2,z+.0),fl,0); q.visible_diffuse=False; area((W-.22,(by0+by1)/2,z+.42),(W-.12,(by0+by1)/2,z),by1-by0-.5,.06,30,(1,.58,.26),110)
for o in gs: o.location=(0,0,-9)
cop=vidro('copo',(.97,.98,.98)); cp=torno([(0,.006),(.030,.006),(.036,.11),(.034,.11),(.028,.012),(0,.012)],cop,(0,0,-9),24)
for i in range(16): copy(cp,(bx+.42+.09*(i%2),by0+1.0+(i//2)*.09,1.115))
P=[torno([(.05,0),(.055,.02),(.03,.04),(.03,.26),(.05,.28),(.05,.34),(0,.36)],lat)]; [P.extend((cyl((-.11,s_*.075,.31),(-.03,s_*.075,.31),.013,c,n=12),cyl((-.03,s_*.075,.32),(-.05,s_*.075,.46),.011,k,r2=.016,n=12),cyl((-.11,s_*.075,.31),(-.115,s_*.075,.26),.008,c,n=10))) for s_ in (-1,0,1)]; P.append(cyl((0,-.12,.31),(0,.12,.31),.032,lat,n=24)); o=join(P); o.location=(bx+.30,-7.4,1.115)
for i in range(7):                                   # pendentes sobre o balcão
    y=by0+.5+i*.88; cyl((bx+.2,y,2.42),(bx+.2,y,H),.004,k,n=6); torno([(.115,0),(.105,.05),(.05,.12),(.022,.15),(.02,.19)],k,(bx+.2,y,2.26),32); torno([(.112,0),(.102,.048),(.045,.115)],lat,(bx+.2,y,2.258),32); ball((bx+.2,y,2.30),.032,mat('bulbo%d'%i,emit=(1,.55,.20),es=28),16); spot((bx+.2,y,2.26),(bx+.2,y,0),26,(1,.62,.30),110,.6,.04)
def banqueta(x,y,h=.76,enc=False):
    P=[torno([(0,h-.03),(.165,h-.03),(.18,h),(.175,h+.035),(.14,h+.06),(0,h+.062)],couro,n=40),torno([(.172,h-.035),(.184,h-.03),(.184,h-.005),(.172,h)],c,n=40)]+[cyl((.10*math.cos(a),.10*math.sin(a),h-.02),(.20*math.cos(a),.20*math.sin(a),0),.012,k,n=12) for a in (.8,2.37,3.94,5.5)]+[tubo([(.165*math.cos(a),.165*math.sin(a),.26) for a in [q*math.pi/12 for q in range(24)]],.009,c,True)]
    o=join(P); o.location=(x,y,0); o.rotation_euler=(0,0,rnd()*3); return o
bq=banqueta(bx-.52,by0+.45)
for i in range(1,8): copy(bq,(bx-.50-.08*rnd(),by0+.45+i*.78+.06*rnd(),0),(0,0,rnd()*6))
# esquerda: sofá de couro encostado, mesas altas e velas
for i in range(2):
    y=-12.0+i*1.75; box((.02,y,.0),(.58,y+1.70,.24),k,.01); soft((.04,y+.01,.24),(.66,y+1.69,.46),couro,.30,wr=.004)
    for j in range(5): soft((.02,y+.02+j*.336,.42),(.20,y+.345+j*.336,1.02),couro,.35,wr=.003)
    box((0,y,1.0),(.16,y+1.70,1.06),mad,.01)
    tx,ty_=1.12,y+.85; torno([(0,.70),(.30,.70),(.31,.71),(.31,.73),(.30,.74),(0,.74)],madx,(tx,ty_,0),48); cyl((tx,ty_,.02),(tx,ty_,.70),.032,k,n=20); torno([(0,0),(.22,0),(.22,.012),(.05,.03)],k,(tx,ty_,0),40)
    torno([(.0,.0),(.036,0),(.042,.08),(.040,.08),(.034,.01)],vidro('castical%d'%i,(1,.45,.2)),(tx,ty_,.74),24); vela(tx,ty_,.745,.03,.016); luz((tx,ty_,.86),3.2,(1,.52,.18),.03)
    copy(bq,(1.62+.06*rnd(),ty_-.25+.5*rnd(),0),(0,0,rnd()*6),(1,1,.62))
# cartazes e arandelas nos tijolos
def cartaz(y,z,cs,sd=0,seed=0):
    m=mat('cartaz%d'%seed,rough=.75); g=G(m); p=g.co(); r_=g('VectorMath','Value',operation='LENGTH',I0=g('VectorMath',operation='SUBTRACT',I0=p,I1=(0,.08*(seed%3-1),.06))); t=g.math('FRACT',g.math('MULTIPLY',r_,5+seed*1.7)) if seed%2 else g.math('FRACT',g.math('MULTIPLY',g('TexNoise',Vector=p,Scale=3.2+.4*seed,Detail=1,Distortion=1.2),9)); g.out(Base_Color=g.mix(.5,g.ramp(t,(0,cs[0]),(.5,cs[1]),(.8,cs[2]),interp='CONSTANT'),g.ramp(g('TexNoise',Vector=p,Scale=14,Detail=8),(.35,.35),(.6,1.0)),'MULTIPLY')); x=0 if sd==0 else W; s_=1 if sd==0 else -1
    box((x,y-.22,z-.31),(x+s_*.004,y+.22,z+.31),m,0); box((x,y-.17,z-.27),(x+s_*.006,y+.17,z-.20),mat('faixa',(.6,.55,.45),.7),0)
cs=(((.55,.46,.30),(.30,.03,.03),(.04,.04,.05)),((.03,.06,.14),(.60,.45,.15),(.55,.50,.40)),((.45,.10,.04),(.05,.05,.05),(.60,.52,.38)),((.05,.14,.12),(.60,.50,.32),(.42,.10,.05)))
for i,(y,z) in enumerate(((-4.75,1.95),(-5.35,1.88),(-6.0,2.0),(-7.7,1.92),(-8.35,2.02),(-10.1,1.95),(-10.8,1.9))): cartaz(y,z,cs[i%4],0,i)
nx=.05; cyl((0,-6.95,2.15),(.03,-6.95,2.15),.34,k,n=64,bv=.004); neon([(nx,-6.95+.28*math.cos(a),2.15+.28*math.sin(a)) for a in [q*math.pi/12 for q in range(24)]],.010,azu,5,True); neon([(nx,-6.95-.02+.0*q,2.15+z_) for q,z_ in ((0,.18),(0,-.02))],.010,ros,5); neon([(nx,-7.03+.07*math.cos(a),2.10+.05*math.sin(a)) for a in [q*math.pi/8 for q in range(16)]],.010,ros,5,True); neon([(nx,-6.97,2.33),(nx,-6.88,2.27),(nx,-6.86,2.18)],.010,ros,5); luz((.30,-6.95,2.15),9,(.35,.40,1),.2)
for y in (-4.4,-7.35,-9.3,-12.3): spot((.30,y,.12),(.02,y+.1,2.6),330,(.10,.42,1),75,.9,.06); cyl((.30,y,.0),(.30,y,.10),.05,k,n=20)
for y in (-4.3,-12.4): spot((W-.30,y,.12),(W-.02,y+.1,2.6),330,(1,.10,.45),75,.9,.06)
# globo espelhado
gb=mat('globo',(.80,.80,.84),.24,.85); g=G(gb); bm=bmesh.new(); bmesh.ops.create_uvsphere(bm,u_segments=44,v_segments=28,radius=.20); bmesh.ops.split_edges(bm,edges=bm.edges[:])
for f in bm.faces:
    a=Vector((rnd()-.5,rnd()-.5,rnd()-.5))*.05; q=f.calc_center_median()
    for v in f.verts: v.co=q+(v.co-q)*.90+f.normal*(v.co-q).dot(a)
ball((W/2,-8.6,H-.66),.194,k,24); o=_obj('globo',bm,gb,(W/2,-8.6,H-.66)); cyl((W/2,-8.6,H-.46),(W/2,-8.6,H),.006,aco,n=8)
for dx,q in ((-1.6,(1,.55,.85)),(1.5,(.55,.8,1)),(.2,(1,.9,.75))): spot((W/2+dx,-10.6,H-.5),(W/2,-8.6,H-.66),55,q,16,.4,.05)
for i in range(70):                                  # pontinhos de luz do globo
    d=Vector((rnd()-.5,rnd()-.5,(rnd()-.62)*.9)).normalized(); o_=Vector((W/2,-8.6,H-.66)); spot(o_+d*.3,o_+d,1.6+1.5*rnd(),random.choice((cor['c'],cor['m'],(1,.8,.6))),2.2,.5,.004)
# cabos no palco e fita no chão, setlist
cb=mat('cabo',(.012,.012,.013),.5)
for p in ([(W/2,-2.75),(4.2,-2.4),(3.6,-2.6),(3.1,-1.6),(2.9,-1.0)],[(2.6,-2.6),(2.2,-2.2),(1.6,-2.5),(1.3,-1.6),(1.4,-.5)],[(6.45,-2.6),(6.9,-2.3),(6.7,-1.7),(7.4,-1.3),(7.5,-.5)]): tubo([(a,b,sh+.006) for a,b in p],.0045,cb)
for x in (4.25,2.35,6.7): box((x,-3.0,sh),(x+.15,-2.79,sh+.002),mat('lista',(.6,.58,.52),.8),0,(0,0,.2*rnd()))
area((3.6,-8.6,3.0),(1.7,-7.0,.9),1.6,1.0,46,(1,.74,.52),95)
# contraluz no pano de fundo, luz de frente e luz geral de serviço
for i,q in enumerate('mvbvm'): x=sx0+.7+i*(sx1-sx0-1.4)/4; spot((x,-.55,sh+.08),(x,-.12,2.4),800,cor[q],95,.9,.08); box((x-.09,-.62,sh),(x+.09,-.48,sh+.12),k,.01)
for x,t in ((2.6,3.4),(6.4,5.4)): spot((x,-6.2,H-.35),(t,-1.3,sh+.7),1900,(1,.74,.50),40,.7,.06); d=(Vector((t,-1.3,sh+.7))-Vector((x,-6.2,H-.35))).normalized(); q=Vector((x,-6.2,H-.36)); cyl(q-d*.32,q-d*.02,.085,k,r2=.105,n=28,bv=.004); cyl(q-d*.17,(x,-6.03,H-.2),.012,aco,n=10)
for i in range(4): area((W/2,-4.6-i*2.4,.9),(W/2,-4.6-i*2.4,H),7,1.2,14,(.55,.20,.62))
area((W/2,-L+.3,3.2),(W/2,-6,.6),5,.8,60,(.62,.50,.95)); area((W/2,-7.5,H-.25),(W/2,-7.5,0),4,5,60,(.80,.40,.70))
def post(img,z,pos):
    img=feixes(img,pos,eye,F,.010,alcance=16); d=np.minimum(np.where(z>1e4,14,z),14)[...,None]; f=1-np.exp(-d*.010); return img*(1-f)+f*np.array((.10,.045,.13))
for o in sc.objects:                                 # luz de apoio não aparece como retângulo no reflexo do piso
    if o.type=='LIGHT' and o.data.type=='AREA': o.visible_glossy=False
deliver('club',float(os.environ.get('EXPO',1.35)),post=post,spp=36)
