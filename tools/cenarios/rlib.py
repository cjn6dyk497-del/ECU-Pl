# Biblioteca comum dos cenários realistas (Blender/Cycles pelo pacote bpy). Rodar com render/v/bin/python.
# Eixos: x como no plugin; Y do Blender = -y do plugin (frente = 0, câmera em Y negativo); z para cima.
import bpy, bmesh, math, random, time
from mathutils import Vector, Matrix
sc=None
def start(seed=1):
    global sc
    random.seed(seed); bpy.ops.wm.read_factory_settings(use_empty=True); sc=bpy.context.scene; return sc
def mat(name,col=(.5,.5,.5),rough=.5,metal=0,emit=None,es=0,coat=0,trans=0):
    m=bpy.data.materials.new(name); m.use_nodes=True; b=m.node_tree.nodes['Principled BSDF']
    b.inputs['Base Color'].default_value=(*col,1); b.inputs['Roughness'].default_value=rough; b.inputs['Metallic'].default_value=metal
    b.inputs['Coat Weight'].default_value=coat; b.inputs['Transmission Weight'].default_value=trans
    if emit: b.inputs['Emission Color'].default_value=(*emit,1); b.inputs['Emission Strength'].default_value=es
    return m
def wood(name,c1,c2,rough=.35,scale=1.0,axis=1,coat=.15):
    # veios: ruído esticado no eixo da tábua, tom por objeto
    m=mat(name,rough=rough,coat=coat); t=m.node_tree; n=t.nodes; k=t.links; b=n['Principled BSDF']
    tc=n.new('ShaderNodeTexCoord'); oi=n.new('ShaderNodeObjectInfo'); mp=n.new('ShaderNodeMapping')
    s=[9*scale]*3; s[axis]=.55*scale; mp.inputs['Scale'].default_value=s
    add=n.new('ShaderNodeVectorMath'); mul=n.new('ShaderNodeVectorMath'); mul.operation='SCALE'; mul.inputs['Scale'].default_value=37
    comb=n.new('ShaderNodeCombineXYZ'); [k.new(oi.outputs['Random'],comb.inputs[i]) for i in range(3)]
    k.new(comb.outputs[0],mul.inputs[0]); k.new(tc.outputs['Object'],add.inputs[0]); k.new(mul.outputs[0],add.inputs[1]); k.new(add.outputs[0],mp.inputs[0])
    n1=n.new('ShaderNodeTexNoise'); n1.inputs['Scale'].default_value=1.6; n1.inputs['Detail'].default_value=9; n1.inputs['Distortion'].default_value=1.2; k.new(mp.outputs[0],n1.inputs['Vector'])
    n2=n.new('ShaderNodeTexNoise'); n2.inputs['Scale'].default_value=14; n2.inputs['Detail'].default_value=6; k.new(mp.outputs[0],n2.inputs['Vector'])
    r=n.new('ShaderNodeValToRGB'); r.color_ramp.elements[0].position=.32; r.color_ramp.elements[1].position=.70
    r.color_ramp.elements[0].color=(*c1,1); r.color_ramp.elements[1].color=(*c2,1); k.new(n1.outputs[0],r.inputs[0])
    hsv=n.new('ShaderNodeHueSaturation'); mr=n.new('ShaderNodeMapRange'); mr.inputs['To Min'].default_value=.62; mr.inputs['To Max'].default_value=1.3
    k.new(oi.outputs['Random'],mr.inputs[0]); k.new(mr.outputs[0],hsv.inputs['Value']); k.new(r.outputs[0],hsv.inputs['Color'])
    mx=n.new('ShaderNodeMix'); mx.data_type='RGBA'; mx.blend_type='MULTIPLY'; mx.inputs[0].default_value=.45
    r2=n.new('ShaderNodeValToRGB'); r2.color_ramp.elements[0].position=.35; r2.color_ramp.elements[1].position=.6; r2.color_ramp.elements[0].color=(.25,.2,.17,1); k.new(n2.outputs[0],r2.inputs[0])
    k.new(hsv.outputs[0],mx.inputs[6]); k.new(r2.outputs[0],mx.inputs[7]); k.new(mx.outputs[2],b.inputs['Base Color'])
    rr=n.new('ShaderNodeMapRange'); rr.inputs['To Min'].default_value=rough-.12; rr.inputs['To Max'].default_value=rough+.2; k.new(n2.outputs[0],rr.inputs[0]); k.new(rr.outputs[0],b.inputs['Roughness'])
    bp=n.new('ShaderNodeBump'); bp.inputs['Strength'].default_value=.12; bp.inputs['Distance'].default_value=.004; k.new(n2.outputs[0],bp.inputs['Height']); k.new(bp.outputs[0],b.inputs['Normal'])
    return m
def fabric(name,col,sc_=260):
    m=mat(name,col,.95); t=m.node_tree; n=t.nodes; b=n['Principled BSDF']; b.inputs['Sheen Weight'].default_value=.35
    tc=n.new('ShaderNodeTexCoord'); w=n.new('ShaderNodeTexNoise'); w.inputs['Scale'].default_value=sc_; t.links.new(tc.outputs['Object'],w.inputs['Vector'])
    bp=n.new('ShaderNodeBump'); bp.inputs['Strength'].default_value=.5; bp.inputs['Distance'].default_value=.003; t.links.new(w.outputs[0],bp.inputs['Height']); t.links.new(bp.outputs[0],b.inputs['Normal'])
    return m

def _obj(name,bm,m,loc,bv=0,smooth=False,rot=None,seg=2):
    me=bpy.data.meshes.new(name); bm.to_mesh(me); bm.free(); me.materials.append(m)
    if smooth:
        for p in me.polygons: p.use_smooth=len(p.vertices)==4
    o=bpy.data.objects.new(name,me); o.location=loc; sc.collection.objects.link(o)
    if rot: o.rotation_euler=rot
    if bv:
        b=o.modifiers.new('b','BEVEL'); b.width=bv; b.segments=seg; b.limit_method='ANGLE'
    return o
def box(a,b,m,bv=.006,rot=None):
    a=Vector(a); b=Vector(b); bm=bmesh.new(); bmesh.ops.create_cube(bm,size=1); d=b-a
    bmesh.ops.scale(bm,vec=[max(abs(x),1e-5) for x in d],verts=bm.verts); return _obj('box',bm,m,(a+b)/2,bv,rot=rot)
def cyl(p,q,r,m,r2=None,n=48,bv=0,smooth=True):
    p=Vector(p); q=Vector(q); d=q-p; bm=bmesh.new()
    bmesh.ops.create_cone(bm,cap_ends=True,segments=n,radius1=r,radius2=r if r2 is None else r2,depth=d.length)
    o=_obj('cyl',bm,m,(p+q)/2,bv,smooth); o.rotation_euler=d.to_track_quat('Z','Y').to_euler(); return o
def ball(c,r,m,n=32,scale=(1,1,1)):
    bm=bmesh.new(); bmesh.ops.create_uvsphere(bm,u_segments=n,v_segments=n//2,radius=r); bmesh.ops.scale(bm,vec=scale,verts=bm.verts)
    o=_obj('ball',bm,m,c); [setattr(p,'use_smooth',True) for p in o.data.polygons]; return o
def copy(o,loc,rot=None,scale=None):
    k=o.copy(); k.location=loc; sc.collection.objects.link(k)     # malha compartilhada: barato para centenas de peças
    if rot is not None: k.rotation_euler=rot
    if scale is not None: k.scale=scale
    return k
def area(p,look,sx,sy,e,col,spread=180):
    l=bpy.data.lights.new('a','AREA'); l.shape='RECTANGLE'; l.size=sx; l.size_y=sy; l.energy=e; l.color=col; l.spread=math.radians(spread)
    o=bpy.data.objects.new('a',l); sc.collection.objects.link(o); o.location=p; o.rotation_euler=(Vector(look)-Vector(p)).to_track_quat('-Z','Y').to_euler(); o.visible_camera=False; return o
def spot(p,look,e,col,deg=70,blend=.8,soft=.06):
    l=bpy.data.lights.new('s','SPOT'); l.energy=e; l.color=col; l.spot_size=math.radians(deg); l.spot_blend=blend; l.shadow_soft_size=soft
    o=bpy.data.objects.new('s',l); sc.collection.objects.link(o); o.location=p; o.rotation_euler=(Vector(look)-Vector(p)).to_track_quat('-Z','Y').to_euler(); return o

# ---- Acréscimos (renders-b): câmera, marcação, entrega, nós curtos e malhas em massa ----
import os, sys, subprocess
import numpy as np
ROOT=os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
def camera(W,L,H,listener_y):
    # Câmera comum da especificação (listener_y de 0 a 1, como no preset). Devolve o olho em coordenadas do Blender.
    ly=listener_y*L; y=min(.97*L,ly+min(5.0,max(1.7,.3*L+.7))); z=min(2.4,max(1.35,.45*H))
    c=bpy.data.cameras.new('cam'); o=bpy.data.objects.new('cam',c); sc.collection.objects.link(o); sc.camera=o
    o.location=(W/2,-y,z); o.rotation_euler=(math.pi/2,0,0); c.sensor_width=36; c.lens=18; c.clip_start=.05; c.clip_end=2000
    sc['sala']=(W,L,H); return Vector(o.location)
class G:
    # Atalho para montar nós: g('TexNoise',Scale=5,Vector=v) cria, liga e devolve a saída 0. Minúsculas = propriedade do nó.
    def __init__(s,tree): s.t=tree.node_tree if hasattr(tree,'node_tree') else tree; s.n=s.t.nodes; s.b=s.n.get('Principled BSDF')
    def set(s,node,key,v):
        i=node.inputs[key]
        if isinstance(v,bpy.types.NodeSocket): s.t.links.new(v,i)
        elif hasattr(i,'default_value'):
            try: i.default_value=v
            except (TypeError,ValueError): i.default_value=(*v,1) if hasattr(v,'__len__') else (v,)*len(i.default_value)
    def __call__(s,kind,out=0,**k):
        n=s.n.new('ShaderNode'+kind)
        for a,v in k.items():
            if a[0].islower(): setattr(n,a,v)
        for a,v in k.items():
            if not a[0].islower(): s.set(n,int(a[1:]) if a[0]=='I' and a[1:].isdigit() else a.replace('_',' '),v)
        return n.outputs[out]
    def co(s,kind='Object',scale=None):
        v=s('TexCoord',kind)
        return v if scale is None else s('Mapping',Vector=v,Scale=scale if hasattr(scale,'__len__') else (scale,)*3)
    def pos(s,scale=None):
        v=s('NewGeometry','Position')
        return v if scale is None else s('Mapping',Vector=v,Scale=scale if hasattr(scale,'__len__') else (scale,)*3)
    def ramp(s,f,*stops,interp='LINEAR'):
        n=s.n.new('ShaderNodeValToRGB'); e=n.color_ramp.elements; n.color_ramp.interpolation=interp
        while len(e)<len(stops): e.new(.5)
        for i,(p,c) in enumerate(stops):
            c=(c,)*3 if not hasattr(c,'__len__') else c; e[i].position=p; e[i].color=(*c[:3],1)
        s.t.links.new(f,n.inputs[0]); return n.outputs[0]
    def math(s,op,a,b=0,c=0,clamp=False): return s('Math',operation=op,use_clamp=clamp,I0=a,I1=b,I2=c)
    def range(s,f,a,b,c=0,d=1): return s('MapRange',Value=f,From_Min=a,From_Max=b,To_Min=c,To_Max=d)
    def mix(s,f,a,b,blend='MIX'):
        n=s.n.new('ShaderNodeMix'); n.data_type='RGBA'; n.blend_type=blend
        for i,v in ((0,f),(6,a),(7,b)): s.set(n,i,v)
        return n.outputs[2]
    def bump(s,h,strength=.3,dist=.01,normal=None):
        k=dict(Height=h,Strength=strength,Distance=dist)
        if normal is not None: k['Normal']=normal
        return s('Bump',**k)
    def out(s,**k):
        for a,v in k.items(): s.set(s.b,a.replace('_',' '),v)
def mark(m,ch):
    # Marca o material como superfície trocável: 'R' parede, 'G' piso, 'B' teto.
    n=m.node_tree.nodes.new('ShaderNodeOutputAOV'); n.aov_name='id'; n.inputs[0].default_value=(ch=='R',ch=='G',ch=='B',1); return m
def malha(name,verts,faces,m,smooth=False,loc=(0,0,0)):
    me=bpy.data.meshes.new(name); me.from_pydata(verts,[],faces); me.materials.append(m); me.update()
    if smooth: me.polygons.foreach_set('use_smooth',[True]*len(me.polygons))
    o=bpy.data.objects.new(name,me); o.location=loc; sc.collection.objects.link(o); return o
def pecas(o,u,v,nu,nv,su,sv,m,gap=.003,tilt=.002,thick=.006,ch=.0015,bond=0,keep=None,jitter=0):
    # Azulejos/tijolos de verdade numa malha só, chanfrados e um pouco desalinhados; tom por peça com 'Random Per Island'.
    # u x v = normal para fora; bond = deslocamento das fiadas ímpares (fração); keep(a,b) filtra pelo centro.
    o=np.array(o,float); u=np.array(u,float); v=np.array(v,float); w=np.cross(u,v); rng=np.random.default_rng(5); V=[]; F=[]
    for j in range(nv):
        for i in range(-1 if bond else 0,nu):
            a0=i*su+(bond*su if j%2 else 0); a1=a0+su; a0=max(a0,0); a1=min(a1,nu*su)
            if a1-a0<.02*su: continue
            ca,cb=(a0+a1)/2,(j+.5)*sv
            if keep and not keep(ca,cb): continue
            ha,hb=(a1-a0-gap)/2,(sv-gap)/2; ta,tb=rng.normal(0,tilt,2); dz=rng.normal(0,jitter) if jitter else 0; k=len(V)
            for (r,z) in ((0,-thick),(0,-ch),(ch,0)):
                for sa,sb in ((-1,-1),(1,-1),(1,1),(-1,1)):
                    a=sa*(ha-r); b=sb*(hb-r); V.append(o+u*(ca+a)+v*(cb+b)+w*(z+thick+dz+a*ta+b*tb))
            for q in (0,4):
                for e in range(4): F.append((k+q+e,k+q+(e+1)%4,k+q+4+(e+1)%4,k+q+4+e))
            F.append((k+8,k+9,k+10,k+11))
    return malha('pecas',[tuple(x) for x in V],F,m)
def text(s,loc,size,m,rot=(math.pi/2,0,0),extrude=.003,align='CENTER'):
    c=bpy.data.curves.new('t','FONT'); c.body=s; c.size=size; c.extrude=extrude; c.align_x=align; c.align_y='CENTER'
    o=bpy.data.objects.new('t',c); sc.collection.objects.link(o); o.location=loc; o.rotation_euler=rot; c.materials.append(m); return o
def tubo(pts,r,m,cyclic=False,smooth=True,res=8):
    # Tubo, fio ou mangueira por uma lista de pontos.
    c=bpy.data.curves.new('tubo','CURVE'); c.dimensions='3D'; c.bevel_depth=r; c.bevel_resolution=max(1,res//2); c.resolution_u=6; c.use_fill_caps=True
    s=c.splines.new('NURBS' if smooth else 'POLY'); s.points.add(len(pts)-1); s.use_cyclic_u=cyclic
    if smooth: s.use_endpoint_u=not cyclic; s.order_u=3
    for p,q in zip(s.points,pts): p.co=(*q,1)
    o=bpy.data.objects.new('tubo',c); sc.collection.objects.link(o); c.materials.append(m); return o
def torno(profile,m,loc=(0,0,0),n=64,scale=(1,1,1)):
    # Sólido de revolução: profile = [(raio,z)...] de baixo para cima por fora.
    V=[];F=[];k=len(profile)
    for i in range(n):
        a=2*math.pi*i/n
        for r,z in profile: V.append((r*math.cos(a)*scale[0],r*math.sin(a)*scale[1],z*scale[2]))
    for i in range(n):
        for j in range(k-1): a=i*k+j; b=((i+1)%n)*k+j; F.append((a,b,b+1,a+1))
    return malha('torno',V,F,m,True,loc)
def _exr(path):
    im=bpy.data.images.load(path); w,h=im.size; a=np.empty(w*h*4,np.float32); im.pixels.foreach_get(a); bpy.data.images.remove(im); return a.reshape(h,w,4)[::-1,:,:3].copy()
def blur(a,s):
    # Gaussiana por FFT, com borda espelhada; s em pixels.
    p=int(min(3*s,min(a.shape[:2])-1)); b=np.pad(a,((p,p),(p,p),(0,0)),'reflect'); h,w=b.shape[:2]
    g=np.exp(-2*(math.pi*s)**2*(np.fft.fftfreq(h)[:,None]**2+np.fft.rfftfreq(w)[None]**2))[...,None]
    return np.fft.irfft2(np.fft.rfft2(b,axes=(0,1))*g,s=(h,w),axes=(0,1))[p:h-p,p:w-p].astype(np.float32)
def deliver(key,exposure=0,look='AgX - Medium High Contrast',bloom=.06,post=None,bounces=8,vignette=.12,clamp=6,spp=96,luz_branca=False):
    # Rende uma vez e grava as três entregas. "python <key>.py" = final nos assets; "python <key>.py [rascunho] 480 16" = rascunho
    # em $SALA_TMP/<key>-r, com confere.jpg (cantos da sala por cima). SALA_THREADS muda o número de threads.
    # luz = sRGB(min(1, (difusa direta + indireta) * 2^exposure / 4)).  post(img,z,pos) altera a imagem linear (névoa etc.).
    a=sys.argv[1:]; draft=bool(a) and a[0]!='final'; a=[int(x) for x in a if x.isdigit()]
    rx=a[0] if a else (480 if draft else 1600); spp=a[1] if len(a)>1 else (12 if draft else min(spp,40))
    tmp=os.path.join(os.environ.get('SALA_TMP','/tmp'),key+('-r' if draft else '-f')); os.makedirs(tmp,exist_ok=True)
    dst=tmp if draft else os.path.join(ROOT,'plugins/Sala/assets'); os.makedirs(dst,exist_ok=True)
    sc.render.engine='CYCLES'; c=sc.cycles; c.samples=spp; c.use_adaptive_sampling=True; c.adaptive_threshold=.06 if draft else .04; c.adaptive_min_samples=min(spp,16); bounces=min(bounces,6)
    c.use_denoising=True; c.denoiser='OPENIMAGEDENOISE'; c.denoising_input_passes='RGB_ALBEDO_NORMAL'; c.denoising_prefilter='ACCURATE'
    c.max_bounces=bounces; c.diffuse_bounces=min(bounces,5); c.glossy_bounces=4; c.transmission_bounces=max(6,bounces); c.transparent_max_bounces=16; c.sample_clamp_indirect=clamp; c.caustics_reflective=False; c.caustics_refractive=False; c.blur_glossy=.6
    r=sc.render; r.resolution_x=rx; r.resolution_y=round(rx/1.5); r.resolution_percentage=100; r.threads_mode='FIXED'; r.threads=int(os.environ.get('SALA_THREADS',1 if draft else 3))
    v=sc.view_settings; v.view_transform='AgX'; v.look=look; v.exposure=exposure
    L=sc.view_layers[0]; L.use_pass_diffuse_direct=L.use_pass_diffuse_indirect=L.use_pass_normal=L.use_pass_z=L.use_pass_position=True
    x=L.aovs.add(); x.name='id'; x.type='COLOR'
    ng=bpy.data.node_groups.new('entrega','CompositorNodeTree'); sc.compositing_node_group=ng; N=ng.nodes; K=ng.links; rl=N.new('CompositorNodeRLayers')
    f=N.new('CompositorNodeOutputFile'); f.directory=tmp+'/'; f.file_name='p_'; f.format.media_type='IMAGE'; f.format.file_format='OPEN_EXR'; f.format.color_depth='32'
    add=N.new('ShaderNodeVectorMath'); K.new(rl.outputs['Diffuse Direct'],add.inputs[0]); K.new(rl.outputs['Diffuse Indirect'],add.inputs[1]); dn=N.new('CompositorNodeDenoise'); K.new(add.outputs[0],dn.inputs['Image']); K.new(rl.outputs['Normal'],dn.inputs['Normal'])
    for name,src in (('img',rl.outputs['Image']),('luz',dn.outputs[0]),('id',rl.outputs['id']),('pos',rl.outputs['Position']),('z',rl.outputs['Depth'])):
        f.file_output_items.new('RGBA' if name!='z' else 'FLOAT',name); K.new(src,f.inputs[name])
    for x in os.listdir(tmp):
        if x.startswith('p_'): os.remove(os.path.join(tmp,x))
    t0=time.time(); bpy.ops.render.render(); dt=time.time()-t0; P={}
    for x in os.listdir(tmp):
        if x.startswith('p_'): P[x[2:].split('.')[0].rstrip('0123456789').rstrip('_')]=_exr(os.path.join(tmp,x))
    if luz_branca:   # vidro, gelo e metal não têm difusa: segunda passada em 1000 px com branco 0,8 nas superfícies marcadas, só para a câmera
        for m in bpy.data.materials:
            if not m.node_tree or not any(n.type=='OUTPUT_AOV' for n in m.node_tree.nodes): continue
            g=G(m); o=[n for n in g.n if n.type=='OUTPUT_MATERIAL'][0].inputs[0]; g.t.links.new(g('MixShader',I0=g('LightPath','Is Camera Ray'),I1=o.links[0].from_socket,I2=g('BsdfDiffuse',Color=(.8,.8,.8,1))),o)
        r.resolution_x=min(rx,800); r.resolution_y=round(r.resolution_x/1.5); c.samples=min(spp,24)
        f.file_output_items.clear(); f.file_output_items.new('RGBA','luz'); K.new(dn.outputs[0],f.inputs['luz'])
        for x in os.listdir(tmp):
            if x.startswith('p_'): os.remove(os.path.join(tmp,x))
        bpy.ops.render.render(); dt=time.time()-t0; P['luz']=_exr(os.path.join(tmp,[x for x in os.listdir(tmp) if x.startswith('p_luz')][0]))
    img=P['img']; z=P['z'][...,0]
    if post: img=np.asarray(post(img,z,P['pos']),np.float32)
    if bloom:
        q=rx/2000; img=np.minimum(img,60); img=img*(1-bloom)+bloom*(.5*blur(img,5*q)+.3*blur(img,28*q)+.2*blur(img,140*q))
    h,w=img.shape[:2]; yy,xx=np.mgrid[0:h,0:w]; img=img*(1-vignette*(((xx/w-.5)*2)**2+((yy/h-.5)*2)**2)[...,None]/1.3)
    img=np.maximum(img,0)*(1+np.random.default_rng(1).normal(0,.012,(h,w,1)))
    im=bpy.data.images.new('s',w,h,float_buffer=True); b=np.ones((h,w,4),np.float32); b[...,:3]=img[::-1]; im.pixels.foreach_set(b.ravel()); s=r.image_settings; s.media_type='IMAGE'; s.file_format='PNG'; s.color_mode='RGB'; s.color_depth='8'; im.save_render(tmp+'/img.png',scene=sc)
    l=np.clip(P['luz']*2**exposure/4,0,1); l=np.where(l<.0031308,l*12.92,1.055*np.maximum(l,1e-9)**(1/2.4)-.055)
    l_h,l_w=l.shape[:2]; (l*255+.5).astype(np.uint8).tofile(tmp+'/luz.raw'); (np.clip(P['id'],0,1)*255+.5).astype(np.uint8).tofile(tmp+'/id.raw')
    W0,L0,H0=sc['sala']; e=sc.camera.location; lines=[]
    def pr(x,d,zz): return ((.5+.5*(x-e.x)/d)*w,h/2-.5*w*(zz-e.z)/d)
    for x in (0,W0): lines+=[(pr(x,-e.y,zz),pr(x,.3,zz)) for zz in (0,H0)]+[(pr(x,-e.y,0),pr(x,-e.y,H0))]
    lines+=[(pr(0,-e.y,zz),pr(W0,-e.y,zz)) for zz in (0,H0)]
    code='''
import sys
from PIL import Image, ImageDraw
tmp,dst,key,w,h,lines=sys.argv[1],sys.argv[2],sys.argv[3],int(sys.argv[4]),int(sys.argv[5]),eval(sys.argv[6]); lw,lh=int(sys.argv[7]),int(sys.argv[8])
im=Image.open(tmp+"/img.png").convert("RGB"); im.save(dst+"/"+key+".jpg",quality=88,optimize=True)
s=(min(w,800),round(min(w,800)/1.5))
Image.frombytes("RGB",(lw,lh),open(tmp+"/luz.raw","rb").read()).resize(s,Image.LANCZOS).save(dst+"/"+key+"-luz.jpg",quality=92)
i=Image.frombytes("RGB",(w,h),open(tmp+"/id.raw","rb").read()).resize(s,Image.BOX); i.save(dst+"/"+key+"-id.png",optimize=True)
g=im.copy(); d=ImageDraw.Draw(g); [d.line([tuple(a),tuple(b)],fill=(255,0,255),width=max(1,w//700)) for a,b in lines]
s2=(w//2,h//2); m=Image.new("RGB",(w,h)); m.paste(g.resize(s2),(0,0)); m.paste(Image.open(dst+"/"+key+"-luz.jpg").resize(s2),(s2[0],0)); m.paste(i.resize(s2),(0,s2[1])); m.save(tmp+"/confere.jpg",quality=88)
'''
    subprocess.run(['python3','-c',code,tmp,dst,key,str(w),str(h),repr([[[float(c) for c in p] for p in l] for l in lines]),str(l_w),str(l_h)],check=True)
    for x in os.listdir(tmp):
        if x.endswith(('.raw','.exr')): os.remove(os.path.join(tmp,x))
    print('RENDER',key,'%.0f s'%dt,rx,spp,'objetos',len(sc.objects),'luz>4: %.1f%%'%(100*(P['luz'].max(-1)*2**exposure>4).mean()),flush=True)

# ---- Acréscimos (renders-a): panos, paredes com vãos, estofados, peças repetidas e materiais de obra ----
def grid(fn,nu,nv,m,smooth=True,thick=0):
    # superfície fn(u,v)->(x,y,z), u e v em 0..1: abóbadas, cortinas, panos
    v=[tuple(fn(i/nu,j/nv)) for j in range(nv+1) for i in range(nu+1)]; w=nu+1
    o=malha('grid',v,[(j*w+i,j*w+i+1,(j+1)*w+i+1,(j+1)*w+i) for j in range(nv) for i in range(nu)],m,smooth)
    if thick: s=o.modifiers.new('s','SOLIDIFY'); s.thickness=thick; s.offset=0
    return o
def plate(outline,holes,thick,m,at=(0,0,0),plane='xz',bv=0):
    # chapa 2D com furos (paredes com arcos, rendilhados). plane 'xz' = parede de frente, 'yz' = lateral, 'xy' = deitada
    cu=bpy.data.curves.new('plate','CURVE'); cu.dimensions='2D'; cu.fill_mode='BOTH'; cu.extrude=max(0,thick/2-bv); cu.bevel_depth=bv; cu.bevel_resolution=1
    for rg in [outline]+list(holes):
        sp=cu.splines.new('POLY'); sp.points.add(len(rg)-1); sp.use_cyclic_u=True
        for p,(a,b) in zip(sp.points,rg): p.co=(a,b,0,1)
    cu.materials.append(m); o=bpy.data.objects.new('plate',cu); sc.collection.objects.link(o); o.location=at
    o.rotation_euler={'xz':(math.pi/2,0,0),'yz':(math.pi/2,0,math.pi/2),'xy':(0,0,0)}[plane]; return o
def rect(a0,b0,a1,b1): return [(a0,b0),(a1,b0),(a1,b1),(a0,b1)]
def arch(cx,z0,w,spring,pointed=0,n=16):
    # contorno de vão em arco: largura w, nascença em spring; pointed 0 = redondo, 1 = ogiva equilátera
    h=w/2; R=h*(1+pointed); dx=R-h; a1=math.acos(dx/R); pts=[(cx-h,z0),(cx+h,z0)]
    pts+=[(cx-dx+R*math.cos(a1*i/n),spring+R*math.sin(a1*i/n)) for i in range(n+1)]
    return pts+[(cx+dx-R*math.cos(a1*i/n),spring+R*math.sin(a1*i/n)) for i in range(n-1,-1,-1)]
def ring(cx,cz,r,n=32): return [(cx+r*math.cos(2*math.pi*i/n),cz+r*math.sin(2*math.pi*i/n)) for i in range(n)]
def join(objs,origin=(0,0,0)):
    # junta peças numa malha só, com origem em origin: repetir com copy() fica barato
    bpy.context.view_layer.update(); dg=bpy.context.evaluated_depsgraph_get(); bm=bmesh.new(); mats=[]
    for o in objs:
        me=bpy.data.meshes.new_from_object(o.evaluated_get(dg),depsgraph=dg); base=len(bm.faces); idx=[]
        for m in me.materials:
            m=m.original
            if m not in mats: mats.append(m)
            idx.append(mats.index(m))
        me.transform(Matrix.Translation(-Vector(origin))@o.matrix_world); bm.from_mesh(me); bm.faces.ensure_lookup_table()
        for f in bm.faces[base:]: f.material_index=idx[f.material_index] if idx else 0
        bpy.data.meshes.remove(me)
    for o in objs: bpy.data.objects.remove(o)
    me=bpy.data.meshes.new('join'); bm.to_mesh(me); bm.free(); [me.materials.append(m) for m in mats]
    o=bpy.data.objects.new('join',me); o.location=origin; sc.collection.objects.link(o); return o
def soft(a,b,m,puff=.18,rot=None,wr=0):
    # almofada/estofado: cubo subdividido e estufado, com rugas leves
    from mathutils import noise
    a=Vector(a); b=Vector(b); d=b-a; bm=bmesh.new(); bmesh.ops.create_cube(bm,size=1); bmesh.ops.subdivide_edges(bm,edges=bm.edges[:],cuts=6,use_grid_fill=True)
    s=random.random()*99; t=min(d)
    for v in bm.verts:
        p=v.co.copy(); q=[p.x*2,p.y*2,p.z*2]; e=[1-abs(x)**3 for x in q]; w=Vector((p.x*d.x,p.y*d.y,p.z*d.z))
        for i in range(3): w[i]+=puff*t*(1 if q[i]>0 else -1)*max(0,e[(i+1)%3])*max(0,e[(i+2)%3])*q[i]**2*.5
        if wr: w+=noise.noise_vector(w*7+Vector((s,s,s)))*wr
        v.co=w
    o=_obj('soft',bm,m,(a+b)/2,rot=rot); o.data.polygons.foreach_set('use_smooth',[True]*len(o.data.polygons))
    x=o.modifiers.new('s','SUBSURF'); x.levels=x.render_levels=2; return o
def plaster(name,col,dirty=.35,rough=.88,bump=.5,scale=1.0):
    # reboco pintado: manchas largas, escorridos leves e grão; coordenadas do mundo, em metros
    m=mat(name,col,rough); g=G(m); k=lambda q:tuple(c*q for c in col); P=g.pos()
    big=g.ramp(g('TexNoise',Vector=P,Scale=.55*scale,Detail=7,Distortion=.6),(.30,k(1-dirty)),(.5,col),(.72,k(1+dirty*.25)))
    run=g.ramp(g('TexNoise',Vector=g.pos((3,3,.25)),Scale=1.5*scale,Detail=6),(.35,1-dirty*.6),(.62,1.0))
    n=g.bump(g('TexNoise',Vector=P,Scale=3*scale,Detail=4),.35*bump,.05); g.out(Base_Color=g.mix(.8,big,run,'MULTIPLY'),Normal=g.bump(g('TexNoise',Vector=P,Scale=70*scale,Detail=5),.5*bump,.004,n)); return m
def _proj(g,plane):
    # posição do mundo com a face escolhida em xy, para tijolo e ladrilho ('auto' = paredes, pela normal)
    s=g.n.new('ShaderNodeSeparateXYZ'); g.t.links.new(g.pos(),s.inputs[0]); o=s.outputs
    if plane=='auto':
        a=g.math('GREATER_THAN',g.math('ABSOLUTE',g('SeparateXYZ',Vector=g('NewGeometry','True Normal'))),.7)
        return g('CombineXYZ',X=g.math('ADD',g.math('MULTIPLY',o[0],g.math('SUBTRACT',1,a)),g.math('MULTIPLY',o[1],a)),Y=o[2])
    i,j={'xz':(0,2),'yz':(1,2),'xy':(0,1)}[plane]; return g('CombineXYZ',X=o[i],Y=o[j])
def _brick(g,v,bw,bh,gap,offset,c1,c2,mortar,wob=0,smooth=.1):
    if wob:
        z=g('VectorMath',operation='SUBTRACT',I0=g('TexNoise','Color',Vector=v,Scale=1.2/bh,Detail=3),I1=(.5,.5,.5)); v=g('VectorMath',I0=v,I1=g('VectorMath',operation='SCALE',I0=z,Scale=wob))
    b=g.n.new('ShaderNodeTexBrick'); b.offset=offset; g.t.links.new(v,b.inputs['Vector'])
    for k,x in (('Scale',1),('Brick Width',bw),('Row Height',bh),('Mortar Size',gap),('Mortar Smooth',smooth),('Bias',0)): b.inputs[k].default_value=x
    for k,x in (('Color1',c1),('Color2',c2),('Mortar',mortar)): b.inputs[k].default_value=(*x,1)
    return b
def stone(name,c1,c2,mortar,bw=.7,bh=.35,gap=.008,plane='auto',rough=.85,wob=.02,bump=1,dirty=.5):
    # cantaria ou tijolo: cor por bloco, manchas e relevo; medidas em metros
    m=mat(name,c1,rough); g=G(m); P=g.pos(); b=_brick(g,_proj(g,plane),bw,bh,gap,.5,c1,c2,mortar,wob,.25)
    c=g.mix(.9,b.outputs[0],g.ramp(g('TexNoise',Vector=P,Scale=.5,Detail=8,Distortion=.8),(.32,1-dirty),(.62,1.0)),'MULTIPLY')
    c=g.mix(.7,c,g.ramp(g('TexNoise',Vector=P,Scale=2.4/bh,Detail=7),(.32,(.55,.53,.5)),(.6,1.0)),'MULTIPLY')
    n=g.bump(g('TexNoise',Vector=P,Scale=3/bh,Detail=8),.6*bump,.06*bh); g.out(Base_Color=c,Normal=g.bump(g.math('SUBTRACT',1,b.outputs[1]),.8*bump,min(.02,gap*1.5),n)); return m
def ladrilho(name,c1,c2,grout,bw=.3,bh=None,gap=.004,plane='xy',rough=.18,checker=False,offset=0,vein=.35,coat=0,bump=1):
    # ladrilho/mármore: cor por peça, veios, junta rebaixada e brilho irregular (gasto)
    m=mat(name,c1,rough,coat=coat); g=G(m); P=g.pos(); v=_proj(g,plane); bh=bh or bw; b=_brick(g,v,bw,bh,gap,offset,c1,c1 if checker else c2,grout); c=b.outputs[0]
    if checker: c=g.mix(b.outputs[1],g('TexChecker',Vector=g('VectorMath',I0=v,I1=(0,0,bw*.5)),Scale=1/bw,Color1=(*c1,1),Color2=(*c2,1)),grout)
    if vein: c=g.mix(vein,c,g.ramp(g('TexNoise',Vector=P,Scale=1.1/bw,Detail=10,Distortion=1.6),(.44,1.0),(.495,(.35,.34,.33)),(.51,(.5,.48,.46)),(.56,1.0)),'MULTIPLY')
    c=g.mix(.6,c,g.ramp(g('TexNoise',Vector=P,Scale=.8,Detail=7),(.32,(.6,.58,.55)),(.6,1.0)),'MULTIPLY')
    n=g.bump(g('TexNoise',Vector=P,Scale=.9/bw,Detail=2),.12*bump,.01)
    g.out(Base_Color=c,Roughness=g.range(g('TexNoise',Vector=P,Scale=2.2,Detail=8,Distortion=.5),.3,.7,max(.03,rough-.1),rough+.22),Normal=g.bump(g.math('SUBTRACT',1,b.outputs[1]),.6*bump,gap*.6,n)); return m
def vidro(name,col=(1,1,1),rough=0):
    # vidro fino: reflete e deixa passar sem refratar; a luz atravessa sem cáustica
    m=mat(name); g=G(m); o=g.n['Material Output']; g.set(o,'Surface',g('MixShader',Fac=g('Fresnel',IOR=1.45),I1=g('BsdfTransparent',Color=(*col,1)),I2=g('BsdfGlossy',Roughness=rough))); return m
def folha(fn,nu,nv,m,esp=0,smooth=True):
    # Superfície paramétrica fn(u,v)->(x,y,z), u e v de 0 a 1: panos, folhas, terreno. esp = espessura.
    V=[tuple(fn(i/nu,j/nv)) for j in range(nv+1) for i in range(nu+1)]; F=[(j*(nu+1)+i,j*(nu+1)+i+1,(j+1)*(nu+1)+i+1,(j+1)*(nu+1)+i) for j in range(nv) for i in range(nu)]
    o=malha('folha',V,F,m,smooth)
    if esp: s=o.modifiers.new('s','SOLIDIFY'); s.thickness=esp; s.offset=0
    return o
def aneis(loops,m,fecha=(True,True),smooth=True,loc=(0,0,0)):
    # Casca por anéis de mesmo número de pontos (banheira, pia, vaso).
    n=len(loops[0]); V=[tuple(p) for l in loops for p in l]; F=[(k*n+i,k*n+(i+1)%n,(k+1)*n+(i+1)%n,(k+1)*n+i) for k in range(len(loops)-1) for i in range(n)]
    if fecha[0]: F.append(tuple(range(n))[::-1])
    if fecha[1]: F.append(tuple((len(loops)-1)*n+i for i in range(n)))
    return malha('aneis',V,F,m,smooth,loc)
def superelipse(a,b,z,e=2.5,n=72,dx=0,dy=0):
    # Anel oval a quadrado arredondado, no plano z.
    r=[]
    for i in range(n):
        t=2*math.pi*i/n; c,s=math.cos(t),math.sin(t); r.append((dx+a*math.copysign(abs(c)**(2/e),c),dy+b*math.copysign(abs(s)**(2/e),s),z))
    return r

# ---- Instrumentos e equipamento (renders-a): cada função devolve uma peça única, frente para -Y, base em z=0 ----
_mc={}
def _m(key,make):
    # material reaproveitado entre peças da mesma cena
    if (sc.as_pointer(),key) not in _mc: _mc[(sc.as_pointer(),key)]=make()
    return _mc[(sc.as_pointer(),key)]
def cromo(): return _m('cromo',lambda:mat('cromo',(.78,.78,.80),.14,1))
def preto(): return _m('preto',lambda:mat('preto fosco',(.018,.018,.02),.42))
def latao():
    def mk():
        m=mat('latao',(.70,.46,.17),.24,1); g=G(m); s=g.n.new('ShaderNodeSeparateXYZ'); g.t.links.new(g.co(),s.inputs[0]); r=g.math('SQRT',g.math('ADD',g.math('MULTIPLY',s.outputs[0],s.outputs[0]),g.math('MULTIPLY',s.outputs[1],s.outputs[1])))
        w=g('TexNoise',Vector=g('CombineXYZ',X=r),Scale=260,Detail=3); g.out(Normal=g.bump(w,.25,.002),Roughness=g.range(g('TexNoise',Vector=g.co(),Scale=6,Detail=5),.3,.7,.14,.42)); return m
    return _m('latao',mk)
def tripe(x,y,h,r=.28,foot=.32,m=None,t=.011):
    m=m or cromo(); a=random.random()*2; return [cyl((x,y,.05),(x,y,h),t,m,n=16),cyl((x,y,.10),(x,y,.17),t*1.7,m,n=16)]+[cyl((x,y,foot),(x+r*math.cos(a+i*2.094),y+r*math.sin(a+i*2.094),.012),t*.8,m,n=10) for i in range(3)]
def bateria(casco=(.02,.12,.11),at=(0,0,0),rot=0,name='shell',frente=(.72,.69,.62)):
    c,b=cromo(),latao(); k=preto(); shell=mat(name,casco,.16,coat=1); g=G(shell); g.out(Base_Color=g.mix(.55,(*casco,1),g.ramp(g('TexVoronoi',Vector=g.co(),Scale=420),(.0,1.0),(.6,.25)),'MULTIPLY'),Metallic=.35)
    skin=_m('pele',lambda:plasterless('pele',(.80,.77,.70))); P=[]
    def drum(ce,ax,r,d,front=None):
        ce=Vector(ce); ax=Vector(ax).normalized(); lo=ce-ax*d/2; hi=ce+ax*d/2; P.append(cyl(lo,hi,r,shell,n=64)); hoop=c if r<.24 else shell
        for q,s in ((lo,-1),(hi,1)):
            u=torno([(r*.985,-.003),(r*1.045,-.003),(r*1.05,.004),(r*1.05,.026),(r*1.02,.030),(r*.985,.030)],hoop); u.rotation_euler=ax.to_track_quat('Z','Y').to_euler(); u.location=q-ax*(.026 if s>0 else .004); P.append(u)
            P.append(cyl(q,q+ax*s*.003,r*.985,skin if front is None or s<0 else front,n=64))
        u=ax.orthogonal().normalized(); v=ax.cross(u); n=8 if r>.17 else 6
        for i in range(n):
            w=(u*math.cos(i*2*math.pi/n+.3)+v*math.sin(i*2*math.pi/n+.3))*r*1.05
            P.append(cyl(ce+w-ax*d*.47,ce+w+ax*d*.47,.0035,c,n=8))
            for s in (-1,1): P.append(cyl(ce+w+ax*(s*d*.22-.022),ce+w+ax*(s*d*.22+.022),.011,c,n=12,bv=.003))
    def cymb(x,y,z,r,tx,ty,base=None):
        n=Vector((tx,ty,1)).normalized(); pr=[(.004,.030),(.02,.030),(.035,.020),(r*.23,.010),(r*.26,.008),(r*.6,.0045),(r,0),(r,-.001),(r*.6,.0025),(r*.2,.006)]
        u=torno(pr,b,n=96); u.rotation_euler=n.to_track_quat('Z','Y').to_euler(); u.location=(x,y,z); P.append(u); P.append(cyl(Vector((x,y,z))+n*.028,Vector((x,y,z))+n*.05,.014,k,n=16,bv=.004)); P.append(cyl(Vector((x,y,z))-n*.02,Vector((x,y,z))+n*.065,.005,c,n=10))
        bx,by=base or (x,y); P.extend(tripe(bx,by,z*.72 if base else z-.02))
        if base: P.append(cyl((bx,by,z*.72),(x,y,z-.02),.008,c,n=12)); P.append(ball((bx,by,z*.72),.02,c,12))
    front=mat('pele frente',frente,.5); drum((0,0,.285),(0,-1,0),.28,.42,front)
    for s in (-1,1): P.append(cyl((s*.24,-.12,.26),(s*.40,-.30,.012),.008,c,n=12)); P.append(ball((s*.40,-.30,.012),.012,k,12))
    drum((-.20,-.02,.78),(-.06,-.30,1),.128,.19); drum((.18,-.02,.78),(.06,-.30,1),.152,.21); P.append(cyl((-.01,.05,.55),(-.01,.05,.80),.013,c,n=16)); P.append(cyl((-.1,.03,.75),(.09,.03,.75),.010,c,n=12))
    drum((.60,.34,.42),(0,-.04,1),.205,.38); drum((-.52,.38,.60),(.02,-.05,1),.178,.14); P+=tripe(-.52,.38,.52)
    for i in range(3): a=i*2.094+.5; P.append(cyl((.60+.222*math.cos(a),.34+.222*math.sin(a),.55),(.60+.225*math.cos(a),.34+.225*math.sin(a),.0),.007,c,n=10))
    cymb(-.62,.02,1.18,.215,.10,-.22,(-.78,.28)); cymb(.42,-.06,1.24,.23,-.10,-.24,(.72,.10)); cymb(.86,.30,1.02,.26,-.16,-.12); cymb(-.86,.36,.86,.178,0,0)
    u=torno([(.004,.03),(.03,.02),(.05,.008),(.178,-.004)],b,n=96); u.location=(-.86,.36,.845); u.scale=(1,1,-1); P.append(u)
    P+=[cyl((-.02,.86,.44),(-.02,.86,.53),.165,_m('couro preto',lambda:mat('couro',(.016,.014,.013),.38)),bv=.03)]+tripe(-.02,.86,.44,.24,.24)
    P+=[box((-.04,.25,.02),(.04,.52,.035),c,.004,(.12,0,0)),box((-.07,.22,0),(.07,.54,.012),k,.003),cyl((0,.24,.05),(0,.22,.30),.005,c,n=8),cyl((0,.225,.30),(0,.205,.30),.024,_m('feltro',lambda:mat('feltro',(.5,.46,.4),.95)),n=20)]
    for s in (-1,1): P.append(cyl((-.52+s*.02,.30,.685),(-.44+s*.05,.62,.70),.0065,_m('baqueta',lambda:mat('baqueta',(.62,.42,.20),.5)),r2=.004,n=12))
    o=join(P); o.location=at; o.rotation_euler=(0,0,rot); return o
def plasterless(name,col):
    # pele de tambor: branca com marcas de uso
    m=mat(name,col,.5); g=G(m); g.out(Base_Color=g.mix(.7,(*col,1),g.ramp(g('TexNoise',Vector=g.co(),Scale=9,Detail=8),(.36,(.42,.40,.37)),(.55,1.0)),'MULTIPLY')); return m
def ampli(w=.68,h=.52,d=.27,tolex=(.016,.015,.014),pano=(.20,.165,.11),at=(0,0,0),rot=0,cab=0):
    # amplificador de guitarra; cab = altura da caixa embaixo (0 = combo)
    key='%.2f%.2f'%(tolex[0],pano[0]); T=_m('tolex'+key,lambda:fabric('tolex',tolex,520)); g_=_m('grade'+key,lambda:fabric('grade',pano,300)); k=preto(); c=cromo(); P=[]; pan=_m('painel',lambda:mat('painel',(.55,.40,.18),.32,.85)); cream=_m('vivo',lambda:mat('vivo',(.62,.55,.40),.5)); led=_m('led verm',lambda:mat('ledv',emit=(1,.06,.03),es=12))
    def cabo(z0,z1,painel):
        P.append(box((-w/2,0,z0),(w/2,d,z1),T,.022)); t=.115 if painel else .03; P.append(box((-w/2+.03,-.004,z0+.03),(w/2-.03,.02,z1-t),g_,.004))
        x0,x1,a,b=-w/2+.028,w/2-.028,z0+.028,z1-t+.002; P.append(tubo([(x0,-.006,a),(x1,-.006,a),(x1,-.006,b),(x0,-.006,b)],.0035,cream,True,False))
        for sx in (-1,1):
            for zz in (z0,z1): P.append(ball((sx*(w/2-.006),.008,zz+(.008 if zz==z0 else -.008)),.021,c,12))
        if painel:
            P.append(box((-w/2+.03,-.006,z1-.10),(w/2-.03,.02,z1-.028),pan,.003)); n=9
            for i in range(n):
                x=-w/2+.09+i*(w-.22)/(n-1); P.append(cyl((x,-.006,z1-.064),(x,-.010,z1-.064),.019,c,n=24)); P.append(cyl((x,-.010,z1-.064),(x,-.028,z1-.064),.0135,k,r2=.011,n=24,bv=.002)); P.append(box((x-.0012,-.030,z1-.064),(x+.0012,-.027,z1-.052),cream,0))
            P.append(cyl((w/2-.06,-.006,z1-.064),(w/2-.06,-.018,z1-.064),.008,led,n=12))
    if cab: cabo(.03,cab,False)
    b=cab+.004 if cab else .03; cabo(b,b+h-.03,True); top=b+h-.03; P.append(tubo([(-.12,d/2,top),(-.10,d/2,top+.028),(.10,d/2,top+.028),(.12,d/2,top)],.010,k)); 
    for sx in (-1,1):
        for y in (.04,d-.04): P.append(cyl((sx*(w/2-.06),y,0),(sx*(w/2-.06),y,.035),.018,k,n=16))
    o=join(P); o.location=at; o.rotation_euler=(0,0,rot); return o
def _suave(pts,n=6):
    # Catmull-Rom fechado, para contornos de corpo
    out=[]; k=len(pts)
    for i in range(k):
        a,b,c,d=(Vector(pts[(i+j-1)%k]) for j in range(4))
        for q in range(n): t=q/n; out.append(tuple(.5*((2*b)+(-a+c)*t+(2*a-5*b+4*c-d)*t*t+(-a+3*b-3*c+d)*t**3)))
    return out
def violao(at=(0,0,0),rot=0,eletrica=False,tampo=((.42,.22,.08),(.62,.38,.16)),corpo=((.06,.022,.010),(.16,.06,.025)),lean=.20,suporte=True):
    P=[]; k=preto(); c=cromo(); esc=_m('escala',lambda:wood('escala',(.025,.012,.008),(.07,.035,.02),.4,3,2)); osso=_m('osso',lambda:mat('osso',(.7,.64,.5),.4)); A=wood('corpo%f'%at[0],*corpo,rough=.2,scale=3,axis=2,coat=.8); B=wood('tampo%f'%at[0],*tampo,rough=.2,scale=5,axis=2,coat=.9)
    if eletrica: half=None; ol=[(0,-.20),(.09,-.205),(.155,-.17),(.168,-.10),(.145,-.03),(.118,.03),(.122,.09),(.135,.145),(.120,.178),(.085,.165),(.05,.125),(.0,.115),(-.05,.13),(-.085,.185),(-.125,.205),(-.146,.17),(-.130,.10),(-.118,.04),(-.135,-.02),(-.165,-.09),(-.158,-.165),(-.09,-.205)]; d=.042; top=.10
    else:
        half=[(.10,-.247),(.165,-.212),(.196,-.145),(.190,-.07),(.160,-.01),(.139,.04),(.140,.095),(.147,.145),(.135,.195),(.085,.234)]; ol=[(0,-.25)]+half+[(0,.24)]+[(-a,b) for a,b in half[::-1]]; d=.10; top=.24
    s=_suave(ol); P+=[plate(s,[],d,A,(0,0,0),bv=.006),plate([(a*.985,b*.985) for a,b in s],[],.004,B,(0,-d/2,0),bv=.001)]
    y=-d/2; P+=[box((-.024,y-.014,top-.10 if eletrica else .13),(.024,y+.004,.58),esc,.003),box((-.020,y+.004,top-.02),(.020,y+.026,.58),A,.008)]
    for i in range(19): z=.58-.60*(1-2**(-(i+1)/12)); P.append(box((-.0235,y-.0155,z-.0008),(.0235,y-.013,z+.0008),c,0))
    for i in (3,5,7,9,12,15): z=.58-.60*(1-2**(-(i-.5)/12)); P.append(cyl((0,y-.0136,z),(0,y-.0146,z),.0035,osso,n=12))
    P.append(plate([(-.024,.58),(.024,.58),(.036,.62),(.033,.755),(.012,.77),(-.012,.77),(-.033,.755),(-.036,.62)],[],.016,A,(0,y+.006,0),bv=.002)); P.append(box((-.022,y-.016,.576),(.022,y-.002,.582),osso,.001))
    for i in range(3):
        for q in (-1,1): z=.64+i*.043; P.append(cyl((q*.036,y+.008,z),(q*.052,y+.008,z),.003,c,n=8)); P.append(ball((q*.057,y+.008,z),.009,osso if not eletrica else c,12,(.7,.5,1))); P.append(cyl((q*.020,y-.002,z),(q*.020,y-.014,z),.0035,c,n=8))
    if eletrica:
        for z in (-.085,.0,.065): P.append(box((-.040,y-.011,z-.010),(.040,y,z+.010),osso,.005))
        P+=[plate(_suave([(-.075,-.11),(.03,-.13),(.095,-.12),(.10,-.02),(.075,.05),(.08,.10),(.03,.10),(-.07,.12),(-.085,.02)]),[],.003,_m('escudo',lambda:mat('escudo',(.75,.72,.65),.25,coat=.5)),(0,y-.003,0)),box((-.042,y-.012,-.135),(.042,y,-.112),c,.003)]
        for a,b in ((.115,-.07),(.125,-.115),(.105,-.155)): P.append(cyl((a,y,b),(a,y-.016,b),.011,osso,n=20,bv=.002))
    else:
        P+=[cyl((0,y-.001,.045),(0,y-.0032,.045),.057,_m('roseta',lambda:mat('roseta',(.10,.05,.02),.4)),n=48),cyl((0,y-.002,.045),(0,y-.0045,.045),.050,_m('boca',lambda:mat('boca',(.006,.004,.003),.95)),n=48),box((-.075,y-.009,-.125),(.075,y,-.098),esc,.004),plate(_suave([(.05,-.005),(.085,-.055),(.115,-.05),(.10,.0),(.065,.045)]),[],.002,_m('palheta',lambda:mat('palheta',(.04,.015,.008),.15,coat=.6)),(0,y-.003,0))]
    zb=-.12 if eletrica else -.11
    for i in range(6): P.append(cyl((-.026+i*.0104,y-.012,zb),(-.017+i*.0068,y-.018,.58),.0006 if i>2 else .0009,c,n=5))
    o=join(P); z=.30+(.20 if eletrica else .25); o.location=(at[0],at[1],at[2]+z); o.rotation_euler=(-lean,0,rot)
    if suporte:
        Q=tripe(0,.10,.62,.24,.18,k,.009)+[tubo([(-.10,-.10,.33),(-.10,-.03,.28),(.10,-.03,.28),(.10,-.10,.33)],.009,k,smooth=False),cyl((0,-.03,.28),(0,.10,.28),.009,k,n=10)]
        q=join(Q); q.location=at; q.rotation_euler=(0,0,rot)
    return o
def microfone(x,y,h,reach=.55,ang=0,mic='cond',m=None):
    # pedestal girafa com microfone de estúdio (cond) ou de voz (din)
    m=m or preto(); P=tripe(0,0,h,.30,.30,m); P+=[cyl((-reach*.45,0,h-reach*.14),(reach,0,h+reach*.30),.007,m,n=12),ball((0,0,h),.022,m,16),cyl((-reach*.45,0,h-reach*.14),(-reach*.58,0,h-reach*.18),.022,m,n=20,bv=.004)]
    e=Vector((reach,0,h+reach*.30)); s=_m('corpo mic',lambda:mat('corpo mic',(.45,.45,.46),.30,1)); w=_m('tela mic',lambda:fabric('telam',(.32,.32,.33),900)); w.node_tree.nodes['Principled BSDF'].inputs['Metallic'].default_value=.8
    if mic=='cond':
        P+=[cyl(e-Vector((0,0,.05)),e-Vector((0,0,.17)),.026,s,n=32,bv=.003),torno([(.024,0),(.027,.005),(.027,.06),(.022,.078),(.008,.086),(0,.087)],w,e-Vector((0,0,.05)))]
        for z in (-.08,-.14): P.append(tubo([(e.x+.055*math.cos(a*math.pi/10),.055*math.sin(a*math.pi/10),e.z+z) for a in range(20)],.004,m,True))
        for i in range(8): a=i*math.pi/4; P.append(cyl((e.x+.055*math.cos(a),.055*math.sin(a),e.z-.08),(e.x+.028*math.cos(a+.5),.028*math.sin(a+.5),e.z-.14),.0015,m,n=5))
        P+=[torno([(.074,-.004),(.080,-.004),(.080,.004),(.074,.004)],m,(e.x-.01,-.12,e.z-.02),scale=(1,1,1))]; P[-1].rotation_euler=(math.pi/2,0,0); f=_m('nylon',lambda:mat('nylon',(.01,.01,.01),.8)); f.node_tree.nodes['Principled BSDF'].inputs['Alpha'].default_value=.55; P.append(cyl((e.x-.01,-.12,e.z-.02),(e.x-.01,-.121,e.z-.02),.075,f)); P.append(tubo([(e.x-.01,-.12,e.z-.10),(e.x+.03,-.08,e.z-.20),(e.x,0,e.z-.16)],.003,m))
    else: d=Vector((.8,0,-.45)).normalized(); P+=[cyl(e,e+d*.15,.011,preto(),r2=.017,n=24),ball(e+d*.18,.025,w,24),cyl(e+d*.15,e+d*.162,.021,s,n=24)]
    o=join(P); o.location=(x,y,0); o.rotation_euler=(0,0,ang); return o
def concreto(name,col=(.36,.35,.33),rough=.82,dirt=.6,streak=.5,wet=0,scale=1.0,ch=None,wetcol=.45,pits=1,paint=None):
    # Concreto em coordenadas do mundo: manchas, escorridos (verticais), poros e, com wet>0, poças lisas (use em piso).
    # paint=(cor,altura): faixa pintada até essa altura, gasta e suja embaixo.
    m=mat(name,col,rough); g=G(m); p=g.pos(); q=g.pos((scale,)*3); T=lambda s,d=6,r=.55,v=None,dist=0: g('TexNoise',Vector=v or q,Scale=s,Detail=d,Roughness=r,Distortion=dist)
    big,mid,fine=T(.45,8,.6),T(3.1,8,.62,dist=.4),T(42,5,.65); rnd=g('ObjectInfo','Random')
    c=g.mix(g.range(big,.33,.68),tuple(x*.70 for x in col),tuple(x*1.18 for x in col)); c=g.mix(g.range(mid,.42,.75,0,.55*dirt),c,tuple(x*.42 for x in col)); c=g.mix(g.range(fine,.3,.7,.22,0),c,(.03,.028,.025))
    c=g('HueSaturation',Color=c,Value=g.range(rnd,0,1,.86,1.12))
    sep=g.n.new('ShaderNodeSeparateXYZ'); g.t.links.new(p,sep.inputs[0]); z=sep.outputs[2]; ro=g.range(mid,.3,.75,rough-.12,min(1,rough+.12))
    if paint:
        edge=g.math('ADD',z,g.math('MULTIPLY',g.math('SUBTRACT',mid,.5),.02)); worn=g.range(g.math('ADD',g.math('MULTIPLY',mid,.6),g.math('MULTIPLY',T(13,8,.72),.6)),.665,.70,1,0)
        pc=g.mix(g.range(big,.35,.7),paint[0],tuple(x*.78 for x in paint[0])); on=g.math('MULTIPLY',g.math('LESS_THAN',edge,paint[1]),worn); c=g.mix(on,c,pc); ro=g.math('SUBTRACT',ro,g.math('MULTIPLY',on,.32))
        c=g.mix(g.math('MULTIPLY',g.range(z,.1,1.5,.75,0),g.range(mid,.3,.65,.55,1)),c,(.045,.038,.030))
    if streak:
        s=T(1,7,.62,g.pos((2.6,2.6,.10))); s2=T(1,5,.6,g.pos((9,9,.22))); c=g.mix(g.math('MULTIPLY',g.range(s,.50,.72),streak),c,(.055,.047,.038)); c=g.mix(g.math('MULTIPLY',g.range(s2,.58,.75),streak*.5),c,(.55,.52,.46))
    h=g.math('ADD',g.math('MULTIPLY',mid,.5),g.math('MULTIPLY',fine,.25))
    if pits: v=g('TexVoronoi',Vector=q,Scale=16,Randomness=1); h=g.math('SUBTRACT',h,g.math('MULTIPLY',g.range(v,.03,.11,1,0),.22*pits))
    st=.55
    if wet:
        w=g.math('ADD',T(.33,4,.5,dist=.3),g.math('MULTIPLY',mid,.10)); mask=g.range(w,.62-.16*wet,.66-.16*wet); damp=g.range(w,.50-.16*wet,.64-.16*wet)
        c=g.mix(g.math('MULTIPLY',damp,.75),c,g.mix(.5,c,tuple(x*wetcol*.35 for x in col))); ro=g.mix(damp,ro,.30); ro=g.mix(mask,ro,.025); st=g.range(mask,0,1,.55,.012); g.out(IOR=1.45)
    g.out(Base_Color=c,Roughness=ro,Normal=g.bump(h,st,.02)); return mark(m,ch) if ch else m

# ---- Vitral, raios de sol e bancos (renders-a) ----
def vitral(name,cores,escala=3.2,forca=1.0,chumbo=.055,plane='auto',opaco=0):
    # vidro colorido em caquilhos com fio de chumbo: a luz do sol atravessa e projeta as cores
    m=mat(name); g=G(m); v=_proj(g,plane); d=g('TexVoronoi','Distance',Vector=v,Scale=escala,feature='DISTANCE_TO_EDGE'); r=g('SeparateColor',Color=g('TexVoronoi','Color',Vector=v,Scale=escala))
    n=len(cores); c=g.ramp(r,*[(i/n,q) for i,q in enumerate(cores)],interp='CONSTANT'); c=g.mix(.6,c,g.ramp(g('TexNoise',Vector=g.pos(),Scale=escala*2.2,Detail=5),(.3,.45),(.65,1.0)),'MULTIPLY')
    q=g('MixShader',Fac=.06,I1=g('BsdfTransparent',Color=c),I2=g('BsdfGlossy',Roughness=.12)); pb=g('BsdfDiffuse',Color=(.02,.02,.022,1)); em=g('AddShader',I0=q,I1=g('Emission',Color=c,Strength=g.math('MULTIPLY',g('LightPath','Is Camera Ray'),forca)))
    g.set(g.n['Material Output'],'Surface',g('MixShader',Fac=g.math('LESS_THAN',d,chumbo),I1=em,I2=pb)); return m
def sol(dir_,forca,cor,ang=.6):
    l=bpy.data.lights.new('sol','SUN'); l.energy=forca; l.color=cor; l.angle=math.radians(ang); o=bpy.data.objects.new('sol',l); sc.collection.objects.link(o); o.rotation_euler=Vector(dir_).to_track_quat('-Z','Y').to_euler(); return o
def ceu(cor,forca):
    w=bpy.data.worlds.new('w'); w.use_nodes=True; b=w.node_tree.nodes['Background']; b.inputs[0].default_value=(*cor,1); b.inputs[1].default_value=forca; sc.world=w
def raios(img,pos,eye,sun,janelas,forca,passos=56,alcance=60,lim=None):
    # Raios de sol na poeira: marcha pela linha de visada e vê se cada ponto enxerga o sol por um vão.
    # janelas: (eixo 'x'|'y', valor do plano, centro, largura, z0, nascença, altura do arco, cor). lim(p)->peso opcional.
    h,w=img.shape[:2]; s=max(1,w//500); P=pos[::s,::s].astype(np.float32); e=np.array(eye,np.float32); d=P-e; D=np.linalg.norm(d,axis=-1,keepdims=True); bad=(np.abs(P).sum(-1,keepdims=True)<1e-6); d=d/np.maximum(D,1e-6); D=np.where(bad,alcance,np.minimum(D,alcance))
    acc=np.zeros(P.shape,np.float32); rng=np.random.default_rng(3); j=rng.random(P.shape[:2]+(1,)).astype(np.float32); u=np.array(sun,np.float32); u=u/np.linalg.norm(u)
    for i in range(passos):
        p=e+d*(D*(i+j)/passos); q=(lim(p)[...,None] if lim else 1)*D/passos
        for ax,val,c,larg,z0,sp,ap,cor in janelas:
            a=0 if ax=='x' else 1; t=(p[...,a]-val)/u[a]; hit=p-u*t[...,None]; k=np.abs(hit[...,1-a]-c)/(larg/2); z=hit[...,2]
            top=sp+ap*np.sqrt(np.clip(1-k**1.6,0,1)); acc+=(((t>0)&(k<1)&(z>z0)&(z<top))[...,None]*q)*np.array(cor,np.float32)
    acc=blur(acc,2.2); y=np.linspace(0,acc.shape[0]-1,h); x=np.linspace(0,acc.shape[1]-1,w); y0=np.floor(y).astype(int); x0=np.floor(x).astype(int); y1=np.minimum(y0+1,acc.shape[0]-1); x1=np.minimum(x0+1,acc.shape[1]-1); fy=(y-y0)[:,None,None]; fx=(x-x0)[None,:,None]
    return img+forca*((acc[y0][:,x0]*(1-fx)+acc[y0][:,x1]*fx)*(1-fy)+(acc[y1][:,x0]*(1-fx)+acc[y1][:,x1]*fx)*fy)
def banco_igreja(w,m,alto=.95,origem=(0,0,0),livros=None):
    # banco de igreja, frente para o altar (+Y): encosto, assento, laterais recortadas, genuflexório e porta-livros
    P=[box((0,-.02,.42),(w,.40,.46),m,.008),box((0,.36-.40,.46),(w,.02,alto),m,.008,(math.radians(7),0,0)),box((-.0,-.075,alto-.02),(w,.0,alto+.025),m,.010),box((0,-.30,.12),(w,-.18,.16),m,.006),box((0,-.12,.60),(w,-.06,.61),m,.003),box((0,-.125,.61),(w,-.118,.68),m,.003)]
    lado=[(-.10,0),(.44,0),(.44,.06),(.41,.10),(.42,.44),(.45,.52),(.42,.62),(.30,.66),(.10,.70),(.06,.80),(.05,alto+.06),(.0,alto+.12),(-.09,alto+.12),(-.13,alto+.05),(-.12,.5),(-.10,.1)]
    for x in (0,w): P.append(plate(lado,[],.055,m,(x,0,0),'yz',.006))
    if w>2.4: P.append(box((w/2-.02,-.0,0),(w/2+.02,.36,.43),m,.004))
    for i in range(int(w/.55)):
        if livros and random.random()<.55: x=.2+i*.55+random.random()*.2; P.append(box((x,-.110,.612),(x+.115,-.088,.61+.175),random.choice(livros),.003))
    return join(P,origem)
def vela(x,y,z,h,r=.022):
    cera=_m('cera',lambda:mat('cera',(.80,.72,.55),.45)); ch=_m('chama',lambda:mat('chama',emit=(1,.55,.18),es=28)); cyl((x,y,z),(x,y,z+h),r,cera,n=20,bv=.003)
    torno([(0,0),(.007,.010),(.009,.020),(.005,.038),(0,.055)],ch,(x,y,z+h+.004),n=12)
def luz(p,e,cor,r=.05):
    l=bpy.data.lights.new('p','POINT'); l.energy=e; l.color=cor; l.shadow_soft_size=r; o=bpy.data.objects.new('p',l); sc.collection.objects.link(o); o.location=p; return o
def pedra(loc,r,m,seed=0,scale=(1,1,1),n=28,cortes=9,ruga=.16):
    # Pedra quebrada: esfera cortada por planos ao acaso e enrugada por ruído.
    from mathutils import noise as mn
    k=random.Random(seed); o=ball(loc,r,m,n); pl=[]
    for _ in range(cortes):
        d=Vector((k.gauss(0,1),k.gauss(0,1),k.gauss(0,1))).normalized(); pl.append((d,r*k.uniform(.55,.88)))
    off=Vector((k.random()*90,0,0))
    for v in o.data.vertices:
        c=v.co*(1+.3*mn.noise(v.co/r+off))
        for d,h in pl:
            q=c.dot(d)
            if q>h: c-=d*(q-h)*.92
        c*=1+ruga*mn.fractal(c/r*1.7+off,.9,2.1,5)
        v.co=(c.x*scale[0],c.y*scale[1],c.z*scale[2])
    o.rotation_euler=(0,0,k.random()*6.28); return o
def feixes(img,pos,eye,luzes,forca,passos=64,alcance=40,fumo=None):
    # Cones de refletor na fumaça. luzes: (posição, direção, meio-ângulo em graus, cor, alcance em m).
    h,w=img.shape[:2]; s=max(1,w//500); P=pos[::s,::s].astype(np.float32); e=np.array(eye,np.float32); d=P-e; D=np.linalg.norm(d,axis=-1,keepdims=True); d=d/np.maximum(D,1e-6); D=np.where(D<.01,alcance,np.minimum(D,alcance)); acc=np.zeros(P.shape,np.float32); j=np.random.default_rng(3).random(P.shape[:2]+(1,)).astype(np.float32)
    for i in range(passos):
        p=e+d*(D*(i+j)/passos); q=D/passos*(1 if fumo is None else fumo(p)[...,None])
        for o,u,ang,cor,al in luzes:
            u=np.array(u,np.float32); u=u/np.linalg.norm(u); v=p-np.array(o,np.float32); a=(v@u)[...,None]; r=np.linalg.norm(v-a*u,axis=-1,keepdims=True); R=.05+np.maximum(a,0)*math.tan(math.radians(ang)); k=np.clip(1-r/R,0,1)
            acc+=(a>0)*(k*k*(3-2*k))*np.exp(-np.maximum(a,0)/al)/(R*R+.05)*q*np.array(cor,np.float32)
    acc=blur(acc,1.6); y=np.linspace(0,acc.shape[0]-1,h); x=np.linspace(0,acc.shape[1]-1,w); y0=np.floor(y).astype(int); x0=np.floor(x).astype(int); y1=np.minimum(y0+1,acc.shape[0]-1); x1=np.minimum(x0+1,acc.shape[1]-1); fy=(y-y0)[:,None,None]; fx=(x-x0)[None,:,None]
    return img+forca*((acc[y0][:,x0]*(1-fx)+acc[y0][:,x1]*fx)*(1-fy)+(acc[y1][:,x0]*(1-fx)+acc[y1][:,x1]*fx)*fy)
def cortina(x0,x1,y,z0,z1,m,dobras=None,prof=.09,abre=0,n=None):
    # cortina franzida de frente (plano xz); abre = quanto a barra se espalha
    dobras=dobras or max(4,int((x1-x0)/.16)); fs=[random.random()*6 for _ in range(6)]
    def f(u,v):
        a=u*dobras*2*math.pi+.7*math.sin(u*9+fs[0]); amp=prof*(.55+.45*v)*(1+.25*math.sin(u*23+fs[1])); return (x0+(x1-x0)*u+.25*amp*math.sin(2*a)+abre*(u-.5)*v,y+amp*math.sin(a+.25*math.sin(v*5+fs[2]+u*7)),z1-(z1-z0)*v)
    return grid(f,n or dobras*14,14,m)
def mundo(cor_zenite=(.16,.33,.70),cor_baixo=(.70,.80,.92),forca=1.0,nuvens=.6,luz_nuvem=(1,.98,.95),sombra_nuvem=(.50,.55,.64),sol=None,brilho=(1,.85,.6),escala=1.0,cobertura=.5,semente=0,chao=(.10,.10,.09)):
    # Céu procedural com nuvens projetadas num plano (sol = direção para o sol, só para o clarão). Devolve o nó Background.
    w=bpy.data.worlds.new('ceu'); sc.world=w; w.use_nodes=True; g=G(w.node_tree); d=g('TexCoord','Generated'); s=g.n.new('ShaderNodeSeparateXYZ'); g.t.links.new(d,s.inputs[0]); z=s.outputs[2]
    zz=g.math('ADD',g.math('MAXIMUM',z,0),.10); u=g('CombineXYZ',X=g.math('DIVIDE',s.outputs[0],zz),Y=g.math('DIVIDE',s.outputs[1],zz),Z=semente)
    c=g.ramp(z,(0,cor_baixo),(.10,tuple(a*.65+b*.35 for a,b in zip(cor_baixo,cor_zenite))),(.6,cor_zenite)); v=g('Mapping',Vector=u,Scale=(.45*escala,.75*escala,1))
    n=g('TexNoise',Vector=v,Scale=1,Detail=10,Roughness=.58,Distortion=.35); n2=g('TexNoise',Vector=g('Mapping',Vector=v,Location=(.10,-.16,0)),Scale=1,Detail=5,Roughness=.55)
    m=g.range(n,1-cobertura-.06,1-cobertura+.16); sh=g.range(g.math('SUBTRACT',n,n2),-.07,.12); c=g.mix(g.math('MULTIPLY',m,nuvens),c,g.mix(sh,sombra_nuvem,luz_nuvem))
    if sol is not None:
        k=g('VectorMath','Value',operation='DOT_PRODUCT',I0=d,I1=tuple(Vector(sol).normalized())); c=g.mix(g.math('MULTIPLY',g.math('POWER',g.math('MAXIMUM',k,0),14),.8),c,brilho); c=g.mix(g.math('POWER',g.math('MAXIMUM',k,0),220),c,tuple(x*7 for x in brilho))
    c=g.mix(g.range(z,-.03,0),chao,c); b=g.n['Background']; g.t.links.new(c,b.inputs[0]); b.inputs[1].default_value=forca; return b
def folhas(P,D,tam,m,larg=.5,var=.35,dobra=.25,seed=0,curva=.25):
    # Milhares de folhas numa malha só: P = bases (n,3), D = direções; cada folha é dobrada na nervura e curvada na ponta.
    k=np.random.default_rng(seed); P=np.asarray(P,float); D=np.asarray(D,float); n=len(P); D=D/np.linalg.norm(D,axis=1,keepdims=True)
    U=k.normal(0,1,(n,3))*.45+np.array([0,0,1.0]); S=np.cross(D,U); S/=np.linalg.norm(S,axis=1,keepdims=True)+1e-9; N=np.cross(S,D); T=(np.asarray(tam)*np.exp(k.normal(0,var,n)))[:,None]; w=larg*T
    a,b=P+D*T*.38,P+D*T*.72-N*T*curva*.35; tip=P+D*T-N*T*curva; e=N*w*dobra
    V=np.stack([P,a+S*w*.5+e,b+S*w*.38+e,tip,b-S*w*.38+e,a-S*w*.5+e,a,b],1).reshape(-1,3); q=np.arange(n)[:,None]*8
    F=np.concatenate([q+[0,1,6,6],q+[1,2,7,6],q+[2,3,7,7],q+[7,3,4,4],q+[6,7,4,5],q+[0,6,5,5]]); fs=[tuple(dict.fromkeys(f)) for f in F.tolist()]
    return malha('folhas',V.tolist(),fs,m,True)
def folhagem(name,c1=(.030,.10,.018),c2=(.12,.22,.04),rough=.42,trans=.35):
    # Folha viva: tom por folha, brilho ceroso e luz que atravessa.
    m=mat(name,c1,rough); g=G(m); r=g('NewGeometry','Random Per Island'); n=g('TexNoise',Vector=g.pos(),Scale=2,Detail=4); c=g.mix(g.range(g.math('ADD',r,n),.45,1.45),c1,c2); g.out(Base_Color=c); t=g('BsdfTranslucent',Color=g.mix(.5,c,(.25,.42,.05))); mx=g('MixShader',I0=trans,I1=g.b.outputs[0],I2=t); g.t.links.new(mx,g.n['Material Output'].inputs[0]); return m
def copa(c,r,n,tam,m,seed=0,galhos=26,achat=.8):
    # Copa de árvore: folhas em tufos dentro de um elipsoide.
    k=np.random.default_rng(seed); B=k.normal(0,1,(galhos,3)); B/=np.linalg.norm(B,axis=1,keepdims=True); B*=r*k.uniform(.35,.95,(galhos,1)); B[:,2]*=achat; i=k.integers(0,galhos,n); P=B[i]+k.normal(0,r*.17,(n,3)); D=P/np.linalg.norm(P,axis=1,keepdims=True)+k.normal(0,.6,(n,3))-[0,0,.2]
    return folhas(P+np.array(c),D,tam,m,.55,seed=seed)
def ilha(m):
    # troca o sorteio por objeto pelo sorteio por peça solta da malha (para usar wood() com pecas())
    t=m.node_tree; o=[n for n in t.nodes if n.bl_idname=='ShaderNodeObjectInfo'][0]; g=t.nodes.new('ShaderNodeNewGeometry'); to=[l.to_socket for l in o.outputs['Random'].links]
    for s in to: t.links.new(g.outputs['Random Per Island'],s)
    return m
def neon(pts,r,cor,forca,closed=False):
    # tubo de neon com suporte: miolo claro e emissão colorida
    m=_m('neon%.2f%.2f%.2f'%tuple(cor),lambda:mat('neon',emit=cor,es=forca)); return tubo(pts,r,m,closed)
_folga=random.Random(77)
def folgada(a,b,m,bv=.006,rot=None):
    # box() com folga sorteada de até 0,7 mm: evita faces coincidentes (viram manchas pretas) em caixilhos e molduras cruzados.
    e=.0001+.0006*_folga.random(); a,b=Vector(a),Vector(b); q=Vector([e if y>=x else -e for x,y in zip(a,b)]); s=Vector([1 if abs(y-x)>.004 else 0 for x,y in zip(a,b)]); q=Vector([i*j for i,j in zip(q,s)]); return box(a+q,b-q,m,bv,rot)
def fresnel(g,ior=1.5):
    # Fresnel de chapa fina, igual nos dois lados da face (o nó puro dá reflexão total quando a face está de costas).
    return g('Fresnel',IOR=g.range(g('NewGeometry','Backfacing'),0,1,ior,1/ior))
def arvore(x,y,h,r,m,tronco,seed=0,n=16000,tam=.11,chao=0):
    # Árvore com tronco, galhos e copa de folhas pequenas; h = altura do centro da copa.
    k=random.Random(seed); tubo([(x,y,chao-.2),(x+k.gauss(0,.08),y+k.gauss(0,.08),chao+(h-chao)*.5),(x+k.gauss(0,.15),y+k.gauss(0,.15),h)],r*.055,tronco,res=8)
    for _ in range(7): a=k.random()*6.28; tubo([(x,y,chao+(h-chao)*k.uniform(.45,.8)),(x+r*.4*math.cos(a),y+r*.4*math.sin(a),h+r*k.uniform(-.2,.2)),(x+r*.75*math.cos(a),y+r*.75*math.sin(a),h+r*k.uniform(0,.5))],r*.018,tronco,res=4)
    return copa((x,y,h),r,n,tam,m,seed,44)
def sebe(x0,y0,x1,y1,h,larg,m,n=20000,tam=.075,seed=0,chao=0):
    # Cerca viva entre dois pontos.
    k=np.random.default_rng(seed); t=k.random(n); d=np.array([x1-x0,y1-y0]); L_=np.hypot(*d); d=d/L_; o=np.array([-d[1],d[0]]); s=np.sqrt(k.random(n))*np.sign(k.normal(0,1,n))*larg/2; z=chao+h*k.random(n)**.6*(1+.13*np.sin(t*L_*2.1+seed)+.08*np.sin(t*L_*5.3)); P=np.stack([x0+d[0]*t*L_+o[0]*s,y0+d[1]*t*L_+o[1]*s,z],1); D=np.stack([o[0]*s,o[1]*s,(z-chao-h*.4)*.8],1)+k.normal(0,.35,(n,3)); return folhas(P,D,tam,m,.55,seed=seed)
