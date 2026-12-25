# Plugins de guitarra: documentação para continuidade

Escrita em 25/12/2026 para outro agente assumir o projeto sem o histórico da conversa.
Commit de referência: `359b608`. Atualizada no mesmo dia com o Coro e a Sala (seção 11).

## 1. Resumo

- **Novos**: **Coro** (dez efeitos de voz) e **Sala** (reverb e delay em sala simulada). Ver seção 11.
- **O que é**: um plugin principal, o **Rig** (cadeia de guitarra completa e reordenável), e seis
  pedais avulsos: Faísca (fuzz), Brasa (overdrive), Válvula (amp com caixa), Dobra (doubler),
  Eco (delay) e Mola (reverb de mola).
- **Tecnologia**: C++17, JUCE 9.0.7, CMake 3.22+, GitHub Actions. Formatos VST3, AU (Mac) e app avulso.
- **Uso**: local, no Mac do dono do projeto, em Ableton Live e Pro Tools. Sem planos de distribuição.
- **Estado**: funcionando. O dono confirmou o Rig no Ableton e, no Pro Tools, dentro do StudioVerse
  com som passando.
- **Repositório** (público): https://github.com/cjn6dyk497-del/ECU-Pl

### Preferências do dono

- Conversa em **português (Brasil)**. Controles dos plugins em **inglês**. Comentários do código,
  testes e README em português.
- Não é programador. Quer soluções prontas e poucos passos; prefere que o agente resolva sozinho.
- Quer os **três layouts** (Workshop, Studio, Tweed) mantidos como opção, no Rig e nos pedais.
- Visual profissional, inspirado em equipamentos clássicos.
- No Pro Tools, precisa funcionar **como insert**, em mono e estéreo. Rotas com dispositivo de áudio
  virtual foram recusadas por dar trabalho demais.

## 2. Pendências

1. **Coro e Sala**: ainda não ouvidos pelo dono nem usados num DAW. Os timbres e volumes dos presets
   foram ajustados só por medição, com voz sintética.
2. **Ainda não testado pelo dono, ou não confirmado**:
   - salvar e reabrir uma sessão do Pro Tools e ver se os ajustes do Rig voltam pelo StudioVerse;
   - Rig em trilha mono dentro do StudioVerse (nos testes automáticos, mono funciona);
   - cada pedal avulso dentro do StudioVerse;
   - projetos do Ableton salvos antes da mudança de pasta dos VST3 (seção 7).
3. **Ajuste de timbre**: ainda não houve retorno do dono sobre o som de cada pedal.
4. **Próximos plugins**: ideias e ordem sugerida em `docs/IDEIAS-DE-PLUGINS.md`.

## 3. Arquitetura

```
common/dsp/                        Filters.h, DelayLine.h, BypassMixer.h (sem JUCE)
common/plugin/ParamSpec.h          descrição de parâmetros; cria os parâmetros do host
common/plugin/ChannelFxProcessor.h processador genérico de cinco pedais (todos menos o Dobra)
common/plugin/MonoOutput.h         trilha mono: processa em estéreo e entrega a média
common/ui/Skin.*                   paletas, fontes e LookAndFeel dos três layouts
common/ui/PedalView.*              desenho e controles de um pedal (card, rack ou amp)
common/ui/PedalEditor.*            janela dos pedais avulsos
common/ui/PedalInfo.h              o que a interface precisa saber de cada pedal
plugins/<Nome>/*Engine.h           motor de áudio (sem JUCE)
plugins/<Nome>/<Nome>Def.h         parâmetros e conversão para os Params do motor
plugins/<Nome>/<Nome>Plugin.cpp    createPluginFilter()
plugins/Dobra/DobraProcessor.h     processador próprio (cria estéreo a partir de um canal)
plugins/Rig/                       RigEngine.h (cadeia, sem JUCE), RigProcessor.*, RigEditor.*
tests/                             testes dos motores, sem JUCE
tools/layout_snapshot.cpp          imagens das janelas e testes com o JUCE
docs/                              imagens usadas no README
.github/workflows/build.yml        CI
```

### Ideias centrais

- **Motores separados do JUCE.** Os testes de som compilam em segundos. Cada motor tem `prepare`,
  `reset`, `setParams` e `process`. Todos tratam um canal por instância, exceto o Dobra, que é estéreo.
- **Uma definição por pedal** (`<Nome>Def.h`). Ela alimenta o pedal avulso, o Rig e a interface.
  `toParams` lê os valores **por posição**: a ordem de `specs()` precisa bater com ela.
- **Sobreamostragem 4x** em Faísca, Brasa, Válvula e em toda a cadeia do Rig. Latência de
  4 amostras, informada ao DAW. Dobra, Eco e Mola avulsos rodam na taxa normal.
- **Bypass sem clique** (`BypassMixer`): passagem de 10 ms, com o sinal seco atrasado para casar
  com a latência. O parâmetro `bypass` é o próprio bypass do DAW.

### Rig

- Ordem interna e padrão: Faísca, Brasa, Válvula, Dobra, Eco, Mola (`rig::Pedal`).
- Ligados por padrão: Brasa, Válvula, Eco e Mola. Desligados: Faísca e Dobra.
- Cada pedal tem o parâmetro `<prefixo>on`, com transição de 10 ms. Pedal desligado não gasta CPU.
- A **ordem** não é parâmetro automatizável: fica na propriedade `order` do estado, como lista de
  chaves separadas por vírgula. No áudio, é lida de um inteiro atômico.
- `output_mode` (Stereo/Mono, seletor **Mode** no topo): em Mono, os dois canais levam a mesma soma.
- O layout escolhido fica guardado no estado do plugin, junto com o projeto do DAW.
- No **app avulso**, as duas entradas são somadas, para a guitarra funcionar em qualquer uma.

### Canais aceitos

mono → mono, mono → estéreo e estéreo → estéreo, em todos. No Rig e no Dobra, mono → mono processa em
estéreo e entrega a média dos dois lados.

### Identificadores (não mudar)

Fabricante `Gtpl`, nome da empresa `Guitar Plugins`, bundle `com.guitarplugins.<Alvo>`. Códigos:
`Rig1`, `Fai1`, `Bra1`, `Val1`, `Dob1`, `Eco1`, `Mol1`, `Cor1`, `Sal1`. Os nomes de arquivo não têm acento
(`Faisca`, `Valvula`). Mudar esses códigos, os IDs de parâmetros ou a ordem das opções de uma chave
quebra projetos já salvos.

## 4. Parâmetros

No Rig, o ID leva o prefixo do pedal, por exemplo `brasa_drive`.

**Faisca** (prefixo no Rig: `faisca_`)

| ID | Nome | Faixa ou opções | Padrão |
|---|---|---|---|
| `mode` | Voicing | Silicon · Germanium · Torn | Silicon |
| `fuzz` | Fuzz | 0 a 10 | 7 |
| `tone` | Tone | 0 a 10 | 5 |
| `starve` | Starve | 0 a 10 | 0 |
| `level` | Level | -24 a 12 dB | 0 dB |

**Brasa** (prefixo no Rig: `brasa_`)

| ID | Nome | Faixa ou opções | Padrão |
|---|---|---|---|
| `mode` | Voicing | Smooth · Classic · Hot | Classic |
| `drive` | Drive | 0 a 10 | 5 |
| `tight` | Tight | 40 a 400 Hz (log) | 120 Hz |
| `tone` | Tone | 0 a 10 | 5 |
| `level` | Level | -24 a 12 dB | 0 dB |

**Valvula** (prefixo no Rig: `valvula_`)

| ID | Nome | Faixa ou opções | Padrão |
|---|---|---|---|
| `channel` | Channel | Clean · Crunch · Lead | Crunch |
| `cabtype` | Cabinet | 4x12 · 2x12 · 1x12 | 4x12 |
| `gain` | Gain | 0 a 10 | 5 |
| `bass` | Bass | 0 a 10 | 5 |
| `mid` | Middle | 0 a 10 | 5 |
| `treble` | Treble | 0 a 10 | 5 |
| `presence` | Presence | 0 a 10 | 5 |
| `master` | Master | 0 a 10 | 5 |
| `cab` | Cab mix | 0 a 100 % | 100 % |
| `level` | Level | -24 a 12 dB | 0 dB |

**Dobra** (prefixo no Rig: `dobra_`)

| ID | Nome | Faixa ou opções | Padrão |
|---|---|---|---|
| `mode` | Voicing | Natural · Wide · Chorus | Natural |
| `detune` | Detune | 0 a 25 cents | 7 cents |
| `delay` | Delay | 0 a 40 ms | 15 ms |
| `motion` | Motion | 0 a 100 % | 30 % |
| `width` | Width | 0 a 100 % | 100 % |
| `lowcut` | Low cut | 20 a 600 Hz (log) | 150 Hz |
| `highcut` | High cut | 2000 a 20000 Hz (log) | 9000 Hz |
| `mix` | Mix | 0 a 100 % | 50 % |
| `output` | Output | -12 a 12 dB | 0 dB |

**Eco** (prefixo no Rig: `eco_`)

| ID | Nome | Faixa ou opções | Padrão |
|---|---|---|---|
| `mode` | Voicing | Tape · Analog · Digital | Tape |
| `sync` | Sync | Free · 1/2 · 1/4 · 1/4 dot · 1/8 · 1/8 dot · 1/8 triplet · 1/16 | Free |
| `time` | Time | 20 a 2000 ms (log) | 380 ms |
| `feedback` | Feedback | 0 a 100 % | 35 % |
| `mix` | Mix | 0 a 100 % | 25 % |
| `tone` | Tone | 0 a 10 | 4 |
| `mod` | Modulation | 0 a 10 | 2 |
| `output` | Output | -12 a 12 dB | 0 dB |

**Mola** (prefixo no Rig: `mola_`)

| ID | Nome | Faixa ou opções | Padrão |
|---|---|---|---|
| `mode` | Voicing | 2 springs · 3 springs · Long | 3 springs |
| `mix` | Mix | 0 a 100 % | 30 % |
| `decay` | Decay | 0.5 a 6 s | 2.4 s |
| `tone` | Tone | 0 a 10 | 5.5 |
| `drip` | Drip | 0 a 10 | 4 |
| `output` | Output | -12 a 12 dB | 0 dB |

## 5. Compilar e testar

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel 4
ctest --test-dir build -C Release --output-on-failure
```

Saída em `build/<Plugin>_artefacts/Release/`. O JUCE é baixado na configuração. No Linux, instale antes
as bibliotecas listadas em `build.yml`.

Só os motores, sem JUCE:

```bash
cmake -B build-tests -DGUITAR_PLUGINS_BUILD_PLUGINS=OFF
cmake --build build-tests
ctest --test-dir build-tests
```

Janelas, bypass, mono e estado salvo: configure com `-DGUITAR_PLUGINS_SNAPSHOT=ON`, compile o alvo
`layout_snapshot` e rode `layout_snapshot <pasta>`. Deve terminar com "Tudo certo." Precisa de tela; no
Linux sem monitor, use `xvfb-run`. Para os novos, `coro_snapshot` e `sala_snapshot`, do mesmo jeito. **O CI não roda essas ferramentas**: rode à mão ao mexer em
interface, bypass, mono ou estado.

| Teste (ctest) | Cobre |
|---|---|
| `dobra` | afinação das vozes, mix 0%, largura, estabilidade |
| `brasa_faisca_valvula` | distorção, ausência de DC, silêncio, EQ, caixa |
| `eco_mola_variacoes` | tempo e decaimento, cauda, variações de todos os pedais |
| `rig` | ordem, reordenar tocando, ligar/desligar sem estalo, estéreo |
| `bypass` | alinhamento com a latência e ausência de clique |
| `coro_afinacao` | altura, harmonia no tom, formantes, latência, estalos |
| `coro_efeitos` | Vocoder, Grit, Radio, Chop, Reverse, Halo |
| `sala` | reflexões, RT60 por banda, delay, mudanças com som tocando |

**CI** (`build.yml`): roda em PRs, em push na `main` e manualmente, em macOS, Windows e Linux. No Mac
também confere assinatura, arquiteturas arm64 e x86_64, macOS mínimo 11.0, texto de permissão do
microfone, e passa o `auval` nos nove plugins. Os plugins saem como artefatos da execução.

### Adicionar um pedal

1. Crie `plugins/<Nome>/` com o motor, o `Def.h` e o `Plugin.cpp` (o Eco é um bom modelo).
2. Registre com `add_guitar_plugin(...)` no `CMakeLists.txt`, com um código novo de 4 letras.
3. Para entrar no Rig: `rig::Pedal`, `Settings` e `RigEngine`; `pedalInfo()` e `readSettings()` no
   `RigProcessor`; as cores em `skin::Palette::pedal` (`numPedalColours`); e o arranjo do `RigEditor`.
   O estado salvo com seis pedais volta à ordem padrão se o número mudar: trate essa migração.
4. Acrescente testes do motor e o código novo à lista do `auval` no `build.yml`.

## 6. Pro Tools

O Pro Tools comum só abre plugins **AAX assinados pela PACE**. A solução em uso é o **StudioVerse Audio
Effects** (Waves, gratuito, antigo StudioRack): um AAX assinado que abre VST3 dentro dele.

1. VST3 em `/Library/Audio/Plug-Ins/VST3/`.
2. Insert → StudioVerse Audio Effects → menu da barra → VST3 → Scan Plugins (de novo a cada plugin
   novo ou alterado).
3. **+** num espaço vazio → VST3, no fim do menu → Rig.

Manual: https://assets.wavescdn.com/pdf/plugins/studioverse-audio-effects.pdf

**AAX próprio**: o projeto aceita `-DAAX_SDK_PATH=<pasta>`, e o SDK vem com o JUCE em
`modules/juce_audio_plugin_client/AAX/SDK`. Esse caminho **nunca foi compilado nem testado**, e o CI não
o gera. O resultado só abriria no Pro Tools comum com assinatura da PACE. Contornar essa assinatura
foi descartado.

## 7. Mac do dono

- Intel (x86_64), macOS 15.8.3, Pro Tools 26.11.1 e Ableton Live 12 Intro. Tem as Command Line Tools,
  sem CMake instalado.
- **VST3** dos sete plugins: `/Library/Audio/Plug-Ins/VST3/`. Foram movidos de `~/Library` em
  25/12/2026, para o StudioVerse encontrá-los. Não deixe cópias nas duas pastas.
- **AU** dos sete: `~/Library/Audio/Plug-Ins/Components/`.
- Rig e Dobra são do commit `18b7ade` (o código não mudou depois dele). Os outros cinco são de uma
  compilação anterior.
- StudioVerse 17.9 e Waves Central instalados.
- Já removidos: o app avulso `Rig.app` e o dispositivo de áudio "Pro Tools + Rig".

Ao instalar uma versão nova: feche os DAWs, substitua os arquivos nas pastas acima, confira com
`codesign --verify --deep --strict` e `auval -v aufx Rig1 Gtpl`, e refaça a busca no StudioVerse.
Plugins baixados do CI ficam em quarentena no macOS; o README traz o comando para liberá-los.

## 8. Problemas já resolvidos

| Sintoma | Causa | Solução |
|---|---|---|
| Mac recusava os plugins | o macOS mínimo era definido depois do `project()` e era ignorado | definir antes; o CI confere |
| Plugins do CI não abriam | o artefato do GitHub perde a permissão de execução | zip feito com `ditto` |
| App avulso sem som de entrada | faltava a permissão de microfone | `MICROPHONE_PERMISSION_*` no CMake |
| Rig e Dobra fora das trilhas mono | só aceitavam saída estéreo | `MonoOutput.h` |
| StudioVerse não achava o Rig | plugins na pasta do usuário e busca não iniciada | pasta geral e Scan Plugins |

## 9. Limitações

- Sem assinatura ou notarização da Apple, nem certificado no Windows (só assinatura local no Mac).
- A caixa do Válvula é feita com filtros, não com IR gravada. Para usar um IR externo, ponha
  **Cab mix** em 0.
- O Rig e os pedais não têm presets de fábrica (o Coro e a Sala têm); use os do DAW ou do StudioVerse.
- Windows e Linux compilam e passam nos testes dos motores, mas não foram usados em um DAW.

## 10. Histórico

- **PR 1** (não mesclado): painel de ECU para BMW E46, de outro assunto. Não faz parte deste projeto.
- **PR 2** (mesclado): os seis pedais, o Rig, os três layouts, o CI e a correção para macOS 11.
- **PR 3**: app avulso com entrada somada, modo Mono, trilhas mono no Rig e no Dobra, StudioVerse.
- **Coro e Sala**: PR seguinte ao 3, com os presets de fábrica e a pesquisa de novos plugins.

## 11. Coro e Sala

### Coro (`plugins/Coro/`)

- `CoroParams.h` (dados), `PitchBlock.h` + `PitchDetector.h` + `PsolaVoice.h` (Tune, Pitch, Harmony e
  Doubler sobre uma só análise da voz), `VoiceFx.h` + `fx/` (os outros seis), `CoroEngine.h` (cadeia),
  `CoroDef.h` (parâmetros), `CoroPresets.h`, `CoroProcessor.h`, `CoroEditor.*`.
- Latência fixa de 28 ms (`latencySeconds` no `PitchBlock.h`), com efeitos ligados ou não. O `ppq` passado
  ao Chop e ao Reverse já desconta essa latência.
- IDs: `<efeito>_<campo>` (`tune_speed`, `harmony_voice1`, `halo_mix`), `<efeito>_on`, `key`, `scale`, `mix`,
  `output`, `bypass`. A ordem das opções também não pode mudar.
- Os presets nunca mudam `key` e `scale`. Desligar Halo ou Reverse corta a cauda em 10 ms, como no Rig.

### Sala (`plugins/Sala/`)

- `RoomModel.h` calcula as fontes-imagem e o RT60 e alimenta **tanto o som quanto o desenho**.
  `RoomEngine.h` + `RoomDsp.h`: reflexões iniciais, cauda (FDN de 16 linhas) e delay. `RoomView.h` desenha a
  sala; `ResponseView.h`, o gráfico do tempo e o RT60 por banda.
- Sem latência. Um parâmetro por campo de `SalaParams.h`, com o ID em minúsculas (`sourcex`, `delaytime`).
  **Size** só existe na janela: escala as três medidas.
- Salas enormes de material duro têm RT60 real muito longo; nos presets isso é contido com `decay`.
- O som seco não muda de lado ao mover a fonte; só o efeito muda, e de forma discreta.

### Presets de fábrica

`common/plugin/Presets.h`: cada preset guarda só o que difere do padrão, por ID e valor real. O nome fica na
propriedade `preset` do estado. Ao criar um, rode o `*_snapshot` do plugin, que confere IDs, faixas e nível.
