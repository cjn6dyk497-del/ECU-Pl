# Road Tunnel: 9 x 60 x 5,5 m, abóbada de concreto em anéis, lâmpadas de sódio, piso molhado e a saída ao fundo.
from rlib import *
import rlib as R; box=folgada
W,L,H=9.0,60.0,5.5
R.start(5); eye=camera(W,L,H,.6)
wall=concreto('parede',(.33,.32,.30),dirt=.8,streak=.75,ch='R',paint=((.47,.455,.40),2.15)); vault=concreto('abobada',(.27,.26,.245),dirt=.9,streak=.35,ch='B'); road=concreto('pista',(.20,.198,.195),.8,dirt=.8,streak=0,wet=1,ch='G',scale=.9)
walk=concreto('passeio',(.33,.32,.30),dirt=.9,streak=0,ch='G'); joint=mat('junta',(.02,.02,.02),.9); steel=mat('aco',(.42,.42,.41),.42,.9); g=G(steel); n=g('TexNoise',Vector=g.pos(),Scale=9,Detail=9); g.out(Base_Color=g.mix(g.range(n,.52,.68),(.42,.42,.41),(.16,.07,.03)),Roughness=g.range(n,.3,.7,.3,.75),Metallic=g.range(n,.52,.68,.9,.1))
dark=mat('preto',(.02,.02,.022),.55); red=mat('vermelho',(.38,.03,.02),.45); g=G(red); n=g('TexNoise',Vector=g.pos(),Scale=6,Detail=8); g.out(Base_Color=g.mix(g.range(n,.5,.7),(.36,.028,.018),(.07,.035,.02)))
# anéis da abóbada: parede reta até 2,75 e meia elipse
zs=2.75
def pt(t,off=0): return (W/2-(W/2+off)*math.cos(t),zs+(H-zs+off)*math.sin(t))
seg=5.0; y=0.0; NA=40
while y>-L-.1:
    y0,y1=y-.012,y-seg+.012
    for ang0,ang1,m in ((0,.242,wall),(.242,.758,vault),(.758,1,wall)):
        folha(lambda u,v:((lambda q:(q[0],y0+(y1-y0)*v,q[1]))(pt(math.pi*(ang0+(ang1-ang0)*u)))),NA,1,m)
    for x in (0,W): folha(lambda u,v:(x,y0+(y1-y0)*v,zs*u),2,1,wall)
    y-=seg
for x in (-.06,W+.02): box((x,-L-1,-.2),(x+.04,0,zs),joint,0)
folha(lambda u,v:((lambda q:(q[0],-L*v,q[1]))(pt(math.pi*u,.03))),60,1,joint)
# pista em placas, passeios com guia, sarjeta
for k in range(12):
    for x0,x1 in ((1.0,W/2),(W/2,W-1.0)): box((x0+.006,-5*k-5+.008,-.1),(x1-.006,-5*k-.008,0),road,.004)
box((.0,-L,-.3),(W,0,-.02),joint,0)
hz=mat('guia',rough=.6); g=G(hz); sep=g.n.new('ShaderNodeSeparateXYZ'); g.t.links.new(g.pos(),sep.inputs[0]); n=g('TexNoise',Vector=g.pos(),Scale=5,Detail=9,Roughness=.7)
c=g.mix(g.math('GREATER_THAN',g.math('PINGPONG',sep.outputs[1],.6),.3),(.50,.30,.03),(.03,.03,.03)); c=g.mix(g.range(n,.52,.60),c,(.17,.165,.155)); g.out(Base_Color=g.mix(g.range(n,.35,.55,.6,0),c,(.03,.028,.025)),Normal=g.bump(n,.4,.01)); mark(hz,'G')
for k in range(30):
    for a,b in ((0,.82),(W-.82,W)): box((a,-2*k-2+.004,-.05),(b,-2*k-.004,.18),walk,.008)
    for a,b in ((.82,1.0),(W-1.0,W-.82)): box((a,-2*k-2+.004,-.05),(b,-2*k-.004,.185),hz,.018)
lin=mat('faixa',(.62,.60,.54),.6); g=G(lin); n=g('TexNoise',Vector=g.pos(),Scale=7,Detail=10,Roughness=.75); al=g.range(n,.50,.60,1,0); g.out(Base_Color=g.mix(g.range(n,.36,.52),(.30,.28,.24),(.62,.60,.54)),Alpha=al)
for k in range(15): folha(lambda u,v:(W/2-.06+.12*u,-1.2-4*k-2*v,.0015),1,1,lin)
for x in (1.22,W-1.32): folha(lambda u,v:(x+.10*u,-L*v,.0015),1,1,lin)
stud=mat('tacha',(.6,.35,.05),.2,emit=(1,.55,.12),es=.8)
for k in range(28):
    for x in (1.12,W-1.12): box((x-.05,-2.2*k-1.05,.0),(x+.05,-2.2*k-.95,.022),stud,.008)
# guarda-corpo
for s in (0,1):
    X=lambda d:d if s==0 else W-d
    for z in (.62,1.08): tubo([(X(.74),0,z),(X(.74),-L,z)],.022,steel,smooth=False)
    for k in range(31): cyl((X(.74),-2*k-.02,.18),(X(.74),-2*k-.02,1.09),.024,steel,n=16); box((X(.74)-.06,-2*k-.08,.18),(X(.74)+.06,-2*k+.04,.192),steel,.002)
# bandeja de cabos, cano de incêndio e abraçadeiras
for s in (0,1):
    X=lambda d:d if s==0 else W-d
    box((X(.0),-L,2.60),(X(.22),0,2.612),steel,0); box((X(.215),-L,2.60),(X(.22),0,2.67),steel,0)
    for i,r in enumerate((.024,.018,.028,.015,.02)):
        pts=[(X(.03+i*.040),-1.5*k,2.612+r+.012*random.random()) for k in range(41)]; tubo(pts,r,dark,res=6)
    for k in range(40): tubo([(X(.0),-1.5*k-.6,2.46),(X(.10),-1.5*k-.6,2.50),(X(.22),-1.5*k-.6,2.60)],.012,steel,smooth=False,res=4)
tubo([(W-.13,0,2.28),(W-.13,-L,2.28)],.057,red,smooth=False,res=16)
for k in range(20): cyl((W-.13,-3*k-1,2.28),(W-.13,-3*k-1.08,2.28),.070,red,n=24); box((W-.13,-3*k-1.06,2.262),(W,-3*k-1.02,2.298),steel,0)
tubo([(.10,0,2.36),(.10,-L,2.36)],.03,steel,smooth=False,res=12)
# luminárias de sódio nos ombros da abóbada, dos dois lados
lamp=mat('sodio',(.8,.7,.5),.2,emit=(1,.50,.14),es=30); lamp2=mat('sodio fraca',(.8,.7,.5),.2,emit=(1,.42,.10),es=7)
for k in range(12):
    for s in (0,1):
        t=math.pi*(.27 if s==0 else .73); x,z=pt(t,-.16); y=-2.6-5*k; a=(-1 if s==0 else 1)*.62
        weak=(k,s) in ((5,1),(8,0))
        box((x-.19,y-.62,z-.055),(x+.19,y+.62,z+.055),steel,.02,(0,-a,0)); d=Vector((math.sin(a)*-1,0,-math.cos(a)))
        c=Vector((x,y,z))+d*.056; box((c.x-.15,y-.56,c.z-.006),(c.x+.15,y+.56,c.z+.006),lamp2 if weak else lamp,.004,(0,-a,0))
        area(c+d*.03,c+d,.28,1.1,26 if weak else 115,(1,.52,.17),165)
        for dy in (-.4,.4): cyl((x,y+dy,z),(x-d.x*.22,y+dy,z-d.z*.22),.012,steel,n=12)
# um ventilador de jato no eixo
fy,fz,fr=-29.0,4.62,.50; cas=mat('carcaca',(.40,.41,.41),.4,.6); g=G(cas); n=g('TexNoise',Vector=g.pos(),Scale=4,Detail=9); g.out(Base_Color=g.mix(g.range(n,.45,.7),(.40,.41,.41),(.12,.10,.08)),Roughness=g.range(n,.3,.7,.3,.7))
torno([(fr-.10,-1.5),(fr-.02,-1.62),(fr,-1.55),(fr,1.55),(fr-.02,1.62),(fr-.10,1.5),(fr-.12,.6),(fr-.12,-.6),(fr-.10,-1.5)],cas,(W/2,fy,fz)).rotation_euler=(math.pi/2,0,0)
for yy in (-1.0,-.5,.5,1.0): tubo([(W/2+(fr+.012)*math.cos(i*math.pi/16),fy+yy,fz+(fr+.012)*math.sin(i*math.pi/16)) for i in range(32)],.014,steel,True,res=4)
cyl((W/2,fy-.5,fz),(W/2,fy+.5,fz),.13,dark); ball((W/2,fy-.5,fz),.13,dark)
for i in range(9): a=i*2*math.pi/9; b=box((-.055,-.012,.12),(.055,.012,.33),dark,.003); b.location=(W/2+.22*math.sin(a),fy-.42,fz+.22*math.cos(a)); b.rotation_euler=(0,a,.6)
for r in (.09,.16,.23,.30): tubo([(W/2+r*math.cos(i*math.pi/12),fy-1.58,fz+r*math.sin(i*math.pi/12)) for i in range(24)],.004,steel,True,res=4)
for yy in (-1.1,1.1):
    for s in (-1,1): cyl((W/2+s*.30,fy+yy,fz+.32),(W/2+s*.42,fy+yy,H-.02),.018,steel,n=12)
    box((W/2-.5,fy+yy-.05,H-.10),(W/2+.5,fy+yy+.05,H-.04),steel,.004)
# caixa SOS à direita, placa de saída à esquerda, porta de emergência
org=mat('laranja',(.62,.16,.02),.4); wht=mat('branco',(.75,.75,.72),.5); lit=mat('sos',(.8,.4,.1),.4,emit=(1,.36,.06),es=3.5); gr=mat('verde',(.02,.3,.1),.4,emit=(.02,.55,.18),es=2.6); wl=mat('branco aceso',(.8,.8,.8),.4,emit=(.85,1,.9),es=4.5)
ys=-29.0; box((W-.30,ys-.35,1.0),(W,ys+.35,1.95),org,.015); box((W-.312,ys-.29,1.08),(W-.295,ys+.29,1.70),dark,.004); box((W-.33,ys-.20,2.0),(W,ys+.20,2.18),lit,.01); text('SOS',(W-.334,ys,2.09),.13,wht,(math.pi/2,0,-math.pi/2)); text('SOS',(W-.165,ys-.204,2.09),.12,wht)
yd=-26.5; box((-.02,yd-.55,.18),(.05,yd+.55,2.30),steel,.01); box((.04,yd-.48,.18),(.07,yd+.48,2.22),mat('porta',(.03,.16,.08),.45),.006); cyl((.07,yd-.36,1.1),(.13,yd-.36,1.1),.012,steel); cyl((.13,yd-.36,1.1),(.13,yd-.22,1.1),.011,steel)
box((.0,yd-.07,2.72),(.62,yd+.07,3.02),dark,.01); box((.03,yd-.078,2.745),(.60,yd+.078,2.995),gr,.004); text('EXIT',(.24,yd-.082,2.87),.17,wl); malha('seta',[(.45,yd-.082,2.83),(.52,yd-.082,2.83),(.52,yd-.082,2.79),(.58,yd-.082,2.87),(.52,yd-.082,2.95),(.52,yd-.082,2.91),(.45,yd-.082,2.91)],[tuple(range(7))],wl); area((.35,yd-.2,2.7),(.5,yd-1,.5),.5,.2,5,(.1,1,.35))
# extintor e cone
cyl((W-.16,ys-1.1,1.0),(W-.16,ys-1.1,1.42),.07,red,bv=.02); cyl((W-.16,ys-1.1,1.42),(W-.16,ys-1.1,1.50),.02,dark)
def cone(x,y,z=0): box((x-.19,y-.19,z),(x+.19,y+.19,z+.03),dark,.01); torno([(.135,0),(.03,.62),(.02,.63),(0,.63)],org,(x,y,z+.03),40); torno([(.1055,.17),(.082,.31)],wht,(x,y,z+.031),40); torno([(.0665,.40),(.050,.50)],wht,(x,y,z+.031),40)
cone(7.35,-30.5); cone(7.55,-27.3); cone(7.30,-24.2)
# lá fora: estrada, encostas e céu encoberto da tarde
out=mat('encosta',(.05,.07,.035),.95); g=G(out); n=g('TexNoise',Vector=g.pos(),Scale=.6,Detail=10,Roughness=.7); g.out(Base_Color=g.mix(g.range(n,.35,.65),(.018,.030,.012),(.10,.115,.055)))
from mathutils import noise as mn
def hill(u,v): x=-120+240*u; y=2+260*v; d=abs(x-W/2); h=max(0,d-6)*.42*min(1,v*6+.25)+(v**2)*8*(.6+.5*math.sin(x*.03+1)); return (x,y,-.15+h*(.65+.7*mn.fractal(Vector((x*.05,y*.05,0)),1,2,5)))
folha(hill,140,90,out); folha(lambda u,v:(1+(W-2)*u,.0+60*v,.0+(v**2)*1.6),2,20,mat('asfalto fora',(.09,.09,.095),.7))
w=bpy.data.worlds.new('w'); R.sc.world=w; w.use_nodes=True; g=G(w.node_tree); sep=g.n.new('ShaderNodeSeparateXYZ'); g.t.links.new(g('TexCoord','Generated'),sep.inputs[0]); nz=g('TexNoise',Vector=g('Mapping',Vector=g('TexCoord','Generated'),Scale=(2,2,7)),Scale=1.6,Detail=8)
c=g.ramp(sep.outputs[2],(0,(.95,.86,.76)),(.12,(.70,.78,.90)),(.5,(.30,.42,.62))); c=g.mix(g.range(nz,.45,.65,0,.6),c,(.9,.9,.93)); bg=g.n['Background']; g.t.links.new(c,bg.inputs[0]); bg.inputs[1].default_value=1.7
o=area((W/2,-.1,2.7),(W/2,-10,1.2),8,5,520,(.78,.87,1.0)); o.visible_glossy=False
for x0,x1,z0,z1 in ((-6,0,-1,9),(W,W+6,-1,9),(-6,W+6,H,12)): box((x0,.0,z0),(x1,.4,z1),mark(mat('boca',(.3,.29,.27),.9),'R') if 0 else wall,0)
def post(img,z,pos):
    d=np.minimum(z,46)[...,None]; t=np.exp(-d*.005); far=np.clip((d-8)/33,0,1); c=np.array([.50,.25,.09])*.45*(1-far*.6)+np.array([.75,.80,.90])*.55*far**2.5; return img*t+c*(1-t)
if __name__=='__main__': deliver('tunnel',exposure=.55,post=post,spp=40,bloom=.09)
