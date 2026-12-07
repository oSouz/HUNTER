# Slice Chaser (`CHR1`)

Efeito FFGL para **Resolume Arena/Avenue 7** que faz chases usando os **slices
reais** do Advanced Output, e não uma grade genérica.

```
Plugin      : Chaser.dll        (ID CHR1, FF_EFFECT)
Gerador     : ChaserGen.exe
API         : FFGL 2.1 (SDK 2.2)
Plataforma  : Windows x64
Dados       : %USERPROFILE%\Documents\SliceChaser\chaser.xml
```

## Arquitetura

```text
Advanced Output do Arena
        │  (InputRect + SliceMask de cada slice)
        ▼
ChaserGen.exe  ──►  chaser.xml
        │            (slices + sequências de passos)
        ▼
Chaser.dll  (lê o XML, rasteriza IDs/máscaras)
        │
        ▼
Step animado no Resolume (BPM Sync / Timeline / FFT / MIDI)
        │
        ▼
Advanced Output → telas
```

O plugin **não dispara clipes**. Ele redesenha a imagem de entrada dentro dos
slices ativos, aplica a máscara poligonal e entrega o resultado para o
Advanced Output, que manda cada slice para a tela.

## 1. Gerar o `chaser.xml`

O gerador procura sozinho o setup ativo:

```powershell
.\dist\Release\ChaserGen.exe --all-modes
```

Ele testa, nesta ordem:

- `Documents\Resolume Arena\Preferences\AdvancedOutput.xml`
- `Documents\Resolume Arena 7\Preferences\AdvancedOutput.xml`
- `Documents\Resolume Arena 6\Preferences\AdvancedOutput.xml`
- `Documents\Resolume Arena 5\preferences\screensetup\advanced.xml`

Se o arquivo tiver o atributo `presetFile`, o gerador resolve o preset em
`Presets\Advanced Output\<nome>.xml`.

Para apontar um arquivo específico:

```powershell
.\dist\Release\ChaserGen.exe `
  --input "C:\...\AdvancedOutput.xml" `
  --out   "$env:USERPROFILE\Documents\SliceChaser\chaser.xml" `
  --mode  rows
```

### sHUNTER (interface gráfica)

`sHunter.exe` faz o mesmo trabalho com uma interface visual (Win32 + Direct2D,
sem dependências externas), com barra superior, menu lateral, canvas de slices e
transporte de passos:

![sHUNTER](studio.png)

```powershell
.\dist\Release\sHunter.exe
.\dist\Release\sHunter.exe --input "C:\...\AdvancedOutput.xml"
```

- **Origem** — detecta o preset ativo, abre o seletor de arquivo ou aceita
  arrastar um `.xml` para a janela (`Ctrl+O`).
- **Sequências** — chips para **Linhas**, **Colunas**, **Diagonal**,
  **Zigue-zague**, **Aleatório**, **Completo**, **Meus slices** e **Todas**
  (as 6 automáticas no mesmo XML). O botão **Lista manual** carrega um arquivo
  `.txt`. Os nomes internos do XML continuam `rows`, `cols`, `diag`, `mirror`,
  `shuffle`, `fill` e `custom`.
- **Grade** — `auto`, um número (`4` vira 4×4) ou `3x2`.
- **Inverter Y** — para setups escritos com origem embaixo.
- **Saída** — mostra e permite alterar o caminho e abrir a pasta.
- **Canvas** — desenha os polígonos reais dos slices, destaca os ativos no passo
  atual e permite alternar a sequência pelas abas. No modo **Meus slices**, clique
  nos slices para montar a sequência.
- **Transporte** — play/pause (`Espaço`), passo anterior/seguinte (setas), troca
  de sequência, reset, slider contínuo de `Step` e botões de passo clicáveis.
- **Resultado** — log com contagem de slices/resolução/passos e status da última
  geração.

As preferências ficam em `%APPDATA%\SliceChaser\studio.ini` (caminho de saída,
modo, grade, flip e passos do modo Meus slices). O CLI e o sHUNTER compartilham a
mesma implementação em `src/ChaserCommon/ChaserBuild.cpp`, então o XML gerado é
idêntico.

### Modos

| Modo | Passos |
|---|---|
| `rows` | uma linha por passo, da esquerda para a direita |
| `cols` | uma coluna por passo, de cima para baixo |
| `diag` | diagonais (soma `x + y`) |
| `mirror` | linhas alternando a direção (serpentina) |
| `shuffle` | um slice por passo, ordem determinística |
| `fill` | todos os slices em um único passo |
| `custom` | os slices escolhidos no canvas, na ordem dos cliques |
| `manual` | um passo por linha de um arquivo texto |

`--all-modes` grava `rows`, `cols`, `diag`, `mirror`, `shuffle` e `fill` no
mesmo XML (até 16 sequências).

### Meus slices

Clique no chip **Meus slices** e depois clique nos slices do canvas, na ordem em
que o chase deve acontecer. Cada clique cria um passo com aquele slice; clicar
de novo no mesmo slice remove o passo. O botão **Limpar** apaga a seleção.

Para deixar o efeito fixo em um único slice, basta clicar só nele: a sequência
Meus slices terá um passo com esse slice e ficará sempre ativo.

Os passos escolhidos são gravados em `studio.ini` e sobrevivem ao reinício do
sHUNTER. Eles usam o `uniqueId` do slice, então continuam válidos enquanto o
Advanced Output mantiver os mesmos IDs.

### Grade forçada

Se os slices não estiverem alinhados, force a grade:

```powershell
.\dist\Release\ChaserGen.exe --mode rows --grid 4x8
```

Cada slice é atribuído à célula pelo centro do `InputRect`.

### Manual

```text
# um passo por linha; nomes ou uniqueIds separados por vírgula
LED L1, LED L2
LED L3, LED L4
```

```powershell
.\dist\Release\ChaserGen.exe --manual .\meu-chase.txt
```

Uma linha vazia é um passo de **blackout** (nenhum slice ativo).

### Diagnóstico

```powershell
.\dist\Release\ChaserGen.exe --debug --input "C:\...\AdvancedOutput.xml" --out .\teste.xml
```

Lista slices, retângulos, máscaras e os passos gerados.

## 2. Formato do `chaser.xml`

```xml
<Chaser version="1" width="1920" height="1080" flipY="0">
  <Slices>
    <Slice id="123" name="LED L1" screen="Screen 1" enabled="1">
      <InputRect>
        <P x="0.00" y="0.00"/>
        <P x="0.25" y="0.00"/>
        <P x="0.25" y="0.25"/>
        <P x="0.00" y="0.25"/>
      </InputRect>
      <Mask>
        <P .../>
      </Mask>
    </Slice>
  </Slices>
  <Sequences>
    <Sequence name="Rows">
      <Step><S id="123"/><S id="124"/></Step>
      <Step><S id="125"/></Step>
    </Sequence>
  </Sequences>
</Chaser>
```

- Coordenadas normalizadas `0..1`, origem no **canto superior esquerdo**.
- `flipY="1"` faz o plugin inverter o eixo Y ao carregar (para arquivos escritos
  com origem embaixo).
- `Mask` é opcional; sem ela, o `InputRect` é usado como forma.
- Um `<Step>` vazio é um blackout.

## 3. Parâmetros do plugin

| # | Nome | Tipo | Default | Função |
|---|---|---|---|---|
| 0 | `Sequence` | inteiro 0–15 | 0 | Sequência do XML |
| 1 | `Step` | float 0–1 | 0 | Passo; anime com BPM Sync/Timeline/FFT/MIDI |
| 2 | `Scaling` | opção | Mask | `Mask`, `Fill` ou `Stretch` |
| 3 | `Echoes` | inteiro 1–8 | 1 | Quantos passos o passo continua visível |
| 4 | `Sustain` | float 0–1 | 0.2 | Fração do passo com opacidade 1 |
| 5 | `Release` | float 0–1 | 0.8 | Fração do passo em fade |
| 6 | `Outside` | opção | Black | `Black` ou `Transparent` fora dos slices ativos |
| 7 | `Slice` | inteiro 0–64 | 0 | `0` = todos; `1..N` = só aquele slice |
| 8 | `Reload` | trigger | — | Recarrega o XML na hora |

### Slice

`Slice = 0` aplica a sequência a todos os slices do XML. Com `1..N`, só o slice N
recebe opacidade — os demais ficam pretos/transparentes conforme `Outside`. O
display mostra o nome do slice. Isso permite várias instâncias do Chaser na mesma
camada, cada uma presa a um slice diferente, usando o mesmo `chaser.xml`.

### Scaling

- **Mask** — não move o conteúdo; apenas recorta buracos onde os slices estão.
- **Fill** — encaixa o conteúdo inteiro no slice, mantendo o aspect e cortando o
  que sobra.
- **Stretch** — estica o conteúdo para preencher o `InputRect` sem respeitar o
  aspect.

### Step, Echoes e fade

`Step` é um parâmetro normal do Resolume: o plugin não tem relógio interno.

Com `Echoes = 1`, `Sustain = 0.2` e `Release = 0.8`, o passo fica 100% visível
até 20% da duração e faz fade linear até 0 nos 80% restantes. `Sustain = 1` e
`Release = 0` cortam seco. Se `Sustain + Release < 1`, sobra um trecho apagado
no fim do passo.

Com `Echoes = 2`, o passo anterior continua visível durante o passo atual, com
opacidade decrescente (com os valores acima, ele aparece a 62,5% no início do
passo atual).

## 4. Recarregar sem reiniciar o Resolume

O plugin verifica o `mtime` do XML a cada ~1 segundo. Para forçar:

1. Gere o XML novamente.
2. Clique no botão/trigger `Reload` (mapeável por MIDI/OSC).

Para testes, a variável de ambiente `SLICECHASER_XML` sobrescreve o caminho:

```powershell
$env:SLICECHASER_XML = "C:\temp\chaser.xml"
```

## 5. Build e testes

```powershell
.\scripts\build.ps1 -Plugin Chaser
```

Isso compila `Chaser.dll`, `ChaserGen.exe` e `sHunter.exe`, roda os testes
do gerador e o harness OpenGL com os fixtures de `tests/chaser-fixtures`.

Instalar no Resolume:

```powershell
.\scripts\install.ps1 -Plugin Chaser
```

## 6. Limitações

- O mapa de IDs é rasterizado uma vez por carga. Slices sobrepostos: o último
  vence; mantenha o Input Map sem sobreposição, como o Chaser original pede.
- `Fill`/`Stretch` usam o **bounding box** do `InputRect`; máscaras e warps
  complexos são recortados pela `Mask`, mas não deformam o conteúdo.
- O aspect do conteúdo usa a resolução de saída. Clipes com letterbox interno
  podem ficar levemente diferentes do esperado.
- O parser cobre o formato do Advanced Output usado pelo app antigo
  (`ScreenSetup → screens → Screen → layers → Slice`). Se uma versão do Arena
  mudar o schema, use `--debug` para diagnosticar.
- O produto comercial Chaser é fechado; este projeto reimplementa as ideias com
  código próprio (BSD-3-Clause), sem copiar código do app GPL antigo.
