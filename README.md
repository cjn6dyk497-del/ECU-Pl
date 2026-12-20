# Plugins de guitarra

Quatro plugins de áudio (VST3, AU no Mac, e versão standalone), feitos em C++ com
[JUCE](https://juce.com). Todos aceitam guitarra mono ou estéreo.

| Plugin | O que é | Controles |
|---|---|---|
| **Dobra** | Doubler estéreo: transforma uma guitarra em duas, uma de cada lado | Desafinação, Atraso, Movimento, Largura, Corte de graves, Corte de agudos, Mix, Saída |
| **Brasa** | Overdrive | Ganho, Firmeza, Tom, Volume |
| **Faísca** | Fuzz | Fuzz, Tom, Falha, Volume |
| **Válvula** | Simulador de amplificador com caixa | Ganho, Graves, Médios, Agudos, Presença, Master, Caixa, Volume |

![Dobra](docs/dobra.png)
![Válvula](docs/valvula.png)
![Brasa](docs/brasa.png)
![Faísca](docs/faisca.png)

Ordem sugerida na trilha: **Faísca ou Brasa → Válvula → Dobra**.

## Como funcionam

- **Dobra**: duas vozes de micro-pitch (esquerda sobe, direita desce alguns cents),
  cada uma com atraso próprio e leve movimento lento. Os graves ficam só no sinal
  seco, então o grave da guitarra continua no centro. Na "Desafinação" um valor de
  5 a 10 cents soa como uma segunda gravação; acima disso fica com cara de chorus.
- **Brasa**: corte de graves ajustável antes da saturação ("Firmeza": mais alto
  deixa a distorção mais justa), realce de médios, saturação suave levemente
  assimétrica e tom que inclina o som de escuro para brilhante.
- **Faísca**: ganho muito alto em dois estágios de corte, com forte assimetria.
  "Falha" imita um fuzz com bateria fraca: sinais fracos somem e o som engasga.
  "Tom" mistura um passa-baixa e um passa-alta; no meio os médios ficam escavados.
- **Válvula**: pré-amp de dois estágios, equalização de 3 bandas (5 = plano),
  amplificador de potência saturável pelo "Master", "Presença", e simulação de caixa
  4x12 por filtros. Se você usa um carregador de IR, coloque "Caixa" em 0 %.

Brasa, Faísca e Válvula rodam com sobreamostragem 4x para a distorção não criar
chiado metálico (aliasing). Isso adiciona alguns samples de latência, que o plugin
informa ao DAW para ele compensar.

## Baixar os plugins prontos

Cada envio para o GitHub dispara o fluxo **Compilar plugins** (aba *Actions*), que
gera os plugins para macOS, Windows e Linux. Abra a execução mais recente e baixe
`plugins-macOS`, `plugins-Windows` ou `plugins-Linux` em *Artifacts*.

### Instalar no Mac

1. Copie os `.vst3` para `~/Library/Audio/Plug-Ins/VST3/` e os `.component` (AU)
   para `~/Library/Audio/Plug-Ins/Components/`.
2. Os plugins não têm assinatura da Apple (só assinatura local). Como foram baixados
   da internet, o macOS bloqueia. Para liberar os que **você mesmo compilou aqui**:

   ```bash
   xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/*.vst3 ~/Library/Audio/Plug-Ins/Components/*.component
   ```
3. Feche o DAW por completo e abra de novo.

### Instalar no Windows

Copie as pastas `.vst3` para `C:\Program Files\Common Files\VST3\` e reabra o DAW.

### Linux

Copie as pastas `.vst3` para `~/.vst3/`.

## Compilar você mesmo

Precisa de CMake 3.22+ e um compilador C++17 (Xcode no Mac, Visual Studio 2022 no
Windows). O JUCE é baixado sozinho na primeira configuração.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel 4
ctest --test-dir build -C Release
```

Os plugins ficam em `build/<Plugin>_artefacts/Release/`.

No Linux, instale antes as bibliotecas listadas no passo "Dependências (Linux)" de
`.github/workflows/build.yml`.

Só para rodar os testes dos motores de áudio (sem JUCE):

```bash
cmake -B build-tests -DGUITAR_PLUGINS_BUILD_PLUGINS=OFF
cmake --build build-tests
ctest --test-dir build-tests
```

## Estrutura

```
common/dsp/Filters.h               filtros (biquad, bloqueio de DC, suavizador)
common/plugin/ParamSpec.h          descrição de parâmetros
common/plugin/ChannelFxProcessor.h processador comum de Brasa/Faísca/Válvula
common/ui/KnobEditor.*             interface de knobs compartilhada
plugins/<Nome>/*Engine.h           motor de áudio de cada plugin (sem JUCE)
plugins/<Nome>/*Plugin.cpp         parâmetros e interface de cada plugin
tests/                             testes dos motores
```

## Limitações

- Sem AAX (Pro Tools): exige o SDK da Avid e assinatura paga da PACE.
- Sem assinatura/notarização da Apple nem certificado de código no Windows.
- A caixa do Válvula é feita com filtros, não com resposta ao impulso (IR) gravada.
