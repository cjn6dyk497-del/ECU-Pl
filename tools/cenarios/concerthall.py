# Sala de concerto clássica: boca de cena dourada, balcões, lustre de cristal, poltronas vermelhas vazias.
import sys; sys.dont_write_bytecode=True
from rlib import *
from rlib import _m
sc=start(3); W,L,H=24.0,45.0,17.0; eye=camera(W,L,H,.45); rnd=random.random; YB=-31.0; k=preto(); lat=latao(); c=cromo()
par=mark(plaster('parede',(.60,.50,.355),.22,.80,.7,1.0),'R'); teto=mark(plaster('teto',(.66,.585,.45),.20,.88,.7,.8),'B'); gesso=plaster('gesso',(.66,.575,.43),.25,.72,.6,2)
piso=mark(ilha(wood('piso',(.14,.058,.022),(.34,.165,.070),.22,1.2,1,.45)),'G')
our=mat('dourado',(.70,.44,.145),.32,1); g=G(our); P_=g.pos(); g.out(Normal=g.bump(g('TexNoise',Vector=P_,Scale=26,Detail=6),.5,.015),Roughness=g.range(g('TexNoise',Vector=P_,Scale=4,Detail=7),.3,.7,.20,.55),Base_Color=g.mix(.7,(.72,.46,.155,1),g.ramp(g('TexNoise',Vector=P_,Scale=7,Detail=8),(.32,(.42,.34,.26)),(.6,1.0)),'MULTIPLY'))
vel=fabric('veludo',(.235,.016,.018),320); vb=vel.node_tree.nodes['Principled BSDF']; vb.inputs['Sheen Weight'].default_value=.8; vb.inputs['Sheen Roughness'].default_value=.35; vb.inputs['Sheen Tint'].default_value=(1,.5,.45,1)
cort=fabric('cortina',(.225,.014,.016),260); cort.node_tree.nodes['Principled BSDF'].inputs['Sheen Weight'].default_value=.7
mog=wood('mogno',(.055,.020,.009),(.165,.066,.028),.28,1.2,0,.5); mogz=wood('mogno z',(.055,.020,.009),(.165,.066,.028),.28,1.2,2,.5); conc=ilha(wood('concha',(.20,.095,.038),(.44,.24,.105),.34,.8,2,.2)); palco=ilha(wood('palco',(.19,.090,.036),(.40,.215,.095),.26,1,1,.35)); verm=plaster('parede camarote',(.16,.025,.020),.25,.85,.5,2)
# casca e piso de tacos
pecas((0,YB,-.012),(1,0,0),(0,1,0),200,52,W/200,-YB/52,piso,gap=.0016,tilt=.0006,thick=.012,ch=.001,bond=.5); box((-1,YB,-.3),(W+1,0,-.012),mark(mat('contrapiso',(.05,.02,.01),.8),'G'),0)
box((-.5,YB,0),(0,.5,H),par,0); box((W,YB,0),(W+.5,.5,H),par,0); box((-1,YB-.4,0),(W+1,YB,H),par,0)
# boca de cena
px0,px1,pz,psp=5.2,W-5.2,1.1,7.6; pw=px1-px0; cxp=W/2
def boca(d,n=24):                                    # contorno em arco abatido
    a=pw/2+d; rs=1.5+d; top=9.6+d; pts=[(cxp-a,pz),(cxp+a,pz),(cxp+a,psp)]
    for i in range(1,n+1): t=i/n*math.pi/2; pts.append((cxp+a-rs*(1-math.cos(t)),psp+(top-psp-.7)*math.sin(t)))
    m_=a-rs; pts+=[(cxp+m_*math.cos(q*math.pi/n),top-.7+.7*math.sin(q*math.pi/n)) for q in range(1,n)]
    for i in range(n,-1,-1): t=i/n*math.pi/2; pts.append((cxp-a+rs*(1-math.cos(t)),psp+(top-psp-.7)*math.sin(t)))
    return pts
plate(rect(-.4,0,W+.4,H+.3),[boca(0)],.5,par,(0,.25,0))
def moldura(d,r_,y,m): p=boca(d); tubo([(a,y,b) for a,b in [(p[1][0],0)]+p[2:]+[(p[0][0],0)]],r_,m,smooth=False,res=10)
moldura(.10,.17,-.04,our); moldura(.38,.09,-.06,gesso); moldura(.62,.13,-.06,our); moldura(.86,.05,-.04,our)
fol=boca(.24)[2:]
for i in range(len(fol)-1):                          # folhas entalhadas na moldura
    a,b=Vector(fol[i]),Vector(fol[i+1]); nn=max(1,int((b-a).length/.21))
    for j in range(nn): q=a+(b-a)*(j+.5)/nn; ball((q.x,-.13,q.y),.085,our,10,(1,.6,1))
for s in (-1,1):
    x=cxp+s*(pw/2+.24)
    for j in range(31): ball((x,-.13,pz+.1+j*.21),.085,our,10,(1,.6,1))
# pilastras, cornija e cartela
for x in (1.3,4.0,W-4.0,W-1.3):
    box((x-.42,-.22,0),(x+.42,0,1.25),gesso,.03); box((x-.48,-.28,0),(x+.48,0,.22),gesso,.03); box((x-.46,-.26,1.17),(x+.46,0,1.32),gesso,.03); box((x-.34,-.16,1.3),(x+.34,0,11.0),gesso,.02)
    for q in (-.2,-.07,.07,.2): box((x+q-.035,-.185,1.75),(x+q+.035,-.15,10.5),gesso,.017)
    torno([(.30,0),(.34,.05),(.32,.14),(.40,.45),(.50,.66),(.52,.72)],our,(x,-.10,10.55),4).rotation_euler=(0,0,math.pi/4); [ball((x+q*.12,-.30-.02*(q%2),10.85+.14*(abs(q)%2)),.09,our,12,(.8,.7,1.4)) for q in (-3,-2,-1,0,1,2,3)]; box((x-.50,-.42,11.2),(x+.50,0,11.33),gesso,.03)
for z0,z1,d in ((11.33,11.50,.22),(11.50,12.05,.12),(12.05,12.18,.30),(12.18,12.32,.42),(12.32,12.50,.55),(12.50,12.58,.62)):
    box((-.1,-d,z0),(W+.1,0,z1),gesso,.025); [box((X0,YB,z0),(X1,0,z1),gesso,.025) for X0,X1 in ((0,d),(W-d,W))]
dent=box((-.06,-.09,-.06),(.06,.0,.06),gesso,.008); dent.location=(0,0,-20)
for i in range(118): copy(dent,(.2+i*.2,-.30,12.115))
for i in range(150):
    for x,s in ((.30,1),(W-.30,-1)): copy(dent,(x,-.2-i*.2,12.115),(0,0,s*math.pi/2))
ros=join([torno([(0,.05),(.05,.055),(.07,.03),(.10,.035),(.12,0)],our,(0,0,0),24)]+[ball((.075*math.cos(a),.075*math.sin(a),.03),.032,our,8,(1,1,.6)) for a in [i*math.pi/4 for i in range(8)]]); ros.location=(0,0,-20)
for i in range(30): copy(ros,(.8+i*(W-1.6)/29,-.125,11.78),(math.pi/2,0,0),(1.5,)*3)
for i in range(38):
    for x,s in ((.125,1),(W-.125,-1)): copy(ros,(x,-.8-i*.8,11.78),(0,s*math.pi/2,0),(1.5,)*3)
torno([(0,.10),(.42,.10),(.50,.16),(.62,.16),(.70,.04),(.72,0)],our,(cxp,-.06,10.62),64,(1.35,1,1)).rotation_euler=(math.pi/2,0,0); lira=[(-.13,.30),(-.22,.16),(-.20,-.02),(-.09,-.16),(0,-.20),(.09,-.16),(.20,-.02),(.22,.16),(.13,.30)]; tubo([(cxp+a,-.21,10.62+b) for a,b in lira],.028,our); [cyl((cxp+q*.05,-.21,10.45),(cxp+q*.05,-.21,10.84),.006,our,n=6) for q in (-2,-1,0,1,2)]; cyl((cxp-.17,-.21,10.84),(cxp+.17,-.21,10.84),.018,our,n=10); box((cxp-.10,-.22,10.34),(cxp+.10,-.18,10.44),our,.01)
for s in (-1,1):                                      # festões ao lado da cartela
    for t in range(26): u=t/25; x=cxp+s*(1.05+2.2*u); z=10.72-.34*math.sin(u*math.pi)-.05*u; [ball((x+(rnd()-.5)*.08,-.10-.05*rnd(),z+(rnd()-.5)*.12*(1+math.sin(u*math.pi))),.045+.035*rnd(),our,8) for _ in range(3)]
# palco: concha de madeira, tubos de órgão, piano e orquestra vazia
sd=9.5; pecas((px0-1.5,-2.2,pz),(1,0,0),(0,1,0),110,6,(pw+3)/110,(sd+2.2)/6,palco,gap=.0016,tilt=.0005,thick=.02,bond=0,ch=.0012)
box((px0-1.5,-2.15,0),(px1+1.5,sd,pz-.02),k,0); prof=lambda u:-2.2-1.1*math.sin(u*math.pi)
grid(lambda u,v:(px0-1.2+(pw+2.4)*u,prof(u),pz*v),60,4,mog); poly=[(px0-1.2+(pw+2.4)*i/40,prof(i/40)) for i in range(41)]
plate([(a,b-.06) for a,b in poly]+[(px1+1.2,-2.0),(px0-1.2,-2.0)],[],.09,mog,(0,0,pz-.045),'xy',.012); plate([(a,b) for a,b in poly]+[(px1+1.2,-2.0),(px0-1.2,-2.0)],[],.01,palco,(0,0,pz+.001),'xy')
for i in range(22): u=(i+.5)/22; x=px0-1.2+(pw+2.4)*u; y=prof(u); an=math.atan2(prof(u+.01)-prof(u-.01),(pw+2.4)*.02); o=box((-.30,-.02,-.36),(.30,.02,.36),mog,.012); o.location=(x,y-.012,.54); o.rotation_euler=(0,0,an); q=join([tubo([(-.24,-.03,-.29),(.24,-.03,-.29),(.24,-.03,.29),(-.24,-.03,.29)],.010,our,True,False)]); q.location=(x,y-.012,.54); q.rotation_euler=(0,0,an)
for x0,y0,x1,y1 in ((px0-.8,.6,px0+1.9,sd-1.5),(px0+1.9,sd-1.5,px1-1.9,sd-1.5),(px1-1.9,sd-1.5,px1+.8,.6)): # painéis inclinados da concha
    d=Vector((x1-x0,y1-y0,0)); l=d.length; u=d.normalized(); n=max(3,int(l/1.05))
    for i in range(n):
        for z0,z1 in ((0,2.5),(2.56,5.0),(5.06,7.4)):
            a=l/n; o=pecas((x0+u.x*(i+.02)*a,y0+u.y*(i+.02)*a,pz+z0),(u.x,u.y,0),(0,0,1),6,1,a*.96/6,z1-z0,conc,gap=.0015,tilt=.0004,thick=.03)
    box((-l/2,.03,0),(l/2,.10,7.6),k,0).__setattr__('location',((x0+x1)/2-u.y*.10,(y0+y1)/2+u.x*.10,pz+3.8)); bpy.context.scene.objects[-1].rotation_euler=(0,0,math.atan2(u.y,u.x))
grid(lambda u,v:(px0-1+(pw+2)*u,.3+(sd-1.7)*v,pz+8.7-1.35*v),8,12,mog)
box((px0-4,sd-1,0),(px1+4,sd+.3,H-3),k,0); [box((a,.5,0),(b,sd,H-3),k,0) for a,b in ((px0-4,px0-3.8),(px1+3.8,px1+4))]; box((px0-4,.5,H-3.2),(px1+4,sd,H-3),k,0)
est=mat('estanho',(.62,.60,.55),.24,1); oy=sd-1.95  # órgão
def torre(cx,n,r_,h0,h1,forma):
    for i in range(n):
        t=(i-(n-1)/2)/max(1,(n-1)/2); h=h0+(h1-h0)*(1-abs(t) if forma else abs(t)); x=cx+(i-(n-1)/2)*r_*2.12; torno([(r_*.28,0),(r_,.42),(r_,h),(r_*.96,h),(r_*.96,h-.02)],est,(x,oy-(.12*(1-abs(t)) if forma else 0),pz+2.35),24); box((x-r_*.42,oy-r_*1.02-(.12*(1-abs(t)) if forma else 0),pz+2.35+.52),(x+r_*.42,oy-r_*.8-(.12*(1-abs(t)) if forma else 0),pz+2.35+.62),k,.004)
torre(cxp,9,.115,2.9,4.6,1); torre(cxp-2.0,9,.075,1.9,3.0,0); torre(cxp+2.0,9,.075,1.9,3.0,0); torre(cxp-3.35,7,.095,2.5,3.7,1); torre(cxp+3.35,7,.095,2.5,3.7,1)
box((cxp-4.4,oy-.45,pz),(cxp+4.4,oy+.3,pz+2.2),mog,.03); box((cxp-4.5,oy-.52,pz+2.2),(cxp+4.5,oy+.3,pz+2.36),mog,.03); [box((cxp-4.2+i*1.42,oy-.475,pz+.25),(cxp-3.0+i*1.42,oy-.44,pz+2.0),mog,.02) for i in range(6)]
for a in (-4.25,-2.72,-1.25,1.25,2.72,4.25): box((cxp+a-.06,oy-.14,pz+2.36),(cxp+a+.06,oy+.1,pz+6.4),mogz,.02); ball((cxp+a,oy-.02,pz+6.5),.12,our,16)
def piano(x,y,z,rot):
    v=mat('laca',(.006,.006,.007),.07,coat=1); br=mat('marfim',(.74,.71,.62),.25); ol=[(-.76,0),(.76,0),(.76,.75),(.70,1.15),(.52,1.55),(.36,1.95),(.18,2.35),(-.10,2.62),(-.45,2.66),(-.70,2.45),(-.76,2.1)]
    P=[plate(ol,[],.30,v,(0,0,.83),'xy',.012)]; t=plate([(-.76,.42),(.76,.42)]+ol[2:],[],.022,v,(0,0,0),'xy',.004); t.location=(-.76,0,.99); t.rotation_euler=(0,-.62,0); bpy.context.view_layer.update()
    e=bpy.data.objects.new('e',None); sc.collection.objects.link(e); e.location=(-.76,0,.99); e.rotation_euler=(0,-.62,0); t.location=(.76,0,0); t.rotation_euler=(0,0,0); t.parent=e; P.append(t); P.append(cyl((.70,1.0,.98),(.42,1.0,1.83),.010,v,n=10)); P.append(plate([(a*.93,b*.96+.06) for a,b in ol if b>.3]+[(-.70,.42)],[],.01,our,(0,0,.965),'xy'))
    P+=[box((-.70,-.02,.80),(.70,.16,.82),v,.004),box((-.68,-.03,.82),(.68,.12,.835),br,.002),box((-.76,-.05,.70),(.76,.02,.80),v,.006),box((-.45,.20,.98),(.45,.23,1.24),v,.006)]+[box((-.655+i*.0253*1.0,.04,.835),(-.644+i*.0253,.13,.848),k,.001) for i in range(52) if i%7 in (0,1,3,4,5)]
    for a,b in ((-.62,.25),(.62,.25),(-.25,2.2)): P+=[cyl((a,b,.70),(a,b,.10),.065,v,r2=.035,n=20),cyl((a-.02,b,.05),(a+.02,b,.05),.05,lat,n=20)]
    P.append(box((-.12,.25,.12),(.12,.30,.70),v,.01)); P+=[box((-.40,-.75,.45),(.40,-.40,.52),k,.03)]+[cyl((a,b,.45),(a,b,0),.022,v,n=10) for a in (-.33,.33) for b in (-.70,-.45)]
    o=join(P); o.location=(x,y,z); o.rotation_euler=(0,0,rot); bpy.data.objects.remove(e)
piano(cxp+2.3,.55,pz,math.radians(68))
P=[soft((-.22,-.22,.43),(.22,.22,.48),k,.3),box((-.20,.20,.62),(.20,.225,.88),k,.012)]+[tubo([(s*.20,-.18,0),(s*.20,-.16,.43),(s*.20,.20,.43),(s*.19,.24,.9)],.011,c) for s in (-1,1)]+[tubo([(s*.20,.24,0),(s*.20,.18,.43)],.011,c) for s in (-1,1)]; cad=join(P); cad.location=(0,0,-20)
P=tripe(0,0,1.0,.24,.22,k,.010)+[box((-.25,-.01,0),(.25,.01,.34),k,.004),box((-.20,-.018,.04),(-.005,-.012,.31),mat('partitura',(.72,.69,.60),.8),0),box((.005,-.018,.04),(.20,-.012,.31),mat('partitura2',(.70,.67,.58),.8),0)]; [q.__setattr__('location',Vector(q.location)+Vector((0,0,.98))) for q in P[-3:]]; estn=join(P); estn.location=(0,0,-20)
for R_,n in ((3.0,9),(4.3,13),(5.6,15)):
    for i in range(n):
        a=math.pi*(.10+.80*i/(n-1)); x=cxp-.6+R_*math.cos(a)*1.02; y=-.2+R_*math.sin(a)*.98
        if (Vector((x,y))-Vector((cxp+1.2,1.1))).length<2.0 or abs(x-cxp)>pw/2-.6: continue
        rt=a-math.pi/2; copy(cad,(x,y,pz),(0,0,rt+.2*(rnd()-.5)))
        if i%2==0: copy(estn,(x-.55*math.cos(a)+.2*rnd(),y-.55*math.sin(a),pz),(0,0,rt+math.pi+.2*(rnd()-.5)))
cob=mat('cobre',(.72,.33,.16),.25,1)
for i,r_ in enumerate((.40,.37,.34,.31)): x=cxp-1.9+i*.92; y=6.1+.12*abs(i-1.5); torno([(.08,.18),(r_*.75,.32),(r_*.97,.55),(r_,.80),(r_*1.05,.80),(r_*1.05,.86),(r_,.86)],cob,(x,y,pz),36); cyl((x,y,pz+.855),(x,y,pz+.862),r_,_m('pele',lambda:plasterless('pele',(.80,.77,.70)))); [cyl((x+r_*1.06*math.cos(a),y+r_*1.06*math.sin(a),pz+.82),(x+r_*.7*math.cos(a),y+r_*.7*math.sin(a),pz),.012,c,n=8) for a in (.3,1.9,3.4,5.0)]
box((cxp-1.1,-1.3,pz),(cxp-.1,-.4,pz+.22),mog,.01)
# cortina de boca
for s in (-1,1): x0=px0-.3 if s<0 else px1-1.35; cortina(x0,x0+1.65,.55,pz+.02,9.7,cort,8,.13); tubo([(x0+(.9 if s<0 else .75)+.62*math.cos(q*math.pi/10),.42+.16*math.sin(q*math.pi/10)-.05,3.1-.06*math.sin(q*math.pi/20)) for q in range(20)],.045,our,True)
nf=7
for i in range(nf):                                   # sanefa em ondas com franja
    a,b=px0-.1+(pw+.2)*i/nf,px0-.1+(pw+.2)*(i+1)/nf; f=lambda u,v,a=a,b=b:(a+(b-a)*u,.38-.10*math.sin(v*math.pi)*abs(math.sin(u*math.pi))-.035*math.sin(v*26+3*abs(u-.5))*math.sin(u*math.pi),9.75-v*(.75+.62*math.sin(u*math.pi)))
    grid(f,30,44,cort); tubo([Vector(f(u/16,1))+Vector((0,-.01,-.02)) for u in range(17)],.035,our); tubo([(b,.33,9.6),(b,.30,8.7)],.05,our); torno([(0,0),(.07,.02),(.05,.22),(.03,.26),(.05,.32),(0,.36)],our,(b,.30,8.38),16)
box((px0-1,.7,9.3),(px1+1,.75,11.5),cort,0)
# balcões laterais em duas ordens, com frente bojuda e ornatos
tapete=fabric('tapete balcao',(.18,.02,.02)); globo=mat('globo luz',emit=(1,.74,.42),es=10); BD=2.7
prf=[(0,-.32),(.10,-.32),(.16,-.24),(.13,-.16),(.20,-.08),(.30,.06),(.36,.24),(.34,.42),(.26,.58),(.20,.70),(.20,.76),(.27,.80),(.27,.86),(.20,.90),(0,.90)]
for x,s in ((0,1),(W,-1)):
    for z in (4.3,8.1):
        box((x,YB,z-.28),(x+s*BD,-.02,z),gesso,.02); X=lambda d:x+s*(BD+d); n=len(prf); V=[(X(a),y,z+b) for y in (YB,-.02) for a,b in prf]; malha('frente',V,[(i,(i+1)%n,n+(i+1)%n,n+i) for i in range(n)],gesso)
        for d,b,r_ in ((.20,-.24,.028),(.31,.02,.018),(.27,.60,.022)): cyl((X(d),YB,z+b),(X(d),-.02,z+b),r_,our,n=12)
        box((min(X(-.05),X(.27)),YB,z+.89),(max(X(-.05),X(.27)),-.02,z+.96),vel,.03)
        cyl((X(.10),YB,z+1.12),(X(.10),-.02,z+1.12),.018,lat,n=12)
        M=[torno([(0,.07),(.05,.075),(.08,.05),(.15,.05),(.18,.07),(.21,.05),(.22,0)],our,(0,0,0),32)]; M[0].rotation_euler=(0,math.pi/2,0)
        for q in (-1,1):
            for t in range(9): u=t/8; M.append(ball((.015,q*(.25+.50*u),.10-.20*math.sin(u*math.pi)),.026+.022*math.sin(u*math.pi),our,8))
            M.append(torno([(0,.03),(.05,.03),(.06,0)],our,(0,q*.80,.10),16)); M[-1].rotation_euler=(0,math.pi/2,0)
        o=join(M); o.location=(X(.35),-1.0,z+.27); o.rotation_euler=(0,.12*s,0 if s>0 else math.pi)
        for i in range(1,18): copy(o,(X(.35),-1.0-i*1.75,z+.27))
        box((x+s*.0-.02,YB,z+.0),(x+s*.02+.02 if s>0 else x+.02,0,z+3.4),verm,0); box((min(x,x+s*BD),YB,z),(max(x,x+s*BD),0,z+.015),tapete,0)
        for i in range(10):                            # colunas, arandelas e portas
            y=-1.9-i*3.0
            zb=0 if z<5 else 4.3; torno([(.17,0),(.17,.10),(.13,.16),(.105,.24),(.095,1.2),(.085,z-zb-.72),(.11,z-zb-.68),(.09,z-zb-.62),(.16,z-zb-.38),(.20,z-zb-.34),(.20,z-zb-.28)],gesso,(x+s*(BD-.35),y,zb),24); torno([(.10,0),(.125,.03),(.165,.22),(.12,.24)],our,(x+s*(BD-.35),y,z-.62),20)
            yy=y-1.5; box((min(x,x+s*.06),yy-.55,z),(max(x,x+s*.06),yy+.55,z+2.25),mog,.02) if i%2 else None; tubo([(x+s*.02,yy+1.1,z+1.75),(x+s*.16,yy+1.1,z+1.68),(x+s*.18,yy+1.1,z+1.80)],.012,our); ball((x+s*.18,yy+1.1,z+1.90),.075,globo,20); luz((x+s*.32,yy+1.1,z+1.90),16,(1,.70,.38),.08)
            tubo([(X(.30),y-1.5,z-.12),(X(.46),y-1.5,z-.20),(X(.48),y-1.5,z-.06)],.012,our); ball((X(.48),y-1.5,z+.02),.065,globo,20); luz((X(.62),y-1.5,z+.02),14,(1,.70,.38),.07)
    for i in range(10):                               # térreo: painéis moldurados, portas e arandelas
        y=-1.9-i*3.0; tubo([(x+s*.02,a,b) for a,b in ((y-.35,1.35),(y-2.65,1.35),(y-2.65,3.55),(y-.35,3.55))],.035,gesso,True,False); tubo([(x+s*.02,a,b) for a,b in ((y-.35,.30),(y-2.65,.30),(y-2.65,.98),(y-.35,.98))],.028,gesso,True,False)
        ball((x+s*.16,y-1.5,2.45),.08,globo,20); tubo([(x,y-1.5,2.2),(x+s*.14,y-1.5,2.25),(x+s*.16,y-1.5,2.36)],.014,our); luz((x+s*.34,y-1.5,2.5),18,(1,.70,.38),.08)
        tubo([(x+s*.02,a,b) for a,b in arch(y-1.5,12.0,2.1,15.1,0)[2:]],.06,gesso,smooth=False); box((min(x,x+s*.03),YB,1.05),(max(x,x+s*.10),0,1.16),gesso,.02) if i==0 else None; box((min(x,x+s*.06),YB,0),(max(x,x+s*.06),0,.24),gesso,.02) if i==0 else None
# teto em caixotões com rosetas
box((-1,YB,H),(W+1,1,H+.3),teto,0); ng=6; mg=8
for i in range(ng+1): x=1.2+i*(W-2.4)/ng; box((x-.22,YB,H-.42),(x+.22,0,H),teto,.04); [box((x+q-.03,YB,H-.30),(x+q+.03,0,H-.24),our,.01) for q in (-.24,.24)]
for j in range(mg+1): y=-1.0-j*3.6; box((0,y-.22,H-.42),(W,y+.22,H),teto,.04); [box((0,y+q-.03,H-.30),(W,y+q+.03,H-.24),our,.01) for q in (-.24,.24)]
for i in range(ng):
    for j in range(mg): copy(ros,(1.2+(i+.5)*(W-2.4)/ng,-1.0-(j+.5)*3.6,H-.02),(math.pi,0,0),(5,5,5))
box((0,YB,H-.75),(.55,0,H),gesso,.08); box((W-.55,YB,H-.75),(W,0,H),gesso,.08); box((0,-.55,H-.75),(W,0,H),gesso,.08); [cyl(a,b,.05,our,n=12) for a,b in (((.55,YB,H-.75),(.55,0,H-.75)),((W-.55,YB,H-.75),(W-.55,0,H-.75)),((0,-.55,H-.75),(W,-.55,H-.75)))]
# lustre de cristal
cr=mat('cristal',(1,.985,.95),.0,trans=1); cr.node_tree.nodes['Principled BSDF'].inputs['IOR'].default_value=1.5; bul=mat('vela lustre',emit=(1,.76,.45),es=42); lx,ly,lz=cxp,-6.8,11.9
pg=torno([(0,-.075),(.022,-.03),(.026,0),(.016,.03),(0,.045)],cr,(0,0,-20),6); pg.data.polygons.foreach_set('use_smooth',[False]*len(pg.data.polygons)); vl_=join([cyl((0,0,0),(0,0,.10),.013,mat('cera l',(.75,.70,.58),.5),n=10),ball((0,0,.135),.016,bul,10,(1,1,2.1)),torno([(0,-.03),(.03,-.02),(.05,0),(.045,.005)],our,(0,0,0),12)]); vl_.location=(0,0,-20)
for R_,z,n in ((1.55,0,30),(1.10,.62,22),(.62,1.18,12)):
    torno([(R_-.03,-.03),(R_+.03,-.03),(R_+.04,.03),(R_-.03,.03),(R_-.03,-.03)],our,(lx,ly,lz+z),64)
    for i in range(n):
        a=i*2*math.pi/n; p=Vector((lx+R_*1.05*math.cos(a),ly+R_*1.05*math.sin(a),lz+z)); copy(vl_,p+Vector((0,0,.05)))
        for q in range(3): copy(pg,p+Vector((0,0,-.10-.11*q)),(0,0,a+q),(1.0+.25*q,)*3)
        b=(i+.5)*2*math.pi/n
        for q in range(5): t=q/4; an=a+(b-a)*2*t; copy(pg,(lx+R_*math.cos(an),ly+R_*math.sin(an),lz+z-.06-.16*math.sin(t*math.pi)),(0,0,an),(.7,)*3)
        r2=max(.18,R_-.48)                              # fios de contas até o anel de cima
        for q in range(1,9): t=q/9; rr=R_+(r2-R_)*t; copy(pg,(lx+rr*math.cos(a),ly+rr*math.sin(a),lz+z+.58*t-.16*math.sin(t*math.pi)),(0,0,a),(.62,)*3)
for q in range(1,8):                                  # pêndulo de baixo
    R_=1.5*math.cos(q/8*math.pi/2); z=-1.15*math.sin(q/8*math.pi/2); n=max(4,int(R_*26)); [copy(pg,(lx+R_*math.cos(i*2*math.pi/n+q),ly+R_*math.sin(i*2*math.pi/n+q),lz+z-.12),(0,0,i),(1.1,)*3) for i in range(n)]
torno([(.05,-.9),(.14,-.5),(.06,-.2),(.16,.2),(.08,.6),(.20,1.0),(.07,1.5),(.12,1.7),(.03,1.9)],our,(lx,ly,lz),28); cyl((lx,ly,lz+1.8),(lx,ly,H),.03,our,n=12); ball((lx,ly,lz-1.35),.09,cr,20); luz((lx,ly,lz+.35),1900,(1,.76,.46),1.0)
# poltronas
def poltrona():
    w=.54; P=[soft((-w/2+.06,.02,.44),(w/2-.06,.13,.90),vel,.35,(-.10,0,0)),soft((-w/2+.045,-.09,.40),(w/2-.045,.02,.98),vel,.28,(-.16,0,0))]
    b=box((-w/2+.035,-.045,.36),(w/2-.035,-.012,.99),mog,.012); b.rotation_euler=(-.16,0,0); b.location=b.location+Vector((0,-.085,0)); P.append(b); b=tubo([(-w/2+.05,-.19,.95),(-w/2+.08,-.20,1.02),(0,-.205,1.055),(w/2-.08,-.20,1.02),(w/2-.05,-.19,.95)],.016,mog); P.append(b); P.append(cyl((0,-.185,.93),(0,-.190,.93),.016,lat,n=14))
    s=-1; P+=[box((-w/2-.03,-.16,0),(-w/2+.03,-.08,.62),k,.008),box((-w/2-.03,-.10,.56),(-w/2+.03,.36,.60),k,.01),box((-w/2-.032,-.10,.60),(-w/2+.032,.38,.635),mog,.012),box((-w/2-.028,.02,.22),(-w/2+.028,.10,.58),k,.008),box((-w/2-.04,-.20,0),(-w/2+.04,.12,.015),k,.004)]
    return join(P)
pt=[poltrona() for _ in range(3)]; [q.__setattr__('location',(0,0,-20)) for q in pt]
lat_=[(-.22,0),(.40,0),(.42,.56),(.34,.66),(-.10,.70),(-.20,1.02),(-.28,1.0),(-.20,.5)]; ponta=join([plate(lat_,[],.05,mog,(0,0,0),'yz',.008),tubo([(-.03,.0,.12),(-.03,.32,.12),(-.03,.34,.52),(-.03,-.06,.56)],.008,our,True,False)]); ponta.location=(0,0,-20); pontb=join([plate(lat_,[],.05,mog,(0,0,0),'yz',.008),tubo([(.03,.0,.12),(.03,.32,.12),(.03,.34,.52),(.03,-.06,.56)],.008,our,True,False)]); pontb.location=(0,0,-20)
ps=.56
for j in range(21):
    y=-5.6-j*.98; n=12 if j%2 else 13
    for sd_ in (-1,1):
        xi=cxp+sd_*1.45
        for i in range(n): x=xi+sd_*(i+.5)*ps; copy(pt[int(rnd()*3)],(x,y,0),(0,0,(rnd()-.5)*.012))
        copy(ponta if sd_>0 else pontb,(xi,y,0),(0,0,0)); copy(ponta if sd_<0 else pontb,(xi+sd_*n*ps,y,0),(0,0,0)); ball((xi,y+.30,.09),.012,_m('luz corredor',lambda:mat('luz corredor',emit=(1,.62,.28),es=8)),8)
for x,s in ((0,1),(W,-1)):                            # cadeiras dos balcões
    for z in (4.3,8.1):
        for i in range(40): copy(pt[i%3],(x+s*(BD-.75),-1.2-i*.62,z),(0,0,-s*math.pi/2+.35*s))
# luz: palco quente, lustre, balcões; reforço suave da plateia
for i in range(5): spot((px0+1.2+i*(pw-2.4)/4,.9,9.3),(px0+2.2+i*(pw-4.4)/4,4.2,pz),900,(1,.80,.55),70,.8,.12)
area((cxp,2.0,8.9),(cxp,8,pz+3),9,1,420,(1,.76,.48)); spot((cxp-6.5,-13,14.5),(cxp+2.2,.8,pz+.6),2600,(1,.84,.62),24,.5,.1); spot((cxp+6.5,-13,14.5),(cxp-2,2,pz+.6),2400,(1,.82,.58),28,.5,.1)
for x in (1.3,4.0,W-4.0,W-1.3): spot((x,-1.0,1.4),(x,-.1,11),160,(1,.72,.42),48,.9,.08)
for i in range(8): 
    for x,s in ((.35,1),(W-.35,-1)): area((x,-2-i*3.6,12.75),(x+s*4,-2-i*3.6,H),3.4,.12,70,(1,.74,.44))
area((cxp,-.35,12.8),(cxp,-3,H),W-2,.12,190,(1,.74,.44)); area((cxp,-29,13),(cxp,-14,2),14,4,520,(1,.82,.62))
F=[((cxp-6.5,-13,14.5),(8.7,13.8,-12.8),7,(1,.80,.55),14),((cxp+6.5,-13,14.5),(-8.5,15,-12.8),8,(1,.80,.55),14)]
def post(img,z,pos): return feixes(img,pos,eye,F,.020,alcance=40)
deliver('concerthall',float(os.environ.get('EXPO',.6)),post=post,spp=38)
