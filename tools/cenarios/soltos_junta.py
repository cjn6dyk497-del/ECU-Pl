# Segunda metade de soltos.py, no Python do sistema (numpy e Pillow): compara a foto com a sala vazia e grava as camadas.
import json, os, sys
import numpy as np
from PIL import Image
tmp,raiz,key=sys.argv[1:4]; assets=raiz+'/plugins/Sala/assets/'; novo=tmp+'/plugins/Sala/assets/'
ler=lambda p: np.asarray(Image.open(p).convert('RGB')).astype(np.float32)
foto=ler(assets+key+'.jpg'); vazia=ler(novo+key+'.jpg'); h,w=foto.shape[:2]
cobre=np.clip(np.load(tmp+'/cobre.npy'),0,1); grupo=np.load(tmp+'/grupo.npy'); caixas=json.load(open(tmp+'/caixas.json')); W,L,H,ex,ey,ez=json.load(open(tmp+'/sala.json'))
def borra(a,s):
    p=int(min(3*s,min(a.shape[:2])-1)); b=np.pad(a,((p,p),(p,p))+((0,0),)*(a.ndim-2),'reflect'); hh,ww=b.shape[:2]
    g=np.exp(-2*(np.pi*s)**2*(np.fft.fftfreq(hh)[:,None]**2+np.fft.rfftfreq(ww)[None]**2)); g=g[...,None] if a.ndim==3 else g
    return np.fft.irfft2(np.fft.rfft2(b,axes=(0,1))*g,s=(hh,ww),axes=(0,1))[p:p+h,p:p+w].astype(np.float32)
passo=lambda a,b,x: (lambda t:t*t*(3-2*t))(np.clip((x-a)/(b-a),0,1))
# Grupos que se encostam na imagem viram um só: um tapa o outro, e separados mostrariam o pedaço que falta.
n=len(caixas); pai=list(range(n+1))
def topo(i):
    while pai[i]!=i: i=pai[i]
    return i
m=grupo.copy()
for dx,dy in [(x,y) for x in range(5) for y in range(-4,5)]:
    b=np.roll(m,(dy,dx),(0,1)); a=(m>0)&(b>0)&(m!=b)
    for i,j in {(int(p),int(q)) for p,q in zip(m[a],b[a])}: pai[topo(i)]=topo(j)
juntos={}
for i in range(1,n+1):
    if (grupo==i).sum()>60: juntos.setdefault(topo(i),[]).append(i)
def longe(g):   # do fundo para a frente
    return np.mean([caixas[i-1][0][1]+caixas[i-1][1][1] for i in g])
ordem=sorted(juntos.values(),key=longe,reverse=True)
final=np.zeros_like(grupo)
for k,g in enumerate(ordem): final[np.isin(grupo,g)]=k+1
# Grupo mais perto de cada ponto e a distância até ele, por ondas de um pixel em 1/4 do tamanho.
q=final[2::4,2::4].copy(); 
for k in range(1,len(ordem)+1):   # objetos finos não se perdem na redução
    a=np.zeros((h//4*4,w//4*4),bool); a[:]=(final==k)[:h//4*4,:w//4*4]; a=a.reshape(h//4,4,w//4,4).any((1,3)); q[:a.shape[0],:a.shape[1]][a]=k
dist=np.where(q>0,0,999).astype(np.float32); perto=q.copy()
for d in range(1,76):
    for eixo,lado in ((0,1),(0,-1),(1,1),(1,-1)):
        v=np.roll(perto,lado,eixo); borda=[slice(None)]*2; borda[eixo]=0 if lado==1 else -1; v[tuple(borda)]=0
        a=(perto==0)&(v>0)&(dist==999); a&=np.roll(dist,lado,eixo)<d; perto[a]=v[a]; dist[a]=d
sobe=lambda a,modo: np.asarray(Image.fromarray(a).resize((w,h),modo))
dist4=sobe((dist*4).astype(np.float32),Image.BILINEAR); perto=sobe(perto.astype(np.uint8),Image.NEAREST).copy(); perto[final>0]=final[final>0]
# Sem os móveis a sala inteira fica mais clara. Essa diferença larga é tirada da sala vazia; sobra só o que é
# do objeto: a sombra e o reflexo no piso e bem junto dele na parede.
fora=1-passo(.02,.10,borra(np.maximum(cobre,(final>0).astype(np.float32)),1.0)); lum=np.array([.3,.6,.1],np.float32); f3=fora[...,None]
# Média antes de dividir: o desenho do piso não entra na sombra.
def razao(a,b,peso,s): x=borra(b,s)*1e-3+3*borra(peso,s)+.05; return np.maximum(borra(a*peso,s)+x,.01)/np.maximum(borra(b*peso,s)+x,.01)
perto_r=razao(foto@lum,vazia@lum,fora,4); peso=f3
for _ in range(3):    # a cada volta, as sombras contam menos
    soma=lambda im: borra(im*peso,55)+.02*borra(im*peso,160)+1e-3
    geral=np.clip(soma(foto)/soma(vazia),.4,1.6); peso=f3*np.maximum(passo(.80,.97,perto_r/(geral@lum)),1e-3)[...,None]
vazia=vazia*geral
a,b=(foto@lum),(vazia@lum); cheio=passo(.1,.5,borra(fora,5)); r=np.clip(razao(a,b,fora,5)*cheio+razao(a,b,fora,12)*(1-cheio),.15,1.6)
u=2*(np.arange(w)+.5)/w-1; v=((h/2-np.arange(h)-.5)*2/w)[:,None]; fundo=-ey; d=np.minimum(ez/np.maximum(-v,1e-4),1e3)
piso=borra(((d<fundo)&(ex+u*d>0)&(ex+u*d<W)).astype(np.float32),5)
janela=piso*(1-passo(90,230,dist4))+(1-piso)*(1-passo(12,56,dist4))
for k in range(1,len(ordem)+1):    # some antes de chegar à zona do vizinho
    g=perto==k; janela[g]*=passo(.55,.9,borra(g.astype(np.float32),10))[g]
m=np.maximum(1-passo(24,60,dist4),janela*passo(.03,.09,borra(np.abs(np.log(r)),5)))
vazia=foto*(1-m[...,None])+vazia*m[...,None]
r=1+(1/(1-m+m/r)-1)*janela; r=np.where(np.abs(r-1)<.012,1,r); perto[(r==1)&(cobre<.004)]=0
Image.fromarray((vazia+.5).clip(0,255).astype(np.uint8)).save(assets+key+'-vazio.jpg',quality=88,optimize=True)
Image.fromarray(np.dstack([(cobre*255+.5).astype(np.uint8),(perto*20).astype(np.uint8),(r*128+.5).clip(1,255).astype(np.uint8)])).save(assets+key+'-solto.png',optimize=True)
for s in ('-luz.jpg','-id.png'): os.replace(novo+key+s,assets+key+s)
nomes=list(json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'soltos.json')))[key])
# Onde cada grupo pisa: um ponto do chão em metros, encostado na parede se o grupo estiver junto dela.
linhas=[]
for k,g in enumerate(ordem):
    area=np.array([(grupo==i).sum() for i in g],float); lo=np.min([caixas[i-1][0] for i in g],0); hi=np.max([caixas[i-1][1] for i in g],0)
    x=float(np.average([(caixas[i-1][0][0]+caixas[i-1][1][0])/2 for i in g],weights=area)); y=float(np.average([-(caixas[i-1][0][1]+caixas[i-1][1][1])/2 for i in g],weights=area))
    x=lo[0] if lo[0]<.45 else hi[0] if hi[0]>W-.45 else x
    yy,xx=np.nonzero(perto==k+1); u=lambda c:2*(c+.5)/w-1; v=lambda c:(h/2-c-.5)*2/w
    linhas.append('    { "%s", %d, %.3f, %.3f, %.4ff, %.4ff, %.4ff, %.4ff, %s },'%(key,k+1,x,y,u(xx.min()),u(xx.max()),v(yy.max()),v(yy.min()),'true' if any(nomes[i-1].startswith('livre') for i in g) else 'false'))
alvo=raiz+'/plugins/Sala/LooseInfo.h'; velhas=[l for l in open(alvo).read().split('\n') if l.startswith('    { "') and '"%s"'%key not in l] if os.path.exists(alvo) else []
open(alvo,'w').write('''#pragma once

// Gerado por tools/cenarios/soltos.py. Móveis e instrumentos soltos de cada cenário, do fundo para a frente.

#include <array>

namespace sala::photo
{
struct Loose
{
    const char* key;
    int group;                      // número no canal G de <key>-solto.png, vezes 20
    double x, y;                    // onde pisa, em metros, na sala da imagem
    float left, right, low, high;   // onde aparece na imagem, com a sombra, em tangentes
    bool free;                      // longe da parede: numa sala mais larga, vai só parte do caminho com ela
};
inline constexpr std::array<Loose, %d> looseInfos { {
%s
} };
} // namespace sala::photo
'''%(len(velhas+linhas),'\n'.join(sorted(velhas+linhas,key=lambda l:l.split('"')[1]))))
if len(sys.argv)>4:
    s=(w//2,h//2); f=Image.new('RGB',(w,h))
    for i,im in enumerate((foto,vazia,np.dstack([r*110]*3),np.dstack([cobre*255,perto*20.,cobre*0]))): f.paste(Image.fromarray(im.clip(0,255).astype(np.uint8)).resize(s),(i%2*s[0],i//2*s[1]))
    f.save(sys.argv[4],quality=88)
print(key,'grupos',ordem,{x:os.path.getsize(assets+key+x)//1024 for x in ('-vazio.jpg','-solto.png')})
