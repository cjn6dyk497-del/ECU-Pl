# Dub Cave: 16 x 32 x 7 m. Gruta calcária molhada, piso antigo de tijolo meio alagado, claraboia natural e luz de visita.
from rlib import *
import rlib as R; box=folgada
from mathutils import noise as mn
W,L,H=16.0,32.0,7.0
R.start(8); eye=camera(W,L,H,.7)
fr=lambda x,y,z,o=6,h=.9: mn.fractal(Vector((x,y,z)),h,2.05,o)
def rock(name,ch,c1=(.37,.28,.19),c2=(.20,.155,.115),wet=.5):
    m=mat(name); g=G(m); p=g.pos(); q=g.pos((1,1,.45)); a=g('TexNoise',Vector=q,Scale=.9,Detail=10,Roughness=.62,Distortion=.8); b=g('TexNoise',Vector=p,Scale=9,Detail=9,Roughness=.68); f=g('TexNoise',Vector=p,Scale=60,Detail=5); s=g('TexNoise',Vector=g.pos((3,3,.35)),Scale=1.2,Detail=6)
    c=g.mix(g.range(a,.34,.66),c2,c1); c=g.mix(g.range(s,.52,.74,0,.38),c,(.50,.41,.29)); c=g.mix(g.range(b,.48,.75,0,.6),c,(.07,.060,.048)); c=g.mix(g.range(g('NewGeometry','Pointiness'),.44,.50,.85,0),c,(.03,.026,.022))
    h=g.math('ADD',g.math('MULTIPLY',b,1.0),g.math('MULTIPLY',f,.25)); damp=g.range(g.math('ADD',a,g.math('MULTIPLY',s,.4)),.55,.85)
    g.out(Base_Color=c,Roughness=g.range(damp,0,1,.78,.24),Normal=g.bump(h,.75,.06),Coat_Weight=g.math('MULTIPLY',damp,wet),Coat_Roughness=.12); return mark(m,ch) if ch else m
wall=rock('rocha','R'); roof=rock('teto','B',(.35,.275,.19),(.18,.145,.11)); form=rock('estalactite',None,(.50,.40,.27),(.24,.18,.12),.9)
# casca: retângulo arredondado de W x H, com pregas e saliências para dentro
def push(x,y,z,t):
    side=abs(math.cos(math.pi*t)); n=fr(x*.16+3,y*.16,z*.2,5); rid=mn.ridged_multi_fractal(Vector((x*.33+7,y*.33,z*.22)),.9,2.1,6,.95,2.0); fl=1-abs(mn.noise(Vector((x*.9,y*.9,z*.13+4)))*2)
    return .60+.95*n+.42*(rid-1.1)+.42*fl*side+.13*fr(x*1.6,y*1.6,z*1.1,6,.75)
e=3.6
def shell(t,y):
    c,s=math.cos(math.pi*t),math.sin(math.pi*t); x=W/2-W/2*math.copysign(abs(c)**(2/e),c); z=H*abs(s)**(2/e); d=push(x,y,z,t)
    nx,nz=c*1.0,-s*1.0; l=math.hypot(nx,nz); return (x+nx/l*d,y+.25*mn.noise(Vector((x*.4,y*.4,z*.4))),max(-.6,z+nz/l*d-.35*(z<.5)))
hx,hy,hr=8.6,-4.4,1.75
def inhole(x,y): return math.hypot((x-hx)/1.25,(y-hy))<hr*(1+.35*mn.noise(Vector((x*.9,y*.9,2)))+.12*mn.noise(Vector((x*3,y*3,5))))
def strip(t0,t1,nu,m,cut=False):
    nv=460; y0,y1=.8,-L-.5; V=[shell(t0+(t1-t0)*i/nu,y0+(y1-y0)*j/nv) for j in range(nv+1) for i in range(nu+1)]; F=[]
    for j in range(nv):
        for i in range(nu):
            a=j*(nu+1)+i; f=(a,a+nu+1,a+nu+2,a+1)
            if cut and inhole(sum(V[k][0] for k in f)/4,sum(V[k][1] for k in f)/4): continue
            F.append(f)
    return malha('casca',V,F,m,True)
strip(0,.24,90,wall); ceil=strip(.24,.76,230,roof,True); strip(.76,1,90,wall)
# chaminé da claraboia
def chim(u,v):
    a=2*math.pi*u; r=hr*(1.02+.35*v)*(1+.3*mn.noise(Vector((math.cos(a)*1.4,math.sin(a)*1.4,v*3)))+.12*mn.noise(Vector((math.cos(a)*4,math.sin(a)*4,v*8)))); return (hx+1.25*r*math.cos(a),hy+r*math.sin(a),H-1.35+4.2*v)
folha(chim,120,50,roof)
# fundo com reentrância
def back(u,v):
    x=-1+18*u; z=-.6+8.6*v; hol=math.exp(-((x-7.2)/3.4)**2-((z-1.5)/2.6)**2); return (x,.2+3.6*hol-1.1*fr(x*.25+9,3,z*.25,5)-.35*mn.ridged_multi_fractal(Vector((x*.45,1,z*.3)),.9,2.1,6,.95,2.0)*.8,z)
folha(back,230,120,wall)
box((-1,-L-1,-1),(W+1,-L-.8,H+1),wall,0)
# terreno, tijolos gastos e água rasa
def gz(x,y): return -.015+.20*fr(x*.16+5,y*.16+2,0,4)+.05*fr(x*.7,y*.7,3,4)+.9*max(0,abs(x-W/2)-5.6)**1.5*.25-.16*math.exp(-((x-8)/3.6)**2-((y+4)/3.5)**2)
mud=rock('lama','G',(.13,.095,.065),(.05,.04,.03),.9); folha(lambda u,v:(W*u,.6-(L+1)*v,gz(W*u,.6-(L+1)*v)-.055+.02*fr(W*u*3,(L+1)*v*3,1,5)),260,460,mud)
bk=mat('tijolo'); g=G(bk); p=g.pos(); rd=g('NewGeometry','Random Per Island'); a=g('TexNoise',Vector=p,Scale=1.1,Detail=8); b=g('TexNoise',Vector=p,Scale=26,Detail=7,Roughness=.7)
c=g.ramp(rd,(0,(.13,.055,.036)),(.35,(.19,.080,.048)),(.7,(.16,.095,.07)),(1,(.075,.045,.038))); c=g.mix(g.range(a,.42,.66,0,.8),c,(.045,.050,.028)); c=g.mix(g.range(b,.42,.68,0,.65),c,(.04,.032,.026)); g.out(Base_Color=c,Roughness=g.range(a,.35,.65,.62,.30),Normal=g.bump(b,.6,.012),Coat_Weight=.35,Coat_Roughness=.2); mark(bk,'G')
V=[];F=[];rng=random.Random(4); bw,bh=.27,.135
for j in range(int((L-3.5)/bh)):
    y=-4.6-j*bh
    if y<-28.2: break
    for i in range(int(12.4/bw)):
        x=1.8+(i+.5*(j%2))*bw; dens=fr(x*.35+1,y*.35,8,3)
        if abs(x-W/2)>4.2+1.1*mn.noise(Vector((y*.35,1,2))) and rng.random()<.35+abs(x-8)*.10: continue
        if dens<-.42 or rng.random()<.02: continue
        z=gz(x,y)+rng.gauss(0,.006); tx,ty,ro=rng.gauss(0,.028),rng.gauss(0,.028),rng.gauss(0,.018); k=len(V); ha,hb=bw/2-.006-rng.random()*.004,bh/2-.006-rng.random()*.003
        for r,dz in ((0,-.06),(0,-.012),(.012,0)):
            for sa,sb in ((-1,-1),(1,-1),(1,1),(-1,1)):
                a_=sa*(ha-r); b_=sb*(hb-r); V.append((x+a_*math.cos(ro)-b_*math.sin(ro),y+a_*math.sin(ro)+b_*math.cos(ro),z+dz+a_*tx+b_*ty))
        for q in (0,4):
            for s in range(4): F.append((k+q+s,k+q+(s+1)%4,k+q+4+(s+1)%4,k+q+4+s))
        F.append((k+8,k+9,k+10,k+11))
malha('tijolos',V,F,bk)
wt=bpy.data.materials.new('agua'); wt.use_nodes=True; g=G(wt); g.n.remove(g.b); n1=g('TexNoise',Vector=g.pos(),Scale=2.6,Detail=3); rip=g('TexWave',wave_type='RINGS',rings_direction='Z',Vector=g('Mapping',Vector=g.pos(),Location=(-hx+.9,-hy+.6,0)),Scale=1.7,Distortion=1.2,Detail=2)
bp=g.bump(g.math('ADD',n1,g.math('MULTIPLY',rip,.25)),.10,.02); fre=g('Fresnel',IOR=g.range(g('NewGeometry','Backfacing'),0,1,1.33,1/1.33),Normal=bp); gl=g('BsdfGlossy',Color=(.95,.97,1),Roughness=.015,Normal=bp); tr=g('BsdfTransparent',Color=(.50,.62,.52)); mx=g('MixShader',I0=fre,I1=tr,I2=gl); g.t.links.new(mx,g.n['Material Output'].inputs[0])
folha(lambda u,v:(W*u,.6-(L+1)*v,-.045),1,1,wt,smooth=False)
# estalactites, colunas e estalagmites
bpy.context.view_layer.update()
def top(x,y):
    ok,loc,_,_=ceil.ray_cast(Vector((x,y,.5)),Vector((0,0,1))); return loc.z if ok else None
def stal(x,y,z,ln,r,up=False,sd=0):
    nu,nv=20,max(14,int(ln*18)); rr=random.Random(sd)
    lean=(rr.gauss(0,.05),rr.gauss(0,.05))
    def fn(u,v):
        a=2*math.pi*u; s=v**1.15; w=r*(((1-s)**1.5*.86+.10*(1-s)+.05*(v<.97)) if not up else .72*(1-v**4)**.5*(1-.35*v))*(1+.16*mn.noise(Vector((math.cos(a)*1.2+sd,math.sin(a)*1.2,s*ln*2.2)))+.10*mn.noise(Vector((sd,2,s*ln*7))))
        if v<.12: w*=1+(1-v/.12)**2*.9
        if v==1: w=0
        dz=(s*ln-.12)*(1 if up else -1); return (x+w*math.cos(a)+lean[0]*s*ln,y+w*math.sin(a)+lean[1]*s*ln,z+dz)
    return folha(fn,nu,nv,form)
rng=random.Random(21); sd=0; LUZES=((2.9,-17.),(13.4,-16.2),(3.3,-10.6),(12.6,-9.),(4.6,-3.6),(11.9,-3.),(3.6,-22.6),(12.0,-22.9))
for _ in range(46):
    cx=rng.uniform(1.5,14.5); cy=-rng.uniform(1.5,22.5); big=rng.random()
    for _ in range(rng.randint(3,9)):
        x=cx+rng.gauss(0,.5); y=cy+rng.gauss(0,.45); t=top(x,y); sd+=1
        if t is None or not 1<x<15 or inhole(x,y): continue
        ln=min(t-1.0 if abs(x-8)>4 else t-3.1,rng.lognormvariate(-.75,.65)*(1.7 if big>.75 else 1)); 
        if ln<.12: continue
        stal(x,y,t,ln,.03+.085*ln**.8*rng.uniform(.7,1.4),sd=sd)
for x,y,r in ((2.3,-9.2,.42),(3.1,-13.8,.30),(13.6,-11.0,.46),(12.9,-6.4,.33),(3.6,-5.0,.36)):
    t=top(x,y) or 5; z=gz(x,y); sd+=1; h=t-z
    folha(lambda u,v:((lambda a,w:(x+w*math.cos(a)+.12*math.sin(v*4+x),y+w*math.sin(a),z-.1+(h+.3)*v))(2*math.pi*u,r*(.62+1.5*(v-.45)**2*2)*(1+.22*mn.noise(Vector((math.cos(2*math.pi*u)*1.6+x,math.sin(2*math.pi*u)*1.6,v*1.3)))+.07*mn.noise(Vector((x,y,v*h*4)))))),40,110,form)
for _ in range(64):
    s=rng.choice((-1,1)); x=8+s*rng.uniform(4.3,6.4); y=-rng.uniform(2,24); sd+=1
    if min(math.hypot(x-a,y-b) for a,b in LUZES)<1.3: continue
    stal(x,y,gz(x,y)-.02,rng.lognormvariate(-1.0,.65),rng.uniform(.07,.20),True,sd)
# pedras soltas
for _ in range(150):
    s=rng.choice((-1,1)); x=8+s*(4.2+abs(rng.gauss(0,1.5))); y=-rng.uniform(.5,26); r=rng.lognormvariate(-2.1,.65); pedra((x,y,gz(x,y)+r*.25),r,mud if rng.random()<.4 else form,_,(rng.uniform(.9,1.5),rng.uniform(.8,1.2),rng.uniform(.5,.8)))
# queda d'água fina na borda da claraboia
fall=bpy.data.materials.new('queda'); fall.use_nodes=True; g=G(fall); g.n.remove(g.b); uv=g.pos((14,14,.55)); n=g('TexNoise',Vector=uv,Scale=1.5,Detail=6,Roughness=.65); al=g.range(n,.50,.72); d=g('BsdfDiffuse',Color=(.85,.92,.95)); t=g('BsdfTranslucent',Color=(.85,.92,.95)); m1=g('MixShader',I0=.5,I1=d,I2=t); mx=g('MixShader',I0=g.math('MULTIPLY',al,.75),I1=g('BsdfTransparent'),I2=m1); g.t.links.new(mx,g.n['Material Output'].inputs[0])
for k,(w_,o_) in enumerate(((.42,0),(.28,.07),(.16,-.06))): folha(lambda u,v:(hx-1.05+(u-.5)*w_*(1+.9*v)+.03*math.sin(v*9+k),hy+.75+o_-.35*v+.05*math.sin(u*6+k),H-1.0-(H-1.0)*v**.8),14,40,fall)
for _ in range(90): a=rng.random()*6.28; r=abs(rng.gauss(0,.35)); q=rng.uniform(.004,.012); ball((hx-1.05+r*math.cos(a),hy+.4+r*math.sin(a),-.02+abs(rng.gauss(0,.16))),q,wt if 0 else fall,8)
# luz: dia pela claraboia, com névoa só no feixe; refletores discretos de visita
sp=spot((hx+5.6,hy+1.5,H+15),(hx-.35,hy-.1,H-.6),300000,(.90,.95,1.0),13,.35,.22); area((hx,hy,H+2.6),(hx,hy,0),2.2,1.8,900,(.60,.78,1.0))
vol=bpy.data.materials.new('ar'); vol.use_nodes=True; g=G(vol); g.n.remove(g.b); den=g.range(g('TexNoise',Vector=g.pos((.6,.6,.35)),Scale=1.1,Detail=4),.35,.7,.5,1.4); v=g('VolumeScatter',Color=(.92,.96,1),Density=g.math('MULTIPLY',den,.016),Anisotropy=.35); g.t.links.new(v,g.n['Material Output'].inputs[1])
box((1.2,-10.5,-.03),(14.8,.2,H+3.0),vol,0)
led=mat('led',emit=(1,.8,.55),es=40); cas=mat('refletor',(.02,.02,.02),.5)
def up(x,y,look,e,col,deg=80):
    z=gz(x,y)+.16; d=(Vector(look)-Vector((x,y,z))).normalized(); cyl(Vector((x,y,z))-d*.10,Vector((x,y,z))+d*.06,.055,cas,.07); cyl((x,y,z-.2),(x,y,z-.04),.012,cas,n=12); m=mat('led%f'%x,emit=col,es=25); cyl(Vector((x,y,z))+d*.050,Vector((x,y,z))+d*.055,.055,m); spot(Vector((x,y,z))+d*.09,look,e,col,deg,.9,.05)
am,tq,vi=(1,.56,.24),(.12,.85,.68),(.50,.30,1.0)
up(2.9,-17.0,(1.0,-14.0,4.2),620,am); up(13.4,-16.2,(15,-13.0,4.0),560,tq); up(3.3,-10.6,(1.8,-7.6,4.5),620,tq); up(12.6,-9.0,(14.6,-5.6,4.2),620,am); up(4.6,-3.6,(4.0,.4,3.0),420,vi); up(11.9,-3.0,(12.2,.6,3.0),380,vi); up(7.2,-.4,(7.2,3.4,2.0),260,am,110); up(3.6,-22.6,(.8,-20.2,3.2),420,am,105); spot((11.4,-24.2,1.5),(15.4,-19.4,3.4),420,tq,100,.9,.08)
area((8,-27.6,5.2),(8,-14,1.0),7,2.5,270,(1,.90,.76))
w=bpy.data.worlds.new('w'); R.sc.world=w; w.use_nodes=True; w.node_tree.nodes['Background'].inputs[0].default_value=(.10,.14,.16,1); w.node_tree.nodes['Background'].inputs[1].default_value=.05
def post(img,z,pos): d=np.minimum(z,34)[...,None]; t=np.exp(-d*.010); return img*t+np.array([.055,.090,.095])*(1-t)
if __name__=='__main__': deliver('cave',exposure=1.25,post=post,spp=40,bloom=.08)
