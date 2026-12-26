# Tiled Bathroom: banheiro azulejado antigo, 2,2 x 3,1 x 2,5 m, luz de janela fosca mais globos quentes.
from rlib import *
import rlib as R; box=folgada
W,L,H=2.2,3.1,2.5
R.start(3); camera(W,L,H,.7)
def ceramic(name,col,var=.10,rough=.07,floor=False,ch='R'):
    m=mat(name,col,rough,coat=.0); g=G(m); rnd=g('NewGeometry','Random Per Island'); p=g.pos()
    base=col
    if floor:   # xadrez pelo centro das peças
        s=W/15; sep=g.n.new('ShaderNodeSeparateXYZ'); g.t.links.new(p,sep.inputs[0])
        a=g.math('FLOOR',g.math('DIVIDE',sep.outputs[0],s)); b=g.math('FLOOR',g.math('DIVIDE',g.math('ADD',sep.outputs[1],L),L/21))
        base=g.mix(g.math('GREATER_THAN',g.math('PINGPONG',g.math('ADD',a,b),1),.5),(.62,.60,.55),(.018,.019,.021))
    n1=g('TexNoise',Vector=p,Scale=2.3,Detail=5); n2=g('TexNoise',Vector=p,Scale=38,Detail=4)
    c=g('HueSaturation',Color=base,Value=g.range(rnd,0,1,1-var,1+var),Hue=g.range(g('TexWhiteNoise',noise_dimensions='1D',W=rnd),0,1,.492,.508),Saturation=1)
    c=g.mix(g.range(n1,.45,.8,0,.35 if floor else .16),c,(.30,.24,.16),'MULTIPLY')
    g.out(Base_Color=c,Roughness=g.range(g.math('ADD',g.math('MULTIPLY',n1,.6),g.math('MULTIPLY',n2,.4)),.3,.75,rough*.7,rough*(3.2 if floor else 2.6)),Normal=g.bump(g('TexNoise',Vector=p,Scale=11,Detail=2),.10,.004))
    return mark(m,ch)
def grout(name,col,ch):
    m=mat(name,col,.9); g=G(m); n=g('TexNoise',Vector=g.pos(),Scale=5,Detail=7)
    g.out(Base_Color=g.mix(g.range(n,.35,.75),col,tuple(c*.45 for c in col)),Normal=g.bump(g('TexNoise',Vector=g.pos(),Scale=160),.4,.002)); return mark(m,ch)
green=ceramic('verde',(.022,.115,.085),.16); cream=ceramic('creme',(.70,.63,.47),.06); black=ceramic('friso',(.012,.013,.014),.1); floor=ceramic('piso',(.6,.6,.6),.07,.13,True,'G')
gw=grout('rejunte',(.52,.48,.40),'R'); gf=grout('rejunte piso',(.20,.18,.15),'G')
teto=mat('teto',(.74,.71,.64),.9); g=G(teto); st=g('TexNoise',Vector=g.pos(),Scale=1.5,Detail=9,Roughness=.62,Distortion=.6); fine=g('TexNoise',Vector=g.pos(),Scale=55,Detail=5)
g.out(Base_Color=g.mix(g.range(st,.50,.72,0,.75),(.74,.71,.64),(.42,.34,.22)),Normal=g.bump(g.math('ADD',fine,g.math('MULTIPLY',st,2)),.22,.004)); mark(teto,'B')
moldura=mat('moldura',(.72,.69,.62),.5)
chrome=mat('cromo',(.82,.82,.84),.10,1); g=G(chrome); g.out(Roughness=g.range(g('TexNoise',Vector=g.pos(),Scale=30,Detail=4),.3,.8,.05,.26))
brass=mat('latao',(.72,.46,.18),.2,1); g=G(brass); g.out(Roughness=g.range(g('TexNoise',Vector=g.pos(),Scale=25,Detail=4),.3,.8,.12,.4))
enamel=mat('esmalte',(.80,.79,.75),.08,coat=.4); g=G(enamel); g.out(Base_Color=g.mix(g.range(g('TexNoise',Vector=g.pos(),Scale=3,Detail=8),.5,.8,0,.35),(.82,.81,.77),(.62,.56,.45)))
paint=mat('tinta janela',(.70,.69,.64),.35); g=G(paint); g.out(Normal=g.bump(g('TexNoise',Vector=g.pos((60,60,8)),Scale=3,Detail=4),.25,.003))
dark=mat('escuro',(.02,.02,.02),.6)
# casca: argamassa atrás, azulejos por cima, abertura da janela
sx=W/15; zl=1.2; x0,x1=5*sx,10*sx; z0,z1=1.40,2.30; rz=.15
box((-.2,-L-.2,-.1),(W+.2,.35,-.004),gf,0); box((-.15,-L-.2,0),(-.004,.3,H),gw,0); box((W+.004,-L-.2,0),(W+.15,.3,H),gw,0); box((-.2,-L-.3,0),(W+.2,-L-.15,H),gw,0)
for a,b in (((0,.004,0),(x0,.18,H)),((x1,.004,0),(W,.18,H)),((x0,.004,0),(x1,.18,z0)),((x0,.004,z1),(x1,.18,H))): box(a,b,gw,0)
box((-.2,-L-.2,H),(W+.2,.3,H+.1),teto,0)
hole=lambda a,b: not(x0<a<x1 and z0<b<z1)
walls=(((0,0),(1,0,0),15,sx),((0,-L),(0,1,0),21,L/21),((W,0),(0,-1,0),21,L/21))
for k,((ox,oy),u,n,s) in enumerate(walls):
    pecas((ox,oy,0),u,(0,0,1),n,8,s,.15,green,.003,.0035,.006,.002)
    pecas((ox,oy,zl),u,(0,0,1),n,1,s,.05,black,.003,.002,.014,.005)
    pecas((ox,oy,1.25),u,(0,0,1),n,8,s,.15,cream,.003,.0035,.006,.002,keep=(lambda a,b:not(x0<a<x1 and z0<b+1.25<z1)) if k==0 else None)
pecas((0,-L,0),(1,0,0),(0,1,0),15,21,sx,L/21,floor,.003,.002,.005,.001)
for a,b in (((0,-.045,2.45),(W,.0,H)),((0,-L,2.45),(.045,0,H)),((W-.045,-L,2.45),(W,0,H))): box(a,b,mark(mat('sanca',(.72,.69,.62),.6),'R'),.018)
# janela de vidro martelado com o dia lá fora
for a,b in (((x0-.0,-.035,z0-.045),(x1+.0,.16,z0)),): box((x0-.05,-.05,z0-.03),(x1+.05,.15,z0+.004),enamel,.006)
f=.045
for a,b in (((x0,.05,z0),(x0+f,.12,z1)),((x1-f,.05,z0),(x1,.12,z1)),((x0,.05,z0),(x1,.12,z0+f)),((x0,.05,z1-f),(x1,.12,z1)),((x0,.045,1.83),(x1,.125,1.87)),((1.088,.06,z0),(1.112,.115,z1))): box(a,b,paint,.005)
for a,b in (((x0-.045,-.012,z0),(x0,.05,z1+.045)),((x1,-.012,z0),(x1+.045,.05,z1+.045)),((x0-.045,-.012,z1),(x1+.045,.05,z1+.045))): box(a,b,paint,.004)
glass=mat('vidro fosco',(.05,.05,.05),.12); g=G(glass); v=g('TexVoronoi',Vector=g.pos(),Scale=70); sep=g.n.new('ShaderNodeSeparateXYZ'); g.t.links.new(g.pos(),sep.inputs[0])
wob=g.math('ADD',g('TexNoise',Vector=g.pos((5,1,4)),Scale=1.3,Detail=3),g.math('MULTIPLY',g.math('SUBTRACT',v,.35),.22))
sky=g.mix(g.range(sep.outputs[2],1.5,2.2),(.42,.50,.36),(.80,.90,1.0)); sky=g.mix(g.range(wob,.42,.62,0,.8),sky,(.16,.24,.12))
g.out(Emission_Color=sky,Emission_Strength=g.range(v,0,.7,9.5,6.5),Normal=g.bump(v,.6,.004)); box((x0,.085,z0),(x1,.09,z1),glass,0)
area((1.1,.02,1.85),(1.1,-2.2,.6),.62,.80,34,(.80,.90,1.0)).visible_glossy=False
box((1.10,.035,1.86),(1.125,.06,1.90),brass,.003)
# banheira de pés
cx,cy=.86,-.44
def tl(a,b,z,e=2.5): return [(x,y,z+.055*max(0,-(x)/.72)**2) for x,y,_ in superelipse(a,b,0,e,96)]
prof=[(.50,.20,.17),(.60,.255,.20),(.665,.30,.30),(.70,.325,.42),(.725,.342,.54),(.735,.35,.575),(.765,.38,.585),(.782,.397,.60),(.782,.397,.615),(.765,.38,.628),(.74,.355,.622),(.715,.332,.595),(.69,.31,.50),(.655,.285,.36),(.60,.25,.26),(.52,.20,.225),(.30,.10,.215)]
aneis([tl(a,b,z) for a,b,z in prof],enamel,loc=(cx,cy,0))
for sx_,sy_ in ((-1,-1),(1,-1),(-1,1),(1,1)):
    px,py=cx+sx_*.50,cy+sy_*.20
    ball((px,py,.19),.05,brass,24,(1,.8,1.1)); cyl((px,py,.17),(px+sx_*.045,py+sy_*.03,.05),.03,brass,.018,24); ball((px+sx_*.055,py+sy_*.035,.030),.032,brass,24,(1.2,1.1,.85))
# misturador na parede e chuveiro
for x in (.40,.56): cyl((x,0,.86),(x,-.05,.86),.022,chrome,bv=.004); cyl((x,-.05,.86),(x,-.13,.86),.013,chrome); 
cyl((.36,-.13,.86),(.60,-.13,.86),.018,chrome,bv=.004); tubo([(.48,-.13,.86),(.48,-.20,.875),(.48,-.255,.85),(.48,-.262,.79)],.013,chrome)
for x in (.37,.59):
    cyl((x,-.13,.86),(x,-.13,.915),.010,chrome)
    for k in range(2): a=k*math.pi/2+.3; cyl((x-.028*math.cos(a),-.13-.028*math.sin(a),.915),(x+.028*math.cos(a),-.13+.028*math.sin(a),.915),.007,chrome,n=16)
tubo([(.48,-.12,.88),(.48,-.10,1.0),(.48,-.10,1.9),(.48,-.10,2.10),(.48,-.18,2.17),(.48,-.34,2.17),(.48,-.38,2.13)],.0095,chrome); cyl((.48,-.38,2.13),(.48,-.385,2.095),.018,chrome,.10,48,.003); cyl((.48,-.02,1.55),(.48,-.10,1.55),.007,chrome)
# varão e cortina
rz_=2.02; ry=-.93; tubo([(W-.01,ry,rz_),(1.2,ry,rz_),(.01,ry,rz_)],.011,brass,smooth=False)
for x in (.012,W-.012): cyl((x-.008,ry,rz_),(x+.008,ry,rz_),.03,brass,bv=.003)
cur=fabric('cortina',(.72,.68,.60),420); g=G(cur); sep=g.n.new('ShaderNodeSeparateXYZ'); g.t.links.new(g.pos(),sep.inputs[0]); z=sep.outputs[2]
st=g.math('GREATER_THAN',g.math('PINGPONG',g.math('ADD',z,.05),.17),.118); g.out(Base_Color=g.mix(st,(.70,.66,.57),(.44,.055,.035)),Transmission_Weight=0,Subsurface_Weight=.0)
def fold(u,v):
    a=2*math.pi*u*7.5; amp=.030*(.45+.55*v)*(1+.35*math.sin(u*17+1)); x=1.60+.46*u*(1+.05*(1-v)*0)+.012*math.sin(a*2+2)*v
    return (x+.02*math.sin(v*3+u*9)*v,ry+amp*math.sin(a+.5*math.sin(v*4))+.012*math.sin(u*31+v*5),rz_-.03-1.72*v-.008*math.sin(a))
folha(fold,220,40,cur,.0015)
for i in range(9): x=1.62+i*.052; o=tubo([(x+.0,ry+.019*math.cos(t),rz_-.008+.019*math.sin(t)) for t in [k*math.pi/4 for k in range(8)]],.0022,chrome,True)
# pia de coluna à direita
px,py=W-.255,-1.62
loops=[superelipse(a,b,z,e,72,dx) for a,b,z,e,dx in ((.10,.10,.62,2,.02),(.16,.18,.70,2.2,.01),(.225,.27,.765,2.6,0),(.245,.295,.80,3,0),(.25,.30,.835,3.4,0),(.246,.296,.848,3.4,0),(.236,.286,.852,3.4,0),(.185,.235,.848,2.6,-.03),(.172,.222,.83,2.5,-.03),(.15,.19,.75,2.3,-.03),(.09,.11,.70,2,-.03),(.02,.02,.692,2,-.03))]
aneis(loops,enamel,loc=(px,py,0)); torno([(.0,0),(.135,0),(.135,.02),(.115,.05),(.085,.10),(.075,.30),(.082,.52),(.12,.64),(.0,.66)],enamel,(px+.03,py,0),64,(1,1.1,1))
box((W-.03,py-.30,.85),(W-.0,py+.30,.93),enamel,.012); cyl((px-.03,py,.694),(px-.03,py,.699),.022,chrome)
tubo([(px+.175,py,.85),(px+.175,py,.99),(px+.13,py,1.045),(px+.06,py,1.03),(px+.05,py,.985)],.0125,brass); cyl((px+.175,py,.848),(px+.175,py,.868),.024,brass,bv=.004)
for s in (-1,1):
    q=(px+.175,py+s*.13); cyl((*q,.848),(*q,.905),.014,brass); cyl((*q,.848),(*q,.86),.023,brass,bv=.003)
    for k in range(2): a=k*math.pi/2+.4; cyl((q[0]-.028*math.cos(a),q[1]-.028*math.sin(a),.915),(q[0]+.028*math.cos(a),q[1]+.028*math.sin(a),.915),.0065,brass,n=16)
soap=mat('sabonete',(.75,.55,.42),.35); aneis([superelipse(a,b,z,2.6,32) for a,b,z in ((.026,.040,0),(.030,.045,.006),(.029,.044,.016),(.02,.034,.022))],soap,loc=(px-.0,py-.262+.0,.853))
glassm=mat('copo',(1,1,1),.02,trans=1); torno([(.0,0),(.032,0),(.036,.10),(.034,.10),(.030,.006),(0,.006)],glassm,(px+.12,py+.24,.853))
for k,(dx,dy,c) in enumerate(((.02,.01,(.65,.08,.06)),(-.015,.018,(.05,.22,.40)))):
    a=Vector((px+.12-dx*.6,py+.24-dy*.6,.862)); b=a+Vector((dx*1.5,dy*1.5,.175)); cyl(a,b,.0042,mat('escova%d'%k,c,.3),n=12); d=(b-a).normalized(); box(b-Vector((.007,.005,.026)),b+Vector((.007,.005,0)),mat('cerdas',(.8,.8,.78),.9),.002)
# espelho e arandelas
def framebox(y0,y1,z0_,z1_,t,m,dx=.03):
    for a,b in (((y0,z0_),(y1,z0_+t)),((y0,z1_-t),(y1,z1_)),((y0,z0_),(y0+t,z1_)),((y1-t,z0_),(y1,z1_))): box((W-dx,a[0],a[1]),(W,b[0],b[1]),m,.006)
wd=wood('nogueira',(.055,.022,.010),(.17,.075,.03),.3,1.4,2,.3)
framebox(py-.27,py+.27,1.30,2.02,.045,wd); mir=mat('espelho',(.86,.88,.87),.012,1); g=G(mir); g.out(Roughness=g.range(g('TexNoise',Vector=g.pos(),Scale=9,Detail=6),.5,.85,.008,.12)); box((W-.016,py-.24,1.33),(W-.012,py+.24,1.99),mir,0)
opal=mat('opalina',(.9,.88,.82),.18,emit=(1,.66,.36),es=9)
for y in (py-.40,py+.40):
    cyl((W-.0,y,1.62),(W-.022,y,1.62),.045,brass,bv=.004); tubo([(W-.02,y,1.62),(W-.09,y,1.60),(W-.115,y,1.63),(W-.115,y,1.665)],.008,brass); cyl((W-.115,y,1.66),(W-.115,y,1.685),.030,brass,.034,bv=.003); ball((W-.115,y,1.745),.068,opal)
# globo do teto
cyl((1.1,-1.35,H),(1.1,-1.35,H-.03),.06,brass,bv=.008); cyl((1.1,-1.35,H-.02),(1.1,-1.35,2.27),.008,brass); cyl((1.1,-1.35,2.285),(1.1,-1.35,2.255),.045,brass,bv=.004); ball((1.1,-1.35,2.165),.105,mat('globo',(.9,.88,.82),.15,emit=(1,.69,.40),es=9),48)
# toalheiro com toalhas à esquerda
ty0,ty1=-1.72,-1.22
for y in (ty0,ty1): cyl((.075,y,.45),(.075,y,1.62),.013,chrome)
zs=[.50,.60,.70,.80,.98,1.08,1.18,1.36,1.46,1.56]
for z_ in zs: cyl((.075,ty0,z_),(.075,ty1,z_),.0095,chrome)
for y in (ty0,ty1):
    for z_ in (.55,1.5): cyl((0,y,z_),(.075,y,z_),.010,chrome); cyl((.008,y,z_),(.016,y,z_),.022,chrome)
def towel(col,y0,y1,z_,l1,l2,name):
    t=fabric(name,col,500); g=G(t); g.out(Normal=g.bump(g('TexNoise',Vector=g.co('Object'),Scale=700,Detail=2),1,.006))
    def fn(u,v):
        y=y0+(y1-y0)*u; s=v*(l1+l2+.05); w=.006*math.sin(u*9+1)+.004*math.sin(u*23+s*4)
        if s<l1: return (.075+.022+w*(1-s/l1+.3)*1.6,y+.004*math.sin(s*20),z_-(l1-s))
        if s<l1+.05: a=(s-l1)/.05*math.pi; return (.075+.019*math.cos(a)+w*.3*0,y,z_+.019*math.sin(a))
        return (.075-.022,y,z_-(s-l1-.05))
    folha(fn,60,70,t,.007)
towel((.42,.045,.03),-1.68,-1.36,1.56,.62,.5,'toalha vermelha'); towel((.70,.66,.58),-1.62,-1.26,.80,.30,.26,'toalha creme')
# prateleira, planta e frascos na parede esquerda perto da banheira
box((.0,-.62,1.62),(.15,-.12,1.642),wd,.004)
for y in (-.55,-.19): box((0,y-.008,1.54),(.012,y+.008,1.62),brass,.002); box((0,y-.008,1.608),(.13,y+.008,1.62),brass,.002)
terra=mat('barro',(.42,.16,.075),.85); torno([(0,0),(.042,0),(.056,.088),(.062,.088),(.062,.108),(.055,.108),(.05,.09),(0,.09)],terra,(.075,-.24,1.642),40)
leaf=mat('folha',(.05,.16,.035),.4); g=G(leaf); g.out(Base_Color=g.mix(g('ObjectInfo','Random'),(.030,.11,.025),(.12,.24,.05)),Subsurface_Weight=.0)
rnd=random.Random(9)
def lf(u,v): w=.5*math.sin(math.pi*min(1,u*1.02))**.8*(1-u*.35); return (u,(v-.5)*w,-.22*u*u+.25*abs(v-.5)*w)
lm=folha(lf,10,4,leaf); lm.location=(0,0,-5)
for i in range(13):
    a=rnd.uniform(-1.6,1.6); l=rnd.uniform(.12,.42); base=Vector((.075,-.24,1.735)); pts=[base]
    for k in range(1,9):
        t=k/8; pts.append(base+Vector((math.cos(a)*.07*min(1,t*2)*1.0,math.sin(a)*(.05+.09*t),.06*math.sin(min(1,t*2.2)*math.pi*.8)-l*max(0,t-.25)*1.3)))
    for q in pts: q.x=max(.02,q.x)
    tubo(pts,.0014,leaf,res=4)
    for q in pts[1:]:
        for _ in range(2): s=rnd.uniform(.03,.055); copy(lm,q,(rnd.uniform(-.7,.7),rnd.uniform(-.2,.9),a+rnd.uniform(-1.4,1.4)),(s,s,s))
def bottle(x,y,z_,r,h,c,cap): torno([(0,0),(r,0),(r,h*.72),(r*.55,h*.82),(r*.38,h*.84),(r*.38,h*.92),(0,h*.92)],c,(x,y,z_),32); cyl((x,y,z_+h*.90),(x,y,z_+h),r*.45,cap,bv=.002)
amb=mat('ambar',(.55,.18,.03),.05,trans=.85); wh=mat('plastico',(.75,.74,.70),.3); bl=mat('azul',(.05,.17,.22),.25)
bottle(.07,-.36,1.642,.028,.17,amb,dark); bottle(.075,-.435,1.642,.032,.13,wh,wh); bottle(.07,-.52,1.642,.026,.19,bl,wh)
# pato de borracha genérico e bandeja
box((.62,-.86,.632),(.80,-.06,.650),wd,.004); yel=mat('pato',(.80,.50,.03),.3); ball((.71,-.34,.683),.04,yel,24,(1.25,.95,.8)); ball((.735,-.34,.735),.025,yel,24); cyl((.755,-.34,.733),(.775,-.34,.730),.009,mat('bico',(.8,.2,.03),.3),.004,16)
bottle(.71,-.55,.650,.026,.16,wh,dark); ball((.70,-.70,.675),.035,mat('esponja',(.70,.52,.22),1),20,(1,1.3,.7))
# tapete, cesto e rolo de papel
rug=fabric('tapete',(.60,.56,.48),260); g=G(rug); nz=g('TexNoise',Vector=g.co(),Scale=170,Detail=3); g.out(Normal=g.bump(nz,1,.012))
folha(lambda u,v:(1.0+.62*u+.01*math.sin(v*7),-1.02-.42*v+.012*math.sin(u*5),.022+.004*math.sin(u*9+v*6)-.010*(1 if u in(0,1) or v in(0,1) else 0)),30,20,rug,.016)
wick=mat('vime',(.36,.22,.10),.75); 
for k in range(15): z_=.015+k*.027; r=.125+.02*math.sin(k/14*math.pi); o=tubo([(.18+r*(1+.05*(-1)**(i+k))*math.cos(i*math.pi/14),-.98+r*(1+.05*(-1)**(i+k))*math.sin(i*math.pi/14),z_) for i in range(28)],.0125,wick,True,res=6)
pap=mat('papel',(.82,.81,.78),.95); cyl((.06,-2.02,.72),(.06,-1.91,.72),.055,pap,bv=.004); cyl((.06,-2.05,.72),(.06,-1.88,.72),.008,chrome)
if __name__=='__main__': deliver('bathroom',exposure=.75,spp=72)
