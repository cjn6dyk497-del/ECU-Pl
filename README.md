# Plugins de guitarra e voz

Uma cadeia de guitarra completa (**Rig**), seis pedais avulsos, dez efeitos de voz
(**Choir**), uma sala simulada com reverb e delay (**Room**) e o **Rig 2**, em VST3, AU (Mac),
AAX (Pro Tools, ver abaixo) e versão standalone. Feitos em C++ com
[JUCE](https://juce.com). Todos aceitam trilhas mono ou estéreo.

## Rig: a cadeia inteira num plugin só

O Rig junta os seis efeitos numa cadeia que você reordena como quiser. Cada pedal
tem chave de liga/desliga (com transição suave, sem clique) e todos os controles
dos pedais avulsos. A ordem da cadeia, o layout e os ajustes são salvos com o
projeto do DAW.

A janela tem **três layouts**, escolhidos em *Layout* no canto superior direito. Os
controles e o som são os mesmos; muda só a aparência. Todos os controles estão em
inglês, como na maioria dos pedais e plugins.

| Workshop | Studio | Tweed |
|---|---|---|
| ![Workshop](docs/rig-workshop.png) | ![Studio](docs/rig-studio.png) | ![Tweed](docs/rig-tweed.png) |
| Pedais martelados sobre madeira, cabeçote com painel dourado | Módulos de rack em aço escovado, VUs de ponteiro, chaves de alavanca | Combo de tweed com painel cromado, pedais em laca creme |

- **Mudar a ordem**: setas ‹ › na faixa *Signal chain* (Workshop e Tweed) ou ▲ ▼ à
  esquerda de cada módulo (Studio).
- **Ligar/desligar**: chave de pisar do pedal, ou clique no nome dele na cadeia.
- **Voltar ao padrão**: duplo clique no knob.
- A janela pode ser redimensionada; o layout acompanha em proporção.

## Pedais avulsos

Os seis efeitos também existem como plugins separados, com os mesmos três layouts:
o pedal em pé (Workshop e Tweed) ou um módulo de rack (Studio); o Valve vira
cabeçote ou combo. A janela muda de tamanho com o layout, e a escolha é salva em cada
instância do plugin. A chave do pedal é o próprio bypass do DAW, sem clique.

| Workshop | Studio | Tweed |
|---|---|---|
| ![Pedais no Workshop](docs/pedais-workshop.png) | ![Pedais no Studio](docs/pedais-studio.png) | ![Pedais no Tweed](docs/pedais-tweed.png) |

## Choir: dez efeitos de voz

Escolha o tom da música em *Key* e *Scale*, depois um dos 57 presets (*Pop*, *Trap &
Hip-hop*, *R&B & Soul*, *Rock*, *Electronic*, *Funk & Latin*, *Worship & Ambient*,
*Harmonies*, *Creative FX*, *Characters* e *Basics*). Trocar de preset não muda o tom.

Não sabe o tom? Clique em **Find key** e cante (ou toque a faixa): depois de uns 15 a 20
segundos de voz o Choir preenche *Key* e *Scale* sozinho. Se não soar bem, *Next guess*
tenta os próximos palpites, porque uma melodia de poucas notas cabe em mais de um tom.

| Workshop | Studio | Tweed |
|---|---|---|
| ![Workshop](docs/coro-workshop.png) | ![Studio](docs/coro-studio.png) | ![Tweed](docs/coro-tweed.png) |

| Efeito | O que faz |
|---|---|
| **Tune** | Afinação automática, da natural à robótica |
| **Pitch** | Muda o tom em até uma oitava, com o formante (tamanho da voz) separado |
| **Harmony** | Até quatro vozes de apoio dentro do tom |
| **Doubler** | 2, 4 ou 8 dobras com afinação e tempo próprios |
| **Vocoder** | A voz fala através de um sintetizador: Chord, Follow, Drone, Whisper |
| **Grit** | Tube, Tape, Fuzz, Crush |
| **Radio** | Phone, AM Radio, Megaphone, Vinyl |
| **Chop** | Corta a voz no ritmo da música |
| **Reverse** | Ecos ao contrário, no andamento |
| **Halo** | Reverb com brilho uma oitava ou quinta acima, e Freeze |

- O sinal passa pelos efeitos nessa ordem. Use uma voz por vez: Tune, Pitch e Harmony
  não reconhecem acordes. Com Tune ou Pitch agindo, a voz principal fica no centro.
- A latência é de 28 ms, informada ao DAW, inclusive em bypass. Se incomodar na hora de
  gravar, ouça-se pela monitoração direta da interface e ponha o Choir depois.

## Room: reverb e delay numa sala que você vê

Catorze lugares, da catedral à cabine de voz. Escolha as medidas, os materiais e a
posição da fonte e dos microfones. O
desenho e o som usam a mesma conta: a cada ataque do áudio, a onda sai da fonte, bate
nas paredes e perde força conforme o material, em câmera lenta. A cor diz quantas vezes a
onda já bateu: branca no som direto, amarela na primeira reflexão, laranja na segunda e
magenta na terceira.

| Workshop | Studio | Tweed |
|---|---|---|
| ![Workshop](docs/sala-workshop.png) | ![Studio](docs/sala-studio.png) | ![Tweed](docs/sala-tweed.png) |

![Os catorze lugares](docs/sala-places.jpg)

![Três microfones em volta do cantor](docs/sala-mics.jpg)

- **Arraste** a fonte, os microfones ou as alças W, L e H; clique numa parede, no piso ou no
  teto para trocar o material. *Plan* mostra a planta e *Ping* solta uma onda sem
  precisar de som.
- **Source** escolhe o que toca na sala: caixa, voz, violão, amplificador, bateria, piano
  ou violoncelo. Cada um joga o som do seu jeito: o amplificador quase só para a frente, a
  bateria para todos os lados. Em *Auto*, cada lugar tem o seu.
- **Mics** (na barra de baixo, na aba *Mics* ou clicando no microfone): até três, cada um
  com posição, nível e pan. São oito tipos, de par estéreo a fita, e cada um ouve de um
  jeito: o condensador ignora as costas, a fita ignora os lados, o omni ouve tudo. O
  microfone 1 está sempre ligado. Trocar de lugar ou de preset não mexe nos microfones.
- **Mic Sound** ligado dá ao som o timbre do tipo de microfone escolhido, inspirado nas
  classes clássicas, e reforça os graves de quem está perto da fonte. Desligado, o áudio
  passa sem coloração. É uma aproximação da classe, não a cópia de um modelo.
- **Align** atrasa os microfones mais próximos para todos ouvirem a fonte juntos. Desligado,
  cada um ouve no seu tempo, como numa gravação de verdade.
- **Time response**: som direto, primeiras reflexões, cauda e repetições do delay.
  **RT60 by band**: quanto o reverb dura em cada faixa, do grave ao agudo.
- **Decay** estica ou encurta o tempo natural da sala; **Size** aumenta tudo junto.
- **Open air** (no menu do teto ou na aba *Reverb*) tira as paredes e o teto: o som vai
  embora e volta depois como eco das encostas, sem cauda de sala. As medidas dizem a que
  distância elas estão; *Decay*, quantos ecos voltam. O lago congelado já entra assim.
- A imagem acompanha as medidas sem esticar o que é solto: bateria, biombos, amplificadores
  e móveis só mudam de lugar e de distância. O resto da foto estica um pouco; o som segue o
  valor exato.
- São 42 presets, de cabine a catedral, mais espaços incomuns, ar livre, delays e efeitos.

## Rig 2: o amplificador, a caixa e o lugar

A evolução do Rig, num plugin separado: os projetos feitos com o Rig continuam iguais. Em
cima está o equipamento dentro do lugar; no meio, a corrente de sinal; embaixo, a peça
escolhida vista de perto, com os knobs de verdade.

| Workshop | Studio | Tweed |
|---|---|---|
| ![Workshop](docs/rig2-workshop.png) | ![Studio](docs/rig2-studio.png) | ![Tweed](docs/rig2-tweed.png) |

- **Clique em qualquer peça** da cena para abri-la. As setas dos lados trocam de lugar.
- **Head**: cinco cabeçotes (*Original*, *American*, *British*, *Modern*, *Boutique*), cada um
  com canais *Clean*, *Crunch* e *Lead*. São circuitos simulados inspirados nas famílias
  clássicas, não cópias de um modelo.
- **Cab & Mic**: cinco caixas e quatro microfones. Arraste o microfone sobre o alto-falante:
  para o lado, do centro brilhante à borda escura; para baixo, para longe da caixa. Com a
  caixa desligada, dá para usar um plugin de IR depois.
- **Grip**: compressor de rack com cinco modos: *Opto*, *FET*, *Pedal*, *Vari-Mu* e *Limiter*.
- **Pedaleira**: onze pedais, com seis versões cada (tabela abaixo), em oito lugares. O **+** da
  corrente abre todos: clique para pôr ou tirar. Quem sai guarda os ajustes.
- **Versões**: o menu embaixo de cada pedal mostra as seis, com uma explicação; a chavinha passa
  para a próxima.
- **Room**: Tracking Room, Night Club, Living Room e Warehouse. O som do lugar é calculado
  pelo mesmo motor do Room, com as medidas e os materiais dele.
- **Corrente**: arraste para mudar a ordem; a luz liga e desliga. *Input*, *Gate* e *Output*
  ficam nas pontas.
- São 40 presets, do limpo de jazz ao grave afinado baixo, com ambientes e efeitos de ritmo.

| Pedal | O que é | Versões | Controles |
|---|---|---|---|
| **Throat** | Wah e filtro | Touch, Down, Auto, Fixed, Talk, Synth | Sens, Range, Peak, Mix, Level |
| **Octave** | Oitavador | Sub, Deep, Up, Organ, Fifth, Twelve | Voice, Dry, Tone, Level |
| **Crackle** | Fuzz | Silicon, Germanium, Torn, Wall, Gated, Buzz | Fuzz, Tone, Starve, Level |
| **Recoil** | Distorção | Hard, Bite, Fat, Scooped, Stack, Folded | Drive, Body, Tone, Level |
| **Ember** | Overdrive | Smooth, Classic, Hot, Clear, Tweed, Boost | Drive, Tight, Tone, Level |
| **Ripple** | Modulação | Chorus, Ensemble, Flanger, Phaser, Vibrato, Rotary | Rate, Depth, Feedback, Tone, Mix, Output |
| **Pulse** | Tremolo | Optical, Bias, Harmonic, Chopper, Auto-Pan, Ramp | Rate ou Sync, Depth, Shape, Level |
| **Shadow** | Doubler | Natural, Wide, Chorus, Tight, Loose, Slap | Detune, Delay, Motion, Width, Low cut, High cut, Mix, Output |
| **Echo** | Delay | Tape, Analog, Digital, Ping-Pong, Multi-Head, Reverse | Time ou Sync, Feedback, Mix, Tone, Mod, Output |
| **Coil** | Reverb de mola | 2 springs, 3 springs, Long, Surf, Dark, Broken | Mix, Decay, Tone, Drip, Output |
| **Cloud** | Reverb ambiente | Plate, Hall, Shimmer, Swell, Gated, Endless | Mix, Decay, Tone, Mod, Pre, Output |

## Os efeitos de guitarra e suas variações

| Efeito | O que é | Variações (*Voicing*) | Controles |
|---|---|---|---|
| **Crackle** | Fuzz | Silicon, Germanium (mais redondo), Torn (com oitava acima) | Fuzz, Tone, Starve, Level |
| **Ember** | Overdrive | Smooth, Classic, Hot (mais ganho e médios) | Drive, Tight, Tone, Level |
| **Valve** | Amplificador com caixa | Channel: Clean, Crunch, Lead · Cab: 4x12, 2x12, 1x12 | Gain, Bass, Middle, Treble, Presence, Master, Cab mix, Level |
| **Shadow** | Doubler estéreo | Natural, Wide, Chorus | Detune, Delay, Motion, Width, Low cut, High cut, Mix, Output |
| **Echo** | Delay | Tape (wow/flutter, satura), Analog (escurece a cada repetição), Digital (limpo) | Time ou Sync com o andamento do DAW, Feedback, Mix, Tone, Mod, Output |
| **Coil** | Reverb de mola | 2 springs, 3 springs, Long | Mix, Decay, Tone, Drip, Output |

Ordem padrão do Rig: **Crackle → Ember → Valve → Shadow → Echo → Coil**.

### Como funcionam

- **Crackle**: ganho muito alto em estágios de corte assimétricos. "Starve" imita bateria
  fraca: sinais fracos somem e o som engasga.
- **Ember**: corte de graves antes da saturação ("Tight"), realce de médios e
  saturação suave levemente assimétrica.
- **Valve**: pré-amp de dois estágios, EQ de 3 bandas (5 = plano), power amp
  saturável pelo "Master", "Presence" e caixa feita com filtros. Se você usa um
  carregador de IR, coloque "Cab mix" em 0.
- **Shadow**: duas vozes de micro-pitch (uma sobe, outra desce alguns cents), cada uma
  com atraso e movimento próprios. Os graves ficam no centro.
- **Echo**: linha de atraso com filtros e saturação dentro da realimentação; no modo
  Tape o tempo "escorrega" quando você gira o knob, como numa fita de verdade.
- **Coil**: cada mola é uma cadeia de filtros passa-tudo dispersivos (o "boing"
  característico) com atraso e decaimento próprios; "Drip" realça o respingo.

Crackle, Ember, Valve e o Rig rodam com sobreamostragem 4x para a distorção não
criar chiado metálico. Isso adiciona 4 samples de latência, que o plugin informa ao
DAW para ele compensar.

## Baixar os plugins prontos

Cada envio para o GitHub dispara o fluxo **Compilar plugins** (aba *Actions*), que
gera os plugins para macOS, Windows e Linux. Abra a execução mais recente e baixe
`plugins-macOS`, `plugins-Windows` ou `plugins-Linux` em *Artifacts*.

### Instalar no Mac (Ableton Live e outros)

1. Baixe `plugins-macOS` (precisa estar conectado ao GitHub) e abra o
   `Plugins-Guitarra-Mac.zip` que vem dentro. Copie os `.vst3` para `~/Library/Audio/Plug-Ins/VST3/` e os `.component` (AU)
   para `~/Library/Audio/Plug-Ins/Components/`.
2. Os plugins não têm assinatura da Apple (só assinatura local). Como foram baixados
   da internet, o macOS bloqueia. Para liberar os que **você mesmo compilou aqui**:

   ```bash
   xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/*.vst3 ~/Library/Audio/Plug-Ins/Components/*.component
   ```
3. No Ableton: *Settings → Plug-ins*, ligue *Use VST3 Plug-in System Folders* e/ou
   *Use Audio Units*, e clique em *Rescan*.

### Pro Tools como insert, com o StudioVerse (Waves)

O jeito mais prático. O **StudioVerse Audio Effects** (gratuito, antigo StudioRack) é um
plugin AAX assinado que abre VST3 de qualquer marca:

1. Copie os `.vst3` para `/Library/Audio/Plug-Ins/VST3/`, a pasta onde ele procura.
2. No **Waves Central**, em *Install Products → All Products*, instale só o **StudioVerse
   Audio Effects** (não a demo).
3. No Pro Tools, abra-o num insert e, no menu da barra, use *VST3 → Scan Plugins*.
4. Clique no **+** de um espaço vazio e escolha o Rig ou um pedal, em *VST3*.

### Pro Tools com o app avulso (Mac)

O app avulso `Rig.app` funciona ao lado do Pro Tools, ligado pelo **Pro Tools Audio
Bridge**, o dispositivo virtual que o Pro Tools instala:

1. No Rig, em **Options → Audio/MIDI Settings**, escolha a sua interface como entrada e
   **Pro Tools Audio Bridge 2-A** como saída, e desligue **Mute audio input**.
2. No Pro Tools, em **Setup → I/O → Input**, use **Aux I/O** para criar um caminho
   estéreo a partir do **Pro Tools Audio Bridge 2-A**.
3. Use esse caminho como entrada de uma trilha estéreo e grave. Para uma trilha mono,
   ponha **Mode** em **Mono** no Rig e use um caminho mono (canal esquerdo) do mesmo
   Audio Bridge: no modo Mono cada canal leva a soma dos dois lados.

O som chega ao Pro Tools já processado; os controles do Rig não são automatizados nem
salvos na sessão.

### Pro Tools (AAX)

O Pro Tools só carrega plugins AAX. Para gerá-los:

1. O JUCE já traz o **AAX SDK** (em `modules/juce_audio_plugin_client/AAX/SDK`), então
   não é preciso baixá-lo. Também dá para usar uma cópia baixada da Avid.
2. Compile apontando para ele:

   ```bash
   cmake -B build -DCMAKE_BUILD_TYPE=Release -DAAX_SDK_PATH=/caminho/para/aax-sdk
   cmake --build build --config Release --parallel 4
   ```
3. Copie os `.aaxplugin` para `/Library/Application Support/Avid/Audio/Plug-Ins/`.

O Pro Tools comum só abre plugins AAX **assinados** pela PACE (ferramenta
*wraptool*, com conta e iLok). Para testar antes da assinatura, use o **Pro Tools
Developer**, que a Avid fornece junto com o SDK e carrega plugins sem assinatura.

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

Os plugins ficam em `build/<Plugin>_artefacts/Release/`. No Mac são gerados binários
universais (Apple silicon e Intel).

No Linux, instale antes as bibliotecas listadas no passo "Dependências (Linux)" de
`.github/workflows/build.yml`.

Só para rodar os testes dos motores de áudio (sem JUCE):

```bash
cmake -B build-tests -DGUITAR_PLUGINS_BUILD_PLUGINS=OFF
cmake --build build-tests
ctest --test-dir build-tests
```

Para gerar imagens de todas as janelas nos três layouts (e testar a chave, o bypass e
o layout salvo), configure com `-DGUITAR_PLUGINS_SNAPSHOT=ON`, compile o alvo
`layout_snapshot` e rode `layout_snapshot <pasta>`. Para os plugins novos, use
`coro_snapshot` e `sala_snapshot` do mesmo jeito.

## Estrutura

As pastas e os códigos internos guardam os nomes antigos, em português, porque os projetos
salvos dependem deles: Faisca é o Crackle; Brasa, o Ember; Valvula, o Valve; Dobra, o Shadow;
Eco, o Echo; Mola, o Coil; Coro, o Choir; e Sala, o Room.

```
common/dsp/                        filtros, linha de atraso, bypass
common/plugin/ParamSpec.h          descrição de parâmetros
common/plugin/ChannelFxProcessor.h processador comum dos pedais avulsos
common/ui/Skin.*, PedalView.*      os três layouts e o desenho de cada pedal
common/ui/PedalEditor.*            janela dos pedais avulsos
plugins/<Nome>/*Engine.h           motor de áudio de cada efeito (sem JUCE)
plugins/<Nome>/<Nome>Def.h         parâmetros, variações e ligação com o motor
plugins/Rig/RigEngine.h            cadeia reordenável (sem JUCE)
plugins/Rig/RigEditor.*            janela do Rig
plugins/Coro/                      efeitos de voz: PitchBlock.h, VoiceFx.h, presets e janela
plugins/Sala/                      RoomModel.h (geometria), RoomEngine.h (som), RoomView.h (cena), assets/ (fotos e objetos)
plugins/Rig2/                      Rig2Engine.h (cadeia), AmpHead.h, Cabinet.h, CompEngine.h, *Pedals.h (som), Rig2Editor.cpp (janela), assets/ (fotos)
common/plugin/Presets.h            presets de fábrica
tests/                             testes dos motores
tools/*_snapshot.cpp               imagens e testes das janelas
```

## Limitações

- AAX: o SDK já vem com o JUCE, mas o Pro Tools comum só abre com assinatura da PACE.
- Sem assinatura/notarização da Apple nem certificado de código no Windows.
- A caixa do Valve é feita com filtros, não com resposta ao impulso (IR) gravada.
