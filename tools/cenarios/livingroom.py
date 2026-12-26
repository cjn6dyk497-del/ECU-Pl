# Sala de estar: noite de inverno, lareira acesa, abajures, sofá verde e poltrona mostarda.
import sys; sys.dont_write_bytecode=True
from rlib import *
from rlib import _m
sc=start(5); W,L,H=4.6,6.2,2.7; eye=camera(W,L,H,.75); rnd=random.random; k=preto(); c=cromo(); lat=latao()
par=mark(plaster('parede',(.33,.345,.27),.14,.80,.45,2.2),'R'); teto=mark(plaster('teto',(.70,.64,.54),.12,.92,.6,2),'B')
piso=mark(fabric('carpete',(.30,.215,.15),420),'G'); g=G(piso); P=g.pos(); g.out(Base_Color=g.mix(.8,(.29,.235,.175,1),g.mix(.5,g.ramp(g('TexNoise',Vector=P,Scale=2.2,Detail=6),(.3,.50),(.65,1.0)),g.ramp(g('TexNoise',Vector=P,Scale=95,Detail=4),(.36,.30),(.62,1.0))),'MULTIPLY'),Normal=g.bump(g('TexNoise',Vector=P,Scale=110,Detail=4),1,.022))
viga=wood('viga',(.050,.022,.009),(.14,.065,.028),.68,1,0,0); nog=wood('nogueira',(.055,.024,.010),(.16,.075,.033),.36,1.6,0,.3); nogz=wood('nogueira z',(.055,.024,.010),(.16,.075,.033),.36,1.6,2,.3); br=mat('esmalte',(.68,.64,.55),.38); papel=mat('papel',(.78,.75,.68),.8)
wx0,wx1,wz0,wz1=.85,2.05,.92,2.12
# casca
box((-.3,-L-.4,-.2),(W+.3,.3,0),piso,0); box((-.3,-L-.4,0),(0,.3,H),par,0); box((W,-L-.4,0),(W+.3,.3,H),par,0); box((-.3,-L-.4,H),(W+.3,.3,H+.2),teto,0); box((0,-L-.4,0),(W,-L-.2,H),par,0)
plate(rect(-.1,-.1,W+.1,H+.1),[rect(wx0,wz0,wx1,wz1),rect(3.0,-.2,3.62,.70)],.24,par,(0,.12,0))
for y in (-.55,-1.75,-2.95,-4.15,-5.35): box((0,y-.075,H-.17),(W,y+.075,H+.02),viga,.012)
for a,b in (((0,-.022,0),(2.72,0,.13)),((3.95,-.022,0),(W,0,.13)),((0,-L,0),(.022,0,.13)),((W-.022,-L,0),(W,0,.13))): box(a,b,br,.006)
for a,b in (((0,-.035,H-.07),(W,0,H)),((0,-L,H-.07),(.035,0,H)),((W-.035,-L,H-.07),(W,0,H))): box(a,b,br,.012)
# janela com noite azul e neve
fr=.055
for a,b in (((wx0-.09,-.03,wz0-.09),(wx0,.02,wz1+.09)),((wx1,-.03,wz0-.09),(wx1+.09,.02,wz1+.09)),((wx0-.09,-.03,wz1),(wx1+.09,.02,wz1+.09)),((wx0-.14,-.10,wz0-.06),(wx1+.14,.12,wz0-.01)),((wx0,.05,wz0),(wx0+fr,.10,wz1)),((wx1-fr,.05,wz0),(wx1,.10,wz1)),((wx0,.05,wz1-fr),(wx1,.10,wz1)),((wx0,.05,wz0),(wx1,.10,wz0+fr)),((wx0,.045,(wz0+wz1)/2-.025),(wx1,.105,(wz0+wz1)/2+.025))): box(a,b,br,.006)
for i in (1,2): x=wx0+(wx1-wx0)*i/3; box((x-.012,.06,wz0),(x+.012,.09,wz1),br,.003)
for z in (wz0+.31,wz1-.31): box((wx0,.06,z-.012),(wx1,.09,z+.012),br,.003)
box((wx0,.074,wz0),(wx1,.077,wz1),vidro('vidro'),0)
neve=mat('neve',(.75,.80,.90),.7); nz=lambda x,y:-.9+.35*math.sin(x*.35+1)*math.cos(y*.22)+.10*max(0,y-6); grid(lambda u,v:(-14+34*u,1+32*v,nz(-14+34*u,1+32*v)),60,60,neve)
pin=mat('pinheiro',(.018,.035,.028),.9); np_=mat('neve pinheiro',(.45,.52,.62),.8)
for i in range(46):
    x,y=-10+26*rnd(),7+20*rnd(); h=2.2+2.6*rnd(); z=nz(x,y); s_=[]
    for j in range(6): r_=h*.24*(1-j/6.4); s_.append(torno([(r_*1.0,0),(r_*.55,h*.10),(r_*.1,h*.27)],pin if j%2 or rnd()<.4 else np_,(x+.03*rnd(),y,z+.2+j*h*.145),9))
casa=mat('casa',(.10,.05,.03),.8); jl=mat('janela longe',emit=(1,.60,.22),es=5); box((-1.2,17,nz(0,17)-.5),(1.4,19.5,nz(0,17)+1.7),casa,0); malha('telh',[(-1.6,16.6,nz(0,17)+1.6),(1.8,16.6,nz(0,17)+1.6),(1.8,20,nz(0,17)+1.6),(-1.6,20,nz(0,17)+1.6),(-1.6,18.3,nz(0,17)+3.1),(1.8,18.3,nz(0,17)+3.1)],[(0,1,5,4),(2,3,4,5),(0,4,3),(1,2,5)],neve)
for x in (-.8,.6): box((x,16.98,nz(0,17)+.5),(x+.45,17,nz(0,17)+1.1),jl,0)
floco=mat('floco',(.8,.85,.95),.8,emit=(.5,.65,1),es=.25); fb=ball((0,3,-20),.012,floco,6)
for i in range(420): copy(fb,(-3+9*rnd(),.7+7*rnd(),-.5+4.5*rnd()),None,(.6+rnd(),)*3)
w=bpy.data.worlds.new('w'); w.use_nodes=True; g=G(w.node_tree); g.b=None; z=g('SeparateXYZ',2,Vector=g('TexCoord')); g.set(w.node_tree.nodes['Background'],'Color',g.ramp(z,(.0,(.20,.27,.50)),(.12,(.085,.14,.36)),(.5,(.015,.03,.12)))); w.node_tree.nodes['Background'].inputs[1].default_value=.9; sc.world=w
linho=fabric('linho',(.50,.44,.34),320); linho.node_tree.nodes['Principled BSDF'].inputs['Transmission Weight'].default_value=.0
cortina(wx0-.38,wx0-.02,-.115,.05,wz1+.20,linho,4,.045); cortina(wx1+.02,wx1+.38,-.115,.05,wz1+.20,linho,4,.045); cyl((wx0-.45,-.115,wz1+.23),(wx1+.45,-.115,wz1+.23),.013,lat,n=20); [ball((x,-.115,wz1+.23),.026,lat,16) for x in (wx0-.46,wx1+.46)]
for x0 in (wx0-.38,wx1+.02):
    for i in range(6): t=tubo([(x0+.03+i*.06,-.115+.020*math.cos(a),wz1+.226+.020*math.sin(a)) for a in [q*math.pi/5 for q in range(10)]],.0025,lat,True)
# lareira de tijolo
tij=stone('tijolo',(.30,.105,.060),(.20,.070,.042),(.30,.26,.21),.215,.072,.009,'auto',.85,.006,1.2,.35); fu=stone('tijolo fuligem',(.050,.030,.022),(.030,.020,.016),(.03,.026,.022),.215,.072,.009,'auto',.95,.006,1.2,.5)
for a,b in (((2.72,-.34,0),(3.0,.0,1.16)),((3.62,-.34,0),(3.90,.0,1.16)),((3.0,-.34,.70),(3.62,.0,1.16))): box(a,b,tij,.004)
box((2.62,-.70,0),(4.0,-.34,.05),stone('lajota',(.17,.10,.075),(.12,.075,.06),(.10,.09,.08),.23,.23,.006,'xy',.6),.008)
for a,b in (((2.9,-.02,-.1),(3.0,.5,.8)),((3.62,-.02,-.1),(3.72,.5,.8)),((2.9,.42,-.1),(3.72,.5,.8)),((2.9,-.02,.70),(3.72,.5,.8)),((2.9,-.34,-.1),(3.72,.5,.02))): box(a,b,fu,0)
box((2.62,-.42,1.16),(4.0,0,1.235),nog,.010); box((2.68,-.38,1.10),(3.94,0,1.16),nog,.012); box((2.80,-.16,1.235),(3.82,0,H),par,.004)
lenha=wood('lenha',(.05,.028,.015),(.16,.09,.05),.9,3,0,0); brasa=mat('brasa'); g=G(brasa); b_=g('TexNoise',Vector=g.co(),Scale=16,Detail=6); g.out(Base_Color=(.02,.015,.012),Emission_Color=g.ramp(b_,(.40,(0,0,0)),(.55,(.9,.10,.01)),(.70,(1,.42,.08))),Emission_Strength=9)
for a,b,r_,m in (((3.05,.02,.12),(3.56,.12,.13),.050,brasa),((3.08,.20,.12),(3.58,.16,.12),.055,brasa),((3.10,.05,.21),(3.50,.20,.24),.045,lenha),((3.16,.20,.20),(3.55,.05,.27),.040,lenha)): o=cyl(a,b,r_,m,n=20)
for x in (3.12,3.50): cyl((x,-.10,.05),(x,.26,.05),.012,k,n=8); cyl((x,-.10,.0),(x,-.10,.24),.012,k,n=8); ball((x,-.10,.26),.022,lat,12)
fogo=mat('fogo'); g=G(fogo); uv=g.co('Generated'); s=g.n.new('ShaderNodeSeparateXYZ'); g.t.links.new(uv,s.inputs[0]); x_,z_=s.outputs[0],s.outputs[2]; n_=g('TexNoise',Vector=g('Mapping',Vector=g.co(),Scale=(1,1,.38)),Scale=11,Detail=4,Distortion=.9)
al=g.math('SUBTRACT',g.math('ADD',g.math('MULTIPLY',n_,1.5),g.math('SUBTRACT',.62,g.math('MULTIPLY',z_,1.05))),g.math('ADD',.42,g.math('MULTIPLY',g.math('ABSOLUTE',g.math('SUBTRACT',x_,.5)),1.35))); al=g.range(al,.0,.42); em=g('Emission',Color=g.ramp(al,(.0,(.9,.08,.005)),(.45,(1,.28,.03)),(1,(1,.62,.20))),Strength=8)
g.set(g.n['Material Output'],'Surface',g('MixShader',Fac=al,I1=g('BsdfTransparent'),I2=em))
for i in range(5): y=.03+i*.045; h=.34+.12*rnd(); d=rnd()*.06; grid(lambda u,v:(3.08+d+.42*u,y+.03*math.sin(u*7+i),.13+h*v),8,8,fogo)
luz((3.31,-.02,.33),30,(1,.42,.12),.10); area((3.31,-.40,.32),(3.1,-2.5,.2),.5,.4,16,(1,.42,.13))
# sobre a lareira: quadro, relógio, velas, vasos; ferros
def quadro(cx,cz,w,h,plane,at,m,mold_=.035):
    pas=.05*min(w,h)/.4; o=[box((-w/2,-.022,-h/2),(w/2,0,h/2),nog,.004),box((-w/2+mold_,-.024,-h/2+mold_),(w/2-mold_,-.021,h/2-mold_),papel,0),box((-w/2+mold_+pas,-.0255,-h/2+mold_+pas),(w/2-mold_-pas,-.0235,h/2-mold_-pas),m,0)]; o=join(o); o.location=at; o.rotation_euler=(0,0,{'f':0,'e':math.pi/2,'d':-math.pi/2}[plane]); return o
def arte(name,cs,esc=2.2,seed=0):                    # aquarela abstrata de morros
    m=mat(name,rough=.7); g=G(m); p=g.co('Object'); z=g('SeparateXYZ',2,Vector=p); x=g('SeparateXYZ',Vector=p); n=g('TexNoise',Vector=g('Mapping',Vector=p,Location=(seed,0,0),Scale=(1,1,.2)),Scale=esc*2,Detail=5); t=g.math('ADD',g.math('MULTIPLY',z,1.9),g.math('ADD',.32,g.math('MULTIPLY',n,.36))); g.out(Base_Color=g.mix(.35,g.ramp(t,*[(i/len(cs),q) for i,q in enumerate(cs)],interp='CONSTANT'),g.ramp(g('TexNoise',Vector=p,Scale=30,Detail=6),(.3,.5),(.7,1.0)),'MULTIPLY')); return m
quadro(0,0,.66,.50,'f',(3.31,-.162,1.78),arte('arte1',((.06,.09,.08),(.16,.15,.08),(.40,.20,.07),(.62,.38,.16),(.70,.58,.38)),2,3),.04)
torno([(.05,0),(.055,.01),(.075,.06),(.08,.13),(.06,.20),(.030,.25),(.034,.29),(.028,.29)],mat('ceramica',(.32,.10,.05),.35,coat=.4),(2.86,-.24,1.235)); torno([(.035,0),(.05,.03),(.052,.08),(.03,.13),(.032,.15)],mat('ceramica2',(.45,.42,.34),.4),(2.99,-.20,1.235))
for x,h in ((3.70,.16),(3.77,.22),(3.85,.12)): torno([(.035,0),(.035,.008),(.012,.012),(.012,.02),(.026,.025)],lat,(x,-.22,1.235),20); vela(x,-.22,1.26,h,.017)
luz((3.77,-.26,1.5),1.2,(1,.55,.22),.03)
for i,x in enumerate((3.96,4.0,4.04)): cyl((x,-.44,.08),(x,-.44,.62),.005,k,n=8); ball((x,-.44,.63),.012,lat,10)
box((3.92,-.50,.05),(4.08,-.38,.07),k,.004); cesto=fabric('cesto',(.22,.13,.06),90); torno([(.0,.0),(.15,0),(.19,.14),(.20,.28),(.185,.28),(.17,.12)],cesto,(2.42,-.38,0),28)
for i in range(9): a=rnd()*3; q=Vector((2.42+(rnd()-.5)*.14,-.38+(rnd()-.5)*.14,.16+i*.022)); d=Vector((.17*math.cos(a),.17*math.sin(a),.05*(rnd()-.5))); cyl(q-d,q+d,.028+.01*rnd(),lenha,n=12)
# estante com livros à direita da lareira
ex0,ex1,ey0,ey1=W-.33,W-.01,-2.25,-.62
for y in (ey0,(ey0+ey1)/2,ey1): box((ex0,y-.014,0),(ex1,y+.014,2.2),nogz,.003)
box((ex1-.012,ey0,0),(ex1,ey1,2.2),nogz,0); viga_y=wood('nogueira y',(.055,.024,.010),(.16,.075,.033),.36,1.6,1,.3)
zs=[.06,.46,.82,1.16,1.50,1.84,2.18]; [box((ex0,ey0,z_-.012),(ex1,ey1,z_+.012),viga_y,.003) for z_ in zs]
lom=[mat('lombada%d'%i,q,.55) for i,q in enumerate(((.16,.03,.025),(.03,.07,.10),(.05,.09,.05),(.36,.28,.15),(.09,.045,.02),(.45,.40,.31),(.24,.11,.03),(.022,.022,.026),(.14,.055,.09),(.10,.13,.15)))]
for z_ in zs[:-1]:
    for y0,y1 in ((ey0+.02,(ey0+ey1)/2-.02),((ey0+ey1)/2+.02,ey1-.02)):
        y=y0; fim=y1-(rnd()*.25 if rnd()<.6 else 0)
        while y<fim-.045:
            t=.016+.030*rnd(); h=.20+.095*rnd(); d=.15+.06*rnd(); m=random.choice(lom); box((ex0+.03+.02*rnd(),y,z_+.012),(ex0+.03+d,y+t-.001,z_+.012+h),m,.003)
            if rnd()<.5: box((ex0+.028,y+.002,z_+.012+h*.78),(ex0+.05,y+t-.003,z_+.012+h*.83),lat,0)
            y+=t
        if y1-fim>.12: torno([(.03,0),(.05,.03),(.055,.08),(.03,.12),(.02,.15),(.028,.17)],random.choice(lom),(ex0+.14,(fim+y1)/2,z_+.012),20)
# sofá de veludo verde à esquerda
vel=fabric('veludo',(.026,.110,.082),380); vb=vel.node_tree.nodes['Principled BSDF']; vb.inputs['Sheen Weight'].default_value=.9; vb.inputs['Sheen Roughness'].default_value=.35; vb.inputs['Roughness'].default_value=.75
def estofado(m,cor,trama,brilho=.5):                 # trama visível, pelo penteado em manchas, vincos e bolinhas de uso
    g=G(m); p=g.co(); man=g.ramp(g('TexNoise',Vector=p,Scale=4.5,Detail=7,Distortion=1.2),(.32,.66),(.52,.90),(.70,1.18)); fio=g.ramp(g('TexNoise',Vector=p,Scale=trama,Detail=2),(.34,.45),(.64,1.1)); g.out(Base_Color=g.mix(1,g.mix(1,(*cor,1),man,'MULTIPLY'),fio,'MULTIPLY'))
    n=g.bump(g('TexNoise',Vector=g('Mapping',Vector=p,Scale=(1,1,2.2)),Scale=5.5,Detail=5,Distortion=1.6),.55,.030); g.out(Normal=g.bump(g('TexNoise',Vector=p,Scale=trama,Detail=2),brilho,.004,n))
estofado(vel,(.030,.125,.092),260,.35)
def vivo(o,m,r=.0055):                               # vivo costurado nas quinas do estofado
    a,b=[Vector(q) for q in o]; z=b.z-.035; pts=[(a.x+.03,a.y,z),(b.x-.03,a.y,z),(b.x,a.y+.03,z),(b.x,b.y-.03,z),(b.x-.03,b.y,z),(a.x+.03,b.y,z),(a.x,b.y-.03,z),(a.x,a.y+.03,z)]; return tubo(pts,r,m,True)
sx,sy0,sy1=.08,-3.95,-1.75
box((sx+.05,sy0+.05,.13),(sx+.88,sy1-.05,.30),vel,.03); soft((sx,sy0+.02,.28),(sx+.24,sy1-.02,.80),vel,.22,wr=.004)
for y in (sy0,sy1-.20): soft((sx,y,.14),(sx+.92,y+.20,.60),vel,.25,wr=.004)
n=2; ly=(sy1-sy0-.40)/n
for i in range(n):
    y=sy0+.20+i*ly; soft((sx+.20,y+.004,.29),(sx+.92,y+ly-.004,.46),vel,.42,wr=.012); vivo(((sx+.24,y+.03,.30),(sx+.955,y+ly-.03,.475)),vel); o=soft((sx+.17,y+.01,.44),(sx+.38,y+ly-.01,.84),vel,.45,(0,-.16,0),.010)
for x in (sx+.10,sx+.82):
    for y in (sy0+.12,sy1-.12): cyl((x,y,.14),(x,y,0),.022,nogz,r2=.013,n=16)
al1=fabric('mostarda',(.46,.24,.035),300); al2=fabric('terracota',(.32,.085,.040),300); al3=fabric('cru',(.52,.46,.36),220); estofado(al1,(.50,.255,.040),170,.7); estofado(al2,(.34,.085,.040),190,.7); estofado(al3,(.55,.48,.37),150,.8)
soft((sx+.34,sy0+.24,.47),(sx+.48,sy0+.68,.88),al2,.75,(.1,-.32,.25),.012); soft((sx+.36,sy1-.70,.47),(sx+.50,sy1-.26,.88),al1,.75,(-.08,-.34,-.22),.012); soft((sx+.46,sy1-.88,.46),(sx+.58,sy1-.52,.80),al3,.7,(-.1,-.42,-.10),.012)
manta=fabric('manta',(.42,.34,.25),160); g=G(manta); q=g('TexWave',Vector=g.co(),Scale=34,Distortion=1.2,Detail=2); g.out(Base_Color=g.mix(1,(.50,.42,.31,1),g.ramp(q,(.15,.45),(.7,1.0)),'MULTIPLY'),Normal=g.bump(q,.9,.010)); grid(lambda u,v:(sx+.955+.012*math.sin(v*9+u*4) if v>.62 else sx+.10+.86*v/.62,sy0+.72+.52*u+.02*math.sin(v*7),(.86-.38*min(1,v/.18) if v<.18 else .50+.012*math.sin(u*14+v*9)) if v<=.62 else .49-.38*(v-.62)/.38),26,50,manta,True,.010)
# poltrona mostarda à direita
P=[box((-.36,-.34,.17),(.36,.36,.30),al1,.03),soft((-.30,-.40,.29),(.30,.24,.46),al1,.42,wr=.006),soft((-.37,.20,.26),(.37,.42,.98),al1,.40,(-.18,0,0),.006),soft((-.45,-.38,.18),(-.28,.36,.62),al1,.45,wr=.004),soft((.28,-.38,.18),(.45,.36,.62),al1,.45,wr=.004)]+[cyl((a,b,.18),(a*1.12,b*1.12,0),.020,nogz,r2=.012,n=16) for a in (-.32,.32) for b in (-.30,.30)]
o=join(P); o.location=(3.78,-3.05,0); o.rotation_euler=(0,0,-1.05)
# mesa lateral, luminária de piso, abajur, arandelas
def cup():                                           # linho da cúpula: trama, costura e luz mais forte no meio
    m=mat('cupula',(.80,.72,.56),.85); g=G(m); p=g.co(); z=g('SeparateXYZ',2,Vector=g.co('Generated')); t=g.ramp(g('TexNoise',Vector=g('Mapping',Vector=p,Scale=(1,1,.12)),Scale=190,Detail=3),(.35,.70),(.62,1.0)); g.out(Emission_Color=g.mix(1,g.ramp(z,(0,(.75,.44,.20)),(.45,(1,.70,.40)),(1,(.62,.36,.16))),t,'MULTIPLY'),Emission_Strength=1.7); return m
def cupula(x,y,z,r0,r1,h,e): 
    m=_m('cupula',cup); torno([(r0,0),(r1,h)],m,(x,y,z),56); torno([(r0+.001,-.003),(r0+.003,.006)],lat,(x,y,z),56); luz((x,y,z+h*.45),e,(1,.77,.53),.04)
tx,ty=.42,-1.32; torno([(0,.52),(.23,.52),(.235,.53),(.23,.545),(0,.545)],nog,(tx,ty,0)); [cyl((tx+.08*math.cos(a),ty+.08*math.sin(a),.52),(tx+.19*math.cos(a),ty+.19*math.sin(a),0),.013,nogz,r2=.009,n=12) for a in (.3,2.4,4.5)]
torno([(.07,0),(.075,.01),(.05,.03),(.085,.12),(.075,.20),(.022,.26),(.014,.27),(.014,.34)],mat('ceramica3',(.10,.16,.17),.22,coat=.7),(tx,ty,.545)); cupula(tx,ty,.86,.165,.10,.20,15)
for i,m in enumerate((lom[1],lom[3])): box((tx+.05,ty-.20+.01*i,.546+i*.026),(tx+.20,ty-.02,.571+i*.026),m,.003,(0,0,.15*i))
lx,ly_=4.22,-3.95; torno([(0,0),(.14,0),(.14,.015),(.02,.03),(.011,.05),(.011,1.42)],lat,(lx,ly_,0)); cupula(lx,ly_,1.40,.21,.13,.26,26)
for x,y,pl in ((0,-4.55,1),(W,-2.62,-1)):
    cyl((x,y,1.62),(x+pl*.02,y,1.62),.05,lat); tubo([(x+pl*.02,y,1.62),(x+pl*.10,y,1.60),(x+pl*.12,y,1.68)],.007,lat); cupula(x+pl*.12,y,1.68,.085,.055,.12,7)
quadro(0,0,.50,.64,'e',(0.0,-2.35,1.55),arte('arte2',((.10,.15,.12),(.22,.27,.18),(.45,.42,.26),(.66,.56,.40)),2.4,8)); quadro(0,0,.50,.64,'e',(0.0,-3.10,1.55),arte('arte3',((.05,.07,.10),(.14,.20,.24),(.38,.40,.38),(.68,.52,.34)),2,15)); quadro(0,0,.44,.56,'d',(W,-4.55,1.55),arte('arte4',((.12,.05,.03),(.32,.12,.05),(.55,.28,.10),(.70,.60,.42)),2,21))
# violão no suporte, planta, mesa de centro baixa ao lado, tapete
import instrumentos as I
I.guitar((1.40,-2.35,0),.30,banco=False); I.amp((1.52,-.62,0),.16,'creme')
spot((2.5,-3.9,H-.2),(1.45,-2.0,.5),42,(1,.80,.58),52,.9,.08)
fol=mat('folha',(.035,.105,.030),.42,coat=.2); g=G(fol); g.out(Base_Color=g.mix(.7,(.045,.135,.035,1),g.ramp(g('TexNoise',Vector=g.co(),Scale=9,Detail=5),(.3,.4),(.7,1.0)),'MULTIPLY'))
def planta(x,y,s,n=22,vaso_=None):
    torno([(.0,.01),(.13*s,.01),(.17*s,.26*s),(.18*s,.30*s),(.165*s,.30*s),(.155*s,.25*s),(0,.25*s)],vaso_ or mat('vaso',(.42,.36,.28),.7),(x,y,0),40)
    for i in range(n):
        a=i*2.4+rnd()*.5; l=(.55+.45*rnd())*s; h=(.55+.75*rnd())*s*(1-.25*i/n); wd=.055*s*(1+.4*rnd()); c_,s_=math.cos(a),math.sin(a)
        def f(u,v): r_=.03+l*.75*v**1.3; z=.26*s+h*(1.5*v-.95*v*v*v); q=(u-.5)*2*wd*math.sin(math.pi*min(1,v*.93+.05))**.8; return (x+c_*r_-s_*q,y+s_*r_+c_*q,z-abs(u-.5)*.03)
        grid(f,4,12,fol)
planta(W-.42,-.36+.0,.95,20); planta(.32,-.42,1.15,24,mat('vaso2',(.10,.13,.13),.3,coat=.5))
rug=mat('tapete',rough=1); g=G(rug); p=g.co(); x=g('SeparateXYZ',Vector=p); y=g('SeparateXYZ',1,Vector=p); F=lambda q:g.math('ABSOLUTE',g.math('SUBTRACT',g.math('FRACT',q),.5)); d=g.math('ADD',F(g.math('ADD',g.math('DIVIDE',x,.52),.5)),F(g.math('DIVIDE',y,.74)))
m1=g.ramp(d,(0,(.30,.075,.035)),(.16,(.46,.39,.28)),(.40,(.045,.060,.060)),(.47,(.46,.39,.28)),(.56,(.045,.060,.060)),(.63,(.48,.41,.30)),interp='CONSTANT'); bd=g.math('MAXIMUM',g.math('SUBTRACT',g.math('ABSOLUTE',x),.70),g.math('SUBTRACT',g.math('ABSOLUTE',y),1.25)); m1=g.mix(g.math('GREATER_THAN',bd,0),m1,g.ramp(g.math('MULTIPLY',bd,8),(0,(.045,.06,.06)),(.18,(.30,.075,.035)),(.75,(.46,.39,.28)),interp='CONSTANT'))
g.out(Base_Color=g.mix(.55,m1,g.ramp(g('TexNoise',Vector=p,Scale=5,Detail=8),(.3,.45),(.65,1.0)),'MULTIPLY'),Normal=g.bump(g('TexWave',Vector=p,Scale=38,Distortion=1.5,Detail=2),.6,.006),Sheen_Weight=.3); o=box((-.85,-1.40,0),(.85,1.40,.013),rug,.005); o.location=(2.28,-2.75,.0065)
fj=fabric('franja',(.46,.40,.30)); [box((1.43+.012*i,-1.35 if sd else -4.20,0),(1.438+.012*i,-1.30 if sd else -4.15,.005),fj,0) for i in range(142) for sd in (0,1)]
# cordão de luzes, interruptor, tomada, chinelos e caneca
pts=[(.25+4.1*i/40,-.045,2.43-.10*math.sin(math.pi*((i%10)/10))) for i in range(41)]; tubo(pts,.0022,mat('fio',(.02,.035,.02),.6)); lu=mat('luzinha',emit=(1,.60,.24),es=30); [ball((q[0],q[1]-.004,q[2]-.018),.0085,lu,10,(1,1,1.4)) for q in pts[::2]]
box((W-.008,-4.7,1.10),(W,-4.62,1.22),br,.003); box((W-.012,-4.67,1.14),(W-.006,-4.65,1.18),papel,.002)
torno([(.0,.003),(.034,.003),(.038,.01),(.040,.085),(.036,.085),(.034,.012),(0,.012)],mat('caneca',(.55,.20,.10),.3,coat=.5),(tx-.10,ty-.10,.545),28)
# brilho geral fraco e azul da janela
area(((wx0+wx1)/2,-.16,1.5),(2.2,-3,.6),1.1,1.1,14,(.36,.52,1.0)); area((W/2,-L+.25,2.3),(W/2,-2,.9),3,.6,11,(1,.80,.58))
for o in sc.objects:                                 # fontes de apoio não aparecem como retângulos em vidros e vigas
    if o.type=='LIGHT': o.visible_glossy=False
deliver('livingroom',float(os.environ.get('EXPO',1.25)),spp=38)
