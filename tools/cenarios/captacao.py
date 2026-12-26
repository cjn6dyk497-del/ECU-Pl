# Quem canta e quem grava: o boneco cantor (emissor) e os microfones (receptores). Usado por objetos.py.
# Metros, origem no chão, frente em -Y. Nenhum modelo copia um microfone de marca.
from equipamentos import *
from rlib import _m
import objetos as O
satin=lambda *a,**k: O._satin(*a,**k)

def funde(P,m,voxel=.0045,liso=10,f=.5):
    # Une as peças numa pele só, sem emendas.
    o=join(P); o.data.materials.clear(); o.data.materials.append(m)
    q=o.modifiers.new('r','REMESH'); q.mode='VOXEL'; q.voxel_size=voxel; q.use_smooth_shade=True; q=o.modifiers.new('s','SMOOTH'); q.factor=f; q.iterations=liso; return o
def membro(ps,m,n=6,ry=1.0):
    # Braço ou perna: esferas seguidas ao longo do caminho (x, y, z, raio).
    return [ball((x,y,z),1,m,20,(r,r*ry,r)) for x,y,z,r in O._cat(ps,n)]
def pano(nome,col,trama,dobras,rough=.88):
    def mk():
        m=mat(nome,col,rough); g=G(m); c=g.co(); d=g('TexNoise',Vector=g.co('Object',(1,1,.38)),Scale=5.5,Detail=2,Roughness=.45,Distortion=.9); t=g('TexNoise',Vector=c,Scale=trama,Detail=2)
        g.out(Normal=g.bump(t,.35,.0006,g.bump(d,dobras,.055)) ,Sheen_Weight=.25,Sheen_Roughness=.5); return m
    return _m(nome,mk)

def singer():
    e=1.585; pele=satin('uretano cinza',(.150,.154,.160),.62,.8); malha_=pano('malha',(.055,.070,.095),420,.55); calca=pano('brim',(.030,.032,.038),620,.50); couro=_m('sapato',lambda:mat('sapato',(.024,.020,.017),.46)); sola=borracha(); P=[]; c=lambda ps,n=6: O._cat(ps,n)
    # cabeça e pescoço, com a boca aberta
    b=[ball((0,.008,e+.046),1,pele,64,(.0790,.1000,.0990)),ball((0,-.028,e-.008),1,pele,64,(.0640,.0670,.0990)),ball((0,-.043,e-.074),1,pele,48,(.0420,.0450,.0400)),ball((0,-.086,e-.018),1,pele,32,(.0120,.0220,.0260)),cyl((0,-.080,e+.024),(0,-.092,e-.018),.0068,pele,.0090,24),*[ball((s*.031,-.0735,e+.0245),1,pele,24,(.0250,.0165,.0072)) for s in (-1,1)],*[ball((s*.0305,-.0690,e+.0040),1,pele,24,(.0150,.0165,.0110)) for s in (-1,1)],*[ball((s*.0330,-.0480,e-.0280),1,pele,24,(.0260,.0230,.0260)) for s in (-1,1)],ball((0,-.083,e-.047),1,pele,32,(.0220,.0130,.0065)),ball((0,-.078,e-.084),1,pele,32,(.0205,.0130,.0070)),
       cyl((0,.018,e-.010),(0,.034,e-.215),.0540,pele,.0640,64)]
    cab=funde(b,pele,.0030,12); P.append(cab); P+=[O.orelha(s,e,pele) for s in (-1,1)]
    P.append(ball((0,-.0790,e-.065),1,_m('boca',lambda:mat('boca',(.012,.010,.010),.8)),32,(.0170,.0140,.0105)))
    # tronco e mangas
    t=[(.062,.060,1.452,.034),(.092,.072,1.434,.034),(.142,.084,1.412,.031),(.182,.096,1.380,.026),(.196,.110,1.330,.018),(.190,.122,1.255,.010),(.178,.122,1.180,.008),(.162,.112,1.090,.008),(.160,.112,1.010,.010),(.172,.120,.940,.012),(.176,.122,.890,.012)]
    T=[aneis([superelipse(a,q,z,2.35,72,0,y) for a,q,z,y in c(t)],malha_)]
    T+=membro([(-.178,.026,1.340,.057),(-.206,.030,1.280,.054),(-.232,.036,1.180,.048),(-.240,.038,1.090,.046),(-.236,.004,.990,.041),(-.226,-.040,.895,.037)],malha_)
    T+=membro([(.178,.026,1.340,.057),(.208,.034,1.280,.054),(.238,.050,1.180,.049),(.246,.044,1.100,.048),(.222,-.050,1.105,.043),(.176,-.165,1.150,.038)],malha_)
    P.append(funde(T,malha_,.0050,14)); P.append(aneis([superelipse(a,q,z,2.2,72,0,.031) for a,q,z in ((.064,.062,1.425),(.0665,.0645,1.448),(.0650,.0630,1.470),(.0600,.0580,1.472),(.0590,.0570,1.440))],malha_,(False,False)))
    P.append(aneis([superelipse(a,q,z,2.35,72,0,.012) for a,q,z in ((.176,.122,.905),(.1815,.1275,.900),(.1815,.1275,.868),(.176,.122,.862))],malha_))
    # mãos: palma e dedos
    def mao(p,d,u,lado):
        d=Vector(d).normalized(); u=Vector(u).normalized(); w=d.cross(u).normalized(); p=Vector(p); H=[]
        for k in range(5): q=p+d*(.012+.016*k); H+=[ball(tuple(q+w*s*.017),.0165+.001*k,pele,16) for s in (-1,0,1)]
        for i,(s,l) in enumerate(((-.030,.058),(-.010,.070),(.011,.066),(.030,.050))):
            a=p+d*.080+w*s; m1=a+d*l*.55+u*.006; f=a+d*l+u*(.022+.004*i); H+=membro([(*a,.0095),(*m1,.0085),(*f,.0072)],pele,4)
        a=p+d*.022+w*lado*.026; H+=membro([(*a,.0120),(*(a+d*.030+w*lado*.022+u*.010),.0100),(*(a+d*.058+w*lado*.026+u*.020),.0080)],pele,4); return funde(H,pele,.0026,6)
    P.append(mao((-.224,-.046,.880),(.05,-.22,-1),(.9,-.35,0),1)); P.append(mao((.168,-.182,1.156),(-.42,-.85,.30),(0,-.25,1),-1))
    P+=[cyl((-.2275,-.036,.905),(-.2240,-.047,.872),.0375,malha_,n=40,bv=.006),cyl((.184,-.150,1.143),(.168,-.182,1.156),.0385,malha_,n=40,bv=.006)]
    # calça e sapatos
    q=[aneis([superelipse(a,b_,z,2.4,72,0,y) for a,b_,z,y in c([(.170,.116,.930,.012),(.176,.122,.870,.012),(.176,.124,.825,.014),(.150,.108,.795,.012)])],calca)]
    for s,y in ((-1,-.012),(1,.030)): q+=membro([(s*.082,.014,.850,.092),(s*.086,.010+y*.2,.775,.0885),(s*.096,.006+y*.3,.690,.080),(s*.106,-.004+y*.7,.530,.064),(s*.110,.004+y,.380,.057),(s*.114,.020+y,.220,.054),(s*.116,.026+y,.075,.055)],calca,10)
    P.append(funde(q,calca,.0050,12))
    for s,y in ((-1,-.012),(1,.030)):
        x=s*.122; S=[ball((x+s*.004,-.085+y,.046),1,couro,32,(.047,.112,.040)),ball((x,.012+y,.058),1,couro,32,(.042,.066,.050)),ball((x+s*.010,-.140+y,.040),1,couro,32,(.040,.055,.028))]
        P.append(funde(S,couro,.0036,8)); P.append(aneis([superelipse(a,l,z,2.3,56,x+s*.005,-.062+y) for a,l,z in ((.043,.130,0),(.045,.133,.004),(.045,.133,.014),(.042,.128,.018))],sola))
    return P

# ---- microfones: pedestal comum, a cápsula a 1,5 m ----
def pedestal(z,y=.0,tripe=False):
    k=satin('preto tubo',(.030,.030,.032),.45,.1); P=[cyl((0,y,.05),(0,y,z-.24),.0115,k,n=40),cyl((0,y,z-.24),(0,y,z-.195),.0175,k,n=40,bv=.002),cyl((0,y,z-.2),(0,y,z-.030),.0078,cromo(),n=32)]
    if not tripe: return P+O.base_redonda(y,.145)
    for i in range(3): a=i*2*math.pi/3+.52; P+=[cyl((.020*math.cos(a),y+.020*math.sin(a),.30),(.34*math.cos(a),y+.34*math.sin(a),.014),.0085,k,n=20),ball((.34*math.cos(a),y+.34*math.sin(a),.014),.014,borracha(),16),cyl((.012*math.cos(a),y+.012*math.sin(a),.13),(.17*math.cos(a),y+.17*math.sin(a),.158),.0048,k,n=12)]
    return P+[cyl((0,y,.27),(0,y,.33),.022,k,n=32,bv=.003),cyl((0,y,.115),(0,y,.145),.018,k,n=32,bv=.003)]
def cabo(pts): return tubo(pts,.0032,_m('cabo',lambda:mat('cabo',(.013,.013,.014),.42)),res=10)
def desce(y,x=.0150): return [(x,y+.012,.95),(x,y+.012,.45),(x,y+.012,.10),(x+.01,y+.03,.045),(.07,y+.10,.012),(.19,y+.07,.005),(.16,y-.10,.005),(.03,y-.17,.005)]
def lapis(z0,m,l=.125,r=.0105):
    # Condensador fino, deitado em -Y a partir da origem: corpo, fendas e tela na ponta.
    te=satin('tela fina',(.070,.070,.072),.55,.6,.4); k=preto(); P=[torno([(0,-l*.62),(r*.82,-l*.62),(r,-l*.58),(r,l*.30),(r*.93,l*.305),(r*.93,l*.325),(r,l*.33),(r,l*.44),(r*.90,l*.455)],m,n=48),torno([(0,l*.462),(r*.55,l*.462),(r*.88,l*.452),(r*.88,l*.44)],te,n=48)]
    P+=[torno([(r*1.004,l*q),(r*1.012,l*q),(r*1.012,l*(q+.018)),(r*1.004,l*(q+.018))],k,n=48) for q in (.345,.375,.405)]; return P
FRONTAL=Matrix.Rotation(math.pi/2,4,'X')
def deitado(P,at,giro=0,pitch=0): return monta(P,mw=Matrix.Translation(at)@Matrix.Rotation(giro,4,'Z')@Matrix.Rotation(pitch,4,'X')@FRONTAL)
def pair():
    # Dois cardioides a 17 cm, abertos 110 graus, numa barra.
    z=1.50; y=.0; m=satin('grafite',(.050,.050,.054),.30,.15,.8); k=satin('preto tubo',(.030,.030,.032),.45,.1); P=pedestal(z,y,True)+[bx((-.115,y-.011,z-.034),(.115,y+.011,z-.024),k,.003),cyl((0,y,z-.055),(0,y,z-.020),.013,k,n=32,bv=.002)]
    for s in (-1,1):
        P+=[cyl((s*.072,y,z-.026),(s*.072,y,z-.012),.0075,k,n=24),torno([(.0108,-.012),(.0140,-.012),(.0140,.012),(.0108,.012)],borracha(),n=40)]; monta([P[-1]],mw=Matrix.Translation((s*.072,y,z))@Matrix.Rotation(-s*math.radians(-55),4,'Z')@FRONTAL)
        P+=deitado(lapis(0,m),(s*.072,y,z),s*math.radians(55)); d=Vector((s*math.sin(math.radians(55)),-math.cos(math.radians(55)),0)); f=Vector((s*.072,y,z))-d*.078
        P.append(tubo([tuple(f),tuple(f-d*.030),(s*.030-d.x*.05,y+.085,z-.060),(s*.014,y+.030,z-.17),(s*.0150,y+.012,1.18)]+[(s*a,b,c_) for a,b,c_ in desce(y)],.0030,_m('cabo',lambda:mat('cabo',(.013,.013,.014),.42)),res=10))
    return P
def dynamic():
    # Microfone de palco: globo de tela e corpo cônico, levemente inclinado para a boca.
    z=1.50; y=.10; m=satin('cinza fosco',(.060,.062,.066),.45,.3,.3); te=_m('tela aco',lambda:mat('tela aco',(.50,.50,.52),.36,1)); G(te).out(Normal=G(te).bump(G(te)('TexVoronoi',Vector=G(te).co(),Scale=520),.9,.0010)); k=satin('preto tubo',(.030,.030,.032),.45,.1)
    F=[torno([(0,-.150),(.0100,-.150),(.0115,-.146),(.0125,-.110),(.0165,-.030),(.0180,-.012),(.0190,-.008)],m,n=64),torno([(.0205,-.010),(.0262,-.004),(.0268,.002),(.0262,.008),(.0205,.010)],satin('aro mic',(.38,.38,.40),.25,.05,1),n=72),
       torno([(.0190,-.006),(.0235,.000),(.0258,.012),(.0262,.024),(.0246,.036),(.0205,.047),(.0140,.054),(.0070,.0570),(0,.0577)],te,n=72),bx((-.0045,-.0165,-.075),(.0045,-.0125,-.055),preto(),.0015)]
    P=pedestal(z-.05,y)+deitado(F,(0,y-.105,z),0,math.radians(-22)); d=Vector((0,-math.cos(math.radians(22)),math.sin(math.radians(22)))); c=Vector((0,y-.105,z)); r=c-d*.085; f=c-d*.150
    P+=[torno([(.0150,-.016),(.0195,-.016),(.0205,.018),(.0160,.018)],k,n=48)]; monta([P[-1]],mw=Matrix.Translation(r)@Matrix.Rotation(math.radians(-22),4,'X')@FRONTAL)
    P+=[cyl((0,y,z-.090),(r.x,r.y+.004,r.z-.014),.0090,k,n=24,bv=.002),cyl((-.016,y,z-.082),(.016,y,z-.082),.0095,k,n=24,bv=.002),cabo([tuple(f),tuple(f-d*.045),(.004,y+.055,z-.160),(.0150,y+.014,z-.28)]+desce(y))]; return P
def ribbon():
    # Fita: corpo alto e estreito, com tela dos dois lados e garfo.
    z=1.50; y=.0; m=satin('bronze',(.30,.24,.17),.30,.15,1); te=_m('tela fita',lambda:mat('tela fita',(.36,.33,.28),.42,1)); g=G(te); g.out(Normal=g.bump(g('TexVoronoi',Vector=g.co(),Scale=430),.9,.0011)); k=satin('preto tubo',(.030,.030,.032),.45,.1); sup=lambda a,b,q: superelipse(a,b,z+q,3.2,72,0,y)
    P=pedestal(z-.10,y)+[aneis([sup(.0270,.0215,-.092),sup(.0300,.0240,-.088),sup(.0300,.0240,-.034),sup(.0290,.0230,-.030)],m),aneis([sup(.0282,.0222,-.030),sup(.0282,.0222,.074)],te),aneis([sup(.0290,.0230,.072),sup(.0300,.0240,.076),sup(.0295,.0235,.090),sup(.0250,.0195,.098),sup(.0120,.0090,.102)],m)]
    P+=[aneis([sup(.0296,.0236,q),sup(.0296,.0236,q+.0030)],m) for q in (.002,.038)]
    for s in (-1,1): P+=[bx((s*.0285-.0014,y-.0045,z-.030),(s*.0285+.0014,y+.0045,z+.074),m,.001),bx((s*.0385-.0030,y-.008,z-.120),(s*.0385+.0030,y+.008,z-.046),k,.002),cyl((s*.0290,y,z-.058),(s*.0460,y,z-.058),.0075,k,n=28,bv=.002)]
    P+=[bx((-.0415,y-.008,z-.128),(.0415,y+.008,z-.118),k,.003),cyl((0,y,z-.150),(0,y,z-.120),.0125,k,n=32,bv=.002),cabo([(0,y+.010,z-.090),(0,y+.030,z-.120),(.010,y+.034,z-.180),(.0150,y+.014,z-.30)]+desce(y))]; return P
def omni():
    # Omnidirecional fino, apontado para cima e para a frente.
    z=1.50; y=.03; m=satin('niquel claro',(.55,.54,.52),.26,.08,1); k=satin('preto tubo',(.030,.030,.032),.45,.1); i=math.radians(-38)
    P=pedestal(z-.045,y,True)+deitado([*lapis(0,m,.150,.0098),torno([(.0100,.0520)]+[(.0195*math.sin(.55+i*(math.pi-.55)/16),.0690-.0215*math.cos(.55+i*(math.pi-.55)/16)) for i in range(17)],_m('espuma',lambda:mat('espuma',(.055,.050,.043),.9)),n=48)],(0,y-.030,z),0,i)
    d=Vector((0,-math.cos(-i),math.sin(-i))); c=Vector((0,y-.030,z)); r=c-d*.032; P.append(torno([(.0102,-.013),(.0142,-.013),(.0142,.013),(.0102,.013)],borracha(),n=40)); monta([P[-1]],mw=Matrix.Translation(r)@Matrix.Rotation(i,4,'X')@FRONTAL)
    P+=[cyl((0,y,z-.075),(0,r.y,r.z-.010),.0080,k,n=24,bv=.002),cabo([tuple(c-d*.092),tuple(c-d*.130),(.006,y+.070,z-.150),(.0150,y+.014,z-.27)]+desce(y))]; return P
def disc():
    # Dois omnis, um de cada lado de um disco de espuma.
    z=1.50; y=.0; m=satin('niquel claro',(.55,.54,.52),.26,.08,1); k=satin('preto tubo',(.030,.030,.032),.45,.1); f=_m('disco',lambda:mat('disco',(.050,.050,.054),.95)); G(f).out(Normal=G(f).bump(G(f)('TexNoise',Vector=G(f).co(),Scale=240,Detail=2),.8,.0016))
    P=pedestal(z-.155,y,True)+[cyl((0,y,z-.200),(0,y,z-.140),.0125,k,n=32,bv=.002),bx((-.100,y-.009,z-.150),(.100,y+.009,z-.141),k,.003)]
    d=[torno([(0,-.0130),(.128,-.0130),(.1385,-.0100),(.1400,-.0060),(.1400,.0060),(.1385,.0100),(.128,.0130),(0,.0130)],f,n=96),torno([(.1392,-.0036),(.1416,-.0030),(.1416,.0030),(.1392,.0036)],k,n=96)]; P+=monta(d,mw=Matrix.Translation((0,y,z))@Matrix.Rotation(math.pi/2,4,'Y'))
    for s in (-1,1):
        P+=deitado(lapis(0,m,.120,.0098),(s*.085,y+.014,z),s*math.radians(12)); P+=[cyl((s*.090,y+.012,z-.146),(s*.090,y+.012,z-.012),.0045,k,n=16),cyl((s*.0885,y+.004,z),(s*.0910,y+.026,z),.0135,borracha(),n=32,bv=.002)]
        P.append(tubo([(s*.0695,y+.085,z),(s*.066,y+.118,z-.006),(s*.055,y+.120,z-.120),(s*.018,y+.045,z-.230),(s*.0150,y+.012,z-.40)]+[(s*a,b,c_) for a,b,c_ in desce(y)],.0030,_m('cabo',lambda:mat('cabo',(.013,.013,.014),.42)),res=10))
    return P
def tube():
    # Valvulado antigo: corpo grande e cilíndrico, grade cromada, num garfo simples.
    z=1.50; y=.055; c=cromo(); m=satin('prata velha',(.42,.42,.41),.34,.12,1); te=_m('tela tubo',lambda:mat('tela tubo',(.60,.60,.60),.30,1)); k=satin('preto tubo',(.030,.030,.032),.45,.1); r=.0315; z0=z-.165
    P=pedestal(z-.150,y+.055)+[torno([(0,0),(.020,0),(.0265,.005),(r,.020),(r,.118),(r*1.035,.1185),(r*1.035,.1265),(r*.99,.127)],m,(0,y-.055,z0),80)]
    g=lambda t:(r*.985*(1 if t<.66 else math.sqrt(max(0,1-((t-.66)/.34)**2.3))),.084*t); z1=z0+.127
    P.append(torno([(g(t/24)[0]*.88,g(t/24)[1]) for t in range(24)],_m('espuma',lambda:mat('espuma',(.055,.050,.043),.9)),(0,y-.055,z1),48))
    for i in range(1,24): q,h=g(i/24); P.append(tubo([(q*math.cos(a*math.pi/16),y-.055+q*math.sin(a*math.pi/16),z1+h) for a in range(32)],.00050,te,True,res=4))
    for i in range(64): a=i*math.pi/32; P.append(tubo([(g(t/18)[0]*math.cos(a),y-.055+g(t/18)[0]*math.sin(a),z1+g(t/18)[1]) for t in range(18)],.00050,te,res=4))
    P+=[tubo([(q*.0322*math.cos(a),y-.055+.0322*math.sin(a),z1+h) for a in [math.pi*i/16 for i in range(32)]],.0012,c,True,res=6) for q,h in ((1,.002),(1,.054))]
    P+=[cyl((0,y-.055-r-.0008,z0+.075),(0,y-.055-r+.001,z0+.075),.0065,_m('selo tubo',lambda:mat('selo tubo',(.06,.07,.13),.25,coat=.6)),n=32),torno([(.0100,-.030),(.0125,-.030),(.0135,-.004),(.0135,.001),(0,.001)],k,(0,y-.055,z0),40)]
    P+=[torno([(r+.0004,.030),(r+.0055,.030),(r+.0055,.046),(r+.0004,.046)],k,(0,y-.055,z0),64),bx((-.008,y-.055+r+.002,z0+.028),(.008,y+.050,z0+.048),k,.003),cyl((-.021,y+.055,z0+.038),(.021,y+.055,z0+.038),.0100,k,n=32,bv=.002),cyl((0,y+.055,z-.205),(0,y+.055,z0+.036),.0105,k,n=32,bv=.002)]
    P.append(tubo([(0,y-.055,z0-.026),(0,y-.050,z0-.075),(.006,y-.005,z0-.120),(.0150,y+.045,z0-.200)]+desce(y+.055),.0046,_m('cabo',lambda:mat('cabo',(.013,.013,.014),.42)),res=10)); return P
def broadcast():
    # Dinâmico de rádio: corpo comprido com espuma grande, num braço em U.
    z=1.50; y=.060; m=satin('carvao',(.055,.055,.058),.50,.4,.2); es=_m('espuma radio',lambda:mat('espuma radio',(.024,.024,.025),.95)); G(es).out(Normal=G(es).bump(G(es)('TexVoronoi',Vector=G(es).co(),Scale=300),.9,.0022)); k=satin('preto tubo',(.030,.030,.032),.45,.1)
    F=[torno([(0,-.115),(.018,-.115),(.0235,-.111),(.0245,-.104),(.0245,-.006),(.0225,-.002)],m,n=72),torno([(.0230,-.004),(.0305,.000),(.0318,.012),(.0318,.058),(.0300,.070),(.0240,.078),(.0120,.081),(0,.0815)],es,n=72)]+[torno([(.0246,q),(.0256,q+.0008),(.0256,q+.0032),(.0246,q+.004)],m,n=72) for q in (-.100,-.088)]
    P=pedestal(z-.075,y+.010)+deitado(F,(0,y-.060,z),0,math.radians(-14)); d=Vector((0,-math.cos(math.radians(14)),math.sin(math.radians(14)))); c=Vector((0,y-.060,z)); q=c-d*.055
    for s in (-1,1): P+=[cyl((s*.0245,q.y,q.z),(s*.0370,q.y,q.z),.0095,k,n=32,bv=.002),bx((s*.0365-.0022,q.y-.007,z-.092),(s*.0365+.0022,q.y+.007,q.z+.008),k,.002)]
    P+=[bx((-.0387,q.y-.007,z-.098),(.0387,q.y+.007,z-.090),k,.002),cyl((0,y+.010,z-.125),(0,y+.010,z-.092),.0125,k,n=32,bv=.002),bx((-.008,min(q.y,y+.010)-.006,z-.100),(.008,max(q.y,y+.010)+.006,z-.092),k,.002)]
    e=c-d*.112; P.append(tubo([tuple(e),tuple(e-d*.035),(.004,y+.105,z-.100),(.0150,y+.030,z-.24)]+desce(y+.010),.0034,_m('cabo',lambda:mat('cabo',(.013,.013,.014),.42)),res=10)); return P
