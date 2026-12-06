# Plugins FFGL para Resolume Arena

Dois efeitos FFGL 2.x para **Resolume Arena/Avenue 7** (Windows x64):

| Plugin | ID | O que faz |
|---|---|---|
| **RGB Split Glitch** | `GLT1` | Separa os canais RGB, adiciona glitch por linha, scanlines e granulado |
| **Slice Chaser** | `CHR1` | Faz chases usando os slices reais do Advanced Output |

```
API          : FFGL 2.1 (SDK 2.2)
Plataforma   : Windows x64
Alvo         : Resolume Arena/Avenue 7.3.1+
Validado com : harness OpenGL próprio (NVIDIA RTX 2060, GL 4.6)
```

## Slice Chaser (`CHR1`)

O **Slice Chaser** lê o Advanced Output do Resolume, transforma cada slice em um
elemento de chase e anima os passos pelo parâmetro `Step` (BPM Sync, Timeline,
FFT ou MIDI). Não é uma grade genérica: usa os polígonos reais dos slices.

```powershell
.\scripts\build.ps1 -Plugin Chaser      # compila DLL + Studio + CLI + testes
.\scripts\install.ps1 -Plugin Chaser    # copia o DLL para o Resolume
.\dist\Release\ChaserStudio.exe         # app com interface gráfica
.\dist\Release\ChaserGen.exe --all-modes
```

O gerador grava `%USERPROFILE%\Documents\SliceChaser\chaser.xml`; o plugin lê
esse arquivo e recarrega quando ele muda (ou pelo trigger `Reload`).

### Slice Chaser Studio

`ChaserStudio.exe` é a interface gráfica do gerador (Win32 + Direct2D, sem
dependências externas). Ela carrega o Advanced Output, mostra os slices reais,
permite alternar entre as sequências, arrastar o `Step` e pré-visualizar cada
passo antes de gerar o `chaser.xml`.

![Slice Chaser Studio](docs/studio.png)

- **Detectar** procura o preset ativo do Resolume automaticamente.
- **Escolher arquivo** ou arrastar um `.xml` para a janela também funciona.
- **Grade** aceita `auto`, um número (`4` = 4×4) ou `3x2`.
- **Todas** gera as 6 sequências (Rows, Cols, Diag, Mirror, Shuffle, Fill) no
  mesmo arquivo; **Manual** permite digitar os IDs dos slices.
- O caminho de saída fica em `%APPDATA%\SliceChaser\studio.ini` e pode ser
  trocado pelo botão **Alterar**.

O CLI continua disponível para scripts e automação; os dois compartilham o
mesmo código em `src/ChaserCommon/ChaserBuild`.

- Documentação: [docs/chaser.md](docs/chaser.md)
- Checklist manual: [tests/checklist-chaser.md](tests/checklist-chaser.md)

## RGB Split Glitch (`GLT1`)

Efeito FFGL 2.x que separa os canais RGB, adiciona deslocamento de blocos por
linha, scanlines e granulado.

```
ID do plugin : GLT1
Tipo         : Efeito (FF_EFFECT)
```

## Instalação

1. Copie `RGBSplitGlitch.dll` para:

   ```
   %USERPROFILE%\Documents\Resolume Arena\Extra Effects\
   ```

   (em versões mais antigas do SDK o caminho é `Documents\Resolume\Extra Effects\`;
   o script `scripts/install.ps1` cobre os dois.)

2. Reinicie o Resolume. O efeito aparece em **Effects → RGB Split Glitch**.

O Resolume só carrega plugins novos/recolocados ao iniciar, então reinicie após
copiar o DLL.

## Build

Pré-requisitos:

- Visual Studio 2022 com workload **Desktop development with C++**
- Windows SDK 10.0.26100 (ou ajuste `WindowsTargetPlatformVersion` no `.vcxproj`)
- Nenhuma dependência externa: o SDK FFGL já está em `ffgl-sdk/`

Pelo Visual Studio:

```
build/RGBSplitGlitch.sln   →   configuração Release | x64   →   Build
build/Chaser.sln           →   compila Chaser.dll + ChaserGen.exe + ChaserStudio.exe
```

Ou por linha de comando (compila, roda o harness de testes e mostra o resultado):

```powershell
.\scripts\build.ps1                     # RGBSplitGlitch
.\scripts\build.ps1 -Plugin Chaser      # Slice Chaser + Studio + ChaserGen
.\scripts\build.ps1 -All                # os dois
```

Saída: `dist\Release\RGBSplitGlitch.dll`, `dist\Release\Chaser.dll`,
`dist\Release\ChaserGen.exe` e `dist\Release\ChaserStudio.exe`
(+ `.pdb` para depuração).

### Depurar dentro do Arena

1. Compile `Debug | x64`.
2. Abra o Resolume Arena.
3. No Visual Studio: **Debug → Attach to Process → Arena.exe**.
4. Os breakpoints em `RGBSplitGlitch.cpp` funcionam; mensagens de shader aparecem
   no Output/DebugView.

## Parâmetros

| # | Nome | Tipo | Range | Default | Descrição |
|---|---|---|---|---|---|
| 0 | `SplitAmount` | inteiro | 0–100 | 8 | Deslocamento dos canais em pixels da saída |
| 1 | `Angle` | float | 0–360 | 0 | Direção do split no modo Uniform |
| 2 | `Mode` | opção | Uniform / Radial | Radial | Direção fixa ou a partir do centro |
| 3 | `CenterX` | float | 0–1 | 0.5 | Centro do modo Radial (X) |
| 4 | `CenterY` | float | 0–1 | 0.5 | Centro do modo Radial (Y) |
| 5 | `Glitch` | float | 0–1 | 0.15 | Intensidade/quantidade de linhas deslocadas |
| 6 | `Blocks` | inteiro | 1–64 | 16 | Número de faixas horizontais |
| 7 | `Scanlines` | float | 0–1 | 0.2 | Escurecimento em scanlines |
| 8 | `Noise` | float | 0–1 | 0.05 | Granulado |
| 9 | `Speed` | float | 0–10 | 1 | Velocidade da animação do glitch |
| 10 | `Mix` | float | 0–1 | 1 | Mistura entre original e efeito |

Todos os parâmetros são mapeáveis por MIDI/OSC e entram em presets automaticamente.

> O FFGL 2.2 não expõe *display names*; por isso os rótulos na interface são os
> identificadores acima (sem espaços). Atualizar o SDK para o branch `master`
> permite nomes amigáveis, mas exige Resolume 7.4+.

## Como funciona

- O base `ffglqs::Effect` entrega `i_uv` já multiplicado por `maxUV` (área de
  conteúdo da textura de entrada). O shader normaliza para 0–1, aplica o efeito e
  multiplica por `maxUV` de novo antes de amostrar.
- **Split:** `R` é amostrado em `uv + dir*offset`, `G` no centro e `B` em
  `uv - dir*offset`. O offset é convertido de pixels para UV usando a resolução
  de saída.
- **Glitch:** `uv.y` é quantizado em `Blocks` faixas; um hash por faixa/tempo
  decide quais linhas deslocam e quanto.
- **Alpha:** a entrada é pré-multiplicada. O shader desfaz a pré-multiplicação,
  combina os canais em cor reta e reaplica o alpha do centro na saída.
- **Estado GL:** todos os binds usam os helpers `ffglex::Scoped*`, que restauram
  textura, sampler, shader e FBO ao final de cada frame.

## Estrutura do projeto

```
├─ src/RGBSplitGlitch/        efeito RGB Split Glitch
├─ src/Chaser/                plugin Slice Chaser
├─ src/ChaserCommon/          parser XML, modelo de slices, build e leitura do Advanced Output
├─ tools/ChaserGen/           CLI que gera o chaser.xml
├─ tools/ChaserStudio/        app Windows (Direct2D) do gerador
├─ build/                     projetos e solution do Visual Studio
├─ tests/harness/             host FFGL mínimo: valida shader e pixels
├─ tests/chaser-fixtures/     Advanced Output e chaser.xml sintéticos
├─ scripts/build.ps1          build + testes (-Plugin / -All)
├─ scripts/install.ps1        copia o DLL para a pasta do Resolume
├─ docs/chaser.md             manual do Slice Chaser
├─ tests/checklist.md         checklist manual do RGB Split Glitch
├─ tests/checklist-chaser.md  checklist manual do Slice Chaser
├─ ffgl-sdk/                  FFGL SDK 2.2 (vendorizado)
└─ dist/                      artefatos de build
```

## Testes automatizados

`tests/harness` cria uma janela oculta com contexto OpenGL real, carrega o DLL,
chama `plugMain`, instancia o plugin (compilando o shader) e renderiza frames
conferindo os pixels:

| Teste | Verifica |
|---|---|
| 1 — identidade | com split/glitch/scanlines/noise em 0, saída == entrada (delta 0) |
| 1b — alpha | ida e volta da pré-multiplicação com alpha variável |
| 1c — estado GL | programa, textura, unidade ativa e blend restaurados |
| 2 — split | R deslocado +10 px, G intacto, B deslocado −10 px |
| 3 — glitch | linhas realmente se deslocam quando `Glitch` sobe |

```powershell
.\scripts\build.ps1      # já roda o harness ao final
```

## Limitações conhecidas

- Efeito procedural, sem buffer de histórico (não há feedback/rastro).
- `SplitAmount` é relativo à resolução de saída: o mesmo valor parece menor em 4K.
- Não implementa suporte a textura *top-left*; o host faz o flip (comportamento
  padrão do Resolume).
- Testado em GPU NVIDIA; o shader é GLSL 410 core e deve rodar em AMD/Intel.

## Licença

BSD-3-Clause — veja `LICENSE`. O FFGL SDK em `ffgl-sdk/` mantém sua própria
licença BSD-3-Clause.
