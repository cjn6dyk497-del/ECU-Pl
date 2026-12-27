# Instrumentos de perto (Blender/Cycles): bateria, piano de cauda, violão no suporte com banqueta, combo valvulado com guitarra apoiada.
# Tudo procedural e nosso, em metros. Uma função por objeto; devolve um Empty com as peças penduradas: origem no chão, no centro, frente para -Y.
# Uso: import instrumentos as I; I.drums(at=(x,y,0),rot=.1). As peças ficam separadas porque pratos, peles e verniz usam a coordenada de cada uma.
import sys; sys.dont_write_bytecode=True
import equipamentos as E
from equipamentos import *
from rlib import _m,_suave
import rlib as R

def conjunto(P,at=(0,0,0),rot=0,nome='conjunto'):
    e=bpy.data.objects.new(nome,None); R.sc.collection.objects.link(e)
    for o in P:
        if o.parent is None: o.parent=e
    e.location=at; e.rotation_euler=(0,0,rot); return e
def _ao(ce,ax): return Matrix.Translation(ce)@Vector(ax).normalized().to_track_quat('Z','Y').to_matrix().to_4x4()
def _curva(P,n=8):
    # Catmull-Rom aberto
    P=[Vector(p) for p in P]; Q=[P[0]*2-P[1]]+P+[P[-1]*2-P[-2]]; out=[]
    for i in range(1,len(Q)-2):
        a,b,c,d=Q[i-1:i+3]
        for q in range(n): t=q/n; out.append(tuple(.5*((2*b)+(c-a)*t+(2*a-5*b+4*c-d)*t*t+(3*b-a-3*c+d)*t**3)))
    return out+[tuple(P[-1])]
def _recuo(P,e,fechado=True):
    # contorno recuado e metros para dentro (sentido do contorno tanto faz)
    n=len(P); A=sum(P[i][0]*P[(i+1)%n][1]-P[(i+1)%n][0]*P[i][1] for i in range(n)); s=1 if A>0 else -1; out=[]
    for i in range(n):
        a=Vector(P[i-1] if i or fechado else P[0]); b=Vector(P[(i+1)%n] if i<n-1 or fechado else P[-1]); d=(b-a).normalized(); out.append((P[i][0]-s*d.y*e,P[i][1]+s*d.x*e))
    return out

# ---- materiais ----
def _raio(g,kind='Object'):
    v=g.co(kind) if kind=='Object' else g('VectorMath',operation='SCALE',I0=g('VectorMath',operation='SUBTRACT',I0=g.co('Generated'),I1=(.5,.5,.5)),Scale=2)
    x,y=g('SeparateXYZ',0,Vector=v),g('SeparateXYZ',1,Vector=v); return g.math('SQRT',g.math('ADD',g.math('MULTIPLY',x,x),g.math('MULTIPLY',y,y)))
def bronze():
    # prato torneado: sulcos finos, marcas de martelo, brilho em leque, oxidação e dedos
    def mk():
        m=mat('bronze prato',(.80,.55,.24),.26,1); g=G(m); P=g.co(); r=_raio(g); s=g('TexNoise',Vector=g('CombineXYZ',X=r),Scale=420,Detail=2); fx=g('TexNoise',Vector=g('CombineXYZ',X=r),Scale=38,Detail=2); u=g('TexNoise',Vector=E._rnd(g),Scale=9,Detail=8,Distortion=.8)
        c=g.mix(1,(.93,.66,.31,1),g.ramp(fx,(.35,(.72,.66,.58)),(.62,(1.05,1.03,1.0))),'MULTIPLY'); c=g.mix(g.range(u,.52,.75,0,.45),c,(.48,.29,.12,1))
        g.out(Base_Color=c,Roughness=g.math('ADD',g.range(u,.3,.7,.17,.40),g.range(s,.3,.7,-.04,.05)),Anisotropic=.72,Tangent=g('Tangent',direction_type='RADIAL',axis='Z'),Normal=g.bump(s,.30,.0007,g.bump(g('TexVoronoi',Vector=P,Scale=44,feature='SMOOTH_F1'),.16,.0022))); return m
    return _m('bronze prato',mk)
def pele(col=(.80,.78,.72),gasto=1.0):
    # pele porosa: miolo cinza das baquetas, borda limpa, riscos curtos
    def mk():
        m=mat('pele porosa',col,.58); g=G(m); r=_raio(g,'Generated'); P=E._rnd(g); n=g('TexNoise',Vector=P,Scale=16,Detail=9,Distortion=.6); q=g.math('ADD',r,g.math('MULTIPLY',g.math('SUBTRACT',n,.5),.75))
        k=g.math('MULTIPLY',g.range(q,.70,.12),.62*gasto); ri=g('TexNoise',Vector=g('Mapping',Vector=P,Scale=(26,190,1),Rotation=(0,0,.5)),Scale=1,Detail=3); k=g.math('ADD',k,g.math('MULTIPLY',g.math('MULTIPLY',g.range(ri,.60,.72),g.range(r,.8,.3)),.40*gasto),clamp=True)
        g.out(Base_Color=g.mix(k,(*col,1),(.20,.19,.175,1)),Roughness=g.range(n,.3,.7,.48,.70),Normal=g.bump(g('TexNoise',Vector=P,Scale=700,Detail=2),.25,.0003),Subsurface_Weight=.08); return m
    return _m('pele%s%s'%(col,gasto),mk)
def casco_lacado(c1,c2):
    # casco de bordo tingido e envernizado: veio dando a volta no tambor, figura atravessada
    def mk():
        m=mat('casco',c2,.20,coat=1); g=G(m); P=g.co(); x,y,z=[g('SeparateXYZ',i,Vector=P) for i in range(3)]; a=g.math('ARCTAN2',y,x); o=g.math('MULTIPLY',g('ObjectInfo',5),31)
        v=g('TexNoise',Vector=g('CombineXYZ',X=g.math('MULTIPLY',a,1.3),Y=g.math('MULTIPLY',z,55),Z=o),Scale=1,Detail=9,Distortion=1.1); f=g('TexNoise',Vector=g('CombineXYZ',X=g.math('MULTIPLY',a,17),Y=g.math('MULTIPLY',z,5),Z=o),Scale=1,Detail=3,Distortion=.7)
        c=g.mix(.55,g.ramp(v,(.32,c1),(.68,c2)),g.ramp(f,(.34,.45),(.64,1.35)),'MULTIPLY'); g.out(Base_Color=c,Coat_Roughness=.045,Roughness=.30,Specular_IOR_Level=.4); return m
    return _m('casco%s%s'%(c1,c2),mk)
def laca():
    # laca preta de piano: espelho com poeira leve e marcas de pano
    def mk():
        m=mat('laca piano',(.0045,.0045,.005),.06,coat=1); g=G(m); u=g('TexNoise',Vector=g.co(),Scale=4.5,Detail=9,Distortion=1.0); g.out(Roughness=g.range(u,.35,.75,.045,.17),Coat_Roughness=g.range(u,.42,.75,.012,.075)); return m
    return _m('laca piano',mk)
def abeto(c1=(.60,.34,.13),c2=(.80,.53,.25)):
    # tampo de abeto: veio reto e fino no comprimento, mais fechado no meio, verniz envelhecido
    def mk():
        m=mat('abeto',c2,.24,coat=.8); g=G(m); P=g.co(); x,z=g('SeparateXYZ',0,Vector=P),g('SeparateXYZ',2,Vector=P); w=g('TexNoise',Vector=P,Scale=3.0,Detail=2); xx=g.math('ADD',g.math('ABSOLUTE',x),g.math('MULTIPLY',w,.010))
        v=g('TexNoise',Vector=g('CombineXYZ',X=g.math('MULTIPLY',xx,430),Y=g.math('MULTIPLY',z,2.2)),Scale=1,Detail=3); l=g('TexNoise',Vector=g('CombineXYZ',X=g.math('MULTIPLY',xx,46),Y=g.math('MULTIPLY',z,1.0)),Scale=1,Detail=3); sd=g('TexNoise',Vector=g('Mapping',Vector=P,Scale=(24,24,95)),Scale=1,Detail=4)
        c=g.mix(1,g.ramp(v,(.32,c1),(.60,c2)),g.ramp(l,(.3,.80),(.7,1.10)),'MULTIPLY'); c=g.mix(.35,c,g.ramp(sd,(.35,.82),(.7,1.14)),'MULTIPLY'); g.out(Base_Color=c,Coat_Roughness=.07,Normal=g.bump(v,.05,.0004)); return m
    return _m('abeto%s'%(c1,),mk)
def explosao(claro=(.86,.40,.07),meio=(.42,.045,.012),fora=(.020,.008,.006)):
    # verniz explosão: âmbar no miolo, vermelho, quase preto na borda; bordo figurado por baixo
    def mk():
        m=mat('explosao',claro,.18,coat=1); g=G(m); P=g.co(); x,z=g('SeparateXYZ',0,Vector=P),g('SeparateXYZ',2,Vector=P)
        el=lambda cz,a,b:g.math('SQRT',g.math('ADD',g.math('POWER',g.math('ABSOLUTE',g.math('DIVIDE',x,a)),2),g.math('POWER',g.math('ABSOLUTE',g.math('DIVIDE',g.math('SUBTRACT',z,cz),b)),2)))
        t=g('Math',operation='SMOOTH_MIN',I0=el(.115,.168,.123),I1=el(.290,.150,.150),I2=.25); v=g('TexNoise',Vector=g('Mapping',Vector=P,Scale=(60,1,3)),Scale=1,Detail=8,Distortion=1); f=g('TexNoise',Vector=g('Mapping',Vector=P,Scale=(5,1,75),Rotation=(0,.12,0)),Scale=1,Detail=3,Distortion=.8)
        c=g.ramp(t,(.40,claro),(.70,meio),(.93,fora)); c=g.mix(.5,c,g.ramp(f,(.34,.55),(.64,1.30)),'MULTIPLY'); g.out(Base_Color=g.mix(.35,c,g.ramp(v,(.3,.6),(.65,1.1)),'MULTIPLY'),Coat_Roughness=.03,Roughness=.28); return m
    return _m('explosao%s'%(claro,),mk)
def tweed():
    # tecido listrado em diagonal com goma-laca, encardido e gasto nas quinas
    def mk():
        m=mat('tweed',(.55,.36,.14),.55,coat=.18); g=G(m); P=E._rnd(g); x,y,z=[g('SeparateXYZ',i,Vector=g.co()) for i in range(3)]; d=g.math('ADD',g.math('ADD',x,y),z); e=g.math('SUBTRACT',g.math('ADD',x,y),z)
        d2=g.math('ADD',g.math('DIVIDE',d,.0060),g.math('MULTIPLY',g.math('FLOOR',g.math('DIVIDE',e,.0011)),.5)); fr=g.math('FRACT',d2); fi=g('TexNoise',Vector=P,Scale=900,Detail=2)
        c=g.ramp(fr,(0,(.17,.075,.028)),(.20,(.66,.45,.19)),(.55,(.76,.57,.30)),(.80,(.60,.38,.14)),interp='CONSTANT'); u=g('TexNoise',Vector=P,Scale=5,Detail=9,Distortion=.6); c=g.mix(.55,c,g.ramp(fi,(.3,.55),(.7,1.25)),'MULTIPLY'); c=g.mix(1,c,g.ramp(u,(.30,(.52,.42,.30)),(.62,(1.0,.96,.90))),'MULTIPLY')
        k=g.range(g.math('ADD',g.math('MULTIPLY',E._quina(g,.005),2.4),g('TexNoise',Vector=P,Scale=48,Detail=7)),.85,1.15,0,.7); g.out(Base_Color=g.mix(k,c,(.21,.115,.045,1)),Roughness=g.range(u,.3,.7,.42,.66),Coat_Roughness=.35,Normal=g.bump(g.math('ADD',g.math('SINE',g.math('MULTIPLY',d2,2*math.pi)),fi),.40,.0006)); return m
    return _m('tweed',mk)
def niquel(): return _m('niquel',lambda:_uso(mat('niquel',(.70,.67,.61),.20,1),.13,.34))
def _uso(m,a,b,esc=22):
    g=G(m); g.out(Roughness=g.range(g('TexNoise',Vector=E._rnd(g),Scale=esc,Detail=8,Distortion=.7),.32,.72,a,b)); return m
def ferragem(): return _m('ferragem',lambda:_uso(mat('ferragem',(.74,.74,.76),.16,1),.09,.30,14))
def osso(): return _m('osso claro',lambda:mat('osso claro',(.74,.68,.55),.34,coat=.3))
def jacaranda(axis=2): return _m('jacaranda%d'%axis,lambda:wood('jacaranda',(.035,.012,.007),(.17,.068,.030),.24,3.0,axis,.8))
def ebano(axis=2): return _m('ebano%d'%axis,lambda:wood('ebano',(.010,.007,.006),(.050,.030,.020),.36,4,axis,.1))
def escala_seca(axis=2): return _m('escala seca%d'%axis,lambda:wood('escala seca',(.035,.014,.008),(.13,.055,.028),.46,3.4,axis,0))
def mogno(axis=2): return _m('mogno%d'%axis,lambda:wood('mogno',(.13,.044,.018),(.30,.125,.055),.24,3.2,axis,.7))
def feltro(c=(.10,.10,.105)): return _m('feltro%s'%(c,),lambda:fabric('feltro',c,900))
def tartaruga():
    def mk():
        m=mat('tartaruga',(.10,.03,.01),.12,coat=1); g=G(m); g.out(Base_Color=g.ramp(g('TexNoise',Vector=g.co(),Scale=48,Detail=3,Distortion=1.6),(.38,(.012,.005,.003)),(.52,(.12,.030,.008)),(.68,(.42,.15,.035)))); return m
    return _m('tartaruga',mk)

# ---- bateria ----
def _borboleta(p,ax,m):
    return monta([cyl((0,0,0),(0,0,.012),.0065,m,n=16)]+[bx((s*.004,-.0018,.003),(s*.019,.0018,.017),m,.0015) for s in (-1,1)],mw=_ao(p,ax))
def _pe3(x,y,h,r=.30,foot=.34,g=None):
    # tripé de ferragem: três seções de tubo com travas, pernas duplas com tirante e ponteira de borracha
    m=ferragem(); b=E.borracha(); a0=random.random()*2 if g is None else g; P=[]; z=[.06,min(.52,h*.55),h*.80,h]; rr_=(.0145,.0115,.0090)
    for i in range(3):
        P.append(cyl((x,y,z[i]-(.03 if i else 0)),(x,y,z[i+1]),rr_[i],m,n=24))
        if i<2: P+=[cyl((x,y,z[i+1]-.022),(x,y,z[i+1]+.010),rr_[i]+.006,m,n=24,bv=.002)]+_borboleta((x+.016,y,z[i+1]-.004),(1,0,0),m)
    P+=[cyl((x,y,foot-.018),(x,y,foot+.018),.022,m,n=24,bv=.003),cyl((x,y,.085),(x,y,.115),.021,m,n=24,bv=.003)]
    for i in range(3):
        a=a0+i*2.0944; u=Vector((math.cos(a),math.sin(a),0)); v=Vector((-u.y,u.x,0)); c=Vector((x,y,0)); q=c+u*r+Vector((0,0,.012)); t=c+u*.020+Vector((0,0,foot)); md=t.lerp(q,.52); lo=c+u*.020+Vector((0,0,.10))
        for s in (-.0085,.0085): P+=[cyl(t+v*s,q+v*s,.0042,m,n=10),cyl(lo+v*s*.6,md+v*s*.6,.0034,m,n=8)]
        P+=[cyl(q-u*.03+Vector((0,0,.016)),q+u*.012-Vector((0,0,.0045)),.0125,b,n=16,bv=.003),cyl(md-v*.012,md+v*.012,.004,m,n=10)]
    return P
def _tambor(ce,ax,r,d,casco,n=8,bumbo=False,frente=None,metal=False,pele2=False):
    # corpo, duas peles, aros, canoas e tirantes; no quadro local a pele batedeira é +Z
    m=ferragem(); M=_ao(ce,ax); S=[]; F=[]; hd=d/2; e=.007
    pr=[(r,-hd),(r,hd),(r-e,hd),(r-e,-hd),(r,-hd)] if not metal else [(r,-hd),(r,-.010),(r+.004,-.006),(r+.004,.006),(r,.010),(r,hd),(r-.003,hd),(r-.003,-hd)]
    S.append(torno(pr,casco,n=128)); aro=.040 if bumbo else .0
    for s in (-1,1):
        z=s*(hd+.002); f=frente if (bumbo and s<0) else pele((.80,.78,.72),1.0 if s>0 else .15)
        if bumbo and s<0: S.append(plate(ring(0,0,r+.002,96),[ring(.115,-.120,.058,48)],.0008,f,(0,0,z),'xy')); F.append(tubo([(a,b,z-.0008) for a,b in ring(.115,-.120,.0595,40)],.0032,preto(),True))
        else: S.append(cyl((0,0,z-s*.004),(0,0,z),r+.001,f,n=96,bv=.0015))
        if bumbo:
            q=torno([(r+.002,0),(r+.013,.002),(r+.014,.006),(r+.014,.036),(r+.012,.040),(r+.002,.040),(r+.001,.036),(r+.001,0)],casco,n=128); q.location=(0,0,(hd-.018) if s>0 else (-hd-.022)); S.append(q)
        else:
            q=torno([(r+.003,-.006),(r+.012,-.006),(r+.012,-.003),(r+.0055,-.001),(r+.0045,.014),(r+.0095,.016),(r+.0100,.018),(r+.0030,.018),(r+.0022,.013),(r+.0022,-.002)],m,n=128); 
            if s<0: q.rotation_euler=(math.pi,0,0)
            q.location=(0,0,z); F.append(q)
    for i in range(n):
        a=(i+.5)*2*math.pi/n; T=Matrix.Rotation(a,4,'Z'); Q=[]; ro=r+(.021 if bumbo else .0095); za=hd*.50 if d>.17 else .0
        for s in (-1,1):
            if za or s>0:
                h=.024 if za else hd*.46; Q+=[bx((r-.001,-.0105,s*za-h),(r+.003,.0105,s*za+h),m,.0012),bx((r+.002,-.0070,s*za-h*.86),(ro+.0065,.0070,s*za+h*.86),m,.0048,5)]
            Q.append(cyl((ro,0,s*(za+.012)),(ro,0,s*(hd+(.016 if not bumbo else .030))),.0028,m,n=10))
            if bumbo: Q+=[bx((r+.004,-.011,s*(hd+.0225)-.002),(r+.026,.011,s*(hd+.0225)+.002),m,.0015),bx((r+.0145,-.011,s*(hd-.004)-.020),(r+.017,.011,s*(hd-.004)+.026),m,.0012),cyl((ro,0,s*(hd+.024)),(ro,0,s*(hd+.040)),.0045,m,n=12),cyl((ro,-.022,s*(hd+.040)),(ro,.022,s*(hd+.040)),.0036,m,n=12)]
            else: Q+=[cyl((ro,0,s*(hd-.004)),(ro,0,s*(hd+.0008)),.0062,m,n=16),cyl((ro,0,s*(hd+.001)),(ro,0,s*(hd+.0035)),.0052,m,n=16),bx((ro-.0028,-.0028,min(s*(hd+.003),s*(hd+.013))),(ro+.0028,.0028,max(s*(hd+.003),s*(hd+.013))),m,.0004)]
        monta(Q,mw=T); F+=Q
    F+=monta([cyl((r-.002,0,0),(r+.0015,0,0),.0075,m,n=20,bv=.0006)],mw=Matrix.Rotation(.35,4,'Z'))
    f=join(F); return monta(S+[f],mw=M)
def _prato(x,y,z,r,nx,ny,sino=.22,alto=.062,flip=False):
    pr=[(.0058,.0),(.010,.0002)]; b=r*sino; hb=r*.080; pr=[(.0060,hb+alto*r),(b*.45,hb*.90+alto*r),(b*.85,hb*.38+alto*r),(b,alto*r)]+[(b+(r-b)*t,alto*r*(1-t**1.7)) for t in (.08,.2,.35,.5,.65,.8,.92,1)]; pr=pr+[(a,z_-.0011) for a,z_ in pr[::-1]]
    o=torno(pr,bronze(),n=160)
    if flip: o.scale=(1,1,-1); bpy.context.view_layer.update()
    monta([o],mw=_ao((x,y,z),(nx,ny,1))); return o
def _fixa(x,y,z,nx,ny,r,alto=.062):
    m=ferragem(); f=feltro((.16,.05,.045)); h=r*(.080+alto); return monta([cyl((0,0,h-.045),(0,0,h+.040),.0040,m,n=12),cyl((0,0,h-.020),(0,0,h-.004),.0165,f,n=24,bv=.003),cyl((0,0,h+.001),(0,0,h+.013),.0165,f,n=24,bv=.003),cyl((0,0,h-.026),(0,0,h-.020),.014,m,n=20,bv=.001),ball((0,0,h-.052),.0125,m,16)]+_borboleta((0,0,h+.015),(0,0,1),m),mw=_ao((x,y,z),(nx,ny,1)))
def drums(at=(0,0,0),rot=0,casco=((.075,.010,.008),(.30,.040,.024)),frente=(.78,.73,.62),tapete_=True):
    # bateria de cinco peças para destro (banco em +Y): bumbo de 22, tons 10 e 12, surdo 16, caixa 14 de metal, chimbal, dois ataques e condução
    m=ferragem(); w=casco_lacado(*casco); k=E.borracha(); S=[]; F=[]; fr=pele(frente,.0)
    S+=_tambor((0,-.28,.300),(0,1,0),.279,.42,w,10,True,fr)
    for s in (-1,1): F+=[cyl((s*.262,-.36,.21),(s*.40,-.50,.018),.0085,m,n=16),bx((s*.272-.016,-.385,.185),(s*.272+.016,-.325,.245),m,.005),cyl((s*.39,-.489,.030),(s*.408,-.507,.002),.013,k,n=16,bv=.003)]
    # tons no suporte duplo do bumbo
    F+=[bx((-.030,-.33,.578),(.030,-.25,.592),m,.004),cyl((0,-.29,.585),(0,-.29,.80),.0125,m,n=24),bx((-.034,-.312,.770),(.034,-.268,.812),m,.006)]
    for x,r,d,z in ((.185,.127,.185,.815),(-.185,.152,.205,.800)):
        ax=(-.05*(1 if x>0 else -1),.24,1); S+=_tambor((x,-.23,z),ax,r,d,w,6); s=1 if x>0 else -1; F+=[tubo([(s*.02,-.29,.80),(s*.045,-.285,.835),(s*(abs(x)-r-.012),-.255,.835)],.0065,m),bx((s*(abs(x)-r-.018)-.014,-.275,.79),(s*(abs(x)-r-.018)+.014,-.222,.862),m,.005)]
    # surdo com três pernas
    S+=_tambor((-.56,.30,.440),(.02,.05,1),.203,.39,w,8)
    for i in range(3):
        a=i*2.094+.62; c,s=math.cos(a),math.sin(a); q=lambda e,z:(-.56+e*c,.30+e*s,z); F+=[tubo([q(.226,.60),q(.226,.20),q(.240,.12),q(.243,.02)],.0050,m,smooth=False),cyl(q(.243,.030),q(.244,.002),.012,k,n=16,bv=.003),bx((-.018,-.012,-.026),(.018,.012,.026),m,.005)]; monta(F[-1:],mw=Matrix.Translation(q(.219,.44))@Matrix.Rotation(a,4,'Z')); F+=_borboleta(q(.237,.44),(c,s,0),m)
    # caixa de metal no suporte com três garras, esteira e automático
    S+=_tambor((.27,.36,.640),(-.03,.10,1),.178,.140,_m('casco metal',lambda:_uso(mat('casco metal',(.62,.60,.57),.22,1),.12,.30)),10,metal=True); F+=_pe3(.27,.37,.52,.25,.30,.5)
    for i in range(3): a=i*2.094+.2; c,s=math.cos(a),math.sin(a); F+=[cyl((.27,.37,.50),(.27+.190*c,.365+.190*s,.545),.0055,m,n=12),tubo([(.27+.186*c,.365+.186*s,.54),(.27+.200*c,.365+.200*s,.55),(.27+.198*c,.365+.198*s,.585)],.0095,k)]
    F+=[bx((.27+.172,.33,.60),(.27+.202,.375,.675),m,.004),cyl((.27+.198,.352,.66),(.27+.222,.352,.715),.0045,m,r2=.006,n=12)]
    # pratos
    for x,y,z,r,nx,ny,px,py in ((.60,-.10,1.24,.215,-.20,-.10,.74,.02),(-.36,-.20,1.30,.230,.16,-.14,-.52,-.12),(-.78,.10,1.03,.255,.24,-.06,-.92,.05)):
        S.append(_prato(x,y,z,r,nx,ny)); F+=_fixa(x,y,z,nx,ny,r); zc=z*.80; F+=_pe3(px,py,zc,.29,.36); b=Vector((px,py,zc)); t=Vector((x,y,z))-Vector((nx,ny,1)).normalized()*.022; u=(t-b).normalized(); F+=[cyl(b-u*.13,t,.0060,m,n=16),cyl(b-u*.17,b-u*.11,.017,m,n=20,bv=.004),cyl(b+Vector((-.016,0,0)),b+Vector((.016,0,0)),.017,m,n=20,bv=.003)]
    # chimbal
    hx,hy,hz=.66,.27,.90; S+=[_prato(hx,hy,hz+.010,.178,.0,.02),_prato(hx,hy,hz-.004,.178,0,0,flip=True)]; F+=_pe3(hx,hy,hz-.10,.25,.32,.9)+[cyl((hx,hy,hz-.12),(hx,hy,hz+.24),.0032,m,n=12),cyl((hx,hy,hz+.028),(hx,hy,hz+.052),.010,m,n=20,bv=.002),cyl((hx,hy,hz-.040),(hx,hy,hz-.024),.022,feltro(),n=24,bv=.002)]+_borboleta((hx+.010,hy,hz+.040),(1,0,0),m)
    for px,py in ((0,.02),(hx,hy+.10)): F+=[bx((px-.045,py-.02,.006),(px+.045,py+.27,.014),m,.003),monta([bx((-.040,0,0),(.040,.235,.007),m,.004)]+[bx((-.030,.03+i*.024,.007),(.030,.040+i*.024,.0095),k,.001) for i in range(8)],mw=Matrix.Translation((px,py+.03,.095))@Matrix.Rotation(-.30,4,'X')) and cyl((px,py+.03,.012),(px,py+.03,.10),.005,m,n=10)]
    F+=[cyl((s*.052,.03,.01),(s*.052,.03,.20),.0065,m,n=12) for s in (-1,1)]+[cyl((-.055,.03,.19),(.055,.03,.19),.0055,m,n=12),cyl((0,.03,.19),(0,-.035,.33),.0030,m,n=10),cyl((0,-.058,.345),(0,-.020,.335),.024,feltro((.55,.52,.46)),n=24,bv=.006)]
    # banco: assento redondo de couro com vivo
    cr=_m('couro banco',lambda:_uso(mat('couro banco',(.020,.017,.016),.40,coat=.1),.30,.55,30)); S.append(torno([(.0,.470),(.150,.470),(.166,.478),(.172,.500),(.170,.525),(.150,.545),(.105,.553),(.05,.551),(0,.549)],cr,(.03,.86,0),96)); F+=[tubo([(.03+a,.86+b,.482) for a,b in ring(0,0,.171,48)],.0035,k,True)]+_pe3(.03,.86,.475,.25,.27,.2)
    # baquetas na caixa e no surdo
    bq=_m('baqueta',lambda:wood('baqueta',(.52,.33,.15),(.74,.53,.29),.42,9,2,.2))
    for a,b in (((.20,.24,.722),(.40,.56,.715)),((.25,.22,.722),(.33,.60,.713))): S+=monta([torno([(0,0),(.0055,.003),(.0072,.012),(.0072,.30),(.0042,.375),(.0036,.383),(.0052,.390),(.0050,.399),(0,.404)],bq,n=20)],mw=_ao(a,Vector(b)-Vector(a)))
    S.append(join(F)); monta(S,(0,-.17,.012 if tapete_ else 0))
    if tapete_: S+=E.tapete(2.35,1.85,(0,0,0),0)
    return conjunto(S,at,rot,'drums')

# ---- piano de cauda ----
def piano(at=(0,0,0),rot=0,banqueta=True):
    # cauda de 2,1 m, laca preta, tampa aberta para -Y; teclado em -X. Dentro: tábua de abeto, chapa dourada, cordas, cravelhas e abafadores
    v=laca(); lt=latao(); k=E.borracha(); our=_m('chapa',lambda:_uso(mat('chapa',(.62,.40,.13),.38,.85),.28,.50)); S=[]; F=[]; B=[]
    X0=-.62; cont=_curva([(X0,.74),(-.2,.74),(.3,.74),(.72,.74),(.92,.725),(1.02,.64),(1.05,.50),(1.04,.36),(.98,.22),(.86,.09),(.70,-.03),(.52,-.16),(.34,-.31),(.17,-.47),(.0,-.61),(-.15,-.695),(-.30,-.733),(-.45,-.74),(X0,-.74)],8); den=_recuo(cont,.045,False); den[0]=(X0,den[0][1]); den[-1]=(X0,den[-1][1])
    F.append(plate(cont+den[::-1],[],.315,v,(0,0,.8225),'xy',.006)); S.append(plate(cont,[],.03,v,(0,0,.668),'xy',.004))
    braco=_curva([(X0+.004,.98),(-.70,.977),(-.775,.945),(-.85,.885),(-.94,.852),(-1.02,.838),(-1.052,.815),(-1.055,.77)],6)+[(-1.055,.665),(X0+.004,.665)]
    F+=[plate(braco,[],.045,v,(0,s*.7175,0),'xz',.005) for s in (-1,1)]+[bx((-1.045,-.70,.655),(-.55,.70,.697),v,.004),bx((-1.055,-.70,.655),(-1.030,.70,.735),v,.005)]+[bx((-1.028,min(s*.616,s*.696),.697),(-.84,max(s*.616,s*.696),.772),v,.005) for s in (-1,1)]
    F.append(plate(_curva([(-.868,.744),(-.866,.80),(-.850,.862),(-.812,.900),(-.765,.912)],6)+[(-.745,.912),(-.745,.744)],[],1.39,v,(0,0,0),'xz',.002)); F.append(bx((-.76,-.695,.900),(X0+.01,.695,.918),v,.003)); S.append(box((-.872,-.615,.735),(-.8665,.615,.7455),feltro((.30,.012,.014)),0))
    # 52 brancas e 36 pretas, graves em +Y
    br=_m('tecla branca',lambda:mat('tecla branca',(.78,.75,.67),.17,coat=.7)); pt=_m('tecla preta',lambda:mat('tecla preta',(.010,.010,.011),.24,coat=.3)); p=1.228/52
    for i in range(52):
        y=.614-(i+.5)*p; dz=random.uniform(-.0004,.0003); B.append(bx((-1.024,y-p/2+.0005,.712+dz),(-.868,y+p/2-.0005,.738+dz),br,.0014))
        if i<51 and i%7 in (0,2,3,5,6): yb=y-p/2; B.append(aneis([[(-.968,yb-.0062,.734),(-.868,yb-.0062,.734),(-.868,yb+.0062,.734),(-.968,yb+.0062,.734)],[(-.965,yb-.0058,.746),(-.868,yb-.0058,.746),(-.868,yb+.0058,.746),(-.965,yb+.0058,.746)],[(-.957,yb-.0046,.7505),(-.868,yb-.0046,.7505),(-.868,yb+.0046,.7505),(-.957,yb+.0046,.7505)]],pt,smooth=False))
    S.append(join(B))
    # dentro da caixa
    pts=[(x,y) for x,y in cont if y<.60 and x>.0-.62]; pts=sorted(pts[pts.index(max(pts,key=lambda q:q[0])):],key=lambda q:q[1]); ys=[q[1] for q in pts]; xs=[q[0] for q in pts]; xm=lambda y:float(np.interp(y,ys,xs)) if y>=-.70 else -.3
    S.append(plate(den,[],.008,_m('tabua',lambda:wood('tabua',(.55,.31,.12),(.78,.51,.24),.30,2.2,0,.6)),(0,0,.795),'xy')); lim=[(-.67,-.47),(-.44,-.22),(-.19,.06),(.09,.34),(.37,.62)]; furos=[]
    for a,b in lim:
        q=[a+(b-a)*i/8 for i in range(9)]; d=[(max(xm(y)-.19,-.27),y) for y in q]; furos.append([(-.30,a),*d,(-.30,b)])
    S.append(plate(_recuo(cont,.052,False),furos,.012,our,(0,0,.862),'xy',.003)); C=[]
    for y in (-.455,-.205,.075,.355): C.append(aneis([[(-.33,y-.013,.866),(xm(y)-.10,y-.013,.866),(xm(y)-.10,y+.013,.866),(-.33,y+.013,.866)],[(-.31,y-.007,.900),(xm(y)-.15,y-.007,.888),(xm(y)-.15,y+.007,.888),(-.31,y+.007,.900)]],our,smooth=False))
    ac=_m('aço corda',lambda:mat('aco corda',(.66,.66,.66),.25,1)); cb=_m('cobre corda',lambda:mat('cobre corda',(.66,.30,.14),.32,1)); pi=[]
    fio=lambda a,b,r,m:C.append(cyl(a,b,r,m,n=5))
    for i in range(136): y=-.655+i*.0078; fio((-.47-.02*(i%3),y,.892),(xm(y)-.115,y+.012,.880),.0009,ac)
    for i in range(26): t=i/25; fio((-.47,.665-.235*t,.908),(.86-.10*t,.46-.30*t,.900),.0024,cb)
    for i in range(170): y=-.665+i*.0079; pi.append((-.565+.028*(i%4),y))
    C+=[cyl((x,y,.862),(x,y,.905),.0034,ferragem(),n=6) for x,y in pi]; C+=[box((-.60,-.69,.858),(-.455,.69,.872),our,.002),box((-.45,-.66,.884),(-.435,.66,.890),feltro((.35,.02,.02)),0)]
    for i in range(66): y=-.42+i*.0162; C+=[box((-.262,y-.0045,.892),(-.222,y+.0045,.902),feltro((.72,.70,.64)),0),bx((-.258,y-.0035,.902),(-.226,y+.0035,.932),v,.001)]
    C.append(box((-.215,-.44,.918),(-.200,.66,.940),feltro((.30,.012,.014)),.002)); S.append(join(C))
    # estante de partitura com folhas
    pp=_m('partitura',lambda:_pauta()); F_=[bx((-.012,-.42,0),(0,.42,.235),v,.004),bx((-.045,-.40,-.004),(0,.40,.008),v,.003)]; pg=[grid(lambda a,b,s=s:(-.020-.010*math.sin(math.pi*a)**.7,s*(.004+a*.215),.009+b*.29),14,2,pp,True) for s in (-1,1)]; S+=monta([join(F_)]+pg,mw=Matrix.Translation((-.665,.03,.921))@Matrix.Rotation(.24,4,'Y'))
    # tampa: folha grande aberta, folha da frente dobrada por cima
    A=Matrix.Translation((0,.752,.988))@Matrix.Rotation(math.radians(-39),4,'X'); big=_recuo(cont,-.012,False); L=[plate([(x,y-.752) for x,y in big],[],.020,v,(0,0,.010),'xy',.004),plate(rect(X0,-1.500,X0+.43,-.004),[],.018,v,(0,0,.031),'xy',.004),cyl((X0-.004,-1.48,.020),(X0-.004,-.01,.020),.0045,lt,n=12)]; S+=monta(L,mw=A)
    F+=[cyl((-.18,-.680,.975),(-.12,.752-1.24*math.cos(math.radians(39)),.984+1.24*math.sin(math.radians(39))),.0085,v,n=20)]+[cyl((x,.757,.985),(x+.10,.757,.985),.006,lt,n=16) for x in (-.5,.1,.7)]
    # pernas, rodízios e lira
    for x,y in ((-.70,.585),(-.70,-.585),(.68,.38)):
        F+=[bx((x-.075,y-.075,.60),(x+.075,y+.075,.660),v,.006),aneis([[(x+a,y+b,z) for a,b in rr(q,q,q*.12,4)] for q,z in ((.112,.605),(.106,.56),(.078,.19),(.070,.150),(.086,.143),(.086,.118),(.060,.108))],v)]; S+=[cyl((x,y,.055),(x,y,.110),.026,lt,r2=.030,n=32,bv=.002)]+[cyl((x-.012,y+q-.009,.032),(x-.012,y+q+.009,.032),.032,lt,n=40,bv=.004) for q in (-.014,.014)]
    F+=[aneis([[(-.62+a,y+b,z) for a,b in rr(q,q*.8,.006,3)] for q,z in ((.06,.66),(.044,.60),(.040,.24),(.056,.16))],v) for y in (-.075,.075)]+[bx((-.715,-.165,.105),(-.545,.165,.168),v,.010),bx((-.66,-.13,.60),(-.58,.13,.66),v,.006)]
    for y in (-.072,0,.072): S+=[bx((-.755,y-.009,.080),(-.60,y+.009,.090),lt,.003),ball((-.775,y,.087),.030,lt,28,(1.15,.62,.24))]
    S+=[cyl((-.56,y,.13),(-.22,y*1.7,.66),.0055,lt,n=14) for y in (-.06,.06)]; S.append(join(F))
    if banqueta:
        co=_m('couro banqueta',lambda:_uso(mat('couro banqueta',(.014,.012,.012),.34,coat=.15),.26,.50,26)); bx_=-1.47
        def al(u,w):
            a,b=(u-.5)*2,(w-.5)*2; e=(1-abs(a)**8)*(1-abs(b)**10); q=abs(math.sin(math.pi*u*2))*abs(math.sin(math.pi*w*4)); return (bx_+a*.175,b*.370,.448+.052*max(e,0)**.4+.016*q**.45*max(e,0))
        S+=[grid(al,48,96,co)]; Q=[bx((bx_-.168,-.362,.375),(bx_+.168,.362,.450),v,.006)]+[aneis([[(bx_+sx*.140+a,sy*.330+b,z) for a,b in rr(q,q,.005,3)] for q,z in ((.050,.40),(.046,.34),(.030,.02),(.026,.004))],v) for sx in (-1,1) for sy in (-1,1)]+[cyl((bx_,s*.362,.412),(bx_,s*.392,.412),.006,lt,n=12) for s in (-1,1)]+[cyl((bx_,s*.385,.412),(bx_,s*.405,.412),.026,v,n=32,bv=.005) for s in (-1,1)]; S.append(join(Q))
    monta(S,(.31 if banqueta else 0,0,0)); return conjunto(S,at,rot,'piano')
def _pauta():
    m=mat('partitura',(.76,.73,.65),.75); g=G(m); v=g('TexCoord','Generated'); y,z=g('SeparateXYZ',1,Vector=v),g('SeparateXYZ',2,Vector=v); t=g.math('FRACT',g.math('MULTIPLY',z,9)); li=g.math('MULTIPLY',g.math('LESS_THAN',g.math('FRACT',g.math('MULTIPLY',t,8)),.16),g.math('MULTIPLY',g.math('GREATER_THAN',t,.25),g.math('LESS_THAN',t,.88))); no=g.math('MULTIPLY',g.math('GREATER_THAN',g('TexNoise',Vector=g('Mapping',Vector=v,Scale=(1,44,90)),Scale=1,Detail=0),.62),g.math('MULTIPLY',g.math('GREATER_THAN',t,.2),g.math('LESS_THAN',t,.92)))
    bo=g.math('MULTIPLY',g.math('MULTIPLY',g.math('GREATER_THAN',y,.07),g.math('LESS_THAN',y,.93)),g.math('MULTIPLY',g.math('GREATER_THAN',z,.06),g.math('LESS_THAN',z,.94))); g.out(Base_Color=g.mix(g.math('MULTIPLY',g.math('MAXIMUM',g.math('MULTIPLY',li,.55),no),g.math('MULTIPLY',bo,.85)),(.76,.73,.65,1),(.03,.03,.03,1))); return m

def _assa(P): return [join([o]) for o in P]     # chapa deitada vira malha em pé: o veio passa a seguir o quadro do instrumento

# ---- cordas dedilhadas: quadro local com z no braço, tampo em y=0, frente para -Y, fundo do corpo em z=0 ----
def _braco(zn,esc,zf,w1,w0,zj,m,mesc,ntr,alt=.006,base=0,salto=None):
    # escala, trastes, marcas e braço arredondado; zf = fim da escala, zj = onde encontra o corpo
    P=[plate([(-w1/2,zf),(w1/2,zf),(w0/2,zn),(-w0/2,zn)],[],alt,mesc,(0,base-alt/2,0),'xz',.0008)]; y=base-alt; wz=lambda z:w1+(w0-w1)*(z-zf)/(zn-zf); S=[]
    for i in range(1,ntr+1): z=zn-esc*(1-2**(-i/12)); S.append(cyl((-wz(z)/2+.0006,y+.0002,z),(wz(z)/2-.0006,y+.0002,z),.0011,niquel(),n=8))
    pm=_m('madreperola',lambda:mat('madreperola',(.78,.76,.70),.18,coat=1))
    for i in (3,5,7,9,12,15,17):
        z=zn-esc*(1-2**(-(i-.5)/12))
        for x in ((-.011,.011) if i==12 else (0,)): S.append(cyl((x,y-.0002,z),(x,y+.001,z),.0032,pm,n=20))
    S.append(bx((-w0/2,y-.0030,zn-.001),(w0/2,base+.004,zn+.0045),osso(),.0008)); L=[]
    for z,p in (salto or [(zj,.020)])+[(zn-.02,.0165),(zn+.012,.0155)]: L.append([(wz(z)/2*math.cos(math.pi*i/14),base-.001+p*math.sin(math.pi*i/14)**.85,z) for i in range(15)])
    return P+[join(S),aneis(L,m)]
def _cabeca(zn,ol,m,face,base=0,incl=14,botao=None,zt=(.042,.086,.130),xt=(.0205,.0215,.0215),bo=(.040,.041,.040),joia=True):
    # mão com três tarraxas de cada lado; devolve peças e os pontos onde as cordas enrolam
    M=Matrix.Translation((0,base-.004,zn))@Matrix.Rotation(math.radians(-incl),4,'X'); n=niquel(); T=[]; pt=[]; P=[plate(ol,[],.013,m,(0,.0085,0),'xz',.0015),plate(_recuo(ol,.0008),[],.0016,face,(0,.0012,0),'xz',.0004)]; botao=botao or osso()
    for j,(z,x,b) in enumerate(zip(zt,xt,bo)):
        for s in (-1,1):
            T+=monta([torno([(.0058,0),(.0058,.0014),(.0044,.0024),(.0040,.0026),(.0032,.0026),(.0031,.0150),(.0027,.0165),(0,.0168)],n,n=28)]+[torno([(.0033,q),(.0040,q+.0006),(.0033,q+.0012)],n,n=16) for q in (.0062,.0074,.0086)],mw=Matrix.Translation((s*x,.0004,z))@FRENTE)
            T+=[bx((min(s*(x-.007),s*(x+.010)),.014,z-.011),(max(s*(x-.007),s*(x+.010)),.024,z+.011),n,.003),cyl((s*x,.019,z-.004),(s*(b+.010),.019,z-.004),.0022,n,n=12),ball((s*(b+.0145),.019,z-.004),.0100,botao,24,(.72,.42,1))]
            pt.append((s,M@Vector((s*(x-.0032 if s>0 else x-.0032),-.0072,z))))
    if joia: P.append(plate([(0,-.013),(.0062,0),(0,.013),(-.0062,0)],[],.0006,_m('madreperola',lambda:mat('madreperola',(.78,.76,.70),.18,coat=1)),(0,.0003,max(z for x,z in ol)-.030),'xz'))
    monta(P+T,mw=M); return P+[join(T)],pt
def _cordas(zs,ys,zn,yn,ws,wn,pt,enrol=(.56,.40,.20)):
    b=_m('bordao',lambda:mat('bordao',enrol,.34,1)); a=_m('aço corda',lambda:mat('aco corda',(.66,.66,.66),.25,1)); C=[]; E_=sorted([p for s,p in pt if s<0],key=lambda p:p.z); D=sorted([p for s,p in pt if s>0],key=lambda p:p.z); al=E_+D[::-1]
    for i in range(6): r=(.00072,.00062,.00054,.00045,.00036,.00030)[i]; m=b if i<3 else a; q=Vector(((i/5-.5)*wn,yn,zn)); C+=[cyl(((i/5-.5)*ws,ys,zs),q,r,m,n=8),cyl(q,al[i],r,m,n=8)]
    return join(C)
def violao_corpo(tampo=None,corpo=None):
    # violão de cordas de aço: tampo de abeto com boca aberta, filetes, roseta, cavalete com pinos, escudo
    ab=tampo or abeto(); ja=corpo or jacaranda(); eb=ebano(); cr=osso(); h=[(.070,.003),(.130,.022),(.178,.070),(.197,.137),(.190,.203),(.164,.258),(.142,.302),(.138,.342),(.146,.387),(.147,.432),(.129,.470),(.085,.493),(.040,.4995)]
    ol=_suave([(0,0)]+h+[(0,.500)]+[(-a,b) for a,b in h[::-1]],8); dn=_recuo(ol,.004); D=.104; bo=.335; P=[plate(ol,[dn],D-.004,ja,(0,D/2,0),'xz'),plate(ol,[],.003,ja,(0,D-.0015,0),'xz',.0008),plate(ol,[ring(0,bo,.0500,64)],.0030,ab,(0,.0015,0),'xz',.0004),box((-.034,D-.0045,bo-.030),(.034,D-.0040,bo+.030),_m('etiqueta',lambda:mat('etiqueta',(.62,.55,.40),.8)),0)]
    linha=lambda q,y,r,m:tubo([(a,y,b) for a,b in q],r,m,True,False); F=[linha(_recuo(ol,.0006),.0012,.0022,cr),linha(_recuo(ol,.0006),D-.0012,.0022,cr)]+[linha(_recuo(ol,e),-.0002,.00055,eb if i%2==0 else cr) for i,e in enumerate((.0036,.0048,.0060))]
    F.append(plate(ring(0,bo,.0625,64),[ring(0,bo,.0560,64)],.0007,_m('roseta',lambda:_roseta()),(0,-.0001,0),'xz')); F+=[linha(ring(0,bo,r,64),-.0003,.0006,m) for r,m in ((.0545,eb),(.0557,cr),(.0628,cr),(.0640,eb))]
    zs=.213; F+=[plate(_suave([(-.077,.197),(-.040,.193),(0,.186),(.040,.193),(.077,.197),(.078,.213),(.074,.221),(.0,.223),(-.074,.221),(-.078,.213)],5),[],.0085,eb,(0,-.0040,0),'xz',.0025),bx((-.036,-.0125,zs-.0014),(.036,-.006,zs+.0014),cr,.0008)]+[q for i in range(6) for q in (ball(((i/5-.5)*.054,-.0095,.2005),.0030,cr,16),)]
    esc=[(.047,.383),(.060,.366),(.0665,.340),(.0665,.320),(.058,.296),(.043,.283),(.052,.262),(.078,.246),(.103,.250),(.114,.272),(.108,.305),(.096,.335),(.086,.368),(.070,.392)]; F.append(plate(_suave(esc,6),[],.0016,tartaruga(),(0,-.0006,0),'xz',.0006))
    F+=[cyl((0,D/2,.004),(0,D/2,-.012),.0045,cr,r2=.0065,n=20,bv=.001)]; zn=.8577; mg=mogno(); P+=_braco(zn,.645,.412,.0565,.0435,.500,mg,eb,20,salto=[(.497,.086),(.515,.070),(.535,.046),(.555,.028),(.580,.0195)])
    c,pt=_cabeca(zn,[(-.0220,.002),(.0220,.002),(.0290,.020),(.0335,.034),(.0360,.170),(.0300,.184),(.0130,.180),(0,.187),(-.0130,.180),(-.0300,.184),(-.0360,.170),(-.0335,.034),(-.0290,.020)],mg,ja); P+=c; P=_assa(P); P.append(_cordas(zs,-.0130,zn+.002,-.0092,.054,.0360,pt)); return P+_assa([F.pop(5)])+[join(F)]
def _roseta():
    m=mat('roseta',(.1,.05,.02),.3,coat=.6); g=G(m); x,z=g('SeparateXYZ',0,Vector=g.co()),g('SeparateXYZ',2,Vector=g.co()); a=g.math('ARCTAN2',g.math('SUBTRACT',z,.335),x); r=g.math('SQRT',g.math('ADD',g.math('POWER',g.math('ABSOLUTE',x),2),g.math('POWER',g.math('ABSOLUTE',g.math('SUBTRACT',z,.335)),2))); f=g.math('FRACT',g.math('ADD',g.math('MULTIPLY',a,14.0),g.math('MULTIPLY',g.math('ABSOLUTE',g.math('SUBTRACT',r,.0592)),160))); g.out(Base_Color=g.ramp(f,(0,(.030,.012,.007)),(.5,(.62,.42,.20)),interp='CONSTANT')); return m
def eletrica_corpo(verniz=None,escudo=False):
    # guitarra maciça de dois recortes, desenho nosso: dois captadores cobertos, ponte fixa, quatro botões
    w=verniz or explosao(); n=niquel(); eb=jacaranda(); cr=osso(); mg=mogno()
    ol=_suave([(0,0),(.075,.002),(.137,.033),(.163,.098),(.151,.163),(.127,.213),(.119,.255),(.131,.300),(.141,.342),(.124,.374),(.092,.368),(.066,.338),(.045,.320),(0,.317),(-.042,.322),(-.060,.348),(-.076,.396),(-.104,.428),(-.136,.411),(-.147,.350),(-.131,.288),(-.122,.240),(-.137,.180),(-.162,.110),(-.147,.040),(-.080,.003)],8)
    b=plate(_recuo(ol,.011),[],.042,w,(0,.021,0),'xz',.011); b.data.bevel_resolution=6; P=[b]; F=[]
    for z,h in ((.270,.0040),(.158,.0055)):
        F+=[bx((-.0450,-h+.0015,z-.0225),(.0450,.001,z+.0225),cr,.0025),bx((-.0345,-h-.0045,z-.0185),(.0345,0,z+.0185),n,.0030,4)]+[cyl((-.0245+i*.0098,-h-.0042,z+.009),(-.0245+i*.0098,-h-.0052,z+.009),.0024,ferragem(),n=16) for i in range(6)]+[cyl((s*.0400,-h+.002,z),(s*.0400,-h+.0005,z),.0018,n,n=12) for s in (-1,1)]
    zs=.115; F+=[bx((-.041,-.0145,zs-.0055),(.041,-.0070,zs+.0055),n,.0020)]+[cyl((s*.0365,.0,zs),(s*.0365,-.0085,zs),.0052,n,n=24,bv=.0008) for s in (-1,1)]+[bx((-.0275+i*.0104,-.0170,zs-.0042),(-.0245+i*.0104,-.0135,zs+.0042),ferragem(),.0004) for i in range(6)]
    F+=[bx((-.0490,-.0125,.0680),(.0490,-.0035,.0820),n,.0042,5)]+[cyl((s*.0410,.0,.075),(s*.0410,-.0140,.075),.0058,n,n=28,bv=.001) for s in (-1,1)]
    kn=[E.knob('copo',.0112,v,(x,0,z),FRENTE) for x,z,v in ((.092,.128,.7),(.130,.102,.6),(.082,.070,.8),(.116,.046,.5))]; F+=E.alavanca((-.088,0,.345),.6,FRENTE,1.35)+[cyl((-.088,-.0004,.345),(-.088,-.0012,.345),.0145,cr,n=36)]+[cyl((0,.021,.003),(0,.021,-.011),.0045,n,r2=.0070,n=20,bv=.001),cyl((.148,.021,.060),(.156,.021,.056),.0105,n,n=28,bv=.001)]
    zn=zs+.628; bs=-.0060; P+=_braco(zn,.628,.3015,.0560,.0430,.330,mg,escala_seca(),21,base=bs,salto=[(.318,.024),(.345,.024),(.372,.0195)]); c,pt=_cabeca(zn,[(-.0215,.002),(.0215,.002),(.0300,.022),(.0365,.040),(.0400,.150),(.0420,.172),(.0200,.166),(.0050,.178),(-.0160,.186),(-.0400,.176),(-.0385,.150),(-.0365,.040),(-.0300,.022)],mg,_m('face preta',lambda:mat('face preta',(.008,.008,.008),.12,coat=1)),bs,13,zt=(.046,.090,.134),bo=(.041,.042,.043)); P+=c
    P.append(_cordas(zs,-.0174,zn+.002,bs-.0092,.0520,.0355,pt,(.58,.57,.55))); return _assa(P)+kn+[join(F)]
def guitar(at=(0,0,0),rot=0,banco=True,**kw):
    # violão no suporte tubular, ao lado de uma banqueta de madeira
    k=_m('ferro suporte',lambda:_uso(mat('ferro suporte',(.020,.020,.022),.38),.30,.52)); es=_m('espuma',lambda:fabric('espuma',(.022,.022,.023),900)); gx=.24 if banco else 0; lean=math.radians(11); S=monta(violao_corpo(**kw),mw=Matrix.Translation((gx,-.075,.150))@Matrix.Rotation(-lean,4,'X')@Matrix.Rotation(.015,4,'Y')); F=[]; y0=.135
    F+=[cyl((gx,y0,.10),(gx,y0,.62),.0125,k,n=24),cyl((gx,y0,.60),(gx,y0,.925),.0095,k,n=24),cyl((gx,y0,.585),(gx,y0,.625),.018,k,n=24,bv=.003),cyl((gx,y0,.185),(gx,y0,.225),.020,k,n=24,bv=.003)]+_borboleta((gx+.018,y0,.605),(1,0,0),k)
    for s in (-1,1):
        F+=[tubo([(gx,y0,.205),(gx+s*.050,y0-.03,.180),(gx+s*.105,y0-.09,.135),(gx+s*.112,-.075,.130),(gx+s*.112,-.103,.134),(gx+s*.112,-.108,.182)],.0060,k),tubo([(gx+s*.109,.040,.1335),(gx+s*.112,-.075,.130),(gx+s*.112,-.103,.135),(gx+s*.112,-.108,.184)],.0125,es)]
        F+=[tubo([(gx,y0,.900),(gx+s*.040,y0-.004,.902),(gx+s*.047,y0-.030,.905),(gx+s*.047,y0-.078,.908)],.0050,k),tubo([(gx+s*.030,y0-.003,.902),(gx+s*.047,y0-.012,.904),(gx+s*.047,y0-.082,.908)],.0110,es)]
    for a in (-2.45,-.69,1.57): u=Vector((math.cos(a),math.sin(a),0)); c=Vector((gx,y0,0)); q=c+u*(.30 if a<0 else .20)+Vector((0,0,.014)); F+=[tubo([c+Vector((0,0,.205)),c+u*.06+Vector((0,0,.175)),q],.0075,k),cyl(q+u*-.02+Vector((0,0,.010)),q+u*.018-Vector((0,0,.003)),.0125,E.borracha(),n=16,bv=.003)]
    S.append(join(F))
    if banco:
        w=_m('carvalho',lambda:wood('carvalho',(.24,.125,.050),(.47,.28,.13),.42,3.4,0,.15)); wp=_m('carvalho perna',lambda:wood('carvalho perna',(.22,.11,.045),(.43,.25,.115),.42,3.4,2,.15)); x,y=-.29,.02; S.append(torno([(0,.606),(.120,.606),(.158,.612),(.168,.622),(.168,.634),(.160,.643),(.120,.641),(.05,.636),(0,.634)],w,(x,y,0),96)); q=lambda a,z:Vector((x+(.112+(.612-z)*.135)*math.cos(a),y+(.112+(.612-z)*.135)*math.sin(a),z))
        for i in range(4):
            a=i*math.pi/2+.5; p0,p1=q(a,0),q(a,.612); L=(p1-p0).length; S+=monta([torno([(0,0),(.0125,.001),(.0135,.01),(.0185,L*.42),(.0185,L*.52),(.0140,L*.97),(.0140,L)],wp,n=28)],mw=_ao(p0,p1-p0))
            for z in ((.20,.36) if i%2 else (.25,.41)): S+=monta([torno([(.0085,0),(.0115,.13),(.0085,.26)],wp,n=20,scale=(1,1,(q(a+math.pi/2,z)-q(a,z)).length/.26))],mw=_ao(q(a,z),q(a+math.pi/2,z)-q(a,z)))
    return conjunto(S,at,rot,'guitar')

# ---- combo com guitarra ----
COMBOS=dict(tweed=dict(casco=tweed,pano=((.115,.040,.022),(.21,.095,.040)),lista=((.52,.34,.13),.0168,.13),painel=('cromado',(.66,.66,.66)),tx=(.03,.02,.015),knob='ponteiro',vivo=(.34,.17,.06),metal=niquel,luz=(1,.06,.02),alca=(.16,.060,.022)),
 preto=dict(casco=lambda:E.tolex((.014,.013,.013)),pano=((.34,.33,.30),(.15,.145,.14)),lista=None,painel=('preto',(.018,.018,.019)),tx=(.76,.74,.68),knob='saia',vivo=(.60,.57,.50),metal=cromo,luz=(1,.06,.02),alca=(.02,.018,.018)),
 creme=dict(casco=lambda:E.tolex((.60,.51,.36)),pano=((.17,.030,.026),(.29,.075,.055)),lista=None,painel=('marrom',(.115,.070,.045)),tx=(.80,.72,.55),knob='creme',vivo=(.62,.47,.20),metal=latao,luz=(.9,.35,.05),alca=(.10,.038,.018)))
def combo(estilo='tweed',at=(0,0,0),rot=0,w=.66,h=.50,d=.26):
    c=COMBOS[estilo]; met=c['metal'](); t=E.tinta(c['tx']); z0=.018; pw=.022; P=E.gabinete(w,h-z0,d,z0,c['casco'](),pw,.020,.005); x1=w/2-pw; a,b=z0+pw,h-pw; pz=b-.082; fr=.006; kp,cp=c['painel']
    pm=E.escovado('painel'+kp,cp,.20) if kp=='cromado' else E.pintura(cp,0,.3,.34); P+=[bx((-x1,fr,pz),(x1,fr+.004,b),pm,.0008),box((-x1,fr+.004,pz-.012),(x1,d-.03,pz),preto(),0),bx((-x1,fr-.003,pz-.010),(x1,fr+.012,pz),c['casco'](),.002)]; g1=pz-.010
    P.append(plate(rect(-x1,a,x1,g1),[ring(s*.150,(a+g1)/2,.118,48) for s in (-1,1)],.014,_m('baffle',lambda:mat('baffle',(.016,.015,.015),.75)),(0,.034,0),'xz')); [P.extend(E.falante(s*.150,(a+g1)/2,.045,.125)) for s in (-1,1)]
    P+=[malha('pano',[(-x1,.014,a),(x1,.014,a),(x1,.014,g1),(-x1,.014,g1)],[(0,1,2,3)],E.trama(*c['pano'],.0021,.08,c['lista'])),tubo([(x,.0105,z) for x,z in ((-x1+.003,a+.003),(x1-.003,a+.003),(x1-.003,g1-.003),(-x1+.003,g1-.003))],.0034,E.tinta(c['vivo']),True,False)]
    y=fr-.0001; zc=(pz+b)/2+.006; L=lambda s,x,z,q=.0062:P.append(E.letra(s,(x,y,z),q,t,rot=(math.pi/2,0,0),esp=1.1))
    for i,(n,v) in enumerate((('VOLUME',.62),('TREBLE',.6),('MIDDLE',.5),('BASS',.45),('REVERB',.35),('SPEED',.3),('DEPTH',.4))): x=-.158+i*.054; P.append(E.knob(c['knob'],.0138,v,(x,fr,zc),FRENTE)); P+=E.escala((x,y,zc),.0138,t,FRENTE,11); L(n,x,zc-.0315)
    for x in (-.268,-.232): P+=[cyl((x,fr,zc),(x,fr-.004,zc),.0095,cromo(),n=6,smooth=False,bv=.0004),torno([(.0070,0),(.0070,.0075),(.0050,.0075),(.0048,.0)],cromo(),n=32)]; monta(P[-1:],mw=Matrix.Translation((x,fr,zc))@FRENTE)
    L('INPUT',-.250,zc-.0315); P+=E.alavanca((.262,fr,zc),0,FRENTE@Matrix.Rotation(math.pi/2,4,'Z'),1.3); L('POWER',.262,zc-.0315); lx=.222; q=[torno([(.0118,0),(.0118,.003),(.0100,.005),(.0086,.005)],met,n=40),ball((0,0,.0030),.0088,E.luzinha(c['luz'],8),24,(1,1,.62))]; P+=monta(q,mw=Matrix.Translation((lx,fr,zc))@FRENTE); L('ON',lx,zc-.0315)
    nz=g1-.036; nx=-x1+.082; P+=[bx((nx-.052,.004,nz-.014),(nx+.052,.012,nz+.014),met,.0025,4),E.letra('VÁLVULA',(nx,.0039,nz),.0165,E.tinta((.02,.012,.008)),E.F_NOME,(math.pi/2,0,0),esp=1.08)]
    P+=E.alca(.20,d,h,_m('couro%s'%estilo,lambda:_uso(mat('couro alca',c['alca'],.42,coat=.1),.32,.58,60)),met)+[E.cantoneira(sx*w/2,0,z0 if sz<0 else h,sx,sz,met,.026) for sx in (-1,1) for sz in (-1,1)]+[cyl((sx*(w/2-.06),yy,0),(sx*(w/2-.06),yy,z0+.002),.018,E.borracha(),r2=.021,n=28,bv=.002) for sx in (-1,1) for yy in (.045,d-.045)]
    o=join(P); o.location=at; o.rotation_euler=(0,0,rot); return o
def amp(at=(0,0,0),rot=0,estilo='tweed',verniz=None,guitarra=True,cabo=True):
    # combo valvulado de dois falantes com a guitarra apoiada na quina e o cabo enrolado no chão
    y0=-.045; h=.50; S=[combo(estilo,(-.02,y0,0))]; gx=.155
    if guitarra:
        th=math.radians(20.5); S+=monta(eletrica_corpo(verniz),mw=Matrix.Translation((gx,y0-.204,.0175))@Matrix.Rotation(.045,4,'Y')@Matrix.Rotation(-th,4,'X'))
        if cabo:
            m=E.cabo_tecido(); cx,cy=-.17,-.25; V=[(-.252-.02,y0+.000,.448),(-.272,y0-.034,.446),(-.285,y0-.060,.40),(-.300,y0-.075,.25),(-.305,y0-.085,.08),(-.290,y0-.12,.012)]
            for i in range(40): a=2.75+i*2*math.pi/13; r=.105+.010*math.sin(i*1.7)+.004*(i%3); V.append((cx+r*1.12*math.cos(a),cy+r*.80*math.sin(a),.0045+.0065*(i//13)))
            V+=[(cx+.10,cy-.09,.014),(.10,-.375,.0045),(.27,-.365,.0045),(.355,-.31,.010),(.345,-.255,.05),(gx+.168,y0-.200,.066)]; S.append(tubo(V,.0033,m)); S+=[cyl((-.272,y0+.004,.448),(-.272,y0-.030,.448),.0062,niquel(),n=20,bv=.001),cyl((gx+.156,y0-.206,.069),(gx+.186,y0-.212,.062),.0062,niquel(),n=20,bv=.001)]
    monta(S,(0,.02,0)); return conjunto(S,at,rot,'amp')
OBJETOS=dict(drums=drums,piano=piano,guitar=guitar,amp=amp)
