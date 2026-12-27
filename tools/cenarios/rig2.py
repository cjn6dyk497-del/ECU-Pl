# Rig 2: o equipamento dentro dos lugares, e as peças de frente para a parte de baixo da janela.
#   python rig2.py cena <lugar> [largura] [amostras]   -> fundo e camadas (cabeçotes, caixas, microfones, pedais apagados)
#   python rig2.py placas <lugar> [largura] [amostras] -> só a pedaleira, vazia e com cada pedal nos oito lugares (sobre o fundo de 'cena')
#   python rig2.py pecas [amostras]                    -> cabeçotes, compressor e pedais de frente, sem knobs, e as tiras de knobs
# Grava em $RIG2_DST (padrão: plugins/Rig2/assets). O lugar vem do script dele, sem mudanças.
import sys, os, math, random, json, time
sys.dont_write_bytecode=True
AQUI=os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0,AQUI)
import numpy as np, bpy
from mathutils import Vector, Matrix
import rlib as R, equipamentos as E, captacao as C, objetos as O
DST=os.environ.get('RIG2_DST',os.path.join(AQUI,'../../plugins/Rig2/assets')); TMP=os.environ.get('RIG2_TMP','/tmp/rig2'); os.makedirs(DST,exist_ok=True); os.makedirs(TMP,exist_ok=True)
CABECAS=('original','american','british','modern','boutique'); CAIXAS=('classic','modern','open','tweed','tens'); MICS=('dynamic','ribbon','condenser','tube'); PEDAIS=('faisca','brasa','dobra','eco','mola','coice','onda','pulso','goela','oitava','nuvem')
TOPO=.762                                      # todas as caixas acabam nesta altura: o cabeçote não muda de lugar
# origem do equipamento na sala (x, y), giro, e olho e alvo da câmera em relação a ela; exposição
OLHO,ALVO_CAM=(.38,-3.0,1.62),(.36,-.16,.44)
LUGARES=dict(
 studio=((3.3,-4.2),0,OLHO,ALVO_CAM,1.25),
 club=((4.4,-4.6),0,(.38,-3.0,1.55),(.38,0,.56),1.5),
 livingroom=((2.1,-2.2),0,OLHO,ALVO_CAM,1.3),
 warehouse=((14.5,-9),0,(.38,-3.0,1.42),(.38,0,.57),.25))
LENTE=dict(studio=27.5,livingroom=27.5,club=24.5,warehouse=24.5)
def novos(f,*a,**k):
    antes=set(bpy.data.objects); f(*a,**k); return [o for o in bpy.data.objects if o not in antes]
def apoio(h):
    # baú de estrada: levanta as caixas pequenas
    w,d=.72,.37; k=E.pintura((.020,.020,.022),0,.5,.5); al=E.aluminio(); P=[E.bx((-w/2,0,.02),(w/2,d,h),k,.004)]
    for z in (.022,h-.002): P+=[E.bx((-w/2-.002,-.002,z-.012),(w/2+.002,.012,z+.002),al,.002)]
    for x in (-w/2,w/2): P+=[E.bx((x-.012,-.002,.02),(x+.012,.012,h),al,.002)]
    for x in (-.2,.2): P+=[E.bx((x-.032,-.006,h*.45-.02),(x+.032,.002,h*.45+.03),E.cromo(),.004)]
    P+=[R.ball((sx*(w/2-.02),.004,z),.011,al,16) for sx in (-1,1) for z in (.032,h-.012)]
    return E.join(P)
def caixa(qual):
    if qual=='classic': return novos(E.caixa,'british')
    if qual=='modern': return novos(E.caixa,'modern')
    def f():
        h={'open':.50,'tweed':.50,'tens':.62}[qual]; z=TOPO-.002-h; b=apoio(z)
        if qual=='open': E.caixa('american',(0,0,z),0,.72,h,.30,fal=((-.17,.265),(.17,.265)),placa='2 × 12')
        if qual=='tweed': E.caixa('tweed',(0,0,z),0,.66,h,.28,fal=((0,.265),),placa='1 × 12')
        if qual=='tens': E.caixa('original',(0,0,z),0,.70,h,.30,fal=((-.145,.19),(.145,.19),(-.145,.46),(.145,.46)),raio=.125,placa='4 × 10')
    return novos(f)
ALVO=(-.176,-.045,.500)                        # onde a ponta do microfone fica: na frente do cone, perto do centro
HASTE=dict(ribbon=0,tube=.110,condenser=.09)    # recuo da haste em cada modelo
def mic(qual):
    if qual=='dynamic': return novos(E.microfone,ALVO,(.12,1,-.03))
    def f():
        # os microfones da Sala, com a cápsula baixada até o cone; o pedestal some no chão
        P=getattr(C if hasattr(C,qual) else O,qual)(); o=E.join([p for p in P if p]); bpy.context.view_layer.update(); o.matrix_world=Matrix.Translation((ALVO[0],ALVO[1]-.035,ALVO[2]-1.5))@Matrix.Rotation(math.pi,4,'Z')@o.matrix_world
        bm=o.data; import bmesh; b=bmesh.new(); b.from_mesh(bm); inv=o.matrix_world.inverted(); p=inv@Vector((ALVO[0],ALVO[1],.030)); n=(inv.to_3x3()@Vector((0,0,1))).normalized(); bmesh.ops.bisect_plane(b,geom=b.verts[:]+b.edges[:]+b.faces[:],plane_co=p,plane_no=n,clear_inner=True); b.to_mesh(bm); b.free()
        q=O.base_redonda(0,.105); w=E.join(q) if len(q)>1 else q[0]; w.location=(ALVO[0],ALVO[1]-.035-HASTE[qual],0)
    return novos(f)
def ajusta(objs,M):
    bpy.context.view_layer.update()
    for o in objs:
        if o.parent is None: o.matrix_world=M@o.matrix_world
def camera(M,olho,alvo,foco,lente=29,f=5.0):
    c=bpy.data.cameras.new('rig'); o=bpy.data.objects.new('rig',c); R.sc.collection.objects.link(o); R.sc.camera=o
    p,q=M@Vector(olho),M@Vector(alvo); o.location=p; o.rotation_euler=(q-p).to_track_quat('-Z','Y').to_euler(); c.sensor_width=36; c.lens=lente; c.clip_start=.05; c.clip_end=2000
    c.dof.use_dof=True; c.dof.focus_distance=foco; c.dof.aperture_fstop=f; c.dof.aperture_blades=8; return o
def lugar(nome):
    s=open(os.path.join(AQUI,nome+'.py')).read(); s=s[:s.rindex("deliver('")]; s=s[:s.rfind('\n')+1] if 'if __name__' in s[s.rfind('\n'):] else s
    exec(compile(s,nome,'exec'),{'__name__':'sala','__file__':os.path.join(AQUI,nome+'.py')}); R.sc=bpy.context.scene
def limpa(M,volumes,sala):
    # tira da frente os móveis do lugar que cairiam em cima do equipamento ou da câmera
    bpy.context.view_layer.update(); I=M.inverted(); n=[]
    for o in sala:
        if o.type!='MESH' or o.hide_render: continue
        b=[I@(o.matrix_world@Vector(c)) for c in o.bound_box]; lo=[min(q[i] for q in b) for i in range(3)]; hi=[max(q[i] for q in b) for i in range(3)]
        if max(hi[0]-lo[0],hi[1]-lo[1])>3.4 or hi[2]<.03: continue
        if any(all(lo[i]<v[1][i] and hi[i]>v[0][i] for i in range(3)) for v in volumes): o.hide_render=True; n.append(o.name)
    print('escondidos',len(n),n[:12],flush=True)
def configura(rx,ry,spp,exp,transp=False,look='AgX - Medium High Contrast'):
    sc=R.sc; sc.render.engine='CYCLES'; c=sc.cycles; c.samples=spp; c.use_adaptive_sampling=True; c.adaptive_threshold=.05 if spp<40 else .02; c.adaptive_min_samples=min(spp,16); c.use_denoising=True; c.denoiser='OPENIMAGEDENOISE'; c.denoising_input_passes='RGB_ALBEDO_NORMAL'
    c.max_bounces=7; c.diffuse_bounces=4; c.glossy_bounces=4; c.transmission_bounces=6; c.transparent_max_bounces=16; c.sample_clamp_indirect=5; c.caustics_reflective=c.caustics_refractive=False; c.blur_glossy=.6
    r=sc.render; r.resolution_x=rx; r.resolution_y=ry; r.resolution_percentage=100; r.threads_mode='FIXED'; r.threads=int(os.environ.get('SALA_THREADS',4)); r.film_transparent=transp; r.use_persistent_data=True
    v=sc.view_settings; v.view_transform='AgX'; v.look=look; v.exposure=exp; s=r.image_settings; s.file_format='PNG'; s.color_mode='RGBA' if transp else 'RGB'; s.color_depth='8'
def foto(nome,corte=None):
    # corte em pixels (x0, y0, x1, y1), y para baixo; devolve a imagem salva
    r=R.sc.render; t=time.time(); r.use_border=r.use_crop_to_border=corte is not None
    if corte: W,H=r.resolution_x,r.resolution_y; r.border_min_x=corte[0]/W; r.border_max_x=corte[2]/W; r.border_min_y=1-corte[3]/H; r.border_max_y=1-corte[1]/H
    r.filepath=os.path.join(TMP,nome+'.png'); bpy.ops.render.render(write_still=True); print('FOTO',nome,'%.0f s'%(time.time()-t),flush=True); return r.filepath
def retangulo(objs,rx,ry,folga=10):
    # onde os objetos caem na tela
    from bpy_extras.object_utils import world_to_camera_view as f
    bpy.context.view_layer.update(); xs=[];ys=[]
    for o in objs:
        if o.type=='MESH':
            for c in o.bound_box: p=f(R.sc,R.sc.camera,o.matrix_world@Vector(c)); xs.append(p.x*rx); ys.append((1-p.y)*ry)
    return (max(0,int(min(xs))-folga),max(0,int(min(ys))-folga),min(rx,int(max(xs))+folga),min(ry,int(max(ys))+folga))
def visivel(objs,sim):
    for o in objs:
        if o.type!='LIGHT': o.visible_camera=sim
def cena(nome,rx=1920,spp=96,tudo=True,padrao=('classic','original','dynamic'),so_placas=False):
    ry=round(rx*454/1280); lugar(nome); (x,y),giro,olho,alvo,exp=LUGARES[nome]; sala=list(bpy.data.objects); M=Matrix.Translation((x,y,0))@Matrix.Rotation(giro,4,'Z'); random.seed(7)
    limpa(M,(((-.75,-1.9,.02),(1.45,.75,1.35)),((-.6,-3.6,.4),(1.3,-1.8,1.7))),sala)
    fixo=novos(E.tapete,2.7,1.9,(.36,-.62,0)) if nome!='livingroom' else []
    # rack em duas versões, aceso e apagado, igual no resto; a pedaleira tem oito vagas e um grupo de pedais iguais por tipo
    def par(f): random.seed(11); a=novos(f,True); random.seed(11); return a,novos(f,False)
    rack,rack0=par(lambda on:E.rack((.93,.05,0),-.16,on))
    antes=set(bpy.data.objects); base,grupo,MP=E.pedaleira8(PEDAIS if tudo or so_placas else PEDAIS[:1],(.80,-.52,.012),-.06); todos_p=[o for v in grupo.values() for o in v]; fixo+=rack+rack0+[o for o in bpy.data.objects if o not in antes]
    for o in rack0+(todos_p if tudo or so_placas else []): o.hide_render=True
    cx={q:caixa(q) for q in (CAIXAS if tudo and not so_placas else padrao[:1])}; cb={q:novos(E.cabecote,q,(0,.03,TOPO)) for q in (CABECAS if tudo and not so_placas else padrao[1:2])}; mc={q:mic(q) for q in (MICS if tudo and not so_placas else padrao[2:])}
    todos=fixo+[o for g in (cx,cb,mc) for v in g.values() for o in v]; ajusta(todos,M)
    camera(M,olho,alvo,3.0,LENTE[nome])
    # uma luz suave de cima, para o equipamento não sumir no escuro do lugar
    l=bpy.data.lights.new('rig','AREA'); l.energy=26; l.size=1.4; l.color=(1,.86,.70); o=bpy.data.objects.new('rig luz',l); R.sc.collection.objects.link(o); p=M@Vector((-1.1,-1.9,2.3)); o.location=p; o.rotation_euler=((M@Vector((.2,-.2,.5)))-p).to_track_quat('-Z','Y').to_euler()
    grupos=dict(caixa=cx,cabeca=cb,mic=mc)
    def usa(**k):
        for g,d in grupos.items():
            for q,v in d.items():
                for o in v: o.hide_render=q!=k[g]
    padrao=dict(zip(('caixa','cabeca','mic'),padrao)); info={}
    if not tudo: usa(**padrao); configura(rx,ry,spp,exp); foto(nome+'-prova'); return
    # fundo: o equipamento padrão só deixa a sombra e o reflexo
    usa(**padrao); troca=[o for g in grupos.values() for v in g.values() for o in v]; visivel(troca,False)
    for o in mc['dynamic']: o.hide_render=True                    # a sombra do microfone é desenhada na hora, porque ele anda
    configura(rx,ry,spp,exp); k=1280/rx
    def ponto(p):
        from bpy_extras.object_utils import world_to_camera_view as f
        q=f(R.sc,R.sc.camera,M@MP@Vector(p)); return [round(q.x*rx*k,2),round((1-q.y)*ry*k,2)]
    # a pedaleira: retrato vazio e um com cada pedal repetido nas oito vagas; as divisas dizem onde cortar
    c=retangulo(base+todos_p,rx,ry); placas=dict(corte=c,divisas=[ponto((E.vaga(i)-E.PASSO/2,y,.024)) for i in range(E.VAGAS+1) for y in (-.12,.075)],luzes=[[ponto((E.vaga(i)-lx,-.030-.0455,E.PH+.005)) for lx in (.0235,.031)] for i in range(E.VAGAS)],pedais=[ponto((E.vaga(i),-.030+y,z)) for i in range(E.VAGAS) for y,z in ((-.066,0),(.066,.038))])
    if so_placas:
        foto(nome+'-placa-vazia',c)
        for t,g in grupo.items():
            for o in todos_p: o.hide_render=o not in g
            foto('%s-placa-%s'%(nome,t),c)
        for o in todos_p: o.hide_render=True
        cr=retangulo(rack0,rx,ry); placas['rack']=cr; foto(nome+'-rack',cr)
        for o in rack: o.hide_render=True
        for o in rack0: o.hide_render=False
        foto(nome+'-rack-off',cr); json.dump(placas,open(os.path.join(TMP,nome+'-placas.json'),'w')); return
    foto(nome); info['rack']=[round(v*k,1) for v in retangulo(rack,rx,ry,0)]
    for o in rack: o.hide_render=True
    for o in rack0: o.hide_render=False
    for n,g in (('rack',rack0),): c=retangulo(g,rx,ry); info[n+'-off']=c; foto('%s-%s-off'%(nome,n),c)
    resto=[o for o in bpy.data.objects if o not in troca and o.type!='LIGHT']
    R.sc.render.film_transparent=True; configura(rx,ry,spp,exp,True); visivel(resto,False)
    for g,d in grupos.items():
        for q,v in d.items():
            usa(**{**padrao,g:q}); visivel(troca,False); visivel(v,True); c=retangulo(v,rx,ry); info[g+'-'+q]=c; foto('%s-%s-%s'%(nome,g,q),c)
    info['rx']=rx; info['camera']=dict(olho=olho,alvo=alvo,lente=LENTE[nome]); json.dump(info,open(os.path.join(TMP,nome+'.json'),'w'))
# ---- peças de frente ----
def palco(frente=True):
    # luz de estúdio: caixa grande em cima à esquerda, apoio à direita, e um ambiente cinza para os metais
    R._mc.clear(); E._cache.clear()                                # os materiais da cena anterior já não existem
    R.start(3); w=bpy.data.worlds.new('w'); R.sc.world=w; w.use_nodes=True; w.node_tree.nodes['Background'].inputs[0].default_value=(.34,.33,.32,1); w.node_tree.nodes['Background'].inputs[1].default_value=.55
    M=Matrix() if frente else Matrix.Rotation(-math.pi/2,4,'X')           # frente: olha para +Y; de cima: olha para -Z
    for p,e,t,c in (((-1.3,-1.6,1.7),60,1.3,(1,.95,.88)),((1.6,-1.8,.5),16,1.6,(.80,.88,1)),((0,-1.0,2.2),20,.6,(1,.97,.93))):
        l=bpy.data.lights.new('l','AREA'); l.energy=e; l.size=t; l.color=c; o=bpy.data.objects.new('l',l); R.sc.collection.objects.link(o); q=M@Vector(p); o.location=q; o.rotation_euler=(-q).to_track_quat('-Z','Y').to_euler()
def reta(x0,x1,y0,y1,escala,spp,frente=True,exp=.2):
    # câmera sem perspectiva: 'escala' pixels por metro
    w,h=x1-x0,y1-y0; c=bpy.data.cameras.new('reta'); o=bpy.data.objects.new('reta',c); R.sc.collection.objects.link(o); R.sc.camera=o; c.type='ORTHO'; c.ortho_scale=max(w,h); c.clip_end=20
    if frente: o.location=((x0+x1)/2,-3,(y0+y1)/2); o.rotation_euler=(math.pi/2,0,0)
    else: o.location=((x0+x1)/2,(y0+y1)/2,3)
    configura(round(w*escala),round(h*escala),spp,exp,True)
def sem_knobs():
    L=[]; de=E.knob
    def f(estilo,r,val,loc,base=None): L.append((estilo,r,tuple(loc))); return R.box((0,.05,.02),(.0001,.0501,.0201),E.preto(),0)
    E.knob=f; return L,de
def pecas(spp=64,so=None):
    info=json.load(open(os.path.join(TMP,'pecas.json'))) if os.path.exists(os.path.join(TMP,'pecas.json')) else {}; quer=lambda n: so is None or n in so
    def grava(n,v): info[n]=v; json.dump(info,open(os.path.join(TMP,'pecas.json'),'w'),indent=1)
    for q in CABECAS:
        if not quer(q): continue
        x0,x1,z0,z1=-.36,.36,-.004,.300; e=2600; pt=None
        for canal in (0,-1,1):
            palco(); L,de=sem_knobs(); E.cabecote(q,canal=canal); E.knob=de; reta(x0,x1,z0,z1,e,spp)
            if canal==0: foto('cabecote-'+q); grava(q,dict(escala=e,x0=x0,y1=z1,knobs=[(k[0],k[1],k[2][0],k[2][2]) for k in L])); pt=L[0][2][2]; cx=-.34+.022+.088
            else: X=lambda v:round((v-x0)*e); Y=lambda v:round((z1-v)*e); foto('cabecote-%s-chave%d'%(q,canal),(X(cx-.013),Y(pt+.010),X(cx+.013),Y(pt-.012)))
    if quer('punho'):
        x0,x1,z0,z1=-.245,.245,-.003,.091; e=3800
        for lig in (True,False):
            palco(); L,de=sem_knobs(); E.compressor(agulha=None,ligado=lig); E.knob=de; reta(x0,x1,z0,z1,e,spp); foto('punho' if lig else 'punho-off')
        grava('punho',dict(escala=e,x0=x0,y1=z1,knobs=[(k[0],k[1],k[2][0],k[2][2]) for k in L]))
    for q in PEDAIS:
        if not quer(q): continue
        w=E.PEDAIS[q]['w']; x0,x1,y0,y1=-w/2-.016,w/2+.016,-.068,.080; e=4320
        for n,lig,ch in ((q,True,0),(q+'-off',False,0),(q+'-chave-1',True,-1),(q+'-chave1',True,1)):
            palco(False); L,de=sem_knobs(); random.seed(5); E.pedal(q,aceso=lig,chave=ch,plugues=False,rotulos=False); E.knob=de; reta(x0,x1,y0,y1,e,spp,False)
            if n==q: foto('pedal-'+n); grava(q,dict(escala=e,x0=x0,y1=y1,w=w,knobs=[(k[0],k[1],k[2][0],k[2][1]) for k in L])); continue
            lx=.0235 if w<.08 else .031; cx=-lx if not lig else lx; X=lambda v:round((v-x0)*e); Y=lambda v:round((y1-v)*e); foto('pedal-'+n,(X(cx-.0085),Y(-.0455+.0085),X(cx+.0085),Y(-.0455-.0085)))
    for q in CAIXAS:
        if not quer('caixa-'+q): continue
        for pano in (True,False):
            palco(); de=E.caixa; E.caixa=lambda *a,**k: de(*a,pano=pano,**k); caixa(q); E.caixa=de; reta(-.40,.40,-.005,.775,900,spp,exp=.5); foto('caixa-%s%s'%(q,'' if pano else '-cones'))
    if quer('cone'):
        # um falante de perto, sem o tecido, e os microfones vistos de quem está atrás deles
        palco(); E.caixa('british',pano=False); reta(-.376,.024,.036,.396,2400,spp,exp=.5); foto('cone')
        for q in MICS: palco(); mic(q); reta(ALVO[0]-.10,ALVO[0]+.10,ALVO[2]-.14,ALVO[2]+.14,2400,spp); foto('mic-'+q)
    for est,r in (('saia',.0088),('creme',.0086),('torneado',.0100),('ponteiro-creme',.015),('copo',.015)):
        if not quer('knob-'+est): continue
        # 128 posições numa foto só (16 x 8), com a sombra de cada uma; quadro de 3,2 raios
        palco(False); d=3.2*r; m=R.mat('chao',(.5,.5,.5),.8); p=R.box((-d*8.2,-d*4.2,-.001),(d*8.2,d*4.2,0),m,0); p.is_shadow_catcher=True
        for i in range(128): E.knob(est,r,i/127,(d*(i%16-7.5),-d*(i//16-3.5),0))
        reta(-d*8,d*8,-d*4,d*4,2304/(d*16),spp,False); foto('film-'+est)
if __name__=='__main__':
    a=sys.argv[1:]
    if a[0]=='pecas': pecas(int(a[1]) if len(a)>1 else 64,a[2:] or None)
    if a[0]=='prova': cena(a[1],int(a[2]) if len(a)>2 else 800,int(a[3]) if len(a)>3 else 16,False,tuple(a[4:7]) if len(a)>6 else ('classic','original','dynamic'))
    if a[0]=='cena': cena(a[1],int(a[2]) if len(a)>2 else 1600,int(a[3]) if len(a)>3 else 32)
    if a[0]=='placas': cena(a[1],int(a[2]) if len(a)>2 else 1600,int(a[3]) if len(a)>3 else 32,so_placas=True)
