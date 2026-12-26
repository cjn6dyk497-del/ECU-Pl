# Sprites dos objetos da Sala (caixa, cabeça binaural, instrumentos): atlas com três camadas de luz, máscara e medidas.
# Uso: objetos.py rascunho|prova|final <key>...   Saída: plugins/Sala/assets/objetos/ + plugins/Sala/SpriteInfo.h
# Objetos em metros, origem no chão, frente em -Y. Bateria, piano, violão e amplificador vêm de instrumentos.py.
import json, sys
from equipamentos import *
from rlib import _m, _suave
import rlib as R
OUT=os.path.join(ROOT,'plugins/Sala/assets/objetos')
G15=[-75+15*i for i in range(11)]; G20=[-60+20*i for i in range(7)]
# altura do quadro (px), distância da câmera, giros, altura do som (m), trecho reto do tubo (z de cima, z de baixo, y do tubo)
OBJ=dict(speaker=(560,4,G15,1.10,(.80,.08,0)),head=(560,4,G15,1.20,(.80,.08,0)),voice=(560,4,G20,1.54,(1.10,.08,.09)),guitar=(560,4,G20,.75,None),amp=(440,4,G20,.45,None),drums=(460,6,G20,.75,None),piano=(480,6,G20,.95,None),cello=(560,4,G20,.60,None))

# ---- modelos ----
def _satin(nome,col,rough=.42,grao=.25,metal=0):
    def mk():
        m=mat(nome,col,rough,metal); g=G(m); n=g('TexNoise',Vector=g.co(),Scale=7,Detail=8,Roughness=.65); f=g('TexNoise',Vector=g.co(),Scale=900,Detail=2); g.out(Roughness=g.range(n,.3,.7,rough-.07,rough+.10),Normal=g.bump(f,grao,.0004)); return m
    return _m(nome,mk)
def base_redonda(y=0,r=.15):
    k=_satin('ferro base',(.022,.022,.024),.40,.5); return [torno([(0,.004),(r*.94,.004),(r,.008),(r,.017),(r*.965,.023),(r*.5,.030),(.026,.034),(.024,.055),(.019,.060),(0,.060)],k,(0,y,0),96),torno([(r*.96,0),(r*.97,.006),(r*.9,.006)],borracha(),(0,y,0),96)]
def speaker():
    w,h,d,z0=.238,.392,.300,.868; casco=_satin('casco monitor',(.030,.031,.033),.44,.5); baf=_satin('baffle monitor',(.040,.041,.044),.36,.35); nog=nogueira(2.2,2); k=borracha(); P=[]
    P+=gabinete(w,h,d,z0,casco,.016,.014,.004); zw,zt=z0+.128,z0+.296
    P.append(plate(rr(w-.004,h-.004,.013,8,0,z0+h/2),[ring(0,zw,.0775,72),ring(0,zt,.056,72),rr(.120,.020,.0099,8,0,z0+.026)],.022,baf,(0,-.009,0),'xz',.003))
    for s in (-1,1): P.append(bx((s*w/2-.0005,.004,z0+.001) if s>0 else (-w/2-.0085,.004,z0+.001),(w/2+.0085,d-.002,z0+h-.001) if s>0 else (-w/2+.0005,d-.002,z0+h-.001),nog,.003))
    cone=_m('cone monitor',lambda:mat('cone monitor',(.060,.058,.054),.62)); g=G(cone); q=g.co('Object',(1,1,1)); g.out(Normal=g.bump(g('TexVoronoi',Vector=q,Scale=700),.35,.0004))
    F=[torno([(.0845,-.001),(.0845,.0025),(.082,.0045),(.0755,.0045),(.0745,.001)],_satin('aro',(.020,.020,.021),.34,.3),n=96),
       torno([(.0755,.0005)]+[(.0755-.0115*i/14,.0005+.0062*math.sin(math.pi*i/14)) for i in range(15)]+[(.0632,-.001)],k,n=96),
       torno([(.0640,.0005),(.0625,-.0015),(.045,-.0135),(.030,-.0235),(.0265,-.0255)],cone,n=96),torno([(.0290,-.0245),(.024,-.0165),(.016,-.0118),(.008,-.0098),(0,-.0094)],_m('calota monitor',lambda:mat('calota',(.030,.030,.031),.36)),n=72)]
    F+=[p for i in range(6) for p in parafuso((.0800*math.cos(i*math.pi/3+.52),.0800*math.sin(i*math.pi/3+.52),.0045),.0030)]
    P+=monta(F,mw=Matrix.Translation((0,-.020,zw))@FRENTE)
    guia=_satin('guia',(.026,.026,.028),.30,.15); F=[torno([(.0590,-.002),(.0590,.0020),(.0560,.0030),(.0500,.0010),(.040,-.0050),(.029,-.0110),(.0200,-.0148),(.0165,-.0155)],guia,n=96),torno([(.0168,-.0150),(.0150,-.0128),(.0145,-.0140)],k,n=64),torno([(.0140,-.0140),(.0125,-.0095),(.0095,-.0060),(.005,-.0040),(0,-.0034)],_m('domo',lambda:mat('domo',(.045,.043,.042),.50)),n=48)]
    F+=[p for i in range(4) for p in parafuso((.0530*math.cos(i*math.pi/2+.785),.0530*math.sin(i*math.pi/2+.785),.0022),.0022)]; P+=monta(F,mw=Matrix.Translation((0,-.020,zt))@FRENTE)
    P.append(bx((-.075,.012,z0+.010),(.075,.02,z0+.045),_m('fundo',lambda:mat('fundo',(.010,.010,.010),.8)),.001)); P+=led((.088,-.0202,z0+.026),(.55,.80,1.0),True,.0016,FRENTE,3)
    monta(P,(0,-d/2,0))
    fe=_satin('ferro base',(.022,.022,.024),.40,.5); P+=[bx((-.165,-.19,.010),(.165,.19,.022),fe,.004),bx((-.115,-.135,.846),(.115,.135,.856),fe,.003),cyl((0,0,.022),(0,0,.846),.0300,fe,n=64),torno([(.046,.022),(.046,.028),(.040,.034),(.031,.036)],fe,n=64),torno([(.031,.832),(.040,.834),(.046,.840),(.046,.846)],fe,n=64)]
    for a in (-1,1):
        for b in (-1,1): P+=[cyl((a*.140,b*.165,0),(a*.140,b*.165,.011),.016,k,n=32),torno([(.0085,0),(.0085,.004),(.006,.005),(0,.005)],cromo(),(a*.140,b*.165,.022),24),cyl((a*.090,b*.110,.856),(a*.090,b*.110,.868),.014,k,n=32)]
    return P
def orelha(s,z,m):
    ol=_suave([(-.0100,.0180),(-.0050,.0285),(.0060,.0335),(.0185,.0305),(.0265,.0205),(.0280,.0070),(.0235,-.0070),(.0155,-.0190),(.0085,-.0285),(.0005,-.0330),(-.0065,-.0290),(-.0090,-.0200),(-.0100,-.0110),(-.0125,-.0020),(-.0120,.0080)],8); n=len(ol); c=(.0005,-.0030); NR=30; V=[];F=[]
    gs=lambda x,q:math.exp(-(x/q)**2); al=math.radians(27)
    for j in range(NR+7):
        r=min(1,j/NR)
        for i,(a,b) in enumerate(ol):
            u,v=c[0]+(a-c[0])*r,c[1]+(b-c[1])*r; ang=math.atan2(b-c[1],a-c[0]); tras=.5+.5*math.cos(ang-.5); lob=1/(1+math.exp((v+.0185)/.0022)); frente=max(0,math.cos(ang-math.pi-.15))**3
            h=.004+.0075*r*(1-frente)+.0050*gs(r-.905,.075)*(1-lob)*(1-.55*frente)-.0042*gs(r-.735,.095)*tras*(1-lob)+.0062*gs(r-.555-.05*math.sin(ang*1.0),.095)*tras**.7*(1-lob)-.0115*gs(r-.10,.31)*(1-.35*lob)+.0065*gs(r-.60,.17)*frente*gs(v+.004,.0085)+.0030*lob*gs(r-.55,.4)
            if j>NR: k=(j-NR)/6; h=h*(1-k)-.0035*math.sin(math.pi*k*.5)-.004*k; u=u-(a-c[0])*.10*k; v=v-(b-c[1])*.06*k
            V.append((s*(.0715+u*math.sin(al)+h*math.cos(al)),.006+u*math.cos(al)-h*math.sin(al),z+v+u*.10))
    for j in range(NR+6):
        for i in range(n): q=[j*n+i,j*n+(i+1)%n,(j+1)*n+(i+1)%n,(j+1)*n+i]; F.append(q if s<0 else q[::-1])
    o=malha('orelha',V,F,m,True); return o
def head():
    e=1.20; corpo=_satin('uretano cinza',(.150,.154,.160),.62,.8); sil=_m('silicone',lambda:mat('silicone',(.215,.208,.203),.50)); G(sil).out(Subsurface_Weight=.12,Subsurface_Scale=.004); k=preto(); P=[]
    b=[ball((0,.008,e+.046),1,corpo,64,(.0820,.1040,.1010)),ball((0,-.028,e-.008),1,corpo,64,(.0665,.0690,.1010)),ball((0,-.047,e-.066),1,corpo,48,(.0450,.0470,.0430)),ball((0,-.088,e-.018),1,corpo,32,(.0125,.0230,.0270)),ball((0,-.076,e+.024),1,corpo,32,(.0480,.0220,.0130)),ball((0,-.078,e-.056),1,corpo,32,(.0240,.0200,.0110)),cyl((0,.018,e-.010),(0,.024,e-.165),.0590,corpo,.0650,64)]
    b.append(aneis([superelipse(a,q,z,2.4,96,0,.022) for a,q,z in _cat(((.056,.054,e-.096),(.070,.064,e-.122),(.104,.075,e-.141),(.148,.085,e-.158),(.182,.092,e-.180),(.198,.095,e-.212),(.201,.095,e-.250),(.196,.093,e-.285)),6)],corpo))
    o=join(b); q=o.modifiers.new('r','REMESH'); q.mode='VOXEL'; q.voxel_size=.0032; q.use_smooth_shade=True; q=o.modifiers.new('s','SMOOTH'); q.factor=.5; q.iterations=16; P.append(o)
    P+=[orelha(s,e,sil) for s in (-1,1)]
    P+=[aneis([superelipse(a,q,z,2.4,96,0,.022) for a,q,z in ((.176,.077,e-.299),(.188,.086,e-.297),(.1925,.0885,e-.285),(.1925,.0885,e-.279))],k),cyl((0,.006,e-.316),(0,.006,e-.297),.044,k,n=48,bv=.003)]
    P+=[cyl((0,0,.862),(0,0,.888),.0190,cromo(),n=48,bv=.002),cyl((0,0,.825),(0,0,.864),.0150,k,n=32,bv=.002),cyl((0,0,.05),(0,0,.888),.0105,_satin('preto tubo',(.030,.030,.032),.45,.1),n=48)]+base_redonda(0,.155); return P
def voice():
    P=[]; k=_satin('niquel escuro',(.23,.23,.235),.27,.1,1); c=_satin('champanhe',(.80,.70,.55),.27,.15,1); y0=.09; zc=1.42; te=_m('tela latao',lambda:mat('tela',(.62,.60,.55),.30,1)); r=.0262
    P+=base_redonda(y0,.150)+[cyl((0,y0,.05),(0,y0,1.17),.0115,k,n=48),cyl((0,y0,1.17),(0,y0,1.215),.0175,k,n=40,bv=.002),cyl((0,y0,1.21),(0,y0,1.40),.0078,cromo(),n=32)]
    P+=[torno([(0,-.052),(.017,-.052),(.0215,-.048),(r,-.030),(r,.046),(r*1.045,.0465),(r*1.045,.0525),(r*.98,.053)],c,(0,0,zc+.02),72)]
    # grade: aros e fios de verdade sobre um miolo escuro com a cápsula dourada
    f=lambda t:(r*(1 if t<.62 else math.sqrt(max(0,1-((t-.62)/.38)**2.4))),.076*t); z1=zc+.073
    P.append(torno([(f(t/24)[0]*.90,f(t/24)[1]) for t in range(24)],_m('espuma',lambda:mat('espuma',(.055,.050,.043),.9)),(0,0,z1),48))
    for i in range(1,27): t=i/27; q,z=f(t); P.append(tubo([(q*math.cos(a*math.pi/16),q*math.sin(a*math.pi/16),z1+z) for a in range(32)],.00042,te,True,res=4))
    for i in range(72): a=i*math.pi/36; P.append(tubo([(f(t/18)[0]*math.cos(a+t*.01),f(t/18)[0]*math.sin(a+t*.01),z1+f(t/18)[1]) for t in range(18)],.00042,te,res=4))
    P+=[torno([(r*1.03,.000),(r*1.05,.003),(r*1.0,.006)],c,(0,0,z1),72),cyl((0,-.0262,zc+.036),(0,-.0268,zc+.036),.0045,_m('selo',lambda:mat('selo',(.45,.30,.10),.25,1)),n=32)]
    # aranha
    R1=.054; zz=(zc-.018,zc+.044)
    for z in zz: P.append(tubo([(R1*math.cos(a*math.pi/20),R1*math.sin(a*math.pi/20),z) for a in range(40)],.0034,k,True,res=10))
    for i in range(4): a=i*math.pi/2+.785; P.append(cyl((R1*math.cos(a),R1*math.sin(a),zz[0]),(R1*math.cos(a),R1*math.sin(a),zz[1]),.0034,k,n=16))
    P+=[torno([(r+.0002,-.006),(r+.0035,-.006),(r+.0035,.006),(r+.0002,.006)],k,(0,0,zc+q),64) for q in (-.010,.036)]
    el=_m('elastico',lambda:mat('elastico',(.020,.020,.021),.8))
    for z,z2 in ((zz[0],zc-.010),(zz[1],zc+.036)):
        for i in range(8): a=i*math.pi/4; P+=[cyl((R1*math.cos(a+s*.18),R1*math.sin(a+s*.18),z),((r+.003)*math.cos(a),(r+.003)*math.sin(a),z2),.0013,el,n=8) for s in (-1,1)]
    P+=[bx((-.007,R1-.002,zc-.022),(.007,R1+.008,zc+.048),k,.002),bx((-.010,R1+.006,zc-.012),(.010,y0+.008,zc+.012),k,.003),cyl((-.024,y0-.006,zc),(.024,y0-.006,zc),.0085,k,n=32,bv=.002),ball((.031,y0-.006,zc),.011,k,20,(.8,1,1)),cyl((0,y0,1.39),(0,y0,zc-.008),.0125,k,n=32,bv=.002)]
    # filtro anti-pop de nylon com pescoço de ganso
    ny=bpy.data.materials.new('nylon'); ny.use_nodes=True; g=G(ny); g.n.remove(g.b); w=g('TexVoronoi',Vector=g.co(),Scale=900); g.t.links.new(g('MixShader',I0=g.range(w,.1,.6,.62,.36),I1=g('BsdfTransparent'),I2=g('AddShader',I0=g('BsdfDiffuse',Color=(.045,.045,.048)),I1=g('BsdfTranslucent',Color=(.07,.07,.075)))),g.n['Material Output'].inputs[0])
    yp,zp,rp=-.105,zc+.105,.078; F=[torno([(rp-.004,-.0045),(rp+.0025,-.0045),(rp+.0035,0),(rp+.0025,.0045),(rp-.004,.0045)],cromo(),n=96),cyl((0,0,-.0018),(0,0,-.0014),rp-.003,ny,n=72),cyl((0,0,.0014),(0,0,.0018),rp-.003,ny,n=72)]; P+=monta(F,mw=Matrix.Translation((0,yp,zp))@FRENTE)
    P+=[cyl((0,yp,zp-rp-.018),(0,yp,zp-rp),.0050,k,n=20),tubo([(0,yp,zp-rp-.014),(0,yp+.002,zp-rp-.070),(.004,yp+.055,zp-rp-.150),(.010,y0-.045,zp-rp-.165),(.016,y0-.010,zp-rp-.150)],.0042,_satin('ganso',(.028,.028,.030),.36,.2),res=12),bx((-.012,y0-.014,1.275),(.022,y0+.014,1.305),k,.004)]
    P.append(tubo([(0,.004,zc-.034),(0,.010,zc-.110),(.004,.050,zc-.185),(.014,y0-.012,zc-.250),(.0155,y0-.004,1.10),(.0155,y0-.004,.9),(.0155,y0-.004,.3),(.0155,y0-.004,.10),(.020,y0-.02,.050),(.05,y0-.08,.036),(.13,y0-.10,.012),(.20,y0-.02,.005),(.16,y0+.13,.005),(.02,y0+.19,.005)],.0032,_m('cabo',lambda:mat('cabo',(.013,.013,.014),.42)),res=10)); P.append(cyl((0,.004,zc-.066),(0,.002,zc-.030),.0092,c,n=32,bv=.001)); return P
def _cat(ps,n):
    out=[]
    for i in range(len(ps)-1):
        a,b,c,d=(Vector(ps[max(0,min(len(ps)-1,i+j-1))]) for j in range(4))
        for q in range(n): t=q/n; out.append(tuple(.5*((2*b)+(-a+c)*t+(2*a-5*b+4*c-d)*t*t+(-a+3*b-3*c+d)*t**3)))
    return out+[tuple(ps[-1])]
def cadeira(x,y,rot):
    k=_satin('tubo cadeira',(.020,.020,.022),.33,.2); c=_m('couro preto',lambda:mat('couro',(.016,.014,.013),.42)); g=G(c); g.out(Normal=g.bump(g('TexVoronoi',Vector=g.co(),Scale=330),.25,.0007)); P=[soft((-.225,-.215,.425),(.225,.205,.480),c,.25),soft((-.205,.215,.66),(.205,.255,.90),c,.30,(-.14,0,0))]
    for s in (-1,1): P+=[tubo([(s*.205,-.235,.008),(s*.205,-.200,.415),(s*.205,.10,.422),(s*.205,.205,.430),(s*.205,.225,.60),(s*.198,.275,.88)],.0115,k,res=12),tubo([(s*.205,.300,.008),(s*.205,.195,.415)],.0115,k,res=12)]+[cyl((s*.205,q,0),(s*.205,q,.02),.015,borracha(),n=20) for q in (-.236,.301)]
    P+=[cyl((-.205,-.19,.405),(.205,-.19,.405),.009,k,n=16),cyl((-.205,.17,.405),(.205,.17,.405),.009,k,n=16)]; return monta(P,(x,y,0),rot)
def cello():
    base=.17; incl=math.radians(9); D=.112; P=[]; va=dict(rough=.17,coat=.9); tp=wood('abeto',(.25,.075,.018),(.46,.17,.040),scale=3.2,axis=2,**va); fd=wood('bordo',(.17,.045,.012),(.36,.115,.028),scale=2.2,axis=0,**va); eb=_m('ebano',lambda:mat('ebano',(.011,.010,.010),.24,coat=.3)); br=_m('cavalete',lambda:mat('cavalete',(.52,.34,.16),.5)); c=cromo()
    low=_cat([(0,.0),(.006,.055),(.022,.115),(.055,.168),(.105,.205),(.165,.219),(.225,.211),(.275,.192),(.305,.186),(.318,.189)],10); mid=_cat([(.320,.187),(.328,.166),(.350,.136),(.385,.119),(.425,.117),(.460,.127),(.482,.146),(.492,.163)],10); up=_cat([(.494,.165),(.505,.160),(.540,.166),(.590,.1725),(.640,.166),(.690,.143),(.725,.105),(.745,.062),(.754,.022),(.756,.0)],10); O=low+mid+up
    Z=[p[0] for p in O]; Wd=[p[1] for p in O]; w=lambda z: float(np.interp(z,Z,Wd))
    def alto(x,z,A=.027): q=w(z)+1e-6; u=min(1,abs(x)/q); return A*min(1,(q/.112))**.8*max(0,(.5+.5*math.cos(math.pi*min(1,u*1.05)))**.85)*min(1,4.5*z+.15)*min(1,4.5*(.756-z)+.15)
    def tampa(s,m,A):
        nu=44; V=[];F=[]
        for z,q in O:
            for i in range(nu+1): u=-1+2*i/nu; u=math.copysign(abs(u)**.85,u); x=u*(q+.004); V.append((x,s*(D/2+.0035+alto(x*q/(q+.004),z,A)),z))
        for j in range(len(O)-1):
            for i in range(nu): f=[j*(nu+1)+i,j*(nu+1)+i+1,(j+1)*(nu+1)+i+1,(j+1)*(nu+1)+i]; F.append(f if s<0 else f[::-1])
        return malha('tampa',V,F,m,True)
    P+=[tampa(-1,tp,.027),tampa(1,fd,.024)]
    for s in (-1,1):
        P.append(malha('faixa',[(s*q,y,z) for z,q in O for y in (-D/2-.001,D/2+.001)],[(2*j,2*j+1,2*j+3,2*j+2) if s<0 else (2*j+2,2*j+3,2*j+1,2*j) for j in range(len(O)-1)],fd,True))
        for t,m in ((-1,tp),(1,fd)): P.append(tubo([(s*(q+.0042),t*(D/2+.0018),z) for z,q in O[::2]+[O[-1]]],.0024,m,smooth=False,res=6))
        P.append(tubo([(s*max(0,q-.006),-(D/2+.0036+alto(max(0,q-.006),z)),z) for z,q in O[4:-4:2]],.00055,eb,smooth=False,res=4))
        # efes
        fp=_cat([(.0455,.428),(.0500,.4355),(.0570,.4320),(.0590,.418),(.0600,.396),(.0665,.370),(.0745,.344),(.0770,.322),(.0800,.309),(.0868,.3065),(.0905,.3130)],8); n=len(fp); L=[]
        for i,(x,z) in enumerate(fp):
            a,b=fp[max(0,i-1)],fp[min(n-1,i+1)]; t=Vector((b[0]-a[0],b[1]-a[1])).normalized(); q=.0018+.0034*math.sin(math.pi*i/(n-1))**1.6; L.append([(x-t.y*q,z+t.x*q),(x+t.y*q,z-t.x*q)])
        pt=lambda x,z:(s*x,-(D/2+.0042+alto(x,z)),z); vv=_m('vao',lambda:mat('vao',(.006,.003,.002),.9)); P.append(malha('efe',[pt(*p) for l in L for p in l],[(2*i,2*i+1,2*i+3,2*i+2) for i in range(n-1)],vv))
        for x,z,r in ((.0475,.4265,.0056),(.0880,.3150,.0070)): P.append(malha('olho',[pt(x+r*math.cos(a*math.pi/12),z+r*math.sin(a*math.pi/12)) for a in range(24)],[tuple(range(24))],vv))
    # espelho, braço, cravelhal, voluta
    zn,ze=1.036,.452; yf=lambda z:-(.079+(zn-z)/(zn-ze)*.058); fb=lambda z:.0155+(zn-z)/(zn-ze)*.0155
    def esp(u,v): z=ze+(zn-ze)*v; a=math.pi*(1.0*u); q=fb(z); return (-q*math.cos(a),yf(z)+.012-.018*math.sin(a)**.55,z)
    P.append(grid(esp,20,40,eb)); P.append(malha('ponta',[esp(i/20,0) for i in range(21)],[tuple(range(21))],eb)); P.append(grid(lambda u,v:((lambda z,a,q:(q*math.cos(a),yf(z)+.012+(.017+.012*max(0,.12-v)/.12*3)*math.sin(a)**.7,z))(.750+(zn-.750)*v,math.pi*u,fb(.750+(zn-.750)*v)*.98)),20,30,fd))
    P.append(bx((-.016,-.082,zn-.002),(.016,-.060,zn+.005),eb,.001))
    P.append(aneis([[(a,b-.066+.03*t*t,zn+.004+.118*t) for a,b,_ in superelipse(.0165-.005*t,.0165-.002*t,0,4,40)] for t in [i/14 for i in range(15)]],fd)); P.append(bx((-.0085,-.092,zn+.010),(.0085,-.060,zn+.105),vv,.003))
    V=[];F=[];n=90
    for i in range(n+1):
        t=i/n*2.45*2*math.pi; q=.0335*math.exp(-.155*t); hw=.0120+.0105*min(1,t/(2*math.pi*1.9))**1.3; r2=q*.60; cy,cz=-.066,zn+.150; a=-math.pi*.5+.9+t
        for x,rr_ in ((-hw,q),(-hw*.75,q*1.035),(0,q*.985),(hw*.75,q*1.035),(hw,q),(hw,r2),(-hw,r2)): V.append((x,cy+rr_*math.cos(a)*1.0,cz+rr_*math.sin(a)))
    for i in range(n):
        for j in range(7): F.append((i*7+j,i*7+(j+1)%7,(i+1)*7+(j+1)%7,(i+1)*7+j))
    P.append(malha('voluta',V,F,fd,True)); P.append(cyl((-.0235,-.066,zn+.150),(.0235,-.066,zn+.150),.0062,fd,n=32,bv=.002))
    for i,(z,s) in enumerate(((zn+.026,1),(zn+.046,-1),(zn+.066,1),(zn+.086,-1))): P+=[cyl((-s*.020,-.074,z),(s*.040,-.074,z),.0050,eb,.0062,24),cyl((s*.038,-.074,z),(s*.046,-.074,z),.0085,eb,.006,24,.002),bx((s*.046 if s>0 else -.078,-.0785,z-.0135),(.078 if s>0 else -.046,-.0695,z+.0135),eb,.0042)]
    # cavalete, cordas, estandarte, espigão
    zb=.368; yb=-(D/2+.003+alto(0,zb)); yt=-.158; pe=yb+.004; ol=[(-.046,0),(-.030,0),(-.026,.012),(-.012,.018),(0,.019),(.012,.018),(.026,.012),(.030,0),(.046,0),(.043,.012),(.034,.024),(.036,.036),(.033,.050),(.024,.0665),(.010,.0715),(-.010,.0715),(-.024,.0665),(-.033,.050),(-.036,.036),(-.034,.024),(-.043,.012)]; k_=(yb-yt)/.0715
    o=plate([(a,b*k_) for a,b in ol],[ring(0,.040*k_,.0055,20),ring(-.019,.036*k_,.0045,16),ring(.019,.036*k_,.0045,16)],.0060,br,bv=.0008); o.rotation_euler=(math.pi,0,0); o.matrix_world=Matrix.Translation((0,pe-.004,zb))@Matrix.Rotation(math.pi/2,4,'X')@Matrix.Rotation(0,4,'Z'); o.matrix_world=Matrix.Translation((0,pe-.004,zb))@Matrix(((1,0,0,0),(0,-1,0,0),(0,0,-1,0),(0,0,0,1))); P.append(o)
    st=_m('corda',lambda:mat('corda',(.55,.54,.52),.28,1))
    for i in range(4): x=-.0205+i*.01367; dy=.0045*(abs(i-1.5)/1.5)**2; xn=-.0105+i*.007; P+=[cyl((x,yt+dy-.0008,zb),(xn,-.0845,zn+.002),.00095-.00012*i,st,n=8),cyl((x,yt+dy-.0008,zb),(x*.92,-.1235,.232),.00095-.00012*i,st,n=8),cyl((xn,-.0845,zn+.002),(xn*.6,-.074,zn+.026+.02*i),.0007,st,n=6)]
    P.append(aneis([[(a,b+y,z) for a,b,_ in superelipse(q,.0048,0,3,40)] for z,q,y in ((.022,.0115,-.0720),(.030,.0150,-.0755),(.10,.0195,-.0920),(.18,.0265,-.1110),(.225,.0315,-.1215),(.236,.0310,-.1235),(.241,.0270,-.1240))],eb))
    for i in range(4): x=(-.0205+i*.01367)*.92; P+=[cyl((x,-.120,.206),(x,-.138,.210),.0036,c,n=20,bv=.0006)]
    P+=[bx((-.02,-.0665,-.004),(.02,-.054,.010),eb,.002),cyl((0,0,-.022),(0,0,.004),.016,eb,.019,32,.003),cyl((0,0,-.10),(0,0,-.015),.005,c,n=20)]
    monta(P,mw=Matrix.Translation((-.27,-.03,base))@Matrix.Rotation(-incl,4,'X'))
    # suporte de chão
    k=_satin('tubo suporte',(.018,.018,.020),.36,.2); f=_m('espuma preta',lambda:mat('espuma preta',(.020,.020,.021),.9)); x0=-.27; S=[]
    for s in (-1,1): S+=[tubo([(x0,.17,.10),(x0+s*.13,.06,.045),(x0+s*.25,-.13,.012)],.011,k,res=10),cyl((x0+s*.25,-.13,0),(x0+s*.25,-.13,.026),.015,borracha(),n=20),tubo([(x0,.150,.36),(x0+s*.13,.13,.34),(x0+s*.185,.02,.325),(x0+s*.215,-.055,.335)],.0085,k,res=10),tubo([(x0+s*.193,.005,.327),(x0+s*.225,-.085,.345),(x0+s*.226,-.105,.372)],.014,f,res=10)]
    S+=[tubo([(x0,.17,.10),(x0,.26,.04),(x0,.33,.012)],.011,k,res=10),cyl((x0,.33,0),(x0,.33,.026),.015,borracha(),n=20),cyl((x0,.172,.07),(x0,.215,.98),.0115,k,n=24),tubo([(x0-.050,.06,1.0),(x0-.045,.14,.985),(x0,.212,.975),(x0+.045,.14,.985),(x0+.050,.06,1.0)],.010,f,res=10)]; P+=S
    P+=cadeira(.33,.10,math.radians(-14))
    # arco pousado na cadeira
    pb=wood('pernambuco',(.12,.035,.012),(.26,.085,.028),.25,6,0,.6); A=[tubo([(-.35,0,.012),(-.12,0,.0065),(.10,0,.004),(.28,0,.0065),(.352,0,.0120)],.0040,pb,res=10),bx((-.352,-.0062,-.016),(-.300,.0062,.006),eb,.002),cyl((-.375,0,.010),(-.352,0,.012),.0048,c,n=24),bx((.342,-.0045,-.012),(.356,.0045,.014),pb,.002),bx((-.302,-.0055,-.0150),(.343,.0055,-.0142),_m('crina',lambda:mat('crina',(.72,.68,.58),.6)),0)]
    P+=monta(A,mw=Matrix.Translation((.375,.03,.503))@Matrix.Rotation(math.radians(38),4,'Z')); return P
def modelo(k):
    if k in globals(): return globals()[k]()
    import instrumentos as I; return I.OBJETOS[k]()

# ---- captura ----
def _pontos():
    bpy.context.view_layer.update(); dg=bpy.context.evaluated_depsgraph_get(); Q=[]
    for i in dg.object_instances:
        o=i.object
        if o.type not in ('MESH','CURVE','FONT') or o.name.startswith('_'): continue
        me=o.to_mesh(); n=len(me.vertices)
        if n: a=np.empty(n*3,np.float32); me.vertices.foreach_get('co',a); a=a.reshape(-1,3)[::max(1,n//4000)]; M=np.array(i.matrix_world); Q.append(a@M[:3,:3].T+M[:3,3])
        o.to_mesh_clear()
    return np.concatenate(Q)
def _enche(c,a):
    # estica a cor para fora do objeto, do borrão largo para o fino
    o=c/np.maximum(a,1e-3); f=np.zeros_like(c)+(c.sum((0,1))/max(a.sum(),1))
    for s in (60,24,9,3.5,1.4):
        wb=blur(a,s); cb=blur(c,s)/np.maximum(wb,1e-4); k=np.clip(wb*6,0,1); f=f*(1-k)+cb*k
    k=np.clip((a-.5)*2.5,0,1); return np.maximum(o*k+f*(1-k),0)
def captura(key,spp,esc=1.0):
    H,D,ang,som,tub=OBJ[key]; R.start(5); sc=R.sc; modelo(key); Q=_pontos(); dir_=lambda t:math.radians(t-180) if key=='head' else math.radians(-t)
    X=[];Z=[]
    for t in ang:
        a=-dir_(t); c,s=math.cos(a),math.sin(a); x=Q[:,0]*c-Q[:,1]*s; y=Q[:,0]*s+Q[:,1]*c; k=D/(D+y); X+=[(x*k).min(),(x*k).max()]; zz=1.6+(Q[:,2]-1.6)*k; Z+=[zz.min(),zz.max()]
    mg=.10+.035*D; hx=float(max(-min(X),max(X))+mg); z0,z1=float(min(Z)-.055*D/4-.02),float(max(Z)+.02); ppm=H/(z1-z0); Wp=int(math.ceil(2*hx*ppm/2))*2; hx=Wp/ppm/2
    # rig: câmera e luzes giram; o objeto fica parado (a árvore de raios é reaproveitada)
    E=bpy.data.objects.new('_rig',None); sc.collection.objects.link(E); cd=bpy.data.cameras.new('c'); cam=bpy.data.objects.new('_c',cd); sc.collection.objects.link(cam); sc.camera=cam; cam.location=(0,-D,1.6); cam.rotation_euler=(math.pi/2,0,0); cam.parent=E
    cd.sensor_fit='HORIZONTAL'; cd.sensor_width=36; cd.lens=36*D/(2*hx); cd.shift_x=0; cd.shift_y=((z0+z1)/2-1.6)/(2*hx); cd.clip_start=.05
    vl=sc.view_layers[0]; [vl.lightgroups.add(name=n) for n in ('amb','esq','dir')]; q=D/4; alvo=Vector((0,0,.8 if D==4 else .7))
    for n,s in (('esq',-1),('dir',1)): p=Vector((s*2.7*q,-2.7*q,.8+2.6*q)); o=area(p,alvo,1.7*q,1.7*q,math.pi**2*(p-alvo).length**2,(1,1,1)); o.name='_'+n; o.lightgroup=n; o.parent=E
    w=bpy.data.worlds.new('w'); sc.world=w; w.lightgroup='amb'; w.use_nodes=True; g=G(w.node_tree); s=g.n.new('ShaderNodeSeparateXYZ'); g.t.links.new(g('TexCoord','Generated'),s.inputs[0]); bg=g.n['Background']; lk=g.ramp(g.range(s.outputs[2],-1,1),(0,.35),(.5,.75),(.62,.92),(.80,1.0),(1,1.2)); g.t.links.new(lk,bg.inputs[0])
    fl=mat('_chao',(.30,.30,.30),.9); piso=malha('_piso',[(-30,-30,-.001),(30,-30,-.001),(30,30,-.001),(-30,30,-.001)],[(0,1,2,3)],fl); piso.visible_camera=False
    r=sc.render; r.engine='CYCLES'; c=sc.cycles; c.samples=spp; c.use_adaptive_sampling=True; c.adaptive_threshold=.02; c.adaptive_min_samples=min(16,spp); c.use_denoising=False; c.max_bounces=7; c.diffuse_bounces=3; c.glossy_bounces=4; c.transmission_bounces=7; c.transparent_max_bounces=12; c.sample_clamp_indirect=5; c.caustics_reflective=False; c.caustics_refractive=False; c.film_transparent_glass=True
    r.film_transparent=True; r.resolution_x=int(Wp*esc); r.resolution_y=int(H*esc); r.threads_mode='FIXED'; r.threads=int(os.environ.get('SALA_THREADS',3)); r.use_persistent_data=True; vl.cycles.denoising_store_passes=True
    tmp=os.path.join(os.environ.get('SALA_TMP','/tmp'),'obj-'+key); os.makedirs(tmp,exist_ok=True)
    ng=bpy.data.node_groups.new('o','CompositorNodeTree'); sc.compositing_node_group=ng; N=ng.nodes; K=ng.links; rl=N.new('CompositorNodeRLayers'); f=N.new('CompositorNodeOutputFile'); f.directory=tmp+'/'; f.file_name='q_'; f.format.media_type='IMAGE'; f.format.file_format='OPEN_EXR'; f.format.color_depth='32'
    for n in ('amb','esq','dir'):
        d=N.new('CompositorNodeDenoise'); K.new(rl.outputs['Combined_'+n],d.inputs['Image']); K.new(rl.outputs['Denoising Albedo'],d.inputs['Albedo']); K.new(rl.outputs['Denoising Normal'],d.inputs['Normal']); f.file_output_items.new('RGBA',n); K.new(d.outputs[0],f.inputs[n])
    f.file_output_items.new('FLOAT','alfa'); K.new(rl.outputs['Alpha'],f.inputs['alfa'])
    def roda(t):
        for x in os.listdir(tmp):
            if x.startswith('q_'): os.remove(os.path.join(tmp,x))
        E.rotation_euler=(0,0,dir_(t)); bpy.ops.render.render(); return {x[2:].split('.')[0].rstrip('0123456789').rstrip('_'):_exr_(os.path.join(tmp,x)) for x in os.listdir(tmp) if x.startswith('q_')}
    t0=time.time(); A=[roda(t) for t in ang]
    # sombra: o objeto some para a câmera e o chão branco mostra quanto do céu uniforme ele tapa
    for o in sc.objects:
        if o.type in ('MESH','CURVE','FONT'): o.visible_camera=(o is piso)
        if o.type=='LIGHT': o.hide_render=True
    G(fl).out(Base_Color=(.8,.8,.8)); g.t.links.remove(bg.inputs[0].links[0]); bg.inputs[0].default_value=(1,1,1,1); c.diffuse_bounces=0; c.max_bounces=0 if key!='voice' else 1; c.samples=min(spp,24); r.resolution_x=int(Wp*min(esc,.5)); r.resolution_y=int(H*min(esc,.5))
    B=[roda(t)['amb'][...,0] for t in ang]; dt=time.time()-t0
    cols=[];mk=[]
    yy,xx=np.mgrid[0:H,0:Wp]; borda=np.clip(np.minimum(np.minimum(xx,Wp-1-xx),np.minimum(yy,H-1-yy))/(.03*H),0,1); borda=borda*borda*(3-2*borda)
    for a,b in zip(A,B):
        al=a['alfa'][...,:1]; al=np.clip(_sz(al,Wp,H),0,1); L=[]
        for n in ('amb','esq','dir'): c_=_enche(np.maximum(_sz(a[n],Wp,H),0),al); c_=np.where(c_>.8,.8+.2*(1-np.exp(-(c_-.8)/.2)),c_); L.append(np.where(c_<.0031308,c_*12.92,1.055*np.maximum(c_,1e-9)**(1/2.4)-.055))
        cols.append(np.concatenate(L,0)); hz=(z1-(1.6-1.6*D/(D+3.5)))*ppm; so=np.clip(1-_sz(b[...,None],Wp,H)[...,0]/.8,0,1); so=np.clip((so-.035)/.965,0,1)*borda*np.clip((yy-hz)/(.04*H),0,1); mk.append(np.stack([al[...,0],so,np.zeros_like(so)],-1))
    at=np.concatenate(cols,1); ma=np.concatenate(mk,1); os.makedirs(OUT,exist_ok=True)
    (np.clip(at,0,1)*255+.5).astype(np.uint8).tofile(tmp+'/a.raw'); (ma*255+.5).astype(np.uint8).tofile(tmp+'/m.raw')
    subprocess.run(['python3','-c','import sys\nfrom PIL import Image\nt,o,w,h=sys.argv[1],sys.argv[2],int(sys.argv[3]),int(sys.argv[4])\nImage.frombytes("RGB",(w,h*3),open(t+"/a.raw","rb").read()).save(o+".jpg",quality=84,optimize=True)\nm=Image.frombytes("RGB",(w,h),open(t+"/m.raw","rb").read()); m=m.point([0 if i<3 else i for i in range(256)]*3); m.save(o+"-m.png",optimize=True)',tmp,os.path.join(OUT,key),str(at.shape[1]),str(H)],check=True)
    py=lambda z,y=0:(z1-(1.6+(z-1.6)*D/(D+y)))*ppm
    info=dict(key=key,frames=len(ang),width=Wp,height=H,perMetre=round(ppm,2),anchorX=Wp/2,anchorY=round(py(0),2),firstAngle=ang[0],stepAngle=ang[1]-ang[0],sourceHeight=som,tubeTop=round(py(tub[0]),1) if tub else 0,tubeBottom=round(py(tub[1]),1) if tub else 0,distance=D)
    p=os.path.join(OUT,'objetos.json'); J=json.load(open(p)) if os.path.exists(p) else {}; J[key]=info; J={k:J[k] for k in OBJ if k in J}; t=json.dumps(J,indent=1); open(p,'w').write(t+'\n'); cabecalho(J); print('OBJETO',key,'%.0f s'%dt,at.shape[1],'x',H*3,info,flush=True)
def _exr_(p): return R._exr(p)
def _sz(a,w,h):
    # redimensiona por interpolação linear
    H,W=a.shape[:2]
    if (W,H)==(w,h): return a
    y=np.clip((np.arange(h)+.5)*H/h-.5,0,H-1); x=np.clip((np.arange(w)+.5)*W/w-.5,0,W-1); y0=np.floor(y).astype(int); x0=np.floor(x).astype(int); y1=np.minimum(y0+1,H-1); x1=np.minimum(x0+1,W-1); fy=(y-y0)[:,None,None]; fx=(x-x0)[None,:,None]
    return (a[y0][:,x0]*(1-fx)+a[y0][:,x1]*fx)*(1-fy)+(a[y1][:,x0]*(1-fx)+a[y1][:,x1]*fx)*fy
def cabecalho(J):
    fl=lambda v:('%.3f'%v).rstrip('0')+('f' if ('%.3f'%v).rstrip('0')[-1]!='.' else '0f')
    L=['    { "%s", %d, %d, %d, %s },'%(i['key'],i['frames'],i['width'],i['height'],', '.join(fl(float(i[k])) for k in ('perMetre','anchorX','anchorY','firstAngle','stepAngle','sourceHeight','tubeTop','tubeBottom','distance'))) for i in J.values()]
    open(os.path.join(ROOT,'plugins/Sala/SpriteInfo.h'),'w').write('''#pragma once

// Gerado por tools/cenarios/objetos.py; não editar à mão.
// Cada atlas (assets/objetos/<key>.jpg) tem 3 linhas de luz (ambiente, esquerda, direita) e um quadro por coluna.
// A máscara (<key>-m.png) tem 1 linha: R = cobertura do objeto, G = sombra no chão.
// Câmera a 1,6 m de altura, olhar horizontal. Giro 0 = de frente (head: de costas); positivo = frente para a direita.
namespace sala
{
struct SpriteInfo
{
    const char* key;
    int frames, width, height;   // quadros e tamanho de cada um, em px
    float perMetre;              // px por metro no plano do centro do objeto
    float anchorX, anchorY;      // px, ponto do chão no centro do objeto
    float firstAngle, stepAngle; // graus
    float sourceHeight;          // m, de onde sai o som (head: altura dos ouvidos)
    float tubeTop, tubeBottom;   // px, trecho reto do tubo que pode ser esticado (0, 0 = não esticar)
    float distance;              // m, da câmera ao centro
};

inline constexpr SpriteInfo spriteInfos[] {
'''+'\n'.join(L)+'''
};
} // namespace sala
''')
if __name__=='__main__':
    a=sys.argv[1:]; fin=a[0]=='final'
    for k in (a[1:] or list(OBJ)): captura(k,160 if fin else 16 if a[0]=='prova' else 6,.5 if a[0]=='rascunho' else 1.0)
