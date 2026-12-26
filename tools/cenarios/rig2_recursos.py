# Leva os renders de rig2.py para dentro do plugin: cor em JPEG, transparência em PNG de um canal, e as medidas em SceneInfo.h.
#   python3 rig2_recursos.py <pasta dos renders> [pasta dos knobs]
import sys, os, json, glob
import numpy as np
from PIL import Image, ImageFilter
AQUI=os.path.dirname(os.path.abspath(__file__)); RAIZ=os.path.join(AQUI,'../..'); DST=os.path.join(RAIZ,'plugins/Rig2/assets'); os.makedirs(DST,exist_ok=True)
SRC=sys.argv[1]; KN=sys.argv[2] if len(sys.argv)>2 else SRC
LUGARES=('studio','club','livingroom','warehouse'); CABECAS=('original','american','british','modern','boutique'); CAIXAS=('classic','modern','open','tweed','tens'); MICS=('dynamic','ribbon','condenser','tube'); PEDAIS=('faisca','brasa','dobra','eco','mola','coice','onda','pulso','goela','oitava','nuvem'); FILMES=('saia','creme','torneado','ponteiro-creme','copo')
falta=[]
def abre(p):
    if not os.path.exists(p): falta.append(os.path.basename(p)); return None
    return Image.open(p)
def grava(img,nome,q=88):
    if img is None: return
    img.convert('RGB').save(os.path.join(DST,nome+'.jpg'),quality=q,subsampling=0 if img.width<1900 else 2,optimize=True)
def camada(img,nome,q=88):
    # cor sem borda preta (a cor vaza para fora do recorte, para o JPEG não sujar a borda) e o recorte à parte
    if img is None: return
    a=img.convert('RGBA'); al=a.getchannel('A'); c=np.asarray(a,dtype=np.float32); f=c[...,3:]/255; pm=Image.fromarray((c[...,:3]*f).clip(0,255).astype('uint8')); out=c[...,:3].copy(); done=f[...,0]>.02
    for r in (2,5,12,30):
        w=np.asarray(al.filter(ImageFilter.GaussianBlur(r)),dtype=np.float32)/255; b=np.asarray(pm.filter(ImageFilter.GaussianBlur(r)),dtype=np.float32); m=(~done)&(w>.01); out[m]=b[m]/w[m][:,None]; done|=m
    out[~done]=60; grava(Image.fromarray(out.clip(0,255).astype('uint8')),nome,q); al.save(os.path.join(DST,nome+'_a.png'),optimize=True)
for f in glob.glob(DST+'/*'): os.remove(f)
info=[]
for l in LUGARES:
    j=os.path.join(SRC,l+'.json')
    if not os.path.exists(j): falta.append(l); continue
    d=json.load(open(j)); d['placas']=json.load(open(os.path.join(SRC,l+'-placas.json'))); info.append((l,d)); fundo=abre(f'{SRC}/{l}.png').convert('RGB')
    # a pedaleira vazia e o rack entram no fundo com a borda esfumada; os pedais de cada vaga o plugin recorta das outras fotos
    for arq,c in (('placa-vazia',d['placas']['corte']),('rack',d['placas']['rack'])):
        i=abre(f'{SRC}/{l}-{arq}.png').convert('RGB'); m=Image.new('L',i.size,0); f=3 if arq=='rack' else 7; livre=c[3]>=fundo.height-1; m.paste(255,(f,f,i.width-f,i.height if livre else i.height-f)); fundo.paste(i,(c[0],c[1]),m.filter(ImageFilter.GaussianBlur(f/2.5)))
    grava(fundo,l,84); [grava(abre(f'{SRC}/{l}-placa-{q}.png'),f'{l}_placa_{q}',88) for q in PEDAIS]
    for g,q in [('caixa',q) for q in CAIXAS]+[('cabeca',q) for q in CABECAS]+[('mic',q) for q in MICS]: camada(abre(f'{SRC}/{l}-{g}-{q}.png'),f'{l}_{g}_{q}',86)
    grava(abre(f'{SRC}/{l}-rack-off.png'),f'{l}_rack_off',86)
pec=json.load(open(SRC+'/pecas.json'))
for q in CABECAS:
    camada(abre(f'{SRC}/cabecote-{q}.png'),'head_'+q); [grava(abre(f'{SRC}/cabecote-{q}-chave{c}.png'),f'head_{q}_{n}',92) for c,n in ((-1,'clean'),(1,'lead'))]
camada(abre(SRC+'/punho.png'),'punho'); camada(abre(SRC+'/punho-off.png'),'punho_off')
for q in PEDAIS:
    camada(abre(f'{SRC}/pedal-{q}.png'),'pedal_'+q); [grava(abre(f'{SRC}/pedal-{q}-{n}.png'),f'pedal_{q}_{m}',92) for n,m in (('off','off'),('chave-1','left'),('chave1','right'))]
for q in CAIXAS: i=abre(f'{SRC}/caixa-{q}.png'); camada(i.resize((i.width//2,i.height//2),Image.LANCZOS) if i else None,'cab_'+q)
def neutra(img):
    # o alto-falante serve para as cinco caixas: o couro vermelho da foto vira preto
    a=np.array(img).astype('f4'); r,g=a[...,0],a[...,1]; m=np.clip((r-1.27*g-3)/9,0,1)[...,None]; l=a[...,:3].mean(-1,keepdims=True)*.55; a[...,:3]=a[...,:3]*(1-m)+l*np.array([1.03,1,.96])*m; return Image.fromarray(a.clip(0,255).astype('uint8'))
i=abre(SRC+'/cone.png'); i=neutra(i.convert('RGBA')) if i else None; grava(Image.alpha_composite(Image.new('RGBA',i.size,(10,9,8,255)),i.convert('RGBA')) if i else None,'cone')
for q in MICS: camada(abre(f'{SRC}/mic-{q}.png'),'mic_'+q)
def filme(img):
    # a sombra some antes da borda de cada quadro (3,2 raios), para não aparecer um quadrado em volta do knob
    if img is None: return
    n=img.width//16; y,x=np.mgrid[0:n,0:n]; dx=(x-(n-1)/2)*1.19; dy=y-(n-1)/2; dy=np.where(dy<0,dy*1.19,dy); d=np.hypot(dx,dy)/(n/3.2); m=np.clip((1.55-d)/.42,0,1); m=m*m*(3-2*m); a=np.array(img.convert('RGBA')); a[...,3]=(a[...,3]*np.tile(m,(8,16))).astype('uint8'); return Image.fromarray(a)
for q in FILMES: camada(filme(abre(f'{KN}/film-{q}.png')),'film_'+q.replace('-creme',''),90)
# ---- medidas ----
f=lambda v:('%.5g'%v+('' if '.' in '%.5g'%v or 'e' in '%.5g'%v else '.0'))+'f'
r=lambda v:'{ '+', '.join(f(x) for x in v)+' }'
o=['#pragma once','','// Gerado por tools/cenarios/rig2_recursos.py. Não editar.','// Cena: pontos da janela (1280 de largura). Peças: metros, y para baixo, a partir do canto da imagem.','','#include <array>','','namespace rig2::art','{','struct Box { float x, y, w, h; };','struct Camera { float eye[3], target[3], lens; };',
 'struct Spot { float x, y; };','// A pedaleira: o recorte da foto; as nove divisas das vagas (frente e fundo); a luz de cada vaga (pedal estreito e largo); o pé de cada pedal (frente e fundo).','struct Board { Box region; std::array<Spot, 18> edges; std::array<Spot, 16> lights, feet; };','struct SceneInfo { const char* key; Camera camera; std::array<Box, 5> cabs, heads; std::array<Box, 4> mics; Box rack, rackOff; Board board; };','struct KnobPlace { int style; float radius, x, y; };','struct Piece { const char* key; float width, height; int numKnobs; std::array<KnobPlace, 8> knobs; };','enum KnobStyle { saia = 0, creme, torneado, ponteiro, copo };','','inline const std::array<SceneInfo, %d> scenes { {'%len(info)]
for l,d in info:
    k=1280/d['rx']; b=lambda c:r([c[0]*k,c[1]*k,(c[2]-c[0])*k,(c[3]-c[1])*k]); b1=lambda c:r([c[0],c[1],c[2]-c[0],c[3]-c[1]]); c=d['camera']
    o.append('    { "%s", { %s, %s, %s },'%(l,r(c['olho']),r(c['alvo']),f(c['lente'])))
    for g,L in (('caixa',CAIXAS),('cabeca',CABECAS),('mic',MICS)): o.append('      { { '+', '.join(b(d[g+'-'+q]) for q in L)+' } },')
    p=d['placas']; S=lambda L:'{ { '+', '.join(r(q) for q in L)+' } }'; o.append('      '+b1(d['rack'])+', '+b(p['rack'])+',\n      { '+b(p['corte'])+', '+S(p['divisas'])+',\n        '+S([q for v in p['luzes'] for q in v])+',\n        '+S(p['pedais'])+' } },')
o+=['} };','']
def peca(q,arq):
    p=pec[q]; i=abre(f'{SRC}/{arq}.png'); e=p['escala']; w,h=(i.size if i else (100,100))
    n=[f"{{ {FILMES.index(k[0])}, {f(k[1])}, {f(k[2]-p['x0'])}, {f(p['y1']-k[3])} }}" for k in p['knobs']]; return '    { "%s", %s, %s, %d, { { %s } } },'%(q,f(w/e),f(h/e),len(n),', '.join(n))
for nome,L,a in (('headPieces',CABECAS,'cabecote-'),('pedalPieces',PEDAIS,'pedal-')): o+=['inline const std::array<Piece, %d> %s { {'%(len(L),nome)]+[peca(q,a+q) for q in L if q in pec]+['} };']
o+=['inline const Piece compPiece ='+peca('punho','punho').strip().rstrip(',')+';'] if 'punho' in pec else []
o+=['} // namespace rig2::art','']; open(os.path.join(RAIZ,'plugins/Rig2/SceneInfo.h'),'w').write('\n'.join(o))
t=sum(os.path.getsize(f) for f in glob.glob(DST+'/*')); print('%.1f MB'%(t/1e6),len(os.listdir(DST)),'arquivos; falta:',falta)
