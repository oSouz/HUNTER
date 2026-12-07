# Checklist manual — Slice Suite

Pré-requisitos:

- Resolume Arena/Avenue 7.3.1+
- Os nove DLLs em `Documents\Resolume Arena\Extra Effects\`
- `chaser.xml` gerado pelo `ChaserGen.exe` ou `sHunter.exe`
- Um composition com pelo menos 4 slices no Advanced Output

## Instalação

- [ ] Os nove plugins aparecem na lista de efeitos/fontes/mixers após reiniciar
- [ ] Nenhum deles aparece como "failed to load"
- [ ] Os nomes e IDs batem com `docs/slice-suite.md`

## Slice Mask (`MSK1`)

- [ ] Em uma camada, adicionar duas fontes e o Mask como mixer
- [ ] `Slice` 0 aplica a máscara em todos; `1` aplica só no primeiro slice
- [ ] `Opacity` 0 mostra só a camada de baixo; 1 mostra a de cima dentro dos slices
- [ ] `Invert` troca dentro/fora
- [ ] Sem `chaser.xml`, o mixer vira um crossfade simples (não trava)

## Slice Sampler (`SMP1`)

- [ ] Cada slice fica preenchido com uma cor sólida
- [ ] `Sample Mode` Center/Average/Blend muda a cor
- [ ] `Color Mode` Luminance deixa os slices em tons de cinza
- [ ] `View` Stage mostra a imagem original fora dos slices

## Slice Outliner (`OUT1`)

- [ ] Contornos aparecem exatamente nas bordas dos slices
- [ ] `Mode` Filled preenche os slices
- [ ] `Width`/`Feather` mudam a espessura/suavidade
- [ ] `Animate`/`Phase`/`Fan` fazem o pulso percorrer os slices
- [ ] `Count` limita quantos slices acendem
- [ ] `Background` fica preto por padrão

## Slice Wiper (`WPR1`)

- [ ] `Mode` Auto anima o wipe sozinho
- [ ] `Next` avança no modo Manual
- [ ] `Flip Direction` troca horizontal/vertical
- [ ] `Odd/Even` e `Swap Directions` alternam os slices
- [ ] `Step` pode ser animado por BPM/MIDI

## Slice Bumper (`BMP1`)

- [ ] `Next`/`Previous` trocam de passo com crossfade
- [ ] `Blast` avança com flash
- [ ] `Fade Speed` e `Blast Speed` alteram a velocidade
- [ ] `Auto Reset` volta ao passo 0 após `Reset Delay`

## Slice Random (`RND1`)

- [ ] `Mode` Auto sorteia slices periodicamente
- [ ] `Next` sorteia no modo Manual
- [ ] `Max Slices` limita quantos slices acendem
- [ ] `Echoes` deixa rastro dos sorteios anteriores
- [ ] `Fade Speed` controla o crossfade

## Slice Tiler (`TLR1`)

- [ ] Os tiles aparecem somente dentro dos slices
- [ ] `TileSize` muda a densidade
- [ ] `Shape` Square/Circle e `Radius`/`Softness` mudam a forma
- [ ] `Mode` Rainbow/Minimal/Texture/Matrix muda a paleta
- [ ] `Mirror Slice X/Y` espelham o conteúdo
- [ ] `Grid Size`/`Grid Color` desenham a grade

## Slice Delayer (`DLY1`)

- [ ] `Delay` 0 mostra o frame atual; valores maiores atrasam
- [ ] `Set Delay In` Frames/Seconds/Beats muda a unidade
- [ ] `Reverse` inverte a leitura do buffer
- [ ] `Quality` reduz a resolução do histórico sem quebrar
- [ ] `Auto Reset` limpa o buffer periodicamente
- [ ] O uso de memória fica estável ao alternar `Max Frames`

## Slice Lightning (`LTN1`)

- [ ] O raio aparece e anima sozinho
- [ ] `Strike` dispara um novo raio
- [ ] `Forkiness`/`Fork Depth`/`Fork Angle` mudam os ramos
- [ ] `Jaggedness`/`Detail` mudam o formato
- [ ] `Thickness`/`Glow` mudam o núcleo/brilho
- [ ] `Red`/`Green`/`Blue` mudam a cor
- [ ] `Odd/Even` e `Swap Directions` alternam os raios

## Robustez

- [ ] `Slice` 0 mostra todos; `1..N` mostra só o slice escolhido
- [ ] O display do `Slice` mostra o nome do slice, não só o número
- [ ] No sHUNTER, o chip **Meus slices** monta a ordem pelos cliques no canvas
- [ ] Renomear/remover o `chaser.xml` não trava nenhum plugin
- [ ] Recriar o `chaser.xml` é detectado em até ~1 segundo
- [ ] Todos os plugins restauram o estado GL (sem vazamento visível)
- [ ] Alternar presets não deixa parâmetros "presos"
- [ ] A saída continua correta em 4K (o mapa de slices é limitado a 2048 px)
