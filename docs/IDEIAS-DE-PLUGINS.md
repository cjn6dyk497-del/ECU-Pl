# Ideias de plugins: o que falta à nossa coleção

Pesquisa de 25/12/2026. Objetivo: escolher os próximos plugins e dar ajustes de voz para conferir os presets do Coro.

**Como ler**
- **[Fonte]** é algo que apareceu nos resultados de busca, com link. O ambiente bloqueou a abertura das páginas:
  li os trechos trazidos pela busca, não os artigos completos.
- **[Opinião]** é a minha avaliação, a confirmar de ouvido.
- Muitos números vêm de blogs de quem vende plugins ou presets. São pontos de partida, não regras.
- Não achei ranking confiável de vendas. "Usado e pedido" aqui quer dizer citado em guias, análises e prêmios.

## Resumo

O Rig cobre guitarra. O Coro cobre os efeitos criativos de voz. A Sala cobre espaço e delay.
**Falta o que vem antes e depois disso:** limpar e controlar a voz, dar movimento no ritmo, dar cor de fita,
cuidar do grave e medir o resultado. [Opinião] As três primeiras apostas:

1. **Trato**: deixa a voz pronta para a mix (volume, "s", asperezas, compressão).
2. **Pulso**: faz qualquer som se mexer no ritmo, com uma curva desenhada na tela.
3. **Fita**: cor de fita, vinil e lo-fi, com oscilação e ruído.

Os nomes são sugestões, no estilo dos que já usamos.

## 1. Voz: técnicas por estilo

"Retune" é a velocidade da afinação, em ms: **quanto menor, mais robótico**. No Coro é o contrário: Speed 100 é o
mais robótico. A coluna "No Coro" é tradução minha, não medição.

| Estilo | O que as fontes dizem | No Coro, para começar [Opinião] |
|---|---|---|
| **Trap melódico** | Retune de 5 a 15 ms; robô total em 0 [1]. Outros guias usam 10 a 25 [2] | Tune 85-95, Humanize 0-10, dobra de 2 vozes |
| **Trap, ad-libs** | Cadeia mais leve, bem abertos no estéreo e com menos reverb que a principal [3] | Radio Phone 80-100, Doubler largo |
| **Pop** | Harmonias começando uns 6 dB abaixo da voz principal [4] | Tune 50-65, harmonia de 3ª e 5ª em -9 dB, dobra larga e baixa |
| **Funk (mandelão, bruxaria)** | Voz picotada em loop [5], vozes sussurradas ou mais graves [6], voz distorcida no funk mineiro [7] | Pitch -3 a -5, Formant -2 a -4, Grit 5-7 com mix 40-60, Chop Stutter 1/16 |
| **Sertanejo** | Terça paralela, uma só voz de apoio, timbre um pouco diferente; reverb de 0,6 a 0,9 s com pre-delay de 30 a 40 ms [8] | Harmonia Third Up ou Down, nível -5 a -7 dB, Formant -1, Humanize 30-40 |
| **Gospel e worship** | Retune de 25 a 50 e Humanize ligado, para não apagar os melismas [9] | Tune 35-50, Humanize 30-50, 3ª e 5ª em -9 dB, Halo com mix 15-20 |
| **Rock** | Cópia distorcida e filtrada, baixa, somada à voz limpa [10]; eco curto, de 60 a 140 ms, quase sem repetição [11] | Grit Tube 3-5, mix 20-35 |
| **Eletrônica** | Mais de poucos semitons sem cuidar do formante dá efeito "esquilo" [12]; picotes presos à grade [13] | Chop Trance 1/16, Smooth 20-30, Formant -5 a -7 para voz gutural |

**Cuidados com a tabela**
- **Funk:** nenhuma fonte trouxe números. A coluna do Coro é palpite meu, a comparar com faixas de referência.
- **Sertanejo:** os números vêm de uma única fonte, comercial. Você provavelmente conhece melhor esse som.
- Ajustes de reverb e eco são trabalho da **Sala**, não do Coro.

**Valores que servem para qualquer estilo**
- **Afinação natural:** retune entre 20 e 40 ms [14]; Humanize entre 10 e 30 [15].
- **Dobra discreta:** desafinar de 2 a 6 cents para cada lado [16], com 17 a 23 ms de atraso [17].
- **Dobra à moda antiga (ADT):** um só atraso de 50 a 100 ms, sem repetição [18].
- **Voz de telefone:** só entre 300 Hz e 3 kHz [19], com uma pitada de saturação.
- **Reverb no worship:** 1,2 a 2 s em música rápida; 2 a 3,5 s em lenta [20].
- **Harmonia no rap:** de 6 a 12 dB abaixo da principal [21].

## 2. Outras categorias: o que existe e o que nos falta

| Categoria | O que a pesquisa mostrou | Temos? |
|---|---|---|
| **Dinâmica da voz** | O Vocal Rider ajusta o volume sozinho, sem ser compressor [22]; não resolve os "s", que pedem de-esser [23] | Não → Trato |
| **EQ dinâmico e ressonâncias** | EQ dinâmico para aspereza fixa; supressor quando ela muda de nota em nota [24] | Não → Trato |
| **Movimento no ritmo** | O ShaperBox 3 está na lista de melhores de 2025 da Plugin Boutique [25] | Só Chop, na voz → Pulso |
| **Lo-fi e fita** | O RC-20 junta seis módulos, entre eles ruído, oscilação e distorção [26] | Só Radio, na voz → Fita |
| **Baixo** | O Parallax X divide em três faixas: comprime o grave e distorce médios e agudos [27] | Não → Grave |
| **Bateria e transientes** | Muda ataque e sustentação sem depender do volume; melhor em peças separadas que em loops [28] | Não → Estalo |
| **Granular** | O Portal é elogiado por ficar musical e tem visual circular [29][30] | Não → Poeira |
| **Modulação** | Chorus, phaser e flanger clássicos seguem sendo recriados [31] | Não → Giro |
| **Estéreo** | Guias pedem grave em mono, em geral abaixo de uns 100 Hz [32] | Parte → Prumo e Grave |
| **Master** | O Spotify ajusta para -14 LUFS e pede pico real abaixo de -1 dB [33] | Não → medir com o Prumo |

O Ableton Live Intro já traz vários efeitos básicos: a página oficial de comparação fala em 27 [34]. Não consegui
confirmar a lista exata. [Opinião] Não vale refazer um compressor ou EQ comum; vale o que junta passos ou mostra o som.

**Uma limitação que pesa na escolha.** Alguns efeitos precisam "ouvir" outra faixa (*sidechain*), como baixar o baixo
quando o bumbo toca. Não achei confirmação de que o StudioVerse entrega esse sinal a plugins de fora. Por isso,
nenhuma das oito ideias depende disso.

## 3. As oito ideias, em ordem

Tudo nesta seção é proposta minha [Opinião], salvo onde há número de fonte. "Dificuldade" é o trabalho de construir,
não o de usar.

### 1. Trato: voz pronta para a mix
- **O que faz:** nivela o volume, segura os "s", acalma ressonâncias, comprime e dá brilho, nessa ordem.
- **Quando usar:** em toda voz gravada, **antes** do Coro e da Sala. Serve também para violão e voz falada.
- **Controles:** Level, De-ess, Smooth, Compress, Body, Air, Output; botão Listen para ouvir só o que é retirado.
- **Visual:** o espectro da voz ao vivo, com as partes cortadas acesas, e um fader que se mexe sozinho.
- **Dificuldade:** média. A parte de ressonâncias (Smooth) é alta e pode ficar para a segunda versão.
- **Por que vale:** é o maior buraco da coleção e entra em todos os seus projetos. Voz controlada também ajuda os
  efeitos do Coro a responderem melhor.
- **Referência para presets:** "s" entre 5 e 8 kHz; aspereza entre 2 e 5 kHz, com cortes de 2 a 4 dB [35].

### 2. Pulso: movimento no ritmo
- **O que faz:** desenha volume, filtro e lado (esquerda/direita) no compasso. Faz o "bombeio" da eletrônica.
- **Quando usar:** pads, guitarras sustentadas, baixo contra o bumbo, viradas e cortes.
- **Controles:** Shape, Rate, Depth, Smooth, Swing, Mix; escolha entre Volume, Filter e Pan.
- **Visual:** a curva grande no centro, com a onda do som passando por baixo e um cursor no tempo. Dá para desenhar.
- **Dificuldade:** média-baixa. O som é simples; o trabalho está no editor da curva.
- **Por que vale:** resultado imediato e divertido. Segue o andamento do projeto, então não precisa de *sidechain*.
  Aproveita o que já fazemos no Chop.

### 3. Fita: cor de fita, vinil e lo-fi
- **O que faz:** saturação, oscilação de afinação, perda de agudos, chiado, falhas e parada de fita (*tape stop*).
- **Quando usar:** beats de trap e lo-fi, teclados, guitarra limpa, bateria inteira, introduções.
- **Controles:** Drive, Wow, Flutter, Age, Noise, Dropouts, Stop, Mix.
- **Visual:** dois rolos girando que tremem com a oscilação e freiam no Stop.
- **Dificuldade:** média-baixa. Reaproveita filtros, atraso e saturação que já temos.
- **Por que vale:** combina com o visual clássico de que você gosta e serve para quase tudo, não só voz.
- **Referência para presets:** oscilação lenta de 0,1 a 4 Hz e rápida de 6 a 20 Hz, como no RC-20 [36].

### 4. Grave: baixo e 808
- **O que faz:** deixa o subgrave limpo, firme e em mono; distorce só a parte de cima, para o baixo aparecer no celular.
- **Quando usar:** baixo gravado direto, baixo de sintetizador, 808 de trap e funk.
- **Controles:** Split, Low Comp, Grit, Character, Sub, Blend, Mono Below, Output.
- **Visual:** o espectro partido em duas cores no ponto do Split, que se arrasta com o mouse.
- **Dificuldade:** média-baixa. O Rig já tem a distorção; falta separar as faixas com cuidado.
- **Por que vale:** o Rig foi pensado para guitarra. Este completa o seu lado instrumental com pouco trabalho novo.

### 5. Prumo: afinador e medidores
- **O que faz:** afina o instrumento e mede volume final (LUFS), picos e compatibilidade com mono. Não muda o som.
- **Quando usar:** antes de gravar e antes de exportar.
- **Controles:** Tuner/Meter, Reference (A = 440), Mute, Mono, Target.
- **Visual:** ponteiro grande de afinação; na outra tela, barra de volume com alvo e desenho do estéreo.
- **Dificuldade:** baixa para o afinador, média para os medidores. É fácil conferir se está certo.
- **Por que vale:** pequeno, útil todo dia e de baixo risco. Pode ser feito entre dois plugins maiores.

### 6. Poeira: nuvens de som
- **O que faz:** corta o som em grãos e os espalha no tempo, na afinação e no estéreo; congela um instante.
- **Quando usar:** ambientes, introduções, fundos feitos de uma nota de guitarra ou de uma sílaba.
- **Controles:** Size, Density, Spread, Pitch (preso ao tom), Reverse, Freeze, Feedback, Mix.
- **Visual:** cada grão é um ponto que nasce, anda e some. É o mais bonito da lista.
- **Dificuldade:** alta. Fazer funcionar é fácil; soar musical e leve para o computador é que demora.
- **Por que vale:** é o mais criativo e difere de tudo o que temos. Fica em sexto pelo trabalho e pelo uso menos diário.

### 7. Estalo: ataque da bateria
- **O que faz:** aumenta ou diminui a batida e a sobra de cada som, com um pouco de saturação.
- **Quando usar:** bumbo e caixa sem força, percussão com muita sala, violão e palhetada.
- **Controles:** Attack, Sustain, Tone, Clip, Mix, Output.
- **Visual:** a onda original e a nova, uma sobre a outra, a cada batida.
- **Dificuldade:** baixa. É um dos mais rápidos de fazer.
- **Por que vale:** dois botões resolvem um problema comum. Perde posições se você usa samples já tratados.

### 8. Giro: chorus, phaser, flanger e tremolo
- **O que faz:** quatro modulações clássicas num só lugar, com velocidade livre ou no andamento.
- **Quando usar:** guitarra limpa, teclados, vozes de fundo, baixo.
- **Controles:** Mode, Rate, Depth, Feedback, Width, Tone, Mix.
- **Visual:** um disco girando que mostra a velocidade e a posição da onda.
- **Dificuldade:** baixa a média.
- **Por que vale:** completa o Rig e poderia entrar nele como sétimo pedal. Fica por último porque é o tipo de efeito
  mais fácil de encontrar pronto.

## 4. O que deixei de fora, por enquanto

- **Abrir espaço para a voz automaticamente** (estilo Trackspacer [37]): muito útil, mas precisa ouvir outra faixa.
  Vale um teste curto de *sidechain* no StudioVerse; se funcionar, entra entre as primeiras.
- **Masterização completa:** arriscada sem uma sala de audição confiável, e o Prumo já evita os erros principais.
- **Alargador de estéreo:** Doubler, Sala e Giro já abrem o som.

## 5. Ordem sugerida

1. Terminar Coro e Sala e ouvir a sua opinião sobre o timbre.
2. **Trato** sem a parte de ressonâncias; depois **Pulso** e **Fita**.
3. **Prumo** ou **Estalo** nos intervalos, por serem menores.

**Duas respostas suas podem mudar a ordem:** você grava mais voz ou mais instrumento? E usa mais 808 ou baixo gravado?
Se o grave for o seu maior problema, o Grave sobe para segundo.

## Fontes

Todas vistas nos resultados de busca de 25/12/2026. (V) = de quem vende produto ligado ao assunto.

**Voz:** 1 [Antares, trap](https://www.antarestech.com/blog/auto-tune-for-rap-hip-hop-how-trap-producers-use-pitch-correction) (V, ver nota) · 2 [Rys Up, trap](https://rysupaudio.com/blogs/news/how-to-mix-trap-vocals) (V, ver nota) · 3 [Sound Oracle, ad-libs](https://soundoracle.net/blogs/soundoracle-net-blog/trap-adlib-vocal-chain) (V) · 4 [Antares, vozes de apoio](https://www.antarestech.com/blog/how-to-build-backing-vocals-and-harmonies-that-actually-sit-in-the-mix) (V) · 5 [Splice, d.Silvestre](https://splice.com/sounds/packs/global-residency-sao-paulo/d-silvestre-the-new-face-of-brazilian-funk/story) · 6 [Melodigging, bruxaria](https://www.melodigging.com/genre/funk-bruxaria) · 7 [Crack, funk mineiro](https://crackmagazine.net/article/profiles/deeper-and-deeper-funk-mineiro/2) · 8 [VoxBooster, sertanejo](https://voxbooster.com/pt-BR/blog/voice-changer-sertanejo-backing-vocal/) (V) · 9 [Antares, gospel](https://www.antarestech.com/blog/autotune-in-gospel-and-worship-music-getting-natural-sounding-correction-for-live-performance) (V) · 10 [Nail The Mix, distorção paralela](https://www.nailthemix.com/?p=9203) (V) · 11 [Sweetwater, delay na voz](https://www.sweetwater.com/insync/supercharge-your-vocals-with-delay-processing/) (V, ver nota) · 12 [EDMProd, formantes](https://www.edmprod.com/formant-shifting/) (ver nota) · 13 [MusicRadar, stutter](https://www.musicradar.com/tuition/tech/how-to-make-vocal-stutter-effects-in-your-daw-394649) · 14 [Antares, guia de afinação](https://www.antarestech.com/blog/pitch-correction-the-complete-guide-to-tuning-vocals) (V, ver nota) · 15 [Antares, ajuda](https://help.antarestech.com/hc/en-us/articles/42858099043092-AutoTune-Best-Practices) (V) · 16 [Sound On Sound, ADT](https://www.soundonsound.com/techniques/easy-d-t) e [Waves](https://www.waves.com/helping-lead-vocals-stand-out) (V) · 17 [FOH Online](https://fohonline.com/?p=103815) · 18 [Sound On Sound, dobra](https://www.soundonsound.com/node/4909157) (ver nota) · 19 [Fórum do Audacity](https://forum.audacityteam.org/t/telephone-equalization-effect/50827) · 20 [ProSoundWeb](https://www.prosoundweb.com/dialing-in-vocal-effects/) (ver nota) · 21 [Antares, hip-hop](https://www.antarestech.com/blog/how-to-make-your-vocals-sit-in-dense-hip-hop-trap-beats) (V)

**Outras categorias:** 22 [Sound On Sound, Vocal Rider](https://www.soundonsound.com/reviews/waves-vocal-rider) · 23 [Violet Recording](https://violetrecording.com/waves-vocal-rider-review/) · 24 [Mastering.com](https://mastering.com/dynamic-eq-vs-resonant-suppressor-when-to-use-which/) · 25 [Plugin Boutique, 2025](https://www.pluginboutique.com/articles/2083-The-Best-VST-Plugins-To-Buy-in-2025) (V) · 26 [Magnetic, RC-20](https://magneticmag.com/2026/06/xln-audio-rc-20-retro-color-review/) · 27 [Sound On Sound, Parallax X](https://www.soundonsound.com/reviews/neural-dsp-parallax-x?amp) · 28 [Sound On Sound, transientes](https://www.soundonsound.com/techniques/using-transient-processors?amp) e [Slate](https://www.soundonsound.com/reviews/slate-digital-transient-shaper?amp) · 29 [MusicRadar, Portal](https://musicradar.com/reviews/output-portal) · 30 [Sweetwater, Portal](https://www.sweetwater.com/store/detail/Portal) (V) · 31 [MusicRadar, Arturia](https://www.musicradar.com/reviews/arturia-3-modulation-fx-youll-actually-use) · 32 [Mastering The Mix](https://www.masteringthemix.com/blogs/learn/how-to-add-width-to-bass-without-losing-mono-compatibility) (V) · 33 [Spotify](https://support.spotify.com/artists/article/loudness-normalization/) (masters mais altos que -14: outra versão da página pede -2 dB) · 34 [Ableton](https://www.ableton.com/en/live/compare-editions/) (outras versões da página mostram números diferentes) · 35 [MixingGPT](https://mixinggpt.com/blog/how-to-fix-vocal-harshness) (V) · 36 [MusicRadar, RC-20](https://musicradar.com/reviews/tech/xln-audio-rc-20-retro-color-646595) · 37 [Trackspacer](https://www.pluginboutique.com/products/3259-Trackspacer) (V)

**Nota:** nas fontes 1, 2, 11, 12, 14, 18 e 20, a busca resumiu várias páginas juntas. O número apareceu no resumo, mas o
link é a página mais provável, não confirmada. A faixa de 60 a 140 ms (11) soma várias fontes.
