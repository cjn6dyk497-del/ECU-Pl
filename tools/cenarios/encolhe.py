# Deixa as folhas dos microfones no tamanho que a janela usa: reduz e corta as sobras dos lados.
#   python3 tools/cenarios/encolhe.py [objeto ...]     (precisa de Pillow e numpy; repetir não muda nada)
import json, os, sys
import numpy as np
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
OUT = os.path.join(ROOT, 'plugins/Sala/assets/objetos')
ALTURA = 572

def encolhe(key, J):
    i = J[key]
    if i['height'] <= ALTURA:
        return
    n, w, h = i['frames'], i['width'], i['height']
    cor = Image.open(os.path.join(OUT, key + '.jpg')).convert('RGB')
    mask = Image.open(os.path.join(OUT, key + '-m.png')).convert('RGB')
    k = ALTURA / h
    m = np.asarray(mask)
    xs = np.concatenate([np.where((m[:, f * w:(f + 1) * w, 0] > 4).any(0))[0] - w / 2 for f in range(n)])
    half = min(w / 2, np.abs(xs).max() + 0.06 * i['perMetre'])
    novo = int(np.ceil(2 * half * k / 2)) * 2
    corta = novo / k / 2
    cols, mks = [], []
    for f in range(n):
        c = (f + .5) * w
        for l in range(3):
            q = cor.resize((novo, ALTURA), Image.LANCZOS, (c - corta, l * h, c + corta, (l + 1) * h))
            cols.append((f, l, q))
        q = np.asarray(mask.resize((novo, ALTURA), Image.LANCZOS, (c - corta, 0, c + corta, h))).astype(float)
        x = np.arange(novo)
        b = np.clip(np.minimum(x, novo - 1 - x) / (.10 * novo), 0, 1)
        q[..., 1] *= b * b * (3 - 2 * b)
        mks.append(q.clip(0, 255).astype(np.uint8))
    folha = Image.new('RGB', (novo * n, ALTURA * 3))
    for f, l, q in cols:
        folha.paste(q, (f * novo, l * ALTURA))
    folha.save(os.path.join(OUT, key + '.jpg'), quality=88, optimize=True)
    Image.fromarray(np.concatenate(mks, 1)).save(os.path.join(OUT, key + '-m.png'), optimize=True)
    i.update(width=novo, height=ALTURA, perMetre=round(i['perMetre'] * k, 2), anchorX=novo / 2, anchorY=round(i['anchorY'] * k, 2),
             tubeTop=round(i['tubeTop'] * k, 1), tubeBottom=round(i['tubeBottom'] * k, 1))
    print(key, w, h, '->', novo, ALTURA)

p = os.path.join(OUT, 'objetos.json')
J = json.load(open(p))
for key in sys.argv[1:] or [k for k in J if J[k]['frames'] * J[k]['stepAngle'] == 360]:
    encolhe(key, J)
open(p, 'w').write(json.dumps(J, indent=1) + '\n')
# o cabeçalho com as medidas é escrito por objetos.py; aqui só trocamos as linhas
h = os.path.join(ROOT, 'plugins/Sala/SpriteInfo.h')
s = open(h).read()
fl = lambda v: ('%.3f' % v).rstrip('0') + ('f' if ('%.3f' % v).rstrip('0')[-1] != '.' else '0f')
linhas = ['    { "%s", %d, %d, %d, %s },' % (i['key'], i['frames'], i['width'], i['height'], ', '.join(fl(float(i[k])) for k in
          ('perMetre', 'anchorX', 'anchorY', 'firstAngle', 'stepAngle', 'sourceHeight', 'tubeTop', 'tubeBottom', 'distance'))) for i in J.values()]
a = s.index('spriteInfos[] {\n') + len('spriteInfos[] {\n')
open(h, 'w').write(s[:a] + '\n'.join(linhas) + s[s.index('\n};\n} // namespace'):])
