# Empty Swimming Pool: 12 x 25 x 3,2 m, vista do fundo da piscina vazia, cobertura baixa de aço e vidro, sol da manhã.
from rlib import *
import rlib as R; box=folgada
W,L,H=12.0,25.0,3.2
R.start(6); eye=camera(W,L,H,.65)
S=Vector((.50,-.42,.62)).normalized(); mundo(sol=S,cobertura=.42,nuvens=.9,forca=1.0,semente=3); sol(-S,8.5,(1,.89,.74),.6)
T=2.64; tx,tz=.24,.12
def tile(name,c1,c2,ch,rough=.10,dirt=.6,floor=False):
    m=mat(name,c1,rough); g=G(m); p=g.pos(); r=g('NewGeometry','Random Per Island'); a=g('TexNoise',Vector=p,Scale=.55,Detail=9,Roughness=.62); b=g('TexNoise',Vector=p,Scale=5,Detail=9,Roughness=.7); s=g('TexNoise',Vector=g.pos((5,5,.35)),Scale=1.3,Detail=6)
    sep=g.n.new('ShaderNodeSeparateXYZ'); g.t.links.new(p,sep.inputs[0]); z=sep.outputs[2]
    c=g.mix(r,c1,c2); c=g.mix(g.math('GREATER_THAN',g('TexWhiteNoise',noise_dimensions='1D',W=r),.965),c,tuple(x*.62 for x in c2))
    c=g.mix(g.range(a,.44,.70,0,dirt),c,(.24,.22,.15),'MULTIPLY'); film=g.range(g.math('ADD',b,g.math('MULTIPLY',a,.5)),.66,.95,0,.55*dirt+.1); c=g.mix(film,c,(.50,.50,.44))
    if not floor: c=g.mix(g.math('MULTIPLY',g.range(s,.52,.70),.45),c,(.30,.22,.12)); c=g.mix(g.math('MULTIPLY',g.range(z,.0,.5,.75,0),g.range(b,.35,.6)),c,(.10,.115,.055)); c=g.mix(g.math('MULTIPLY',g.math('COMPARE',z,2.28,.10),g.range(b,.35,.6,.1,.55)),c,(.62,.60,.52))
    ro=g.math('ADD',g.range(b,.3,.7,rough*.7,rough*2.6),g.math('MULTIPLY',film,.6)); nm=g.bump(b,.12,.004)
    if floor:
        w=g('TexNoise',Vector=g('Mapping',Vector=p,Location=(3.1,1.7,0)),Scale=.24,Detail=5,Distortion=.4); mk=g.range(w,.575,.60); dp=g.range(w,.53,.595); c=g.mix(g.math('MULTIPLY',dp,.45),c,(.05,.10,.10)); ro=g.mix(dp,ro,.05); nm=g.bump(b,g.range(mk,0,1,.12,.008),.004)
    g.out(Base_Color=c,Roughness=ro,Normal=nm); return mark(m,ch)
aqua=((.20,.52,.57),(.34,.64,.66)); navy=((.012,.045,.13),(.02,.075,.18))
wa=tile('parede',*aqua,'R'); wn=tile('parede marinho',*navy,'R'); fa=tile('piso',*aqua,'G',.12,.8,True); fn=tile('raia',*navy,'G',.12,.5,True)
def grout(ch):
    m=mat('rejunte'+ch,(.42,.43,.39),.95); g=G(m); n=g('TexNoise',Vector=g.pos(),Scale=2.2,Detail=8); g.out(Base_Color=g.mix(g.range(n,.35,.65),(.44,.44,.39),(.13,.135,.10)),Normal=g.bump(g('TexNoise',Vector=g.pos(),Scale=90,Detail=4),.6,.004)); return mark(m,ch)
gr,gf=grout('R'),grout('G')
box((-.3,-L-.3,-.3),(W+.3,.3,-.004),gf,0)
for a,b in (((-.3,-L-.3,-.1),(-.004,.3,T)),((W+.004,-L-.3,-.1),(W+.3,.3,T)),((-.3,.004,-.1),(W+.3,.3,T)),((-.3,-L-.3,-.1),(W+.3,-L-.05,T))): box(a,b,gr,0)
rng=random.Random(2); miss={(rng.randint(0,103),rng.randint(0,21),k) for k in range(3) for _ in range(16)}
nl=104; sl=L/nl; lane=(12,13,24,25,36,37)
isl=lambda a,b: int(a/tx) in lane and 1.3<b<L-1.6
mf={(rng.randint(0,49),rng.randint(0,207)) for _ in range(46)}
pecas((0,-L,0),(1,0,0),(0,1,0),50,208,tx,L/208,fa,.005,.0016,.007,.0016,keep=lambda a,b: not isl(a,b) and (int(a/tx),int(b/(L/208))) not in mf)
pecas((0,-L,0),(1,0,0),(0,1,0),50,208,tx,L/208,fn,.005,.0016,.007,.0016,keep=isl)
for k,((ox,oy),u,n,s) in enumerate((((0,0),(1,0,0),50,tx),((0,-L),(0,1,0),nl,sl),((W,0),(0,-1,0),nl,sl))):
    cr=lambda a,b: k==0 and any(abs(a-(i+.5)*tx*1.0-0)<.25 for i in (12.5,24.5,36.5)) and .7<b<1.9 or k==0 and any(abs(a-(i+.5)*tx)<.55 for i in (12.5,24.5,36.5)) and 1.15<b<1.5
    band=lambda b: b>T-.25
    pecas((ox,oy,0),u,(0,0,1),n,22,s,tz,wa,.005,.0018,.007,.0016,keep=lambda a,b: not band(b) and not cr(a,b) and (int(a/s),int(b/tz),k) not in miss)
    pecas((ox,oy,0),u,(0,0,1),n,22,s,tz,wn,.005,.0018,.007,.0016,keep=lambda a,b: band(b) or cr(a,b))
# borda: canaleta e pedra de arremate; mureta de aço e faixa de vidro
cop=mat('arremate',(.55,.53,.47),.7); g=G(cop); n=g('TexNoise',Vector=g.pos(),Scale=4,Detail=9,Roughness=.68); g.out(Base_Color=g.mix(g.range(n,.38,.68),(.58,.56,.50),(.25,.235,.20)),Normal=g.bump(n,.4,.01))
for k in range(25):
    for x0,x1 in ((-.45,.035),(W-.035,W+.45)): box((x0,-k-1+.004,T),(x1,-k-.004,T+.055),cop,.014)
for k in range(12): box((k+.004,-.035,T),(k+.996,.45,T+.055),cop,.014)
deck=concreto('deque',(.42,.41,.38),streak=0); 
for a,b in (((-6,-L-2,T-.1),(-.44,6,T+.05)),((W+.44,-L-2,T-.1),(W+6,6,T+.05)),((-6,.44,T-.1),(W+6,6,T+.05))): box(a,b,deck,0)
steel=mat('aco pintado',(.66,.68,.67),.38); g=G(steel); n=g('TexNoise',Vector=g.pos(),Scale=5,Detail=10,Roughness=.7); ru=g.range(n,.60,.66); g.out(Base_Color=g.mix(ru,g.mix(g.range(n,.35,.6),(.70,.72,.71),(.50,.52,.50)),(.17,.065,.022)),Roughness=g.mix(ru,.36,.85))
ino=mat('inox',(.70,.71,.72),.16,1); g=G(ino); g.out(Roughness=g.range(g('TexNoise',Vector=g.pos(),Scale=12,Detail=7),.35,.7,.10,.42))
gl=bpy.data.materials.new('vidro teto'); gl.use_nodes=True; g=G(gl); g.n.remove(g.b); d=g('TexNoise',Vector=g.pos((1,.5,1)),Scale=1.6,Detail=9,Roughness=.65); fr=fresnel(g); tr=g('BsdfTransparent',Color=(.86,.95,.93)); gs=g('BsdfGlossy',Color=(.9,.95,.95),Roughness=.03); a=g('MixShader',I0=g.math('MULTIPLY',fr,.9),I1=tr,I2=gs); df=g('MixShader',I0=.5,I1=g('BsdfDiffuse',Color=(.42,.42,.36)),I2=g('BsdfTranslucent',Color=(.5,.5,.42))); mx=g('MixShader',I0=g.range(d,.50,.80,.01,.24),I1=a,I2=df); g.t.links.new(mx,g.n['Material Output'].inputs[0]); mark(gl,'B')
X0,X1,Y1=-.25,W+.25,.25
for k in range(26):
    y=Y1-k*1.02
    folha(lambda u,v:(X0+(X1-X0)*u,y-1.02*v,H),1,1,gl,smooth=False)
    if k%2==0:   # vigas de alma treliçada
        box((X0,y-.035,H-.055),(X1,y+.035,H-.0),steel,.003); box((X0,y-.025,H-.40),(X1,y+.025,H-.36),steel,.003)
        for i in range(24): x=X0+(X1-X0)*i/24; q=(X1-X0)/24; cyl((x,y,H-.38 if i%2 else H-.03),(x+q,y,H-.03 if i%2 else H-.38),.0125,steel,n=10)
        for s in (-.12,W+.12): box((s-.04,y-.04,T+.05),(s+.04,y+.04,H),steel,.004)
    else: box((X0,y-.02,H-.045),(X1,y+.02,H+.01),steel,.002)
for i in range(13): x=X0+(X1-X0)*i/12; box((x-.02,-L-1,H-.035),(x+.02,Y1,H+.012),steel,.002); box((x-.025,Y1-.05,T+.05),(x+.025,Y1,H),steel,.003)
side=gl.copy(); side.name='vidro lateral'; [side.node_tree.nodes.remove(n) for n in list(side.node_tree.nodes) if n.type=='OUTPUT_AOV']
for x in (-.12,W+.12): folha(lambda u,v:(x,Y1-(L+1)*u,T+.05+(H-T-.05)*v),1,1,side,smooth=False)
folha(lambda u,v:(X0+(X1-X0)*u,Y1-.02,T+.05+(H-T-.05)*v),1,1,side,smooth=False)
# escada de concreto azulejada ao fundo
for k in range(6):
    z=1.38-.23*k; y0,y1=-.30*k,-.30*(k+1); box((4.08,y1+.01,-.02),(7.92,.0,z-.012),gf,0)
    pecas((4.08,y1,z-.007),(1,0,0),(0,1,0),16,2,.24,.15,fa,.005,.002,.007,.0025); pecas((4.08,y1+.005,z-.235),(1,0,0),(0,0,1),16,2,.24,.115,wa,.005,.002,.007,.0025)
for x in (4.4,7.6): tubo([(x,.1,T+.05),(x,.1,T+.55),(x,-.15,T+.62),(x,-1.8,1.15),(x,-2.0,1.02),(x,-2.02,.0)],.021,ino,res=12)
# escadas de marinheiro
def ladder(x,s,y):
    for dy in (-.25,.25): tubo([(x-s*.45,y+dy,T+.05),(x-s*.42,y+dy,T+.42),(x-s*.12,y+dy,T+.50),(x+s*.10,y+dy,T+.30),(x+s*.13,y+dy,T-.1),(x+s*.13,y+dy,.95)],.020,ino,res=12); 
    for i in range(6): z=1.05+.28*i; box((x+s*.10,y-.25,z-.012),(x+s*.17,y+.25,z+.012),ino,.004); 
    for z in (1.2,2.2):
        for dy in (-.25,.25): cyl((x,y+dy,z),(x+s*.13,y+dy,z),.012,ino,n=16); cyl((x,y+dy,z),(x+s*.012,y+dy,z),.03,ino,bv=.003)
ladder(0,1,-6.6); ladder(W,-1,-6.6); ladder(W,-1,-15.2)
# refletores subaquáticos acesos, ralos, bocais
lens=mat('refletor',(.8,.9,.95),.1,emit=(.62,.90,1.0),es=16); lens2=mat('refletor apagado',(.35,.42,.44),.08,coat=1)
for y in (-3.2,-9.6,-13.2,-17.0):
    for x,s in ((0,1),(W,-1)):
        on=(y,s) not in ((-9.6,-1),(-17.0,1)); cyl((x,y,1.35),(x+s*.035,y,1.35),.17,ino,.15,bv=.006); cyl((x+s*.030,y,1.35),(x+s*.042,y,1.35),.125,lens if on else lens2)
        for i in range(8): a=i*math.pi/4; cyl((x+s*.036,y+.148*math.cos(a),1.35+.148*math.sin(a)),(x+s*.042,y+.148*math.cos(a),1.35+.148*math.sin(a)),.008,ino,n=8)
        if on: area((x+s*.06,y,1.35),(x+s*3,y,.6),.22,.22,42,(.62,.90,1.0),150)
for y in (-8.5,-14.6): box((5.72,y-.28,.004),(6.28,y+.28,.014),ino,.004); [box((5.76+i*.052,y-.24,.0142),(5.79+i*.052,y+.24,.0152),mat('fenda%d%f'%(i,y),(.01,.01,.01),.9),0) for i in range(10)]
# marcas de profundidade
wh=mat('placa',(.70,.70,.66),.15); ink=mat('tinta',(.02,.05,.13),.3)
for y in (-8.2,-14.0): 
    for x,s in ((0,1),(W,-1)): box((x,y-.24,2.10),(x+s*.012,y+.24,2.34),wh,.003); text('2.6 m',(x+s*.0125,y,2.22),.17,ink,(math.pi/2,0,s*math.pi/2),.001)
for i,x in enumerate((1.5,4.5,7.5,10.5)): box((x-.12,-.012,2.10),(x+.12,0,2.34),wh,.003); text(str(i+1),(x,-.0125,2.22),.17,ink,extrude=.001)
# corda de raia largada no chão, boia, mangueira, esfregão, folhas secas
redp=mat('boia vermelha',(.55,.045,.03),.35); whp=mat('boia branca',(.75,.74,.70),.35)
pts=[Vector((8.6+1.5*t+.35*math.sin(t*5),-3.2-6.4*t+.5*math.sin(t*8),.062)) for t in [i/90 for i in range(91)]]
fl=[]
for m in (redp,whp): fl.append(torno([(.012,-.04),(.05,-.038),(.056,-.02),(.040,0),(.056,.02),(.05,.038),(.012,.04)],m,(0,0,-9),20))
for i,(a,b) in enumerate(zip(pts,pts[1:])): copy(fl[(i//6)%2],(a+b)/2,(b-a).to_track_quat('Z','Y').to_euler())
tubo(pts,.006,mat('cabo',(.2,.3,.5),.6))
b=torno([(.26+.075*math.cos(a),.075*math.sin(a)) for a in [i*math.pi/12 for i in range(25)]],None or whp,(0,0,0),64); b.location=(.09,-4.7,1.72); b.rotation_euler=(0,math.pi/2,0)
for k in range(4): a0=k*math.pi/2+.5; o=folha(lambda u,v:((.26+.078*math.cos(2*math.pi*v))*math.cos(a0+.45*u),(.26+.078*math.cos(2*math.pi*v))*math.sin(a0+.45*u),.078*math.sin(2*math.pi*v)),12,20,redp); o.location=b.location; o.rotation_euler=b.rotation_euler
cyl((0,-4.7,2.03),(.06,-4.7,2.03),.012,ino)
hose=mat('mangueira',(.10,.28,.12),.45); tubo([(1.55+(.42-.0*i)*math.cos(i*.5)+rng.gauss(0,.03),-10.2+.42*math.sin(i*.5)+rng.gauss(0,.03),.018+.006*(i%13)) for i in range(50)]+[(2.3,-9.2,.018),(1.9,-8.2,.018),(1.0,-7.6,.018),(.4,-7.3,.02)],.014,hose,res=10)
dry=folhagem('folha seca',(.16,.07,.02),(.32,.17,.05),.7,.15); k=np.random.default_rng(4); n=420; P=np.stack([np.where(k.random(n)<.55,np.abs(k.normal(0,.8,n)),k.uniform(0,W,n)),-k.uniform(.3,20.5,n),np.full(n,.012)],1); P[:,0]=np.where(k.random(n)<.45,W-P[:,0],P[:,0]); D=k.normal(0,1,(n,3)); D[:,2]=k.uniform(-.02,.10,n); folhas(P,D,.055,dry,.6,var=.22,curva=.1,dobra=.3)
buck=mat('balde',(.06,.17,.30),.4); torno([(0,0),(.12,0),(.155,.28),(.165,.28),(.165,.295),(.15,.295),(.115,.012),(0,.012)],buck,(10.9,-9.4,.0),40); tubo([(10.9+.158*math.cos(a),-9.4,.285+.0+.17*math.sin(a)) for a in [i*math.pi/10 for i in range(11)]],.004,ino,res=6)
cyl((11.05,-9.35,.03),(11.93,-9.1,1.55),.013,mat('cabo madeira',(.42,.27,.13),.6),n=16)
# árvores do lado de fora
tr=mat('tronco',(.10,.070,.045),.95); lf=folhagem('arvore',(.020,.055,.012),(.07,.12,.025),.5,.3)
for i,(x,y,z,r) in enumerate(((-6,-6,5.2,2.4),(-8,1,5.6,3.0),(-7,-13,4.6,2.2),(19,-3,5.0,2.6),(20.5,-10,5.6,2.8),(3,11,5.0,2.8),(9.5,13,5.4,3.2),(16,10,5.0,2.9),(-3.5,11,5.6,3.0))): arvore(x,y,z-.5,r,lf,tr,i,17000,.13,T)
def post(img,z,pos): d=np.minimum(z,24)[...,None]; t=np.exp(-d*.0015); return img*t+np.array([.62,.76,.80])*.8*(1-t)
if __name__=='__main__': deliver('pool',exposure=-.15,post=post,spp=40,luz_branca=True)
