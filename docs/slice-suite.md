# Slice Suite

Complemento do **Slice Chaser** (`CHR1`): nove plugins FFGL 2.1 para Windows x64
que usam os slices reais do Advanced Output do Resolume como unidade de trabalho.

A suíte é uma reimplementação independente, em **BSD-3-Clause**, inspirada na
interface pública da suíte original da Hybrid Constructs. Nenhum código dos
binários originais foi copiado; os nomes dos parâmetros foram mantidos para
facilitar a migração de presets.

## Plugins

| Plugin | ID | Tipo | O que faz |
|---|---|---|---|
| **Slice Mask** | `MSK1` | Mixer | Usa os slices como máscara para compor a camada de cima sobre a de baixo |
| **Slice Sampler** | `SMP1` | Efeito | Preenche cada slice com a cor/luminância amostrada da imagem |
| **Slice Outliner** | `OUT1` | Source | Desenha contornos e preenchimentos dos slices, com animação e cor |
| **Slice Wiper** | `WPR1` | Efeito | Transições de wipe direcionais entre os passos da sequência |
| **Slice Bumper** | `BMP1` | Efeito | Avança/volta passos com crossfade, blast e reset automático |
| **Slice Random** | `RND1` | Efeito | Chase aleatório de slices com crossfade e rastro |
| **Slice Tiler** | `TLR1` | Efeito | Mosaico de tiles com máscara de slice, espelhamento e grade |
| **Slice Delayer** | `DLY1` | Efeito | Delay de vídeo por frames/segundos/beats, com buffer circular |
| **Slice Lightning** | `LTN1` | Source | Gerador procedural de raios com forks, glow e twitch |

## Dados

Todos leem o mesmo `chaser.xml` do Slice Chaser:

```
%USERPROFILE%\Documents\SliceChaser\chaser.xml
```

Ou o caminho definido em `SLICECHASER_XML`. O arquivo é recarregado quando muda
(mtime, no máximo uma vez por segundo). O gerador `ChaserGen.exe` e o
`ChaserStudio.exe` continuam sendo a forma recomendada de criar o XML.

## Seleção de slice

Todos os plugins têm o parâmetro **`Slice`** como primeiro controle:

| Valor | Efeito |
|---|---|
| `0` | Todos os slices |
| `1..N` | Apenas o slice N, na ordem do `chaser.xml` |

O display mostra `All` ou o nome do slice (`TL`, `TR`, `LED L1`…). Isso permite
usar o mesmo `chaser.xml` em várias camadas e escolher, em cada instância, qual
slice ela afeta. O filtro é aplicado tanto na opacidade compartilhada quanto nos
plugins que usam texturas próprias (Bumper, Random, Mask e Lightning).

Para uma sequência/chase, use o modo **Custom** do `ChaserStudio.exe`: clique
nos slices da prévia na ordem desejada. Para deixar o efeito fixo em um slice,
clique só nele (ou use o parâmetro `Slice` no Resolume).

## Parâmetros

### Slice Mask (`MSK1`)

| Parâmetro | Tipo | Default | Descrição |
|---|---|---|---|
| `Opacity` | float 0–1 | 1 | Mistura final da máscara |
| `Invert` | opção Off/On | Off | Inverte dentro/fora dos slices |

### Slice Sampler (`SMP1`)

| Parâmetro | Tipo | Default | Descrição |
|---|---|---|---|
| `View` | opção Slices/Stage | Slices | Fora dos slices: preto ou imagem original |
| `Sample Mode` | opção Center/Average/Blend | Average | Como a cor do slice é amostrada |
| `Color Mode` | opção Color/Luminance | Color | Cor original ou luminância |

### Slice Outliner (`OUT1`)

| Parâmetro | Tipo | Default | Descrição |
|---|---|---|---|
| `View` | opção Slices/Stage | Slices | Reservado para compatibilidade |
| `Mode` | opção Pixel/Filled | Pixel | Contorno ou preenchimento |
| `Width` | float 0–1 | 0.15 | Espessura do contorno |
| `Fill` | float 0–1 | 0 | Mistura contorno → preenchimento |
| `Color` | HSBA | branco | Cor do contorno/preenchimento |
| `Feather` | float 0–1 | 0.25 | Suavização do contorno |
| `Animate` | float 0–1 | 0.35 | Velocidade da animação |
| `Phase` | float 0–1 | 0 | Fase global |
| `Fan` | float 0–1 | 0.08 | Defasagem por slice |
| `Randomise` | float 0–1 | 0.25 | Defasagem aleatória por slice |
| `Length` | float 0–1 | 0.6 | Duração do pulso |
| `Count` | inteiro 1–64 | 64 | Quantidade de slices ativos |
| `Odd/Even` | opção All/Odd/Even | All | Filtro de paridade |
| `Flip Direction` | opção Horizontal/Vertical | Horizontal | Eixo da animação |
| `Envelope` | opção Linear/Sine/Exponential/Smooth/Triangle | Smooth | Curva do pulso |
| `Background` | HSBA | preto | Cor de fundo |

### Slice Wiper (`WPR1`)

| Parâmetro | Tipo | Default | Descrição |
|---|---|---|---|
| `Scaling` | opção Mask/Fill/Stretch | Fill | Mapeamento da imagem no slice |
| `Sequence` | inteiro 0–15 | 0 | Sequência do `chaser.xml` |
| `Mode` | opção Auto/Manual | Auto | Avanço automático ou por trigger |
| `Next` | evento | — | Avança um passo no modo Manual |
| `Speed` | float 0–1 | 0.5 | Velocidade no modo Auto |
| `Envelope` | opção | Linear | Curva da transição |
| `Step` | float 0–1 | 0 | Offset animável do passo |
| `Length` | float 0–1 | 0.2 | Suavidade da borda do wipe |
| `Overlap` | float 0–1 | 0.5 | Defasagem entre slices |
| `Loops` | inteiro 1–8 | 1 | Repetições do wipe por passo |
| `Flip Direction` | opção Horizontal/Vertical | Horizontal | Eixo do wipe |
| `Odd/Even` | opção All/Odd/Even | All | Filtro de paridade |
| `Swap Directions` | opção Off/On | Off | Inverte o eixo nos slices pares |

### Slice Bumper (`BMP1`)

| Parâmetro | Tipo | Default | Descrição |
|---|---|---|---|
| `Scaling` | opção Mask/Fill/Stretch | Fill | Mapeamento da imagem no slice |
| `Sequence` | inteiro 0–15 | 0 | Sequência do `chaser.xml` |
| `Fade Speed` | float 0–1 | 0.25 | Velocidade do crossfade |
| `Previous` | evento | — | Volta um passo |
| `Next` | evento | — | Avança um passo |
| `Blast` | evento | — | Avança com flash |
| `Blast Speed` | float 0–1 | 0.5 | Decaimento do flash |
| `Envelope` | opção | Smooth | Curva do crossfade |
| `Auto Reset` | opção Off/On | Off | Volta ao passo 0 após inatividade |
| `Reset Delay` | float 0–10 s | 2 | Tempo até o reset |

### Slice Random (`RND1`)

| Parâmetro | Tipo | Default | Descrição |
|---|---|---|---|
| `Scaling` | opção Mask/Fill/Stretch | Fill | Mapeamento da imagem no slice |
| `View` | opção Slices/Stage | Slices | Fora dos slices: preto ou imagem original |
| `Mode` | opção Auto/Manual | Auto | Sorteio automático ou por trigger |
| `Speed` | float 0–1 | 0.5 | Intervalo entre sorteios |
| `Next` | evento | — | Sorteia no modo Manual |
| `Fade Speed` | float 0–1 | 0.5 | Velocidade do crossfade |
| `Max Slices` | inteiro 1–64 | 4 | Slice máximo por sorteio |
| `Echoes` | float 0–1 | 0.35 | Rastro dos sorteios anteriores |
| `Envelope` | opção | Smooth | Curva do crossfade |

### Slice Tiler (`TLR1`)

| Parâmetro | Tipo | Default | Descrição |
|---|---|---|---|
| `View` | opção Slices/Stage | Slices | Fora dos slices: preto ou imagem original |
| `TileSize` | float 0.02–0.5 | 0.1 | Tamanho do tile em coordenadas de palco |
| `Color` | opção Pattern/Sample | Pattern | Cor do padrão ou amostra da imagem |
| `Phase` | float 0–1 | 0 | Fase da paleta |
| `Seed` | float 0–1 | 0 | Semente do randomise |
| `Mirror Slice X` | opção Off/On | Off | Espelha o conteúdo no eixo X |
| `Mirror Slice Y` | opção Off/On | Off | Espelha o conteúdo no eixo Y |
| `Mode` | opção Rainbow/Minimal/Texture/Matrix | Rainbow | Paleta do tile |
| `Mirror Comp` | opção Off/On | Off | Espelha a composição |
| `Randomise` | float 0–1 | 0 | Deslocamento aleatório dos tiles |
| `Fan Comp` | float 0–1 | 0 | Modulação em leque |
| `Length` | float 0–1 | 0.5 | Comprimento do leque |
| `Hue` | float 0–1 | 0 | Matiz base |
| `Shape` | opção Square/Circle | Square | Forma do tile |
| `Radius` | float 0.1–1 | 0.8 | Raio da forma |
| `Softness` | float 0–0.5 | 0.05 | Suavidade da borda |
| `Edge Only` | opção Off/On | Off | Só a borda da forma |
| `Grid Size` | float 0–0.5 | 0.02 | Espessura da grade |
| `Grid Color` | HSBA | branco 25% | Cor da grade |

### Slice Delayer (`DLY1`)

| Parâmetro | Tipo | Default | Descrição |
|---|---|---|---|
| `Scaling` | opção Mask/Fill/Stretch | Fill | Mapeamento da imagem no slice |
| `Sequence` | inteiro 0–15 | 0 | Sequência do `chaser.xml` |
| `Delay` | float 0–1 | 0.2 | Quantidade de delay |
| `Reverse` | opção Off/On | Off | Inverte a leitura do buffer |
| `Set Delay In` | opção Frames/Seconds/Beats | Frames | Unidade do delay |
| `Max Frames` | inteiro 1–60 | 30 | Tamanho máximo em frames |
| `Max Seconds` | float 0–10 | 2 | Tamanho máximo em segundos |
| `Max Beats` | float 0–16 | 4 | Tamanho máximo em beats |
| `Quality` | float 0–1 | 1 | Escala do buffer de histórico |
| `Auto Reset` | opção Off/On | Off | Limpa o histórico após inatividade |
| `Reset Delay` | float 0–10 s | 2 | Tempo até o reset |

O buffer é limitado a 1280×720 e a 61 frames para manter o uso de memória
previsível.

### Slice Lightning (`LTN1`)

| Parâmetro | Tipo | Default | Descrição |
|---|---|---|---|
| `Strike` | evento | — | Dispara um novo raio |
| `Sequence` | inteiro 0–15 | 0 | Semente da sequência |
| `Forkiness` | float 0–1 | 0.35 | Intensidade dos forks |
| `Fork Length` | float 0–1 | 0.5 | Comprimento dos forks |
| `Fork Angle` | float 0–1 | 0.5 | Abertura dos forks |
| `Fork Depth` | inteiro 1–5 | 3 | Quantidade de forks |
| `Jaggedness` | float 0–1 | 0.6 | Irregularidade do raio |
| `Detail` | float 1–20 | 8 | Detalhe do ruído |
| `Thickness` | float 0–1 | 0.35 | Espessura do núcleo |
| `Glow` | float 0–1 | 0.6 | Brilho ao redor |
| `Red` / `Green` / `Blue` | float 0–1 | 0.7/0.8/1.0 | Cor do raio |
| `Strike Speed` | float 0–1 | 0.5 | Velocidade da animação |
| `Twitch Rate` | float 0–1 | 0.5 | Frequência do tremor |
| `Twitch Amount` | float 0–1 | 0.3 | Amplitude do tremor |
| `Fade Out` | float 0–1 | 0.5 | Decaimento após o strike |
| `Flip Direction` | opção Off/On | Off | Espelha horizontalmente |
| `Odd/Even` | opção All/Odd/Even | All | Filtro de paridade dos raios |
| `Swap Directions` | opção Off/On | Off | Inverte a direção dos raios pares |

## Instalação

Copie os nove DLLs para a mesma pasta do `Chaser.dll`:

```
%USERPROFILE%\Documents\Resolume Arena\Extra Effects\
```

Ou use o script:

```powershell
.\scripts\install.ps1 -Plugin SliceSuite
```

Reinicie o Resolume. Os plugins aparecem com os nomes **Slice Mask**,
**Slice Sampler**, **Slice Outliner**, **Slice Wiper**, **Slice Bumper**,
**Slice Random**, **Slice Tiler**, **Slice Delayer** e **Slice Lightning**.

## Build e testes

```powershell
.\scripts\build.ps1 -Plugin SliceSuite   # compila os 9 DLLs e roda o harness
.\scripts\package.ps1 -Plugin SliceSuite # gera dist\SliceSuite-v0.1.0-win64.zip
```

O harness valida, para cada DLL, a instanciação (compilação do shader), um
render real com o fixture `chaser-2x2.xml`, saída não vazia e restauração do
estado OpenGL (FBO, programa, textura, unidade ativa e blend).

## Diferenças em relação à suíte original

- O original guarda dados proprietários em `Chaser/preferences/*.dat`. Nós
  usamos um `chaser.xml` aberto e documentado.
- O parâmetro `Envelope` do original carrega curvas externas; aqui ele é um
  seletor de cinco curvas internas (Linear, Sine, Exponential, Smooth,
  Triangle).
- `Echoes` é contínuo em 0–1, como no original, e internamente vira até 8
  repetições.
- Os plugins são independentes e não fazem licenciamento, trial ou chamadas de
  rede. A suíte original contém endpoints de registro/trial da Hybrid
  Constructs; nada disso foi copiado.
- `View` é um seletor simples Slices/Stage; o original o usa para escolher a
  view do Advanced Output. Como o `chaser.xml` já contém os slices da view
  escolhida, o parâmetro é mantido para compatibilidade de presets.

## Licença

BSD-3-Clause. Veja `LICENSE`.
