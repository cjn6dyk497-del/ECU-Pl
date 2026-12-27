# Warehouse Kit: 22 x 34 x 9 m. Galpão antigo de concreto com abobadilhas de tijolo, vigas de aço, claraboias e porta-paletes.
from rlib import *
import rlib as R; box=folgada
W,L,H=22.0,34.0,9.0
R.start(12); eye=camera(W,L,H,.7)
S=Vector((-.62,.30,.60)).normalized(); mundo((.20,.36,.66),(.86,.80,.70),1.0,cobertura=.5,semente=7,sol=S); sol(-S,16,(1,.76,.50),.7)
wall=concreto('parede',(.40,.385,.355),dirt=.75,streak=.6,ch='R',paint=((.33,.36,.34),1.7)); floor=concreto('piso',(.235,.225,.21),.55,dirt=.95,streak=0,wet=.72,ch='G',scale=.8,wetcol=.6)
conc=concreto('pilar',(.38,.37,.345),dirt=.8,streak=.6)
def aco(name,col,ferr=.62,rough=.45):
    m=mat(name,col,rough); g=G(m); n=g('TexNoise',Vector=g.pos(),Scale=3.5,Detail=11,Roughness=.72); r=g.range(n,ferr,ferr+.05); g.out(Base_Color=g.mix(r,g.mix(g.range(n,.3,.62),col,tuple(x*.62 for x in col)),(.13,.055,.022)),Roughness=g.mix(r,rough,.9),Normal=g.bump(n,.25,.006)); return m
beam=aco('viga',(.10,.115,.11),.56); blue=aco('montante',(.025,.075,.22),.66,.4); orange=aco('longarina',(.62,.17,.025),.66,.4); yellow=aco('amarelo',(.60,.36,.03),.63,.4); zinc=aco('zinco',(.42,.43,.43),.60,.4); redd=aco('tambor vermelho',(.40,.05,.03),.60)
dark=mat('escuro',(.02,.02,.02),.6)
# tijolo das abobadilhas: fiadas ao longo de x, coordenadas do mundo
bk=mat('tijolo teto'); g=G(bk); p=g.pos(); sep=g.n.new('ShaderNodeSeparateXYZ'); g.t.links.new(p,sep.inputs[0]); n=g('TexNoise',Vector=p,Scale=1.0,Detail=9,Roughness=.65); f=g('TexNoise',Vector=p,Scale=30,Detail=6)
v=g('CombineXYZ',X=sep.outputs[0],Y=sep.outputs[1]); bt=g.n.new('ShaderNodeTexBrick'); g.t.links.new(v,bt.inputs['Vector'])
for k_,x in (('Scale',1),('Brick Width',.235),('Row Height',.075),('Mortar Size',.007),('Mortar Smooth',.15),('Bias',-.1)): bt.inputs[k_].default_value=x
bt.inputs['Color1'].default_value=(.30,.105,.055,1); bt.inputs['Color2'].default_value=(.17,.065,.04,1); bt.inputs['Mortar'].default_value=(.30,.27,.22,1)
c=g.mix(g.range(n,.45,.72,0,.75),bt.outputs[0],(.055,.045,.038)); c=g.mix(g.range(f,.4,.7,0,.4),c,(.06,.04,.03)); w=g('TexNoise',Vector=p,Scale=.45,Detail=6); c=g.mix(g.range(w,.60,.72,0,.55),c,(.48,.45,.40)); g.out(Base_Color=c,Roughness=.9,Normal=g.bump(g.math('SUBTRACT',g.math('MULTIPLY',f,.3),bt.outputs[1]),.7,.012)); mark(bk,'B')
# casca com janelas altas à esquerda
wz0,wz1=4.6,7.1; wins=[(-6.2-5.6*k,-2.0-5.6*k) for k in range(6)]
box((-.35,-L-1,-.3),(W+.35,.35,0),floor,0); box((W,-L-1,0),(W+.35,.35,H+.4),wall,0); box((-.35,-L-1.3,0),(W+.35,-L-1,H+.4),wall,0)
box((-.35,-L-1,0),(0,.35,wz0),wall,0); box((-.35,-L-1,wz1),(0,.35,H+.4),wall,0); e_=[.35]+[q for a,b in wins for q in (b,a)]+[-L-1]
for a,b in zip(e_[::2],e_[1::2]): box((-.35,min(a,b),wz0),(0,max(a,b),wz1),wall,0)
dx0,dx1,dh=8.6,13.4,4.6
for a,b in (((0,0,0),(dx0,.35,H+.4)),((dx1,0,0),(W,.35,H+.4)),((dx0,0,dh),(dx1,.35,H+.4))): box(a,b,wall,0)
box((0,-L,2.45),(.05,0,2.57),conc,.01); box((W-.05,-L,2.45),(W,0,2.57),conc,.01)
for x in (3.6,7.2,14.8,18.4): box((x-.25,-.10,0),(x+.25,0,H-.5),conc,.02)
for k in range(7):
    y=-1.6-5.6*k
    for x0,x1 in ((0,.22),(W-.22,W)): box((x0,y-.28,0),(x1,y+.28,H-.55),conc,.02)
# caixilhos industriais: vidro sujo, alguns quebrados
gl=bpy.data.materials.new('vidro sujo'); gl.use_nodes=True; g=G(gl); g.n.remove(g.b); d=g('TexNoise',Vector=g.pos(),Scale=2.6,Detail=9,Roughness=.7); r=g('NewGeometry','Random Per Island'); a=g('MixShader',I0=g.math('MULTIPLY',g('Fresnel',IOR=1.5),.8),I1=g('BsdfTransparent',Color=(.80,.87,.82)),I2=g('BsdfGlossy',Color=(.9,.9,.9),Roughness=.06)); df=g('MixShader',I0=.6,I1=g('BsdfDiffuse',Color=(.35,.33,.27)),I2=g('BsdfTranslucent',Color=(.62,.57,.44))); mx=g('MixShader',I0=g.math('ADD',g.range(d,.35,.75,.05,.55),g.math('MULTIPLY',r,.25)),I1=a,I2=df); g.t.links.new(mx,g.n['Material Output'].inputs[0])
rng=random.Random(5)
for a,b in wins:
    V=[];F=[]
    for i in range(7):
        for j in range(5):
            if rng.random()<.07: continue
            y0,y1=a+.6*i,a+.6*i+.6; z0,z1=wz0+.5*j,wz0+.5*j+.5; t=rng.gauss(0,.008); k=len(V); V+=[(-.18+t,y0,z0),(-.18-t,y1,z0),(-.18-t*.5,y1,z1),(-.18+t*.5,y0,z1)]; F.append((k,k+1,k+2,k+3))
    malha('vidros',V,F,gl)
    for i in range(8): w_=.035 if i in (0,7) else .014; box((-.21,a+.6*i-w_,wz0),(-.15,a+.6*i+w_,wz1),beam,.002)
    for j in range(6): w_=.035 if j in (0,5) else .014; box((-.21,a,wz0+.5*j-w_),(-.15,b,wz0+.5*j+w_),beam,.002)
    box((-.36,a-.1,wz0-.10),(.07,b+.1,wz0),conc,.012)
# teto: vigas I em x, abobadilhas entre elas, claraboias nos vãos
bay=3.4; zt=H-.42; sky=[(q,*p_) for q in (1,3,5,7) for p_ in ((6.9,9.7),(12.3,15.1))]
NX,NV=110,16
for b in range(11):
    y1=.35-bay*b; y0=y1-bay; V=[];F=[]; zz=lambda v: zt+.10+.42*math.sin(math.pi*v)
    for j in range(NV+1):
        for i in range(NX+1): V.append((W*i/NX,y1-bay*j/NV,zz(j/NV)))
    ho=[(p0,p1) for (q,p0,p1) in sky if q==b]
    for j in range(NV):
        for i in range(NX):
            xc=W*(i+.5)/NX
            if any(p0<xc<p1 for p0,p1 in ho) and 3<=j<NV-3: continue
            k=j*(NX+1)+i; F.append((k,k+1,k+NX+2,k+NX+1))
    malha('abobadilha',V,F,bk,True)
    for p0,p1 in ho:
        ya,yb=y1-bay*3/NV,y1-bay*(NV-3)/NV; zc=zz(3/NV)-.03
        for a_,b_ in (((p0-.06,yb-.06,zc),(p0+.02,ya+.06,H+1.0)),((p1-.02,yb-.06,zc),(p1+.06,ya+.06,H+1.0)),((p0,ya-.02,zc),(p1,ya+.06,H+1.0)),((p0,yb-.06,zc),(p1,yb+.02,H+1.0))): box(a_,b_,conc,.01)
        for i in range(5): xa=p0+(p1-p0)*i/5; xb=p0+(p1-p0)*(i+1)/5; malha('v',[(xa,ya,H+.9),(xb,ya,H+.9),(xb,yb,H+.9),(xa,yb,H+.9)],[(0,1,2,3)],gl); box((xa-.02,yb,H+.86),(xa+.02,ya,H+.92),beam,.002)
        box((p0,(ya+yb)/2-.02,H+.86),(p1,(ya+yb)/2+.02,H+.92),beam,.002)
    y=y0; h=.46
    for a_,b_ in (((0,y-.13,zt-h),(W,y+.13,zt-h+.028)),((0,y-.012,zt-h),(W,y+.012,zt+.12)),((0,y-.13,zt+.09),(W,y+.13,zt+.12))): box(a_,b_,beam,.004)
# colunas de aço rebitadas em duas linhas
rv=ball((0,0,-20),.016,beam,10)
for x in (5.6,16.4):
    box((x-.15,-L-1,zt-1.02),(x+.15,0,zt-.99),beam,.004); box((x-.013,-L-1,zt-1.02),(x+.013,0,zt-.46),beam,0); box((x-.15,-L-1,zt-.49),(x+.15,0,zt-.46),beam,.004)
    for k in (1,3,5,7):
        y=.35-bay*k-bay
        for s in (-1,1): box((x-.15,y+s*.14-.012,0),(x+.15,y+s*.14+.012,zt-1.0),beam,.003)
        box((x-.012,y-.13,0),(x+.012,y+.13,zt-1.0),beam,0); box((x-.28,y-.28,0),(x+.28,y+.28,.03),beam,.004); box((x-.21,y-.21,zt-1.3),(x+.21,y+.21,zt-1.02),beam,.01)
        for z in np.arange(.3,zt-1.3,.32):
            for dx in (-.10,.10): copy(rv,(x+dx,y-.154,z))
        box((x-.20,y-.20,.03),(x+.20,y+.20,1.05),yellow,.015)
# porta de enrolar com número, meio aberta, e luz de fora
dm=aco('porta',(.36,.40,.41),.64,.4); gap=.95
def door(u,v): z=gap+(dh+.15-gap)*v; return (dx0+(dx1-dx0)*u,.16+.028*math.sin(z*2*math.pi/.095),z)
folha(door,1,560,dm); box((dx0,.10,gap-.10),(dx1,.20,gap),beam,.01); box((dx0-.1,-.30,dh),(dx1+.1,0,dh+.62),zinc,.03)
for x in (dx0-.12,dx1): box((x,-.06,0),(x+.12,.24,dh),beam,.006)
nm=mat('numero',(.70,.69,.64),.6); g=G(nm); n=g('TexNoise',Vector=g.pos(),Scale=5,Detail=10,Roughness=.75); g.out(Base_Color=g.mix(g.range(n,.46,.62),(.70,.69,.64),(.34,.37,.38))); text('07',(11,.120,2.95),1.55,nm,extrude=.004)
haz=mat('zebrado',rough=.55); g=G(haz); sep=g.n.new('ShaderNodeSeparateXYZ'); g.t.links.new(g.pos(),sep.inputs[0]); n=g('TexNoise',Vector=g.pos(),Scale=5,Detail=9,Roughness=.7); c=g.mix(g.math('GREATER_THAN',g.math('PINGPONG',g.math('ADD',sep.outputs[0],sep.outputs[2]),.16),.08),(.58,.36,.03),(.02,.02,.02)); g.out(Base_Color=g.mix(g.range(n,.52,.62),c,(.16,.10,.07)))
for x in (dx0-.45,dx1+.45): cyl((x,-.45,0),(x,-.45,1.15),.085,haz,bv=.02); cyl((x,-.45,0),(x,-.45,.012),.16,beam)
box((-20,.35,-.35),(40,40,-.02),concreto('patio',(.45,.43,.40),streak=0),0); area((11,3.4,1.7),(11,-6,0),4.6,1.6,420,(1,.86,.66),120)
# porta-paletes à direita, com paletes e caixas de papelão
card=mat('papelao',rough=.85); g=G(card); r=g('ObjectInfo','Random'); n=g('TexNoise',Vector=g.co(),Scale=7,Detail=7); cw=g('TexNoise',Vector=g.co('Object',(4,4,160)),Scale=1); c=g.mix(r,(.33,.205,.11),(.46,.31,.18)); c=g.mix(g.range(n,.48,.75,0,.5),c,(.18,.11,.06)); g.out(Base_Color=c,Normal=g.bump(cw,.12,.003))
tape=mat('fita',(.42,.30,.16),.25); lab=mat('etiqueta',(.72,.72,.70),.5); wood_=wood('palete',(.20,.13,.07),(.42,.30,.18),.75,1.2,1,0); film=mat('filme',(.55,.58,.60),.18,coat=.6)
pal=[]
for i in range(7): pal.append(box((-.5+i*.155,-.6,.125),(-.4+i*.155,.6,.147),wood_,.003))
for i in range(3):
    x=-.5+i*.45; pal.append(box((x,-.6,0),(x+.10,.6,.022),wood_,.003)); pal+=[box((x,yy,.022),(x+.10,yy+.14,.125),wood_,.004) for yy in (-.6,-.07,.46)]
for o in pal: o.location.z-=30
def putpal(x,y,z,rot=0):
    c_,s_=math.cos(rot),math.sin(rot)
    for o in pal: l=o.location; copy(o,(x+l.x*c_-l.y*s_,y+l.x*s_+l.y*c_,z+l.z+30),(0,0,rot))
def carton(x,y,z,sx,sy,sz,rot,frente):
    M=Matrix.Rotation(rot,3,'Z'); c0=Vector((x,y,z+sz/2)); o=box((-sx/2,-sy/2,-sz/2),(sx/2,sy/2,sz/2),card,.008); o.location=c0; o.rotation_euler=(0,0,rot)
    if frente:
        q=[((-sx/2-.001,-.03,sz/2-.11),(-sx/2+.004,.03,sz/2+.001),tape)]+([((-sx/2-.0015,sy*.12,-sz*.2),(-sx/2+.002,sy*.12+.13,-sz*.2+.10),lab)] if rng.random()<.6 else [])
        for a_,b_,m in q: t_=box(a_,b_,m,0); t_.location=M@t_.location+c0; t_.rotation_euler=(0,0,rot)
def load(x,y,z,hmax):
    putpal(x,y,z,rng.gauss(0,.02)); t=rng.random(); z+=.148
    if t<.62:
        nx,ny=rng.choice(((2,2),(2,3),(2,2))); sx,sy=1.0/nx,1.18/ny; sz=rng.uniform(.28,.45); nz=max(1,min(int((hmax-.2)/sz),rng.randint(1,4)))
        for k in range(nz):
            for i in range(nx):
                for j in range(ny):
                    if k==nz-1 and rng.random()<.28: continue
                    carton(x-.5+sx*(i+.5)+rng.gauss(0,.008),y-.59+sy*(j+.5)+rng.gauss(0,.008),z+k*sz,sx-.012,sy-.012,sz-.004,rng.gauss(0,.015),i==0)
    elif t<.82: h=min(hmax-.25,rng.uniform(.8,1.3)); box((x-.48,y-.57,z),(x+.48,y+.57,z+h),film,.05)
    else:
        for i in (-.24,.24):
            for j in (-.3,.3): cyl((x+i,y+j,z),(x+i,y+j,z+.85),.225,rng.choice((blue,zinc,redd)),bv=.012,n=32); [tubo([(x+i+.229*math.cos(q*math.pi/12),y+j+.229*math.sin(q*math.pi/12),z+h_) for q in range(24)],.007,zinc,True,res=4) for h_ in (.28,.57)]
xs0,xs1=17.6,18.75; lev=(.12,2.05,3.9,5.7); span=2.75
for k in range(9):
    y=-3.2-span*k
    for x in (xs0,xs1): box((x-.045,y-.04,0),(x+.045,y+.04,6.6),blue,.004); box((x-.09,y-.09,0),(x+.09,y+.09,.01),blue,0)
    for i in range(9): z0=.25+.7*i; a_,b_=(xs0,xs1) if i%2==0 else (xs1,xs0); cyl((a_,y,z0),(b_,y,min(6.5,z0+.7)),.014,blue,n=8)
    if k<8:
        for z in lev:
            for x in (xs0,xs1): box((x-.028,y-span+.04,z-.12),(x+.028,y-.04,z),orange,.004)
            for q in range(2):
                if rng.random()<.93: load((xs0+xs1)/2,y-.72-q*1.32,z,1.7)
    box((xs0-.16,y-.14,0),(xs0-.10,y+.14,.45),yellow,.008)
# lado esquerdo: caixotes de madeira, tambores, paletes
pine=wood('caixote',(.24,.15,.075),(.46,.32,.18),.7,1.0,1,0)
def crate(x,y,z,sx,sy,sz,rot=0):
    ps=[box((-sx/2+.02,-sy/2+.02,.02),(sx/2-.02,sy/2-.02,sz-.02),pine,0)]; nb=max(3,int(sz/.13))
    for s in (-1,1):
        for i in range(nb): z0=sz*i/nb; ps+=[box((-sx/2,s*sy/2-.012,z0+.004),(sx/2,s*sy/2+.012,z0+sz/nb-.004),pine,.003),box((s*sx/2-.012,-sy/2,z0+.004),(s*sx/2+.012,sy/2,z0+sz/nb-.004),pine,.003)]
        ps+=[box((x_,s*sy/2+s*.012-.012,0),(x_+.09,s*sy/2+s*.012+.012,sz),pine,.003) for x_ in (-sx/2,sx/2-.09)]+[box((s*sx/2+s*.012-.012,y_,0),(s*sx/2+s*.012+.012,y_+.09,sz),pine,.003) for y_ in (-sy/2,sy/2-.09)]
    ps+=[box((-sx/2+i*.13+.004,-sy/2,sz-.01),(-sx/2+i*.13+.126,sy/2,sz+.012),pine,.003) for i in range(int(sx/.13))]
    c_,s_=math.cos(rot),math.sin(rot)
    for o in ps: l=o.location.copy(); o.location=(x+l.x*c_-l.y*s_,y+l.x*s_+l.y*c_,z+l.z); o.rotation_euler=(0,0,rot)
for q in ((1.7,-7.0,0,1.3,1.3,1.1,.04),(1.75,-7.0,1.12,1.1,1.1,.9,-.12),(3.0,-6.4,0,1.0,1.0,.8,.3),(1.6,-9.6,0,1.4,1.7,1.2,-.03),(1.6,-13.2,0,1.2,1.2,1.2,.08),(1.65,-13.1,1.22,1.0,1.0,.75,.2),(2.9,-13.9,0,.9,.9,.7,-.35),(1.5,-18.4,0,1.2,1.5,1.0,.02)): crate(*q)
for x,y,m in ((1.2,-16.2,blue),(1.85,-16.4,redd),(1.4,-15.55,zinc),(1.0,-21.6,blue),(1.65,-21.9,blue)): cyl((x,y,0),(x,y,.88),.29,m,bv=.014); [tubo([(x+.294*math.cos(q*math.pi/16),y+.294*math.sin(q*math.pi/16),h_) for q in range(32)],.010,m,True,res=4) for h_ in (.02,.30,.59,.87)]
for i in range(4): putpal(2.6,-24.4+rng.gauss(0,.03),.148*i,rng.gauss(0,.05))
# carrinho hidráulico
jx,jy=15.2,-13.2
for dx in (-.17,.17): box((jx+dx-.08,jy-1.15,.055),(jx+dx+.08,jy,.11),yellow,.01); cyl((jx+dx-.04,jy-1.0,.04),(jx+dx+.04,jy-1.0,.04),.04,dark)
box((jx-.26,jy,.06),(jx+.26,jy+.14,.50),yellow,.02); cyl((jx,jy+.16,.10),(jx,jy+.16,.55),.05,beam); tubo([(jx,jy+.18,.5),(jx,jy+.42,1.05),(jx,jy+.50,1.22)],.018,beam); tubo([(jx-.12,jy+.46,1.14),(jx-.15,jy+.52,1.28),(jx,jy+.545,1.33),(jx+.15,jy+.52,1.28),(jx+.12,jy+.46,1.14),(jx,jy+.44,1.08)],.014,dark,True)
for dx in (-.07,.07): cyl((jx+dx-.025,jy+.16,.09),(jx+dx+.025,jy+.16,.09),.09,dark)
cm=mat('cone',(.62,.13,.02),.45)
for x,y in ((7.6,-2.3),(14.6,-2.6),(15.9,-15.4)): box((x-.19,y-.19,0),(x+.19,y+.19,.03),dark,.01); torno([(.135,0),(.03,.62),(.02,.63),(0,.63)],cm,(x,y,.03),40); torno([(.1055,.17),(.082,.31)],lab,(x,y,.031),40)
# linhas pintadas, gastas, e juntas do piso
ln=mat('linha',(.55,.36,.05),.55); g=G(ln); n=g('TexNoise',Vector=g.pos(),Scale=4,Detail=11,Roughness=.75); g.out(Alpha=g.range(n,.50,.60,1,0))
for x0,y0,x1,y1 in ((6.2,-30,6.3,-1.2),(15.7,-30,15.8,-1.2),(6.2,-1.3,15.8,-1.2)): malha('l',[(x0,y0,.0015),(x1,y0,.0015),(x1,y1,.0015),(x0,y1,.0015)],[(0,1,2,3)],ln)
cut=mat('junta',(.03,.028,.025),.9)
for k in range(6): box((0,-5.6*k-3.1,-.01),(W,-5.6*k-3.092,.0012),cut,0)
box((10.996,-L,-.01),(11.004,0,.0012),cut,0)
# pendentes esmaltados
en=mat('esmalte',(.05,.10,.08),.25,coat=.5); inn=mat('esmalte dentro',(.8,.78,.7),.3); bulb=mat('lampada',emit=(1,.62,.30),es=70)
for y in (-4.7,-11.5,-18.3,-25.1):
    for x in (8.1,13.9): z=5.75; cyl((x,y,z+.42),(x,y,zt-.4),.011,dark,n=10); cyl((x,y,z+.26),(x,y,z+.46),.06,en,.045,bv=.01); torno([(.29,0),(.285,.02),(.20,.11),(.09,.24),(.05,.28)],en,(x,y,z),48); torno([(.283,.004),(.19,.10),(.08,.225),(0,.24)],inn,(x,y,z),48); ball((x,y,z+.09),.055,bulb,20); spot((x,y,z+.02),(x,y,0),900,(1,.66,.36),130,.6,.08)
# ponte rolante ao fundo, eletrodutos, hidrante
cy=-8.9
for a_,b_ in (((.6,cy-.16,6.42),(W-.6,cy+.16,6.46)),((.6,cy-.012,6.42),(W-.6,cy+.012,7.0)),((.6,cy-.16,6.97),(W-.6,cy+.16,7.0)),((9.6,cy-.32,6.02),(10.3,cy+.32,6.40)),((9.86,cy-.05,4.35),(10.04,cy+.05,4.62))): box(a_,b_,yellow,.004)
cyl((9.95,cy,6.05),(9.95,cy,4.6),.008,dark,n=8); tubo([(9.95,cy,4.36),(9.95,cy,4.26),(10.02,cy,4.20),(9.98,cy,4.12),(9.90,cy,4.15)],.018,beam)
for x in (.45,W-.45): box((x-.08,-L-1,6.30),(x+.08,0,6.42),beam,.004)
for x,z in ((.06,3.3),(.06,3.42),(W-.06,3.3)): tubo([(x,-.1,z),(x,-L,z)],.022,zinc,smooth=False)
tubo([(W-.16,-.2,4.1),(W-.16,-L,4.1)],.05,redd,smooth=False,res=12)
def post(img,z,pos):
    d=np.minimum(z,40)[...,None]; t=np.exp(-d*.0042); img=img*t+np.array([.50,.40,.30])*.42*(1-t)
    return raios(img,pos,eye,-S,[('x',0,(a+b)/2,b-a,wz0,wz1,0,(1,.78,.52)) for a,b in wins],.055,alcance=34)
for b in (1,3,5,7):   # luz do céu que entra pelas claraboias
    for x in (8.3,13.7): area((x,.35-bay*b-bay/2,H+.8),(x,.35-bay*b-bay/2,0),2.6,2.0,330,(.72,.84,1.0))
area((.3,-15,5.8),(8,-15,3),26,2.2,260,(.95,.88,.78)); area((11,-30,3.5),(11,-12,7.5),12,3,200,(1,.84,.66))
if __name__=='__main__': deliver('warehouse',exposure=.05,post=post,spp=40)
