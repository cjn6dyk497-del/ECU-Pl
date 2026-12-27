# Separa os móveis e instrumentos soltos do resto do cenário, para a janela mudar o tamanho da sala sem
# esticá-los. Grava em plugins/Sala/assets:
#   <key>-vazio.jpg  o mesmo lugar, com a mesma luz, sem os soltos
#   <key>-solto.png  R = quanto do pixel é objeto solto, G = número do grupo x 20, B = sombra e reflexo em volta (128 = nada)
#   <key>-luz.jpg e <key>-id.png de novo, agora também sem os soltos
# e as linhas do cenário em plugins/Sala/LooseInfo.h. A foto <key>.jpg não muda.
#
#   python soltos.py <key> mapa     só numera os grupos, em $SALA_TMP/<key>-mapa.jpg (segundos)
#   python soltos.py <key>          entrega final
import sys; sys.dont_write_bytecode=True
import json, os, runpy, subprocess
import numpy as np, bpy, math
import rlib
from mathutils import Vector
AQUI=os.path.dirname(os.path.abspath(__file__)); KEY=sys.argv[1]; ARGS=sys.argv[2:]; MAPA='mapa' in ARGS
TMP=os.path.join(os.environ.get('SALA_TMP','/tmp'),KEY+'-s'); os.makedirs(TMP,exist_ok=True)
# Escolha à mão, a partir do mapa: cada grupo é uma caixa [x0, x1, y0, y1, altura] em metros, nos eixos do plugin.
# 'livre:' no nome = longe da parede: numa sala mais larga, não vai todo o caminho com ela.
# Sem escolha para o cenário, o mapa mostra os grupos que acha sozinho.
ESCOLHA=json.load(open(os.path.join(AQUI,'soltos.json'))).get(KEY)
SEM=('cabo','lombada')    # fios seguem o piso; livros, a estante

def caixas(sc):
    bpy.context.view_layer.update(); out=[]
    for o in sc.objects:
        if o.type not in ('MESH','CURVE','FONT') or o.hide_render: continue
        q=[o.matrix_world@Vector(c) for c in o.bound_box]; lo=np.array([min(p[i] for p in q) for i in range(3)]); hi=np.array([max(p[i] for p in q) for i in range(3)])
        marcado=any(m and m.node_tree and any(n.type=='OUTPUT_AOV' for n in m.node_tree.nodes) for m in (s.material for s in o.material_slots))
        out.append((o,lo,hi,marcado))
    return out
def material(o): return o.material_slots[0].material.name if o.material_slots and o.material_slots[0].material else ''
def escolhidos(sc):    # plantas ficam: as folhas passam dos limites da caixa
    W=sc['sala'][0]; out=[]; todos=caixas(sc)
    for nome,(x0,x1,y0,y1,z1) in ESCOLHA.items():
        g=[(o,lo,hi) for o,lo,hi,marcado in todos if not marcado and not material(o).startswith(('folha','vaso')) and lo[0]>=x0 and hi[0]<=x1 and -hi[1]>=y0 and -lo[1]<=y1 and hi[2]<=z1 and .16<(lo[0]+hi[0])/2<W-.16]
        assert g,(KEY,nome,'caixa vazia')
        out.append((np.min([x[1] for x in g],0),np.max([x[2] for x in g],0),[x[0] for x in g]))
    return out
def grupos(sc):
    if ESCOLHA: return escolhidos(sc)
    W,L,H=sc['sala']; livres=[]
    for o,lo,hi,marcado in caixas(sc):
        d=hi-lo
        if material(o).startswith(SEM): continue
        if marcado or max(d[0],d[1])>4.2 or lo[0]<.012 or hi[0]>W-.012 or hi[1]>-.03 or lo[1]<-L or hi[2]>H-.2 or lo[2]<-.05: continue
        livres.append((o,lo,hi))
    n=len(livres); pai=list(range(n))
    def raiz(i):
        while pai[i]!=i: pai[i]=pai[pai[i]]; i=pai[i]
        return i
    if n:
        LO=np.array([x[1] for x in livres])-.006; HI=np.array([x[2] for x in livres])+.006
        for i in range(n):
            for j in np.nonzero(((LO[i]<=HI[i+1:])&(HI[i]>=LO[i+1:])).all(1))[0]: pai[raiz(i)]=raiz(i+1+int(j))
    G={}
    for i,x in enumerate(livres): G.setdefault(raiz(i),[]).append(x)
    out=[]
    for g in G.values():
        lo=np.min([x[1] for x in g],0); hi=np.max([x[2] for x in g],0)
        if lo[2]>.06 or max(hi[0]-lo[0],hi[1]-lo[1])>6 or max(hi-lo)<.12: continue
        out.append((lo,hi,[x[0] for x in g]))
    out.sort(key=lambda g:(round(-g[0][1],2),round(g[0][0],2))); return out
def saida(sc,itens,tmp):
    # liga os passes pedidos a arquivos EXR e devolve quem lê
    r=sc.render; ng=bpy.data.node_groups.new('soltos','CompositorNodeTree'); sc.compositing_node_group=ng; rl=ng.nodes.new('CompositorNodeRLayers'); f=ng.nodes.new('CompositorNodeOutputFile')
    f.directory=tmp+'/'; f.file_name='s_'; f.format.media_type='IMAGE'; f.format.file_format='OPEN_EXR'; f.format.color_depth='32'
    for nome,passe,tipo in itens: f.file_output_items.new(tipo,nome); ng.links.new(rl.outputs[passe],f.inputs[nome])
    for x in os.listdir(tmp):
        if x.startswith('s_'): os.remove(os.path.join(tmp,x))
    bpy.ops.render.render(); P={}
    for x in os.listdir(tmp):
        if x.startswith('s_'): P[x[2:].split('.')[0].rstrip('0123456789').rstrip('_')]=rlib._exr(os.path.join(tmp,x)); os.remove(os.path.join(tmp,x))
    return P
def mascara(sc,rx,spp):
    sc.render.engine='CYCLES'; c=sc.cycles; c.samples=spp; c.use_adaptive_sampling=False; c.use_denoising=False; c.max_bounces=0; c.transparent_max_bounces=16
    r=sc.render; r.resolution_x=rx; r.resolution_y=round(rx/1.5); r.resolution_percentage=100; r.threads_mode='FIXED'; r.threads=int(os.environ.get('SALA_THREADS',3))
    V=sc.view_layers[0]; V.use_pass_object_index=True
    if 'solto' not in V.aovs: x=V.aovs.add(); x.name='solto'; x.type='VALUE'
    # um só material, sem luz, para todos: a máscara sai em segundos
    m=bpy.data.materials.new('mascara'); m.use_nodes=True; N=m.node_tree.nodes; N.clear(); e=N.new('ShaderNodeEmission'); s=N.new('ShaderNodeOutputMaterial'); m.node_tree.links.new(e.outputs[0],s.inputs[0])
    a=N.new('ShaderNodeOutputAOV'); a.aov_name='solto'; i=N.new('ShaderNodeObjectInfo'); k=N.new('ShaderNodeMath'); k.operation='MINIMUM'; k.inputs[1].default_value=1
    m.node_tree.links.new(i.outputs['Object Index'],k.inputs[0]); m.node_tree.links.new(k.outputs[0],a.inputs['Value']); V.material_override=m
    P=saida(sc,(('cobre','solto','FLOAT'),('grupo','Object Index','FLOAT')),TMP)
    V.material_override=None; bpy.data.materials.remove(m)
    V.use_pass_object_index=False
    while len(V.aovs): V.aovs.remove(V.aovs[0]) if hasattr(V.aovs,'remove') else bpy.ops.scene.view_layer_remove_aov()
    return P['cobre'][...,0],np.rint(P['grupo'][...,0]).astype(int)
def pil(codigo,*a): subprocess.run(['python3','-c',codigo,*map(str,a)],check=True)

entrega=rlib.deliver
def deliver(key,exposure=0,**k):
    sc=rlib.sc; W,L,H=sc['sala']; G=grupos(sc)
    for i,(lo,hi,obs) in enumerate(G):
        for o in obs: o.pass_index=i+1
    cobre,grupo=mascara(sc,800 if MAPA else 1600,1 if MAPA else 48)
    if MAPA:
        # quanto de cada grupo aparece, e quanto apareceria sem o que é fixo na frente
        import collections; vis=collections.Counter(grupo.ravel().tolist())
        for o,lo,hi,_ in caixas(sc):
            if o.pass_index==0: o.hide_render=True
        so=mascara(sc,800,1)[1]; tot=collections.Counter(so.ravel().tolist()); rot=[]
        for i,(lo,hi,obs) in enumerate(G):
            if vis[i+1]<40 and not ESCOLHA: continue
            yy,xx=np.nonzero(grupo==i+1); rot.append((i+1,int(np.median(xx)),int(np.median(yy))))
            print('%3d  visivel %5d de %5d  x %.2f..%.2f  y %.2f..%.2f  alto %.2f  pecas %d'%(i+1,vis[i+1],tot[i+1],lo[0],hi[0],-hi[1],-lo[1],hi[2],len(obs)))
            if 'pecas' in ARGS and len(obs)>30: [print('       %-12s %-14s x %.2f..%.2f  y %.2f..%.2f  z %.2f..%.2f'%(o.name[:12],o.material_slots[0].material.name[:14],a[0],b[0],-b[1],-a[1],a[2],b[2])) for o,a,b,_ in caixas(sc) if o in obs and max(b-a)>.25]
        grupo.astype(np.uint8).tofile(TMP+'/g.raw')
        pil('''
import sys,colorsys
from PIL import Image,ImageDraw,ImageFont
import numpy as np
foto,raw,out,rot=sys.argv[1],sys.argv[2],sys.argv[3],eval(sys.argv[4]); im=np.asarray(Image.open(foto).convert("RGB").resize((800,533))).astype(float); g=np.fromfile(raw,np.uint8).reshape(533,800)
for i in np.unique(g):
    if i: c=np.array(colorsys.hsv_to_rgb(i*.381%1,.9,1))*255; im[g==i]=im[g==i]*.45+c*.55
im=Image.fromarray(im.astype(np.uint8)); d=ImageDraw.Draw(im); f=ImageFont.load_default(15)
for i,x,y in rot: d.text((x,y),str(i),fill="white",stroke_width=3,stroke_fill="black",font=f,anchor="mm")
im.save(out,quality=90)''',rlib.ROOT+'/plugins/Sala/assets/'+key+'.jpg',TMP+'/g.raw',os.path.join(os.path.dirname(TMP),key+'-mapa.jpg'),rot)
        return
    np.save(TMP+'/cobre.npy',cobre.astype(np.float32)); np.save(TMP+'/grupo.npy',grupo)
    json.dump([[lo.tolist(),hi.tolist()] for lo,hi,_ in G],open(TMP+'/caixas.json','w')); json.dump([W,L,H,*sc.camera.location],open(TMP+'/sala.json','w'))
    for i,(lo,hi,obs) in enumerate(G):
        for o in obs: o.hide_render=True; o.pass_index=0
    raiz=rlib.ROOT; rlib.ROOT=TMP; sys.argv=[key,'final']; entrega(key,exposure,**k); rlib.ROOT=raiz    # em TMP/plugins/Sala/assets
rlib.deliver=deliver
sys.argv=[KEY+'.py']; sys.path.insert(0,AQUI); runpy.run_path(os.path.join(AQUI,KEY+'.py'),run_name='__main__')
if not MAPA: subprocess.run(['python3',os.path.join(AQUI,'soltos_junta.py'),TMP,rlib.ROOT,KEY,os.path.join(os.path.dirname(TMP),KEY+'-camadas.jpg')],check=True)
