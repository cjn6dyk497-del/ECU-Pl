# Frozen Lake: 38 x 58 x 20 m. Lago congelado à noite entre paredões de gelo, aurora, pinheiros nevados e cabana acesa.
from rlib import *
import rlib as R; box=folgada
from mathutils import noise as mn
W,L,H=38.0,58.0,20.0
R.start(17); eye=camera(W,L,H,.7); rng=random.Random(31)
fr=lambda x,y,z=0,o=6,h=.9: mn.fractal(Vector((x,y,z)),h,2.05,o)
# céu: estrelas, aurora em cortinas e brilho no horizonte
w=bpy.data.worlds.new('noite'); R.sc.world=w; w.use_nodes=True; g=G(w.node_tree); d=g('TexCoord','Generated'); s=g.n.new('ShaderNodeSeparateXYZ'); g.t.links.new(d,s.inputs[0]); X,Y,Z=s.outputs
az=g.math('DIVIDE',X,g.math('MAXIMUM',Y,.12)); base=g.ramp(Z,(0,(.045,.075,.115)),(.12,(.020,.040,.080)),(.6,(.005,.011,.030)))
def cortina_(alt,amp,seed,esc,cor1,cor2,forca):
    onda=g('TexNoise',noise_dimensions='2D',Vector=g('CombineXYZ',X=g.math('ADD',g.math('MULTIPLY',az,esc),seed),Y=0),Scale=1.0,Detail=4,Roughness=.45); pe=g.math('ADD',alt,g.math('MULTIPLY',g.math('SUBTRACT',onda,.5),amp)); el=g.math('DIVIDE',Z,g.math('SQRT',g.math('ADD',g.math('MULTIPLY',X,X),g.math('MULTIPLY',Y,Y)))); h=g.math('SUBTRACT',el,pe)
    fio=g('TexNoise',noise_dimensions='2D',Vector=g('CombineXYZ',X=g.math('ADD',g.math('MULTIPLY',az,7),g.math('MULTIPLY',onda,7)),Y=seed),Scale=1.0,Detail=5,Roughness=.62); largo=g('TexNoise',noise_dimensions='2D',Vector=g('CombineXYZ',X=g.math('MULTIPLY',az,1.6),Y=seed+3),Scale=1.0,Detail=2)
    k=g.math('MULTIPLY',g.range(h,-.03,.05),g.math('POWER',2.718,g.math('MULTIPLY',g.math('MAXIMUM',h,0),-7.5))); k=g.math('MULTIPLY',k,g.math('MULTIPLY',g.range(fio,.28,.72,.38,1),g.range(largo,.42,.60,.0,1))); return g.mix(g.range(h,.02,.42),cor1,cor2),g.math('MULTIPLY',k,forca)
def soma(c,cor,k): return g.mix(1.0,c,g.mix(k,(0,0,0),cor),'ADD')
c=base
for a in ((.30,.34,2.3,.75,(.06,.85,.28),(.22,.10,.60),.62),(.55,.42,7.7,.55,(.05,.70,.34),(.42,.07,.50),.40),(.17,.16,12.4,1.3,(.10,.70,.30),(.08,.28,.50),.30)): c=soma(c,*cortina_(*a))
st=g('TexVoronoi',Vector=d,Scale=210); br=g('TexWhiteNoise',Vector=g('VectorMath',operation='FLOOR',I0=g('Mapping',Vector=d,Scale=(60,)*3))); c=soma(c,(1,.97,.92),g.math('MULTIPLY',g.range(st,.018,.055,1,0),g.math('POWER',br,3.0)))
b=g.n['Background']; g.t.links.new(c,b.inputs[0]); b.inputs[1].default_value=1.5
M=Vector((.42,.30,.55)).normalized(); sol(-M,.62,(.66,.80,1.0),1.0)
# materiais: neve, gelo do lago, gelo dos paredões, rocha
def neve(name='neve'):
    m=mat(name,(.80,.84,.90),.6); g=G(m); n=g('TexNoise',Vector=g.pos(),Scale=5,Detail=9,Roughness=.6); f=g('TexNoise',Vector=g.pos(),Scale=170,Detail=3); g.out(Base_Color=g.mix(n,(.74,.80,.88),(.86,.88,.91)),Normal=g.bump(g.math('ADD',n,g.math('MULTIPLY',f,.12)),.45,.06),Subsurface_Weight=.0); return m
snow=neve(); chao_neve=mark(neve('neve do lago'),'G')
lago=mat('gelo do lago',(.02,.07,.09),.06); g=G(lago); p=g.pos(); big=g('TexNoise',Vector=p,Scale=.11,Detail=7,Roughness=.6,Distortion=.6); mid=g('TexNoise',Vector=p,Scale=.9,Detail=9,Roughness=.65)
warp=g('VectorMath',operation='ADD',I0=p,I1=g('VectorMath',operation='SCALE',I0=g('TexNoise',1,Vector=p,Scale=.35,Detail=6),Scale=2.4))
def racha(sc_,larg,v=warp): return g.range(g('TexVoronoi',feature='DISTANCE_TO_EDGE',voronoi_dimensions='2D',Vector=v,Scale=sc_),0,larg,1,0)
rc1=racha(.085,.0085); rc2=racha(.31,.010); rc3=racha(1.3,.018); glow=racha(.085,.07); vis=g.range(g('TexNoise',Vector=p,Scale=.23,Detail=3),.42,.60)
rac=g.math('MAXIMUM',rc1,g.math('MULTIPLY',g.math('MAXIMUM',g.math('MULTIPLY',rc2,.75),g.math('MULTIPLY',rc3,.35)),vis))
bol=g('TexVoronoi',Vector=g.pos((1,1,0)),Scale=5.5,Randomness=1); bolhas=g.math('MULTIPLY',g.range(bol,.10,.16,1,0),g.range(g('TexNoise',Vector=p,Scale=.5,Detail=3),.60,.68))
geada=g.range(g.math('ADD',big,g.math('MULTIPLY',mid,.35)),.66,.84)
c=g.mix(g.range(mid,.3,.7),(.008,.040,.058),(.020,.095,.115)); c=g.mix(g.math('MULTIPLY',glow,.35),c,(.10,.30,.34)); c=g.mix(g.math('MULTIPLY',bolhas,.55),c,(.40,.55,.60)); c=g.mix(g.math('MULTIPLY',rac,.85),c,(.62,.74,.80)); c=g.mix(g.math('MULTIPLY',geada,.8),c,(.62,.70,.78))
g.out(Base_Color=c,Roughness=g.mix(geada,g.range(mid,.35,.7,.045,.15),.62),IOR=1.31,Normal=g.bump(g.math('SUBTRACT',g.math('MULTIPLY',mid,.5),g.math('MULTIPLY',rac,.4)),.10,.02)); mark(lago,'G')
par=mat('paredao de gelo',(.35,.55,.68),.2); g=G(par); p=g.pos(); a=g('TexNoise',Vector=p,Scale=.35,Detail=9,Roughness=.6,Distortion=.6); b=g('TexNoise',Vector=g.pos((1,1,3.2)),Scale=.8,Detail=9,Roughness=.65); v=g('TexNoise',Vector=g.pos((3,3,.3)),Scale=1,Detail=7); nz=g.n.new('ShaderNodeSeparateXYZ'); g.t.links.new(g('NewGeometry','Normal'),nz.inputs[0])
c=g.mix(g.range(a,.35,.65),(.10,.33,.46),(.42,.62,.72)); c=g.mix(g.range(b,.50,.70,0,.6),c,(.60,.72,.80)); c=g.mix(g.range(v,.55,.72,0,.5),c,(.05,.20,.30)); top=g.range(g.math('ADD',nz.outputs[2],g.math('MULTIPLY',g.math('SUBTRACT',a,.5),.5)),.38,.55); c=g.mix(top,c,(.82,.86,.91))
g.out(Base_Color=c,Roughness=g.mix(top,g.range(b,.35,.7,.10,.42),.7),Normal=g.bump(g.math('ADD',a,g.math('MULTIPLY',b,.6)),.5,.12),Coat_Weight=.25,Coat_Roughness=.08); mark(par,'R')
# lago, neve acumulada
folha(lambda u,v:(-14+(W+28)*u,40-(L+45)*v,0),2,2,lago,smooth=False)
def hn(x,y):
    b=min(x,W-x); h=.75*max(0,1-b/5.0)**1.4+max(0,-b)*.25; h+=.20*(fr(x*.10+3,y*.10,1,5)-.02)-.035; f=max(0,(y+9)/9); h+=(.75*min(1,f)**1.5+max(0,y)*.03)*(1 if y>-9 else 0)*(.65+.5*fr(x*.12,y*.12,9,4)); return h if abs(x-W/2)>5.5 or y>-14 else min(h,h*.55-.02)
folha(lambda u,v:((lambda x,y:(x,y,hn(x,y)+.02*fr(x*1.6,y*1.6,4,4)))(-14+(W+28)*u,40-(L+43)*v)),330,470,chao_neve)
# paredões facetados nos dois lados (planos x = 0 e x = W)
def fenda(y,z,k):
    c1=mn.cell_vector(Vector((y*.16+k*9,z*.10,k))); c2=mn.cell_vector(Vector((y*.42+k*5,z*.23,k+3))); return 1.5*(c1.x)+.55*c2.x+.9*fr(y*.12,z*.10,k*7,5)+.32*mn.ridged_multi_fractal(Vector((y*.35,z*.22,k*3)),.9,2.1,5,.95,2.0)
for k,s in ((0,1),(1,-1)):
    top=lambda y:9.5+4.6*fr(y*.045+k*4,2.2,k,4)+1.6*mn.cell(Vector((y*.20,k*3,0)))-max(0,y+6)*.12
    def f(u,v):
        y=16-(L+18)*u; h=max(3,top(y)); z=-.5+h*v; q=fenda(y,z,k)-.6; x=q+3.4*max(0,v-.72)**1.1*-2.2-.05*z; return ((x if s==1 else W-x)-s*.6,y+.6*mn.noise(Vector((y*.3,z*.3,k))),z+.35*fr(y*.4,z*.4,k,4))
    folha(f,420,90,par,smooth=False); folha(lambda u,v:((lambda y,xx:((xx if s==1 else W-xx),y,max(3,top(y))-.45+.9*fr(xx*.2,y*.2,k,4)))(16-(L+18)*u,-2.2-22*v)),200,40,snow)
    # pingentes de gelo
    for _ in range(150):
        y=-rng.uniform(1,50); z=rng.uniform(4.0,max(5,top(y)-1.0)); x=fenda(y,z,k)-.6-.05*z-.6*1; l=rng.lognormvariate(-.5,.6); xx=x+.10 if s==1 else W-x-.10; cyl((xx,y,z),(xx,y,z-l),.05+.05*l,par if 0 else snow,.004,9)
# montanhas ao fundo
def monte(u,v): x=-150+340*u; y=70+130*v; h=60*math.sin(math.pi*min(1,v*1.15))**1.1*(.50+.62*mn.ridged_multi_fractal(Vector((x*.012+4,y*.012,0)),.95,2.1,8,.95,2.0)*.62)*(.62+.5*abs(x-19)/170); return (x,y,h-3)
rocha=mat('montanha',(.5,.5,.5),.9); g=G(rocha); nz=g.n.new('ShaderNodeSeparateXYZ'); g.t.links.new(g('NewGeometry','Normal'),nz.inputs[0]); n=g('TexNoise',Vector=g.pos(),Scale=.12,Detail=10,Roughness=.7); g.out(Base_Color=g.mix(g.range(g.math('ADD',nz.outputs[2],g.math('MULTIPLY',g.math('SUBTRACT',n,.5),.7)),.52,.68),(.045,.055,.070),(.70,.76,.84)))
folha(monte,360,150,rocha)
# pinheiros: tronco, galhos com agulhas e neve por cima
casca=mat('casca',(.06,.042,.03),.95); agulha=folhagem('agulhas',(.010,.026,.016),(.028,.055,.030),.6,.15)
def pinheiro(seed,h=8.0):
    k=np.random.default_rng(seed); P=[];D=[];T=[];Q=[];QD=[];QT=[]
    for i in range(int(h*9)):
        t=(i/(h*9))**.92; z=.5+(h-.6)*t; r=(h*.235)*(1-t)**.85+.10; na=int(6+7*(1-t))
        for j in range(na):
            a=k.uniform(0,6.28); l=r*k.uniform(.65,1.12); c_,s_=math.cos(a),math.sin(a)
            for m_ in range(int(5+l*9)):
                q=(m_+.6)/(5+l*9); x=l*q; zz=z+.16*l*q-.42*l*q*q-.05; w_=.30*l*(1-q)+.07
                for e in (-1,0,1): P.append((c_*x,s_*x,zz)); D.append((c_*.9-s_*e*1.0,s_*.9+c_*e*1.0,-.22+k.normal(0,.12))); T.append(w_*k.uniform(.7,1.2)+.05)
                if k.random()<.62: Q.append((c_*x,s_*x,zz+.035)); QD.append((c_-s_*k.normal(0,.7),s_+c_*k.normal(0,.7),-.18)); QT.append(w_*1.25+.10)
    o=join([folhas(P,D,T,agulha,.16,.15,.3,seed,.15),folhas(Q,QD,QT,snow,.62,.2,-.25,seed+1,.18),cyl((0,0,0),(0,0,h*.97),.035*h*.45,casca,.01,10)]); o.location=(0,0,-60); return o
pin=[pinheiro(1,8.2),pinheiro(2,6.2),pinheiro(3,9.6),pinheiro(4,4.2)]
for x,y,i,s_ in [(3.0,-26,0,.95),(4.6,-22.5,1,1.0),(2.4,-20,2,.95),(4.9,-17.5,3,1.0),(3.2,-14.5,0,1.05),(5.6,-12.2,1,1.0),(2.5,-9.5,2,.95),(35.0,-27,2,.92),(33.2,-24,1,1.0),(35.6,-21,0,1.0),(33.6,-18.5,3,1.1),(34.6,-15.5,2,.90),(32.4,-12,1,1.05),(35.2,-9,0,1.05),(31.0,-7.5,3,1.1),(29.4,-3,1,1.1)]+[(rng.uniform(-6,44),rng.uniform(2,34),rng.randint(0,3),rng.uniform(.8,1.25)) for _ in range(150)]:
    if 5<x<18 and -5<y<7: continue
    copy(pin[i],(x,y,hn(x,y)-.10),(rng.gauss(0,.02),rng.gauss(0,.02),rng.random()*6.28),(s_,)*3)
# cabana de toras com janela acesa, chaminé, lampião e trapiche
tora=wood('tora',(.075,.040,.020),(.20,.115,.060),.75,.9,0,0); tora2=wood('tora2',(.075,.040,.020),(.20,.115,.060),.75,.9,1,0); qx,qy,qz=9.5,-2.2,.62
quente=mat('janela acesa',(.8,.5,.2),.3,emit=(1,.50,.17),es=11); g=G(quente); n=g('TexNoise',Vector=g.pos(),Scale=1.7,Detail=2); g.out(Emission_Strength=g.range(n,.3,.7,5,15)); esc=mat('escuro',(.03,.022,.016),.7)
for i in range(11):
    z=qz+.12+.225*i
    for a,b,m in (((qx-2.7,qy,z),(qx+2.7,qy,z),tora),((qx-2.7,qy+3.6,z),(qx+2.7,qy+3.6,z),tora),((qx-2.4,qy-.3,z+.11),(qx-2.4,qy+3.9,z+.11),tora2),((qx+2.4,qy-.3,z+.11),(qx+2.4,qy+3.9,z+.11),tora2)): cyl(a,b,.122,m,n=20)
box((qx-2.4,qy,qz),(qx+2.4,qy+3.6,qz+2.5),esc,0)
for s in (-1,1):
    for nome,m,e,t0,t1 in (('telha',tora,0,-.0,.09),('neve',snow,.10,.09,.40)):
        o=folha(lambda u,v:(qx+s*(3.05+e*.6)*u,qy-.75-e+(5.1+2*e)*v,qz+2.35+1.75*(1-u)+(t1 if m is snow else 0)*(.75+.35*mn.noise(Vector((u*3+s,v*4,2))))-(0 if m is not snow else .30*max(0,u-.93)*8)),30,40,m,.0 if m is snow else .09)
malha('empena',[(qx-2.4,qy-.02,qz+2.5),(qx+2.4,qy-.02,qz+2.5),(qx,qy-.02,qz+4.0)],[(0,1,2)],tora)
for x0,x1 in ((qx-1.95,qx-.85),(qx+.95,qx+2.0)):
    box((x0,qy-.16,qz+.95),(x1,qy-.13,qz+1.85),quente,0)
    for a,b in (((x0-.07,qy-.20,qz+.88),(x1+.07,qy-.12,qz+.95)),((x0-.07,qy-.20,qz+1.85),(x1+.07,qy-.12,qz+1.92)),((x0-.07,qy-.20,qz+.9),(x0,qy-.12,qz+1.9)),((x1,qy-.20,qz+.9),(x1+.07,qy-.12,qz+1.9)),(((x0+x1)/2-.02,qy-.19,qz+.95),((x0+x1)/2+.02,qy-.15,qz+1.85)),((x0,qy-.19,qz+1.38),(x1,qy-.15,qz+1.42))): box(a,b,esc,.004)
    area(((x0+x1)/2,qy-.25,qz+1.4),((x0+x1)/2,qy-6,-.3),1.0,.85,55,(1,.50,.18),150); box((x0-.1,qy-.26,qz+.86),(x1+.1,qy-.10,qz+.93),snow,.03)
box((qx-.55,qy-.17,qz),(qx+.45,qy-.13,qz+2.05),tora,.01); cyl((qx+.32,qy-.18,qz+1.0),(qx+.32,qy-.24,qz+1.0),.025,esc)
box((qx+1.2,qy+1.5,qz+2.9),(qx+1.95,qy+2.25,qz+4.75),concreto('chamine',(.22,.21,.20),streak=0),.03); box((qx+1.12,qy+1.42,qz+4.75),(qx+2.03,qy+2.33,qz+4.95),snow,.07)
def poste(x,y,h,e):
    z=hn(x,y); cyl((x,y,z-.3),(x,y,z+h),.045,esc,n=12); cyl((x,y,z+h),(x+.38,y,z+h-.02),.025,esc,n=10); cyl((x+.36,y,z+h-.08),(x+.36,y,z+h-.34),.085,mat('lampiao%f'%x,(1,.7,.4),.2,emit=(1,.55,.20),es=60),n=16); cyl((x+.36,y,z+h-.08),(x+.36,y,z+h-.0),.13,esc,.03,16); luz((x+.36,y,z+h-.42),e,(1,.55,.22),.08)
poste(13.4,-4.4,2.5,150); poste(11.8,-13.0,2.3,110)
for i in range(26): y=-3.4-.36*i; box((11.0,y-.16,.34),(12.5,y+.16,.40),tora,.01); box((11.0+rng.uniform(0,.1),y-.15,.40),(12.5-rng.uniform(0,.3),y+.15,.40+rng.uniform(.03,.08)),snow,.02)
for i in range(7): [cyl((x,-3.6-1.5*i,-.1),(x,-3.6-1.5*i,.75),.07,tora,n=14) for x in (11.02,12.48)]
# blocos de gelo, pedras com neve e pegadas de vento
for i in range(70):
    s=rng.choice((-1,1)); x=W/2+s*rng.uniform(9.5,17); y=-rng.uniform(4,42); r=rng.lognormvariate(-1.1,.55); pedra((x,y,hn(x,y)+r*.15),r,par if rng.random()<.0 else (snow if rng.random()<.45 else rocha),i,(rng.uniform(.9,1.6),rng.uniform(.8,1.2),rng.uniform(.5,.95)),20)
gelo2=par.copy(); gelo2.name='bloco de gelo'; [gelo2.node_tree.nodes.remove(n) for n in list(gelo2.node_tree.nodes) if n.type=='OUTPUT_AOV']
for i,(x,y,r) in enumerate(((7.2,-31,.75),(8.4,-32.0,.42),(30.6,-31.5,.85),(29.2,-30.4,.45),(31.4,-24,.6),(27.8,-14,.5),(8.0,-24.5,.45))): pedra((x,y,r*.35),r,gelo2,i+200,(1.3,.9,.9),26,12,.07)
def post(img,z,pos):
    d=np.minimum(z,230)[...,None]; sky=(z>1000)[...,None]; t=np.exp(-d*.0045); return np.where(sky,img,img*t+np.array([.030,.075,.095])*(1-t))
if __name__=='__main__': deliver('ice',exposure=1.45,post=post,spp=40,luz_branca=True,bloom=.10)
