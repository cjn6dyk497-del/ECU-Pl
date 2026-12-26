# Equipamento do Rig de guitarra (Blender/Cycles): pedais, pedaleira, cabeçotes, caixas, rack com compressor, microfone e cabos.
# Tudo procedural e nosso, em metros. Cada peça é um objeto só, frente para -Y, base em z=0; em pedais, "frente" é o lado do pé.
# Knobs: valor de 0 a 1 (7 h a 5 h). Uso: import equipamentos as E; start(); E.pedal('brasa',at=(0,0,0)); E.cabecote('british')
import sys; sys.dont_write_bytecode=True
from rlib import *
from rlib import _m
import rlib as R
FRENTE=Matrix.Rotation(math.pi/2,4,'X')     # deita uma peça feita para cima (+Z) num painel vertical virado para -Y
F_NOME=('/usr/share/fonts/truetype/crosextra/Caladea-Bold.ttf','/usr/share/fonts/truetype/dejavu/DejaVuSerif-Bold.ttf')
F_ROT=('/usr/share/fonts/opentype/inter/Inter-SemiBold.otf','/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf')

# ---- materiais ----
def _rnd(g,q=7): return g('VectorMath',I0=g.co(),I1=g('VectorMath',operation='SCALE',I0=g('CombineXYZ',X=g('ObjectInfo',5),Y=g('ObjectInfo',5)),Scale=q))
def _quina(g,raio=.0016):
    # 0 nas faces planas, sobe nas quinas
    b=g('Bevel',samples=4,Radius=raio); return g.math('SUBTRACT',1,g('VectorMath',1,operation='DOT_PRODUCT',I0=b,I1=g('NewGeometry','Normal')))
def pintura(col,martelado=1,gasto=.5,rough=.34,metal=0,metalico=0):
    # tinta de caixa de pedal: martelada, com lascas nas quinas, riscos e marcas de dedo
    def mk():
        m=mat('pintura',col,rough,metalico,coat=.35); g=G(m); P=_rnd(g); g.out(Coat_Roughness=.18)
        c=g.mix(1,(*col,1),g.ramp(g('TexNoise',Vector=P,Scale=30,Detail=6),(.3,.80),(.65,1.05)),'MULTIPLY')
        q=g.math('ADD',g.math('MULTIPLY',_quina(g),5),g.math('MULTIPLY',g('TexNoise',Vector=P,Scale=170,Detail=5,Distortion=.6),.62))
        lasca=g.range(q,1.02-.42*gasto,1.06-.42*gasto)
        ri=g('Mapping',Vector=P,Scale=(900,38,900),Rotation=(0,0,.6)); risco=g.math('MULTIPLY',g.range(g('TexNoise',Vector=ri,Scale=1,Detail=2),.735,.76),g.range(g('TexNoise',Vector=P,Scale=22),.5,.6)); risco=g.math('MULTIPLY',risco,.55*gasto)
        k=g.math('MAXIMUM',lasca,risco); h=g('TexVoronoi',Vector=P,Scale=420,feature='SMOOTH_F1')
        g.out(Base_Color=g.mix(k,c,(.50,.50,.52,1)),Metallic=g.math('MAXIMUM',k,metalico),Roughness=g.range(g('TexNoise',Vector=P,Scale=45,Detail=7,Distortion=.8),.3,.72,rough-.10,rough+.16),Normal=g.bump(h,.32*martelado,.0006))
        return m
    return _m('pintura%s%s%s%s'%(col,martelado,gasto,rough),mk)
def escovado(nome,col,rough=.30,eixo=0,forca=1):
    # metal escovado no sentido do eixo, com manchas de uso
    def mk():
        m=mat(nome,col,rough,1); g=G(m); P=_rnd(g); s=[2600]*3; s[eixo]=14; r=g('TexNoise',Vector=g('Mapping',Vector=P,Scale=s),Scale=1,Detail=3); u=g('TexNoise',Vector=P,Scale=16,Detail=8,Distortion=.7)
        g.out(Base_Color=g.mix(1,(*col,1),g.mix(1,g.ramp(r,(.25,1-.30*forca),(.75,1.08)),g.ramp(u,(.3,.74),(.62,1.0)),'MULTIPLY'),'MULTIPLY'),Roughness=g.math('ADD',g.range(u,.3,.7,-.07,.16),g.range(r,.2,.8,rough-.05,rough+.09)),Normal=g.bump(r,.12*forca,.0003)); return m
    return _m('esc'+nome,mk)
def tolex(col,rough=.50):
    # couro sintético de amplificador: grão de casca, brilho seco, quinas surradas
    def mk():
        m=mat('tolex',col,rough); g=G(m); P=_rnd(g); v=g('TexVoronoi',Vector=g('VectorMath',I0=P,I1=g('VectorMath',operation='SCALE',I0=g('TexNoise','Color',Vector=P,Scale=260),Scale=.0025)),Scale=520,feature='DISTANCE_TO_EDGE'); n=g('TexNoise',Vector=P,Scale=900,Detail=3)
        k=g.range(g.math('ADD',g.math('MULTIPLY',_quina(g,.004),2.2),g('TexNoise',Vector=P,Scale=60,Detail=7)),.92,1.1)
        g.out(Base_Color=g.mix(g.math('MULTIPLY',k,.5),g.mix(1,(*col,1),g.ramp(g('TexNoise',Vector=P,Scale=7,Detail=6),(.3,.75),(.65,1.12)),'MULTIPLY'),(*[min(1,c*1.8+.05) for c in col],1)),Roughness=g.range(g('TexNoise',Vector=P,Scale=12,Detail=7),.3,.7,rough-.10,rough+.16),Normal=g.bump(n,.2,.0004,g.bump(g.ramp(v,(0,0.),(.22,1.0)),.55,.0009))); return m
    return _m('tolex%s'%(col,),mk)
def trama(c1,c2,passo=.0021,furo=.10,lista=None):
    # tecido de grade de caixa: fios trançados de verdade no relevo, dois tons e um pouco transparente nos vãos
    def mk():
        m=mat('trama',c1,.82); g=G(m); s=g.n.new('ShaderNodeSeparateXYZ'); g.t.links.new(g.co(),s.inputs[0]); x,z=s.outputs[0],s.outputs[2]; f=math.pi/passo
        sx=g.math('SINE',g.math('MULTIPLY',x,f)); sz=g.math('SINE',g.math('MULTIPLY',z,f)); xx=g.math('ABSOLUTE',sx); zz=g.math('ABSOLUTE',sz)
        cruz=g.math('GREATER_THAN',g.math('MULTIPLY',g.math('SINE',g.math('ADD',g.math('MULTIPLY',x,f),math.pi/2)),g.math('SINE',g.math('ADD',g.math('MULTIPLY',z,f),math.pi/2))),0)
        h=g('Mix',Factor=cruz,I2=g.math('MULTIPLY',xx,g.math('ADD',.55,g.math('MULTIPLY',zz,.45))),I3=g.math('MULTIPLY',zz,g.math('ADD',.55,g.math('MULTIPLY',xx,.45))))
        cel=g('CombineXYZ',X=g.math('FLOOR',g.math('DIVIDE',x,passo*2)),Y=g.math('FLOOR',g.math('DIVIDE',z,passo*2))); rn=g('TexWhiteNoise',Vector=cel)
        c=g.mix(g.ramp(g('Mix',Factor=.6,I2=cruz,I3=rn),(.35,0.),(.65,1.0)),(*c1,1),(*c2,1))
        if lista: c=g.mix(g.math('LESS_THAN',g.math('FRACT',g.math('DIVIDE',x,lista[1])),lista[2]),c,(*lista[0],1))
        c=g.mix(1,c,g.ramp(g('TexNoise',Vector=g.co(),Scale=5,Detail=6),(.3,.78),(.65,1.05)),'MULTIPLY'); g.out(Base_Color=g.mix(1,c,g.ramp(h,(.1,.25),(.7,1.0)),'MULTIPLY'),Normal=g.bump(h,.8,.0008),Sheen_Weight=.2)
        o=g.n['Material Output']; b=o.inputs[0].links[0].from_socket; g.set(o,'Surface',g('MixShader',Fac=g.math('MULTIPLY',g.math('LESS_THAN',g.math('MAXIMUM',xx,zz),.45 if furo<.5 else .80),min(1,furo*4)),I1=b,I2=g('BsdfTransparent'))); return m
    return _m('trama%s%s%s%s'%(c1,c2,furo,bool(lista)),mk)
def tinta(col): return _m('tinta%s'%(col,),lambda:mat('tinta',col,.45))
def baquelite(col=(.012,.011,.011),rough=.28):
    def mk():
        m=mat('baquelite',col,rough,coat=.2); g=G(m); g.out(Roughness=g.range(g('TexNoise',Vector=_rnd(g),Scale=120,Detail=7),.3,.7,rough-.08,rough+.2)); return m
    return _m('baq%s'%(col,),mk)
def aluminio(): return escovado('aluminio',(.62,.62,.64),.28)
def borracha(): return _m('borracha',lambda:mat('borracha',(.016,.016,.017),.62))
def luzinha(col,es): return _m('luz%s%s'%(col,es),lambda:mat('led',col,.2,emit=col,es=es))
def nogueira(esc=3,axis=0): return _m('nogueira%s%s'%(esc,axis),lambda:wood('nogueira',(.085,.036,.015),(.25,.125,.055),.36,esc,axis,.25))

# ---- peças miúdas ----
def monta(objs,at=(0,0,0),rot=0,mw=None):
    # leva um conjunto pronto para o lugar (rot em z ou matriz inteira)
    M=mw if mw is not None else Matrix.Translation(at)@Matrix.Rotation(rot,4,'Z'); bpy.context.view_layer.update()
    for o in objs: o.matrix_world=M@o.matrix_world
    return objs
def _fim(P,at,rot): o=join(P); o.location=at; o.rotation_euler=(0,0,rot); return o
def bx(a,b,m,bv=.003,seg=3):
    # caixa de quinas arredondadas e sombreado limpo
    o=box(a,b,m,bv,seg=seg) if False else box(a,b,m,0); x=o.modifiers.new('b','BEVEL'); x.width=bv; x.segments=seg; x.harden_normals=True; x.limit_method='ANGLE'; o.data.polygons.foreach_set('use_smooth',[True]*6); return o
def letra(s,loc,size,m,fonte=F_ROT,rot=(0,0,0),align='CENTER',esp=1.0,alto=.00005):
    c=bpy.data.curves.new('t','FONT'); c.body=s; c.size=size; c.extrude=alto; c.align_x=align; c.align_y='CENTER'; c.space_character=esp; c.resolution_u=4
    f=next((f for f in fonte if os.path.exists(f)),None)
    if f: c.font=bpy.data.fonts.load(f,check_existing=True)
    o=bpy.data.objects.new('t',c); R.sc.collection.objects.link(o); o.location=loc; o.rotation_euler=rot; c.materials.append(m); return o
def rr(w,h,r,n=6,cx=0,cy=0):
    # contorno de retângulo arredondado
    P=[]
    for sx,sy,a0 in ((1,1,0),(-1,1,90),(-1,-1,180),(1,-1,270)):
        for i in range(n+1): a=math.radians(a0+90*i/n); P.append((cx+sx*(w/2-r)+r*math.cos(a),cy+sy*(h/2-r)+r*math.sin(a)))
    return P
def caixote(w,l,h,rc,rt,m,z0=0):
    # caixa fundida: quinas verticais rc, borda de cima rt, tampa plana
    L=[[(x,y,z0) for x,y in rr(w,l,rc)]]
    for i in range(6): a=math.pi/2*i/5; e=rt*(1-math.cos(a)); L.append([(x,y,z0+h-rt+rt*math.sin(a)) for x,y in rr(w-2*e,l-2*e,max(rc-e,.0005))])
    L.append([(x,y,z0+h) for x,y in rr(w-2*rt-.0016,l-2*rt-.0016,max(rc-rt-.0008,.0004))]); o=aneis(L,m); n=len(o.data.polygons); o.data.polygons[n-1].use_smooth=False; o.data.polygons[n-2].use_smooth=False; return o
def _anel(r,z,k=0,d=0,n=96): return [((r-d*(.5-.5*math.cos(k*2*math.pi*i/n))**2)*math.cos(2*math.pi*i/n),(r-d*(.5-.5*math.cos(k*2*math.pi*i/n))**2)*math.sin(2*math.pi*i/n),z) for i in range(n)]
_cache={}
def knob(estilo,r,val,loc,base=None):
    # estilos: saia, creme, torneado, ponteiro, copo. Base encostada no painel, indicador girado pelo valor.
    key=(R.sc.as_pointer(),estilo,r)
    if key not in _cache:
        h=r*1.35; P=[]; wh=tinta((.80,.78,.72)); pr=baquelite(); T=lambda L,m:P.append(aneis(L,m))
        def tampo(o): o.data.polygons[len(o.data.polygons)-1].use_smooth=False
        P.append(cyl((0,0,0),(0,0,.0012),r*.62,borracha(),n=24))
        if estilo=='saia':
            T([_anel(r,.0008),_anel(r,.0020),_anel(r*.96,.0030),_anel(r*.78,.0036)],pr)
            T([_anel(r*.76,.003,12,r*.07),_anel(r*.70,h*.9,12,r*.07),_anel(r*.67,h*.97,12,r*.06),_anel(r*.62,h)],pr); P.append(cyl((0,0,h),(0,0,h+.0004),r*.52,aluminio(),n=48)); P+=[bx((-r*.045,r*.62,h*.2),(r*.045,r*.99,.0034),wh,.0001),bx((-r*.045,r*.12,h+.0003),(r*.045,r*.62,h+.0007),wh,.0001)]
        elif estilo=='creme':
            c=baquelite((.62,.54,.38),.30); T([_anel(r,.0008,20,r*.06),_anel(r*.96,h*.35,20,r*.06),_anel(r*.86,h*.86,20,r*.05),_anel(r*.80,h*.96),_anel(r*.66,h),_anel(r*.62,h*.985)],c); tampo(P[-1]); P.append(bx((-r*.05,r*.10,h*.98),(r*.05,r*.80,h+.0004),tinta((.05,.025,.015)),.0001))
        elif estilo=='torneado':
            c=aluminio(); T([_anel(r,.0008),_anel(r,h*.16),_anel(r*.95,h*.18,48,r*.05,192),_anel(r*.95,h*.86,48,r*.05,192),_anel(r*.93,h*.88)][0:2],c); T([_anel(r*.95,h*.14,40,r*.06,240),_anel(r*.95,h*.84,40,r*.06,240)],c); T([_anel(r*.96,h*.83),_anel(r*.96,h*.95),_anel(r*.90,h),_anel(r*.87,h)],c); tampo(P[-1]); P.append(bx((-r*.055,r*.15,h-.0002),(r*.055,r*.97,h+.0003),tinta((.01,.01,.01)),.0001)); P.append(bx((-r*.055,r*.90,h*.2),(r*.055,r*.975,h),tinta((.01,.01,.01)),.0001))
        elif estilo in ('ponteiro','ponteiro-creme'):
            c=pr if estilo=='ponteiro' else baquelite((.62,.54,.38),.30); T([_anel(r*.82,.0008),_anel(r*.80,h*.30),_anel(r*.72,h*.42),_anel(r*.6,h*.44)],c)
            def pt(e,z): return [(x*e,y*e,z) for x,y in _bico(r)]
            T([pt(1,h*.12),pt(1,h*.75),pt(.95,h*.93),pt(.82,h)],c); tampo(P[-1]); P.append(bx((-r*.05,r*.25,h-.0002),(r*.05,r*1.02,h+.0004),wh if estilo=='ponteiro' else tinta((.05,.02,.01)),.0001))
        elif estilo=='copo':
            c=baquelite((.030,.016,.010),.22); T([_anel(r,.0008),_anel(r,.0025),_anel(r*.90,.0040),_anel(r*.80,h*.35),_anel(r*.80,h*.80),_anel(r*.74,h*.94),_anel(r*.60,h),_anel(r*.5,h)],c); P.append(cyl((0,0,h-.0002),(0,0,h+.0004),r*.46,latao(),n=48)); P.append(bx((-r*.05,r*.78,.002),(r*.05,r*.93,.0048),wh,.0001)); P.append(bx((-r*.05,r*.74,.003),(r*.05,r*.815,h*.8),wh,.0001))
        o=join(P); _cache[key]=o.data; bpy.data.objects.remove(o)
    o=bpy.data.objects.new('knob',_cache[key]); R.sc.collection.objects.link(o); o.matrix_world=Matrix.Translation(loc)@(base or Matrix())@Matrix.Rotation(math.radians(135-270*val),4,'Z'); return o
def _bico(r):
    # contorno do knob "bico": corpo oval que afina para a frente
    return [(r*.52*math.copysign(abs(math.cos(t))**.8,math.cos(t))*(1-.45*max(0,math.sin(t))),r*(1.12 if math.sin(t)>0 else .95)*math.copysign(abs(math.sin(t))**.75,math.sin(t))) for t in (2*math.pi*i/48 for i in range(48))]
def escala(loc,r,m,base=None,n=11,num=None,fonte=.0036):
    # traços (e números) em volta do knob
    P=[]; B=Matrix.Translation(loc)@(base or Matrix())
    for i in range(n):
        a=math.radians(225-270*i/(n-1)); o=box((0,0,0),(r*.24,r*.055,.0001),m,0); o.matrix_world=B@Matrix.Rotation(a,4,'Z')@Matrix.Translation((r*1.30,0,.00005)); P.append(o)
        if num and i%num==0: t=letra(str(i),(0,0,0),fonte,m); t.matrix_world=B@Matrix.Translation((r*1.82*math.cos(a),r*1.82*math.sin(a),0)); P.append(t)
    return P
def chave_pe(loc):
    # chave de pé: arruela, porca sextavada, rosca e botão cromado
    x,y,z=loc; c=cromo(); return [cyl((x,y,z),(x,y,z+.0009),.0098,c,n=40),cyl((x,y,z+.0009),(x,y,z+.0036),.0086,c,n=6,bv=.0004,smooth=False),cyl((x,y,z+.0036),(x,y,z+.0072),.0058,aluminio(),n=32),torno([(.0051,.0060),(.0051,.0100),(.0047,.0114),(.0036,.0124),(.0018,.0129),(0,.0130)],c,loc,40)]
def led(loc,col=(1,.05,.02),aceso=True,r=.0024,base=None,es=30):
    m=luzinha(col,es) if aceso else _m('led off%s'%(col,),lambda:mat('ledoff',tuple(c*.16+.02 for c in col),.12,coat=.8)); P=[torno([(r*1.75,0),(r*1.75,r*.35),(r*1.45,r*.62),(r*1.08,r*.62),(r*1.05,r*.2)],cromo(),n=32),ball((0,0,r*.35),r,m,20,(1,1,1.15))]
    return monta(P,mw=Matrix.Translation(loc)@(base or Matrix()))
def alavanca(loc,pos=0,base=None,k=1.0):
    # chavinha de alavanca de três posições (-1, 0, 1), de lado a lado
    c=cromo(); a=pos*.32; d=Vector((math.sin(a),0,math.cos(a))); p=Vector((0,0,.0035*k)); P=[cyl((0,0,0),(0,0,.0008*k),.0050*k,c,n=32),cyl((0,0,.0008*k),(0,0,.0026*k),.0043*k,c,n=6,smooth=False,bv=.0002),cyl((0,0,.002*k),(0,0,.0045*k),.0029*k,aluminio(),n=24),cyl(p,p+d*.0095*k,.0010*k,c,r2=.0016*k,n=20),ball(p+d*.0098*k,.0017*k,c,16)]
    return monta(P,mw=Matrix.Translation(loc)@(base or Matrix()))
def parafuso(loc,r=.0035,base=None):
    a=random.random()*3; P=[torno([(r,0),(r,r*.2),(r*.75,r*.5),(0,r*.62)],cromo(),n=28)]+[bx((-r*.72,-r*.10,r*.42),(r*.72,r*.10,r*.66),borracha(),.0001),bx((-r*.10,-r*.72,r*.42),(r*.10,r*.72,r*.66),borracha(),.0001)]; return monta(P,mw=Matrix.Translation(loc)@(base or Matrix())@Matrix.Rotation(a,4,'Z'))
def cabo(pts,r=.003,m=None): return tubo(pts,r,m or _m('cabo',lambda:mat('cabo',(.013,.013,.014),.42)))
def cabo_tecido(c1=(.30,.20,.09),c2=(.035,.018,.010)):
    def mk():
        m=mat('cabo tecido',c1,.8); g=G(m); v=g('TexVoronoi',Vector=g.co('Object',(1,1,1)),Scale=420); g.out(Base_Color=g.ramp(g('TexVoronoi','Color',Vector=g.co(),Scale=520),(.42,c1),(.58,c2)),Normal=g.bump(v,.7,.0006),Sheen_Weight=.3); return m
    return _m('cabot%s'%(c1,),mk)
def plugue(jack,sx):
    # plugue em L encostado no jaque lateral (sx = lado: -1 esquerda, 1 direita); devolve peças e a saída do cabo
    x,y,z=jack; c=cromo(); k=borracha(); xc=x+sx*.0085
    return [cyl((x,y,z),(x+sx*.0022,y,z),.0072,c,n=6,smooth=False,bv=.0003),cyl((x,y,z),(x+sx*.004,y,z),.0045,c,n=24),cyl((xc,y-.0085,z),(xc,y+.013,z),.0062,k,n=32,bv=.0015),cyl((xc,y+.012,z),(xc,y+.020,z),.0040,k,r2=.0030,n=24)],(xc,y+.018,z)

# ---- pedais ----
OURO=(1.0,.62,.10); 
PEDAIS=dict(
 faisca=dict(nome='CRACKLE',sub='FUZZ',w=.074,cor=(.50,.31,.045),tx=(.020,.014,.008),est='saia',r=.0088,knobs=(('FUZZ',-1,0,.70),('TONE',1,0,.5),('STARVE',-1,1,.12),('LEVEL',1,1,.68)),desenho='raios',chave=-1,luz=(1,.06,.02)),
 brasa=dict(nome='EMBER',sub='OVERDRIVE',w=.074,cor=(.36,.022,.016),tx=(.80,.74,.62),est='creme',r=.0086,knobs=(('DRIVE',-1,0,.5),('TIGHT',1,0,.45),('TONE',-1,1,.5),('LEVEL',1,1,.66)),desenho='brasa',chave=0,luz=(1,.06,.02)),
 dobra=dict(nome='SHADOW',sub='STEREO DOUBLER',w=.096,cor=(.012,.115,.105),tx=(.72,.80,.74),est='torneado',r=.0068,knobs=(('DETUNE',-1.5,0,.3),('DELAY',-.5,0,.38),('MOTION',.5,0,.3),('WIDTH',1.5,0,.95),('LO CUT',-1.5,1,.55),('HI CUT',-.5,1,.62),('MIX',.5,1,.5),('OUTPUT',1.5,1,.5)),desenho='dobra',chave=-1,luz=(.10,.45,1)),
 eco=dict(nome='ECHO',sub='DELAY',w=.096,cor=(.66,.59,.44),tx=(.050,.030,.020),est='saia',r=.0082,knobs=(('TIME',-1,0,.6),('FEEDBACK',0,0,.35),('MIX',1,0,.25),('TONE',-1,1,.4),('MOD',0,1,.2),('OUTPUT',1,1,.5)),desenho='eco',chave=-1,luz=(1,.06,.02)),
 mola=dict(nome='COIL',sub='SPRING REVERB',w=.096,cor=(.50,.165,.055),tx=(.86,.78,.64),est='creme',r=.0084,knobs=(('MIX',-1,0,.3),('DECAY',0,0,.38),('TONE',1,0,.55),('DRIP',-.5,1,.4),('OUTPUT',.5,1,.5)),desenho='mola',chave=0,luz=(1,.06,.02)),
 coice=dict(nome='RECOIL',sub='DISTORTION',w=.074,cor=(.020,.020,.023),tx=(.86,.79,.66),est='torneado',r=.0086,knobs=(('DRIVE',-1,0,.6),('BODY',1,0,.5),('TONE',-1,1,.5),('LEVEL',1,1,.62)),desenho='coice',chave=-1,luz=(1,.06,.02)),
 onda=dict(nome='RIPPLE',sub='MODULATION',w=.096,cor=(.026,.060,.27),tx=(.78,.82,.86),est='creme',r=.0082,knobs=(('RATE',-1,0,.35),('DEPTH',0,0,.5),('FEEDBACK',1,0,.3),('TONE',-1,1,.6),('MIX',0,1,.5),('OUTPUT',1,1,.5)),desenho='onda',chave=-1,luz=(.10,.45,1)),
 pulso=dict(nome='PULSE',sub='TREMOLO',w=.074,cor=(.17,.37,.22),tx=(.012,.026,.016),est='saia',r=.0086,knobs=(('RATE',-1,0,.45),('DEPTH',1,0,.6),('SHAPE',-1,1,.3),('LEVEL',1,1,.62)),desenho='pulso',chave=-1,luz=(1,.06,.02)),
 goela=dict(nome='THROAT',sub='WAH + FILTER',w=.096,cor=(.15,.028,.21),tx=(.86,.78,.66),est='creme',r=.0084,knobs=(('SENS',-1,0,.55),('RANGE',0,0,.45),('PEAK',1,0,.6),('MIX',-.5,1,1),('LEVEL',.5,1,.6)),desenho='goela',chave=-1,luz=(1,.06,.02)),
 oitava=dict(nome='OCTAVE',sub='SUB + UP',w=.074,cor=(.30,.31,.33),tx=(.022,.020,.024),est='saia',r=.0086,knobs=(('VOICE',-1,0,.6),('DRY',1,0,.7),('TONE',-1,1,.4),('LEVEL',1,1,.62)),desenho='oitava',chave=-1,luz=(1,.06,.02)),
 nuvem=dict(nome='CLOUD',sub='AMBIENT REVERB',w=.096,cor=(.17,.38,.54),tx=(.010,.022,.040),est='torneado',r=.0082,knobs=(('MIX',-1,0,.35),('DECAY',0,0,.5),('TONE',1,0,.55),('MOD',-1,1,.3),('PRE',0,1,.2),('OUTPUT',1,1,.5)),desenho='nuvem',chave=-1,luz=(.10,.45,1)))
PH,PL=.034,.124                      # altura da caixa e comprimento
def _risco(pts,m,r=.00030,cyclic=False): return tubo(pts,r,m,cyclic)
def pedal(tipo='brasa',at=(0,0,0),rot=0,aceso=True,valores=None,cor=None,gasto=.5,plugues=True,chave=None,rotulos=True):
    # caixa ~7x12x5 cm (9,6 cm nos de muitos knobs); valores = lista de 0 a 1 no lugar dos padrões
    d=PEDAIS[tipo]; w,h=d['w'],PH; t=tinta(d['tx']); P=[caixote(w,PL,h,.0065,.0026,pintura(cor or d['cor'],gasto=gasto),.003)]; z=h+.003; e=z+.00006
    P+=[bx((-w/2+.0015,-PL/2+.0015,.0015),(w/2-.0015,PL/2-.0015,.0034),borracha(),.0006)]
    col=max(abs(k[1]) for k in d['knobs']); dx={1:.0185 if w<.08 else .0290,1.5:.0212}[col]; r=d['r']
    for i,(n,kx,ky,v) in enumerate(d['knobs']):
        v=valores[i] if valores else v; x,y=kx*dx,.0425-ky*.0288; P.append(knob(d['est'],r,v,(x,y,z))); P+=escala((x,y,e),r,t); P+=[letra(n,(x,y-r-.0062,e),.0036,t,esp=1.08)] if rotulos else []
    P.append(letra(d['nome'],(0,-.0172,e),.0158 if w<.08 else .0178,t,F_NOME,esp=1.04)); P.append(letra(d['sub'],(0,-.0275,e),.0036,t,esp=1.35))
    fy=-.0455; P+=chave_pe((0,fy,z)); lx=.0235 if w<.08 else .031; P+=led((-lx,fy,z),d['luz'],aceso); P+=alavanca((lx,fy,z),d['chave'] if chave is None else chave)
    D=d['desenho']; pt=lambda x,y:(x,y,e-.0001)
    if D=='raios':
        for i in range(13):
            a=math.pi*(-.12+1.24*i/12); k=.0155+(.0030 if i%2 else 0); 
            if abs(k*math.sin(a))<.012 : P.append(_risco([pt(k0*math.cos(a),fy+k0*math.sin(a)) for k0 in (.0125,k)],t))
    elif D=='brasa':
        for j,q in enumerate((.0122,.0142,.0162)): P.append(_risco([pt(q*math.cos(a),fy+q*math.sin(a)*(.93+.07*math.sin(6*a+j))) for a in [math.pi*(-.18+1.36*i/40) for i in range(41)]],t,.00032-.00007*j))
    elif D=='dobra':
        for s in (-1,1): P.append(_risco([pt(s*.0022+.0128*math.cos(a),fy+.0128*math.sin(a)) for a in [2*math.pi*i/48 for i in range(48)]],t,cyclic=True))
    elif D=='eco':
        for j in range(4): q=.0125+.0030*j; P+=[_risco([pt(s*q*math.cos(a),fy+q*math.sin(a)) for a in [math.radians(-42+84*i/20) for i in range(21)]],t,.00040-.00008*j) for s in (-1,1)]
    elif D=='mola':
        for s in (-1,1): P.append(_risco([pt(s*(.0125+.0115*u)+.0022*math.sin(u*math.pi*10),fy-.0002+.0036*math.cos(u*math.pi*10)-(.0075 if s<0 else -.0) *0) for u in [i/60 for i in range(61)]][:36],t))
    elif D=='coice':
        for i in range(7):
            a=math.pi*(-.06+1.12*i/6); u,v=math.cos(a),math.sin(a); f=lambda k,q:pt(k*u-q*v,fy+k*v+q*u); c=.62 if v>.5 else 1
            P.append(_risco([f(.0118,0),f(.0118+.0030*c,.0016*c),f(.0118+.0022*c,-.0004),f(.0118+.0058*c,.0004)],t,.00050))
    elif D=='onda':
        for s in (-1,1):
            for j in (-1,0,1): P.append(_risco([pt(s*(.0128+.0120*u),fy+.0042*j+.0014*math.sin(u*math.pi*3+j*.6)) for u in [i/40 for i in range(41)]],t,.00034))
    elif D=='pulso':
        for i in range(-6,7): x=i*.0021; P.append(_risco([pt(x,fy+.0128),pt(x,fy+.0128+.0036*(.30+.90*math.cos(i*math.pi/8)**2 if i%2==0 else .20))],t,.00055))
    elif D=='goela':
        for j in range(4): q=.0130+.0030*j; P+=[_risco([pt(s*q*math.cos(a),fy+(.0088-.0014*j)*math.sin(a)) for a in [math.radians(-80+160*i/30) for i in range(31)]],t,.00042-.00008*j) for s in (-1,1)]
    elif D=='oitava':
        P.append(_risco([pt(.0123*math.cos(a),fy+.0123*math.sin(a)) for a in [2*math.pi*i/64 for i in range(64)]],t,cyclic=True))
        for i in range(8): b=math.pi/8+i*math.pi/4; P.append(_risco([pt(.0148*math.cos(b+e),fy+.0148*math.sin(b+e)) for e in [-.24+.48*k/8 for k in range(9)]],t,.00040))
    elif D=='nuvem':
        for j,q in enumerate((.0122,.0146)): P.append(_risco([pt(q*1.0*math.cos(a)+.0022*abs(math.sin(3.5*a+j))*math.cos(a),fy+(q+.0022*abs(math.sin(3.5*a+j)))*math.sin(a)*(.92 if j else .96)) for a in [math.pi*(-.15+1.30*i/90) for i in range(91)]],t,.00038-.00010*j))
    P+=[cyl((s*w/2,.030,.020),(s*(w/2+.0016),.030,.020),.0075,cromo(),n=32) for s in (-1,1)]
    P+=[cyl((0,PL/2-.001,.020),(0,PL/2+.012,.020),.0048,borracha(),n=24,bv=.0008)]
    if plugues:
        for s in (-1,1): P+=plugue((s*(w/2+.001),.030,.020),s)[0]
    return _fim(P,at,rot)
def pedaleira(tipos=('faisca','brasa','dobra','eco','mola'),at=(0,0,0),rot=0,esc=1.0,vao=.037,incl=math.radians(9),acesos=None,**kw):
    # pedaleira de sarrafos com laterais de nogueira, pedais, cabos curtos e fonte; devolve os objetos (pedais primeiro) e as pontas (entrada, saída)
    W=sum(PEDAIS[t]['w'] for t in tipos)+vao*(len(tipos)-1)+.075; D=.27; P=[]; al=_m('sarrafo',lambda:mat('sarrafo',(.030,.030,.032),.38,.7)); ve=_m('velcro',lambda:fabric('velcro',(.012,.012,.013),900)); O=[]
    for i in range(4): y=-D/2+.006+i*.0675; P+=[bx((-W/2,y,-.012),(W/2,y+.052,-.0022),al,.002),bx((-W/2+.012,y+.006,-.003),(W/2-.012,y+.046,0),ve,.0008)]
    for s in (-1,1): P.append(bx((s*(W/2+.009)-.009,-D/2-.006,-.032),(s*(W/2+.009)+.009,D/2+.006,.010),nogueira(4,1),.004)); P+=[p for y in (-.09,.09) for p in parafuso((s*(W/2+.018),y,-.010),.0032,Matrix.Rotation(s*math.pi/2,4,'Y'))]
    P+=[bx((-.10,.02,-.045),(.10,.10,-.013),preto(),.003)]; base=join(P)
    x=-W/2+.0375; J=[]
    for i,t in enumerate(tipos):
        w=PEDAIS[t]['w']; cx=x+w/2; O.append(pedal(t,(cx,-.030+(.004 if i%2 else -.002),0),random.uniform(-.012,.012),(acesos[i] if acesos else True),**kw)); J.append((cx-w/2,cx+w/2)); x+=w+vao
    C=[]; f=lambda s,q:(q+s*.0095,.018,.020)
    for i in range(len(tipos)-1):
        a,b=f(1,J[i][1]),f(-1,J[i+1][0]); l=.050+.012*random.random(); C.append(cabo([a,(a[0],a[1]+.02,.021),(a[0]-.006,a[1]+l,.024),((a[0]+b[0])/2,a[1]+l+.022,.030),(b[0]+.006,b[1]+l,.024),(b[0],b[1]+.02,.021),b],.0027))
    for i,(a,b) in enumerate(J): c=(a+b)/2; C.append(cabo([(c,.042,.020),(c,.066,.020),(c+.006,.084,.010),(c*.9,.095,-.006),(c*.6,.09,-.030)],.0014))
    M=Matrix.Translation(at)@Matrix.Rotation(rot,4,'Z')@Matrix.Scale(esc,4)@Matrix.Translation((0,0,.054))@Matrix.Rotation(incl,4,'X'); monta(O+[base]+C,mw=M)
    pes=[monta([cyl((sx*(W/2-.02),y,-.001),(sx*(W/2-.02),y,z),.010,borracha(),n=24)],mw=Matrix.Translation(at)@Matrix.Rotation(rot,4,'Z')@Matrix.Scale(esc,4))[0] for sx in (-1,1) for y,z in ((-D/2+.03,.020),(D/2-.03,.055))]
    return O+[base]+C+pes,(M@Vector(f(-1,J[0][0])),M@Vector(f(1,J[-1][1])))

PASSO,VAGAS=.110,8                   # a pedaleira grande: oito lugares iguais, para qualquer pedal em qualquer ordem
def pedaleira8(tipos,at,rot):
    # devolve a base vazia, um grupo de oito pedais iguais para cada tipo, e a matriz da pedaleira
    W=PASSO*VAGAS+.05; D=.27; P=[]; al=_m('sarrafo',lambda:mat('sarrafo',(.030,.030,.032),.38,.7)); ve=_m('velcro',lambda:fabric('velcro',(.012,.012,.013),900))
    for i in range(4): y=-D/2+.006+i*.0675; P+=[bx((-W/2,y,-.012),(W/2,y+.052,-.0022),al,.002),bx((-W/2+.012,y+.006,-.003),(W/2-.012,y+.046,0),ve,.0008)]
    for s in (-1,1): P.append(bx((s*(W/2+.009)-.009,-D/2-.006,-.032),(s*(W/2+.009)+.009,D/2+.006,.010),nogueira(4,1),.004)); P+=[p for y in (-.09,.09) for p in parafuso((s*(W/2+.018),y,-.010),.0032,Matrix.Rotation(s*math.pi/2,4,'Y'))]
    base=join(P); M=Matrix.Translation(at)@Matrix.Rotation(rot,4,'Z')@Matrix.Translation((0,0,.054))@Matrix.Rotation(math.radians(9),4,'X'); base.matrix_world=M@base.matrix_world
    pes=[monta([cyl((sx*(W/2-.02),y,-.001),(sx*(W/2-.02),y,z),.010,borracha(),n=24)],mw=Matrix.Translation(at)@Matrix.Rotation(rot,4,'Z'))[0] for sx in (-1,1) for y,z in ((-D/2+.03,.020),(D/2-.03,.055))]
    grupos={}
    for t in tipos:
        # cabos por cima: saem do fundo do pedal e descem pelo vão dos sarrafos, sem invadir a vaga do lado
        fios=[cabo([(x,.030,.020),(x,.046,.022),(x*.96,.058,.016),(x*.92,.0655,.001),(x*.9,.0665,-.030)],r) for x,r in ((-.021,.0024),(.021,.0024),(0,.0014))]
        o=join([pedal(t,(0,-.030,0),0,plugues=False)]+fios); L=[]
        for i in range(VAGAS):
            c=o if i==0 else bpy.data.objects.new(o.name,o.data)
            if i: R.sc.collection.objects.link(c)
            c.matrix_world=M@Matrix.Translation((vaga(i),(.003 if i%2 else -.002),0))@Matrix.Rotation(((i*7)%5-2)*.005,4,'Z'); L.append(c)
        grupos[t]=L
    return [base]+pes,grupos,M
def vaga(i): return (i-(VAGAS-1)/2)*PASSO

# ---- cabeçotes e caixas ----
def valvula(x,y,z,h=.085,r=.017,brilho=6):
    # válvula de vidro: base, placa interna, filamento aceso, topo espelhado
    g=vidro_v(); k=baquelite(); a=_m('placa',lambda:mat('placa',(.16,.15,.14),.45,.8)); q=luzinha((1,.27,.045),brilho*4); P=[cyl((x,y,z),(x,y,z+h*.16),r*.88,k,n=32,bv=.001),torno([(r*.80,0),(r*.96,h*.06),(r,h*.14),(r,h*.62),(r*.90,h*.74),(r*.60,h*.83),(r*.22,h*.87),(0,h*.88)],g,(x,y,z+h*.14),40)]
    P+=[bx((x-r*.55,y-r*.30,z+h*.26),(x+r*.55,y+r*.30,z+h*.70),a,.001)]+[cyl((x+s*r*.66,y,z+h*.2),(x+s*r*.66,y,z+h*.76),.0007,cromo(),n=8) for s in (-1,1)]
    P+=[cyl((x-r*.5,y,z+h*.72),(x+r*.5,y,z+h*.72),r*.10,q,n=10),cyl((x-r*.2,y-r*.34,z+h*.30),(x-r*.2,y-r*.34,z+h*.66),r*.07,q,n=8),cyl((x+r*.2,y-r*.34,z+h*.30),(x+r*.2,y-r*.34,z+h*.66),r*.07,q,n=8)]; return P
def vidro_v(): return _m('vidro valv',lambda:vidro('vidro valv',(.96,.93,.88)))
def colmeia(x0,x1,z0,z1,y,m,cel=.0085,barra=.0014,esp=.0012):
    # tela de metal com furos sextavados, geometria de verdade
    V=[];F=[];r=cel/math.sqrt(3); dz=cel*math.sqrt(3)/2; H=[(math.cos(math.pi/6+i*math.pi/3),math.sin(math.pi/6+i*math.pi/3)) for i in range(6)]; ri=r-barra/math.sqrt(3); j=0; z=z0
    while z<=z1+dz:
        x=x0+(cel/2 if j%2 else 0)
        while x<=x1+cel/2:
            k=len(V); cl=lambda a,b:(min(max(a,x0),x1),y,min(max(b,z0),z1)); V+=[cl(x+r*a,z+r*b) for a,b in H]+[cl(x+ri*a,z+ri*b) for a,b in H]; F+=[(k+i,k+(i+1)%6,k+6+(i+1)%6,k+6+i) for i in range(6)]; x+=cel
        z+=dz; j+=1
    o=malha('colmeia',V,F,m); s=o.modifiers.new('s','SOLIDIFY'); s.thickness=esp; return o
def alca(w,d,z,m,ponta):
    return [grid(lambda u,v:((u-.5)*w,d/2+(v-.5)*.024,z+.004+.024*math.sin(math.pi*u)**.6),24,2,m,True,.005)]+[q for s in (-1,1) for q in [bx((s*w/2-.016,d/2-.016,z-.001),(s*w/2+.016,d/2+.016,z+.007),ponta,.003)]+parafuso((s*w/2,d/2,z+.007),.0035)]
def gabinete(w,h,d,z0,m,parede=.022,rq=.018,bv=.004):
    # moldura funda de quinas arredondadas, aberta na frente, com fundo preto
    o=plate(rr(w,h,rq,8,0,z0+h/2),[rr(w-2*parede,h-2*parede,.004,3,0,z0+h/2)],d,m,(0,d/2,0),'xz',bv); return [o,box((-w/2+.01,d-.02,z0+.01),(w/2-.01,d-.012,z0+h-.01),_m('fundo',lambda:mat('fundo',(.010,.010,.010),.8)),0)]
CABECOTES=dict(
 original=dict(nome='VALVE',sub='TUBE HEAD',casco=('tolex',(.013,.012,.012)),painel=('ouro',(.62,.41,.14)),tx=(.035,.020,.010),est='saia',frente='valvulas',em='baixo',metal='latao',luz=(1,.05,.02),vivo=None),
 american=dict(nome='AMERICAN',sub='CLEAN HEAD',casco=('tolex',(.085,.165,.150)),painel=('prata',(.60,.60,.60)),tx=(.03,.03,.035),est='creme',frente=((.44,.34,.19),(.25,.17,.08)),em='cima',metal='cromo',luz=(.15,.55,1),vivo=(.66,.58,.42)),
 british=dict(nome='BRITISH',sub='CRUNCH HEAD',casco=('tolex',(.135,.016,.018)),painel=('preto',(.016,.015,.015)),tx=(.74,.64,.44),est='ponteiro-creme',frente=((.10,.085,.07),(.30,.25,.18)),em='baixo',metal='latao',luz=(1,.42,.05),vivo=(.62,.44,.18)),
 modern=dict(nome='MODERN',sub='HIGH GAIN HEAD',casco=('metal',(.035,.037,.040)),painel=('chumbo',(.13,.135,.145)),tx=(.80,.80,.80),est='torneado',frente='colmeia',em='baixo',metal='preto',luz=(1,.03,.02),vivo=None),
 tweed=dict(nome='TWEED',sub='SMALL COMBO',casco=('tecido',((.52,.36,.13),(.27,.15,.045))),painel=('ouro',(.62,.41,.14)),tx=(.035,.020,.010),est='saia',frente=((.13,.050,.022),(.30,.17,.075)),em='baixo',metal='latao',luz=(1,.05,.02),vivo=(.30,.10,.04)), # só a caixa
 boutique=dict(nome='BOUTIQUE',sub='HAND WIRED',casco=('madeira',None),painel=('marfim',(.60,.52,.37)),tx=(.075,.030,.015),est='copo',frente='fenda',em='baixo',metal='latao',luz=(.10,.85,.55),vivo=None))
KNOBS_CAB=(('GAIN',.5),('BASS',.5),('MIDDLE',.55),('TREBLE',.6),('PRESENCE',.4),('MASTER',.45),('LEVEL',.66))
def _painel(c):
    k,q=c['painel']
    if k in ('ouro','prata','chumbo'): return escovado('painel'+k,q,.30 if k!='chumbo' else .38)
    return pintura(q,0,.25,.36)
def cabecote(estilo='original',at=(0,0,0),rot=0,ligado=True,valores=None,w=.68,h=.255,d=.24,canal=0):
    # cabeçote de válvulas; pés, alça, painel com sete knobs, entrada, canal, lâmpada e chaves
    c=CABECOTES[estilo]; t=tinta(c['tx']); met={'latao':latao,'cromo':cromo,'preto':preto}[c['metal']](); z0=.016; k,q=c['casco']; pw=.022
    casco=tolex(q) if k=='tolex' else pintura(q,.35,.5,.42) if k=='metal' else nogueira(2.2,0); P=gabinete(w,h,d,z0,casco,pw,.018 if k!='metal' else .006,.004 if k!='metal' else .0015)
    x0,x1,a,b=-w/2+pw,w/2-pw,z0+pw,z0+h-pw; ph=.092; frente=.006          # vão da frente
    pz0,pz1=(a,a+ph) if c['em']=='baixo' else (b-ph,b); g0,g1=(pz1,b) if c['em']=='baixo' else (a,pz0)
    P.append(bx((x0,frente,pz0),(x1,frente+.004,pz1),_painel(c),.0008)); P.append(box((x0,frente+.004,pz0),(x1,d-.03,pz0+.004 if c['em']=='baixo' else pz0+.004),preto(),0)); P.append(box((x0,frente+.02,pz1-.004),(x1,d-.03,pz1),preto(),0))
    P+=[p for sx in (-1,1) for sz in (pz0+.008,pz1-.008) for p in parafuso((sx*(x1-.008),frente,sz),.0030,FRENTE)]
    f=c['frente']; gm=(g0+g1)/2; gh=g1-g0
    if f in ('valvulas','colmeia','fenda'):
        fio=_m('fio'+estilo,lambda:mat('fio',(.45,.31,.12) if f!='colmeia' else (.05,.052,.056),.34,.9))
        if f=='fenda':                                                         # tampa de madeira com janela comprida
            P.append(plate(rect(x0,g0,x1,g1),[rr(.36,gh*.62,.030,8,0,gm)],.012,nogueira(3.1,0),(0,frente+.008,0),'xz',.0015)); P.append(tubo([(x,frente+.0005,z) for x,z in rr(.36,gh*.62,.030,8,0,gm)],.0022,met,True,False)); P.append(colmeia(-.185,.185,gm-gh*.34,gm+gh*.34,frente+.016,fio,.0105,.0011))
        else: P.append(colmeia(x0,x1,g0,g1,frente+.004,fio,.0088 if f=='valvulas' else .0135,.0013 if f=='valvulas' else .0030,.0014))
        vm=ligado and f!='colmeia'
        if f!='colmeia':
            for i,(x,hh,r) in enumerate(((-.265,.062,.0105),(-.225,.062,.0105),(-.185,.062,.0105),(-.120,.092,.018),(-.066,.092,.018),(.066,.092,.018),(.120,.092,.018),(.190,.060,.0105),(.235,.060,.0105))):
                if f=='fenda' and abs(x)>.18: continue
                P+=valvula(x,.075+.012*(i%2),g0+.004,hh,r,9 if vm else .02)
        else: P+=[box((x0+.03,.10,g0+.012),(x1-.03,.104,g0+.018),luzinha(c['luz'],14 if ligado else .01),0)]
        P.append(box((-.29,.13,g0),(.29,.20,g1-.015),_m('trafo',lambda:mat('trafo',(.03,.03,.032),.5,.5)),0))
    else: P.append(bx((x0,frente+.001,g0),(x1,frente+.008,g1),trama(*f),.002))
    if c['vivo']: v=tinta(c['vivo']); e=.0012; P.append(tubo([(x,frente-.001,z) for x,z in ((x0+e,g0+e),(x1-e,g0+e),(x1-e,g1-e),(x0+e,g1-e))],.0026,v,True,False))
    # plaqueta com o nome
    nw=.030*len(c['nome'])*.62+.03; zz=gm if f!='fenda' else None
    if f=='fenda': P.append(letra(c['nome'],(x0+.082,frente+.0014,gm+.006),.021,met,F_NOME,(math.pi/2,0,0),alto=.0008)); P.append(letra(c['sub'],(x0+.082,frente+.0014,gm-.016),.0062,met,rot=(math.pi/2,0,0),esp=1.3,alto=.0004)); P.append(letra('No. 07',(x1-.082,frente+.0014,gm),.014,met,F_NOME,(math.pi/2,0,0),alto=.0006))
    else:
        px=0 if f in('valvulas','colmeia') else x0+nw/2+.03; P+=[bx((px-nw/2,frente-.004,zz-.018),(px+nw/2,frente+.002,zz+.018),met if c['metal']!='preto' else escovado('placa',(.5,.5,.52),.3),.0015),letra(c['nome'],(px,frente-.00405,zz+.0045),.0235,tinta((.02,.012,.008)),F_NOME,(math.pi/2,0,0),esp=1.06),letra(c['sub'],(px,frente-.00405,zz-.0115),.0052,tinta((.02,.012,.008)),rot=(math.pi/2,0,0),esp=1.4)]
    # painel
    pm=(pz0+pz1)/2+.006; y=frente-.00006; L=lambda s,x,z,q=.0066,**kw:P.append(letra(s,(x,y,z),q,t,rot=(math.pi/2,0,0),esp=1.10,**kw))
    kr=.0150; xs=[-.170+i*.0575 for i in range(7)]
    for i,(n,v) in enumerate(KNOBS_CAB): v=valores[i] if valores else v; P.append(knob(c['est'],kr,v,(xs[i],frente,pm),FRENTE)); P+=escala((xs[i],y,pm),kr,t,FRENTE,11,5,.0046); L(n,xs[i],pm-kr-.0165)
    P+=[cyl((x0+.034,frente,pm),(x0+.034,frente-.004,pm),.0098,cromo(),n=6,smooth=False,bv=.0004),cyl((x0+.034,frente,pm),(x0+.034,frente-.0065,pm),.0072,cromo(),n=32),cyl((x0+.034,frente-.0066,pm),(x0+.034,frente-.0068,pm),.0048,borracha(),n=24)]; L('INPUT',x0+.034,pm-.0315)
    P+=alavanca((x0+.088,frente,pm),canal,FRENTE,1.25); L('CHANNEL',x0+.088,pm-.0315)
    for s,x in (('CLEAN',-.0155),('LEAD',.0155)): L(s,x0+.088+x,pm+.013,.0042)
    lx=x1-.072; P+=[torno([(.0125,0),(.0125,.003),(.0105,.005),(.0090,.005)],met if c['metal']!='preto' else cromo(),n=40),ball((0,0,.0030),.0092,luzinha(c['luz'],7) if ligado else mat('off',(.1,.02,.02),.1),24,(1,1,.62))]; monta(P[-2:],mw=Matrix.Translation((lx,frente,pm))@FRENTE); L('POWER',lx,pm-.0315)
    P+=alavanca((x1-.030,frente,pm),0,FRENTE@Matrix.Rotation(math.pi/2,4,'Z'),1.35); L('ON',x1-.030,pm+.020,.0048); L('STANDBY',x1-.030,pm-.0315,.0056)
    P+=alca(.19,d,z0+h,borracha() if k!='madeira' else _m('couro alca',lambda:mat('couro',(.13,.045,.018),.42)),met); P+=[cyl((sx*(w/2-.06),yy,0),(sx*(w/2-.06),yy,z0+.001),.017,borracha(),r2=.020,n=28,bv=.002) for sx in (-1,1) for yy in (.045,d-.045)]
    if k=='tolex': P+=[cantoneira(sx*w/2,0,z0+(h if sz>0 else 0),sx,sz,met,.026) for sx in (-1,1) for sz in (-1,1)]
    o=_fim(P,at,rot)
    if ligado and f in('valvulas','fenda'): l=area(o.matrix_basis@Vector((0,.05,g1-.006)),o.matrix_basis@Vector((0,.07,g0)),.5,.03,.55,(1,.36,.10))
    return o
def cantoneira(x,y,z,sx,sz,m,t=.03):
    # canto metálico dobrado, um milímetro para fora da caixa
    e=.0012; return bx((x+sx*e,y-e,z+sz*e),(x-sx*t,y+t,z-sz*t),m,t*.36,5)
def falante(x,z,y,r=.150):
    # alto-falante de 12 pol. visto de frente: aro, suspensão ondulada, cone de papel e calota
    pa=_m('papel cone',lambda:_papel()); P=[torno([(r,0),(r,.004),(r*.93,.006),(r*.92,.002)],preto(),n=72),torno([(r*.925,.003)]+[(r*(.925-.075*i/16),.003+.0022*abs(math.sin(i*math.pi/5.4))) for i in range(17)]+[(r*.845,.001),(r*.60,-.022),(r*.30,-.045),(r*.27,-.047)],pa,n=96),torno([(r*.30,-.046),(r*.25,-.036),(r*.15,-.028),(0,-.025)],_m('calota',lambda:mat('calota',(.035,.033,.030),.55)),n=64)]
    P+=[p for i in range(8) for p in [cyl((r*.965*math.cos(i*math.pi/4+.39),r*.965*math.sin(i*math.pi/4+.39),.003),(r*.965*math.cos(i*math.pi/4+.39),r*.965*math.sin(i*math.pi/4+.39),.008),.004,cromo(),n=6)]]
    return monta(P,mw=Matrix.Translation((x,y,z))@FRENTE)
def _papel():
    m=mat('papel cone',(.040,.036,.031),.82); g=G(m); s=g.n.new('ShaderNodeSeparateXYZ'); g.t.links.new(g.co(),s.inputs[0]); g.out(Normal=g.bump(g('TexNoise',Vector=g.co(),Scale=420,Detail=5),.4,.0008),Base_Color=g.mix(1,(.050,.045,.038,1),g.ramp(g('TexNoise',Vector=g.co(),Scale=14,Detail=7),(.3,.6),(.7,1.1)),'MULTIPLY')); return m
FAL4=((-.176,.216),(.176,.216),(-.176,.562),(.176,.562))
def caixa(estilo='original',at=(0,0,0),rot=0,w=.76,h=.76,d=.36,furo=.10,pano=True,falantes=True,fal=None,raio=.150,placa='4 × 12'):
    # caixa com alto-falantes atrás do tecido (fal = centros x, z; padrão 4x12); pano=False mostra os cones. Combina com cabecote(estilo).
    c=CABECOTES[estilo]; k,q=c['casco']; met={'latao':latao,'cromo':cromo,'preto':preto}[c['metal']](); casco=tolex(q) if k=='tolex' else pintura(q,.35,.5,.42) if k=='metal' else trama(*q,.0030,0) if k=='tecido' else nogueira(1.7,0); z0=.03; H=h-z0; pw=.024
    P=gabinete(w,H,d,z0,casco,pw,.016,.004); x1=w/2-pw; a,b=z0+pw,h-pw; yb=.030; fal=fal or FAL4; bf=_m('baffle',lambda:mat('baffle',(.016,.015,.015),.75))
    P.append(plate(rect(-x1,a,x1,b),[ring(x,z,raio*.953,48) for x,z in fal],.016,bf,(0,yb+.008,0),'xz'))
    if falantes:
        for x,z in fal: P+=falante(x,z,yb+.018,raio)
    P+=[tubo([(x,.010,z) for x,z in ((-x1+.002,a+.002),(x1-.002,a+.002),(x1-.002,b-.002),(-x1+.002,b-.002))],.0032,tinta(c['vivo'] or (.40,.28,.11)),True,False)]
    if pano:
        f=c['frente'] if isinstance(c['frente'],tuple) else {'original':((.030,.026,.022),(.155,.120,.070)),'modern':((.018,.018,.019),(.045,.046,.048)),'boutique':((.42,.33,.20),(.22,.13,.06))}[estilo]
        P.append(malha('pano',[(-x1,.012,a),(x1,.012,a),(x1,.012,b),(-x1,.012,b)],[(0,1,2,3)],trama(f[0],f[1],.0021,furo)))
    nx=-x1+.075; P+=[bx((nx-.045,.004,b-.040),(nx+.045,.010,b-.016),met if c['metal']!='preto' else aluminio(),.0012),letra(placa,(nx,.00395,b-.028),.0135,tinta((.02,.012,.008)),F_NOME,(math.pi/2,0,0),esp=1.1)]
    for sx in (-1,1):
        P+=[bx((sx*(w/2-.004),d/2-.075,h*.56),(sx*(w/2+.003),d/2+.075,h*.56+.085),preto(),.003),bx((sx*(w/2+.0025),d/2-.055,h*.56+.018),(sx*(w/2+.0036),d/2+.055,h*.56+.066),borracha(),.0005)]
        for y in (.05,d-.05): P.append(cyl((sx*(w/2-.06),y,0),(sx*(w/2-.06),y,z0+.002),.022,borracha(),r2=.027,n=28,bv=.003))
        if k!='madeira': P+=[cantoneira(sx*w/2,0,z0 if sz<0 else h,sx,sz,met if k=='tolex' else preto(),.040) for sz in (-1,1)]
    return _fim(P,at,rot)

# ---- rack e compressor ----
def medidor(w,h,val=.55,ligado=True):
    # medidor de agulha iluminado, virado para -Y, centro na origem
    f=_m('mostrador%s'%ligado,lambda:mat('mostrador',(.75,.64,.42),.6,emit=(1,.76,.42),es=1.1 if ligado else .0)); k=tinta((.03,.02,.015)); v=tinta((.55,.03,.02)); e=-.0022; cz=-h*.42; r=h*.72
    P=[plate(rr(w+.012,h+.012,.005,5),[rr(w,h,.003,4)],.010,baquelite(),(0,-.005,0),'xz',.0012),box((-w/2-.002,-.0020,-h/2-.002),(w/2+.002,0,h/2+.002),f,0)]
    A=lambda u:math.radians(138-96*u); pt=lambda u,q:(q*1.25*math.cos(A(u)),e,cz+q*math.sin(A(u)))
    P+=[tubo([pt(i/30,r) for i in range(22)],.00030,k),tubo([pt(i/30,r) for i in range(21,31)],.00075,v)]
    for i,n in enumerate(('20','10','7','5','3','1','0','1','3')): u=(0,.2,.32,.43,.55,.66,.72,.84,1)[i]; P+=[tubo([pt(u,r),pt(u,r*1.09)],.0003,k if i<7 else v,smooth=False),letra(n,pt(u,r*1.18),h*.088,k if i<7 else v,rot=(math.pi/2,0,0))]
    P+=[letra('GAIN REDUCTION',(0,e,cz+h*.30),h*.066,k,rot=(math.pi/2,0,0),esp=1.2),letra('dB',(0,e,cz+h*.44),h*.095,k,F_NOME,(math.pi/2,0,0))]
    q=pt(val or 0,r*1.05); P+=[] if val is None else [tubo([(0,-.0042,cz),(q[0],-.0042,q[2])],.00035,tinta((.01,.01,.01)),smooth=False)]; P+=[cyl((0,-.001,cz-.002),(0,-.0065,cz-.002),h*.10,baquelite(),n=32,bv=.001)]
    P.append(malha('vidro',[(-w/2,-.0085,-h/2),(w/2,-.0085,-h/2),(w/2,-.0085,h/2),(-w/2,-.0085,h/2)],[(0,1,2,3)],vidro_v())); return P
U=.0445
def compressor(at=(0,0,0),rot=0,valores=(.45,.35,.55,.4,.6),agulha=.42,ligado=True,cor=(.026,.034,.045)):
    # Punho: compressor de 2U com medidor de agulha
    W,H=.482,2*U-.001; t=tinta((.78,.72,.58)); y=-.00006; P=[bx((-W/2,0,0),(W/2,.004,H),pintura(cor,.5,.35,.36),.0008),box((-.218,.004,.003),(.218,.22,H-.003),preto(),0)]; zc=H/2
    P+=[p for s in (-1,1) for z in (.012,H-.012) for p in parafuso((s*(W/2-.009),0,z),.0040,FRENTE)]
    P+=[p for s in (-1,1) for p in (bx((s*(W/2-.022)-.004,-.030,.018),(s*(W/2-.022)+.004,-.022,H-.018),cromo(),.003),cyl((s*(W/2-.022),0,.022),(s*(W/2-.022),-.026,.022),.004,cromo(),n=16),cyl((s*(W/2-.022),0,H-.022),(s*(W/2-.022),-.026,H-.022),.004,cromo(),n=16))]
    P+=[letra('GRIP',(-.166,y,zc+.012),.0235,t,F_NOME,(math.pi/2,0,0),esp=1.05),letra('TUBE COMPRESSOR',(-.166,y,zc-.006),.0049,t,rot=(math.pi/2,0,0),esp=1.25)]
    P+=led((-.186,0,zc-.024),(1,.05,.02),ligado,.0028,FRENTE)+alavanca((-.150,0,zc-.024),1,FRENTE,1.1); P+=monta(medidor(.088,.062,agulha,ligado),(-.062,0,zc))
    for i,(n,x,r) in enumerate((('SUSTAIN',.022,.0135),('ATTACK',.068,.0105),('RELEASE',.106,.0105),('BLEND',.144,.0105),('LEVEL',.190,.0135))): P.append(knob('torneado',r,valores[i],(x,0,zc+.006),FRENTE)); P+=escala((x,y,zc+.006),r,t,FRENTE,11,5,.0040); P.append(letra(n,(x,y,zc-.0275),.0050,t,rot=(math.pi/2,0,0),esp=1.12))
    return _fim(P,at,rot)
def rack(at=(0,0,0),rot=0,ligado=True,pe=.30,**kw):
    # móvel de nogueira de 4U: respiro, Punho, painel de conexões com cabos; pés de palito
    n=nogueira(2.6,0); nv=nogueira(2.6,2); W=.482; h=4*U+.004; e=.018; D=.30; z=pe+e; k=preto(); P=[bx((-W/2-e,-.012,pe),(W/2+e,D,pe+e),n,.002),bx((-W/2-e,-.012,z+h),(W/2+e,D,z+h+e),n,.002)]+[bx((s*(W/2+e/2)-e/2,-.012,z),(s*(W/2+e/2)+e/2,D,z+h),nv,.002) for s in (-1,1)]+[box((-W/2,D-.01,z),(W/2,D-.004,z+h),k,0)]
    P+=[cyl((sx*(W/2-.03),yy,pe),(sx*(W/2+.015),yy+(-.02 if yy<.1 else .03),0),.013,nv,r2=.008,n=20) for sx in (-1,1) for yy in (.03,D-.05)]
    zt=z+3*U; pr=pintura((.03,.03,.032),.4,.3,.42); P+=[plate(rect(-W/2,zt+.0005,W/2,zt+U-.0005),[rr(.030,.0055,.0027,4,-.175+i*.050,zt+.0135+j*.009) for i in range(8) for j in range(3)],.002,pr,(0,.001,0),'xz'),box((-.21,.04,zt),(.21,.05,zt+U),k,0)]
    P.append(bx((-W/2,0,z+.0005),(W/2,.003,z+U-.0005),pr,.0006)); J=[]
    for j in range(2):
        for i in range(16): x=-.195+i*.026; zz=z+.0135+j*.018; P+=[cyl((x,0,zz),(x,-.0025,zz),.0062,cromo(),n=20),cyl((x,-.0026,zz),(x,-.0028,zz),.0036,k,n=16)]; J.append((x,zz))
    for a,b,c in ((17,6,(.40,.03,.02)),(20,27,(.55,.40,.06)),(9,14,(.02,.10,.22)),(29,23,(.013,.013,.014))):
        p,q=J[a],J[b]; m=tinta(c); P+=[cyl((u[0],-.002,u[1]),(u[0],-.030,u[1]),.0048,m,n=20,bv=.0008) for u in (p,q)]; s=abs(p[0]-q[0]); P.append(cabo([(p[0],-.028,p[1]),(p[0],-.050,p[1]-.002),(p[0]*.7+q[0]*.3,-.066,min(p[1],q[1])-.03-s*.22),(p[0]*.3+q[0]*.7,-.066,min(p[1],q[1])-.03-s*.22),(q[0],-.050,q[1]-.002),(q[0],-.028,q[1])],.0021,m))
    P+=[p for s in (-1,1) for zz in (zt+.010,z+.010) for p in parafuso((s*(W/2-.009),0,zz),.0040,FRENTE)]
    a=compressor((0,0,z+U+.0005),0,ligado=ligado,**kw); b=join(P); monta([a,b],at,rot); return [a,b]

# ---- microfone ----
def _tela():
    def mk():
        m=mat('tela mic',(.42,.41,.40),.34,1); g=G(m); u=g('SeparateXYZ',Vector=g.co()); s=g.n.new('ShaderNodeSeparateXYZ'); g.t.links.new(g.co(),s.inputs[0]); f=lambda a:g.math('ABSOLUTE',g.math('SINE',g.math('MULTIPLY',a,2100)))
        h=g.math('MULTIPLY',f(g.math('ADD',s.outputs[0],s.outputs[2])),f(g.math('SUBTRACT',s.outputs[0],s.outputs[2]))); g.out(Base_Color=g.mix(g.ramp(h,(.04,1.0),(.30,0.)),(.50,.49,.47,1),(.02,.02,.02,1)),Normal=g.bump(h,.7,.0008,None)); return m
    return _m('tela mic2',mk)
def microfone(ponta,direcao,at=None,lado=-1,braco=.42,altura=None,cabo_=True):
    # microfone dinâmico de instrumento em pedestal baixo de base redonda. ponta = grade do microfone; direcao = para onde aponta;
    # at = (x,y) da base (padrão: atrás e ao lado da ponta); lado = de que lado fica o pedestal
    p=Vector(ponta); d=Vector(direcao).normalized(); q=d.to_track_quat('Z','Y').to_matrix().to_4x4(); c=escovado('corpo mic',(.20,.195,.185),.36,2,.4); k=preto(); cr=cromo()
    B=[torno([(.0098,-.168),(.0112,-.164),(.0118,-.150),(.0125,-.125),(.0128,-.080),(.0145,-.064),(.0190,-.052),(.0200,-.047)],c,n=64),torno([(.0200,-.047),(.0212,-.046),(.0212,-.040),(.0202,-.039)],latao(),n=64),torno([(.0200,-.039),(.0200,-.012),(.0190,-.005),(.0160,-.0012),(.010,0),(0,.0003)],_tela(),n=64),torno([(.0203,-.0255),(.0207,-.0245),(.0207,-.0225),(.0203,-.0215)],cr,n=64),cyl((0,0,-.168),(0,0,-.176),.0088,cr,n=32),cyl((0,0,-.174),(0,0,-.225),.0092,k,r2=.0060,n=32,bv=.001)]
    B+=[torno([(.0128,-.128),(.0165,-.128),(.0165,-.098),(.0128,-.098)],borracha(),n=48)]; mic=join(B); mic.matrix_world=Matrix.Translation(p)@q
    s=p-d*.113; hz=Vector((d.x,d.y,0)).normalized(); lat=Vector((-hz.y,hz.x,0))*-lado; j=s-Vector((0,0,.030)); base=Vector((*at,0)) if at else Vector((j.x,j.y,0))+lat*-braco*.75-hz*braco*.75; topo=Vector((base.x,base.y,altura or max(.16,j.z-.05))); u=(j-topo).normalized(); T=[]
    T+=[cyl(s-Vector((0,0,.012)),j,.0075,borracha(),n=24,bv=.002),cyl(j+u*.012,j-u*.026,.0085,cr,n=28,bv=.001),cyl(j,topo-u*.13,.0062,cr,n=24),cyl(topo-u*.10,topo-u*.145,.013,k,n=28,bv=.003)]
    T+=[cyl(topo-Vector((0,0,.03)),topo+Vector((0,0,.012)),.013,k,n=32,bv=.002),cyl(topo+hz*.022,topo-hz*.022,.0135,k,n=32,bv=.002),cyl(topo+hz*.022,topo+hz*.045,.0050,cr,n=12),bx(tuple(topo+hz*.045-Vector((.004,.004,.013))),tuple(topo+hz*.045+Vector((.004,.004,.013))),k,.002)]
    T+=[cyl((base.x,base.y,.02),topo,.0095,cr,n=28),cyl((base.x,base.y,.02),(base.x,base.y,topo.z*.55),.0125,k,n=28),cyl((base.x,base.y,topo.z*.55-.02),(base.x,base.y,topo.z*.55+.012),.0165,k,n=28,bv=.003),torno([(.098,0),(.100,.004),(.098,.013),(.090,.019),(.030,.024),(.020,.034),(.0145,.036)],_m('ferro',lambda:_ferro()),(base.x,base.y,0),72)]
    O=[mic,join(T)]
    if cabo_:
        f=p-d*.222; m=topo-u*.02; O.append(cabo([f,f-d*.05+Vector((0,0,-.006)),f-d*.09+Vector((0,0,-.05)),(f*.5+m*.5)+Vector((0,0,-.09)),m+Vector((0,0,-.05)),m+Vector((.012,-.012,-.12)),(base.x+.016,base.y-.016,topo.z*.4),(base.x+.03,base.y-.05,.03),(base.x+.07,base.y-.11,.005),(base.x+lat.x*-.3,base.y-.16,.004),(base.x+lat.x*-.8,base.y+.05,.004)],.0031))
    return O
def _ferro():
    m=mat('ferro',(.020,.020,.021),.5,.3); g=G(m); g.out(Normal=g.bump(g('TexNoise',Vector=g.co(),Scale=700,Detail=3),.4,.0006)); return m

# ---- cenário miúdo ----
def tapete(w=2.4,d=1.7,at=(0,0,0),rot=0,cores=((.20,.022,.018),(.022,.028,.070),(.38,.27,.14),(.10,.030,.022))):
    # tapete de nós: desenho em espelho, borda dupla, pelo gasto e franja
    a,b,c,e=cores; m=mat('tapete rig',rough=1); g=G(m); P=g.co(); s=g.n.new('ShaderNodeSeparateXYZ'); g.t.links.new(g('VectorMath',I0=P,I1=g('VectorMath',operation='SCALE',I0=g('TexNoise','Color',Vector=P,Scale=9,Detail=2),Scale=.012)),s.inputs[0]); no=.0042
    nx=lambda v:g.math('MULTIPLY',g.math('ROUND',g.math('DIVIDE',v,no)),no); ax=g.math('ABSOLUTE',nx(s.outputs[0])); ay=g.math('ABSOLUTE',nx(s.outputs[1])); bd=g.math('MAXIMUM',g.math('SUBTRACT',ax,w/2-.24),g.math('SUBTRACT',ay,d/2-.24)); v=g('CombineXYZ',X=ax,Y=ay)
    f1=g.ramp(g('TexVoronoi',Vector=v,Scale=7.5,distance='MANHATTAN'),(0,c),(.10,e),(.22,a),(.40,tuple(q*.8 for q in a)),(.47,b),(.55,a),interp='CONSTANT'); f2=g.ramp(g('TexVoronoi',Vector=v,Scale=13,distance='CHEBYCHEV'),(0,c),(.14,a),(.28,b),(.44,tuple(q*.7 for q in b)),interp='CONSTANT')
    k=g.mix(g.math('GREATER_THAN',bd,0),f1,f2); fita=lambda p,q:g.math('LESS_THAN',g.math('ABSOLUTE',g.math('SUBTRACT',bd,p)),q)
    k=g.mix(g.math('MAXIMUM',fita(.012,.012),fita(.205,.014)),k,(*c,1)); k=g.mix(fita(.036,.008),k,(*b,1)); u=g.ramp(g('TexNoise',Vector=P,Scale=2.6,Detail=8),(.3,.50),(.65,1.0)); pel=g('TexNoise',Vector=P,Scale=620,Detail=4)
    k=g.mix(.75,k,u,'MULTIPLY'); k=g.mix(.55,k,g.ramp(pel,(.3,.35),(.65,1.25)),'MULTIPLY'); no2=g('TexVoronoi',Vector=P,Scale=1/no); g.out(Base_Color=k,Normal=g.bump(pel,.9,.004,g.bump(g.math('SUBTRACT',1,no2),.5,.002)),Sheen_Weight=.25,Specular_IOR_Level=.1)
    from mathutils import noise
    t=grid(lambda i,j:((i-.5)*w,(j-.5)*d,.009+.0035*noise.noise(Vector((i*w*2.1,j*d*2.1,3)))),90,64,m,True,.006); P2=[]; fr=fabric('franja rig',(.40,.33,.22))
    for i in range(int(d/.0105)):
        for sx in (-1,1): y=-d/2+.005+i*.0105; r=random.uniform; P2.append(tubo([(sx*w/2,y,.008),(sx*(w/2+.02),y+r(-.004,.004),.006),(sx*(w/2+.045+r(0,.014)),y+r(-.012,.012),.0025)],.0016,fr,res=4))
    o=[t,join(P2)]; monta(o,at,rot); return o
