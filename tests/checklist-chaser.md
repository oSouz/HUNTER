# Checklist manual — Slice Chaser no Resolume Arena

Execute depois de instalar `Chaser.dll` e gerar o `chaser.xml`.

## Preparação

- [ ] O Advanced Output tem slices com `uniqueId` e Input Map sem sobreposição.
- [ ] `ChaserGen.exe --all-modes --debug` lista os slices esperados.
- [ ] O XML foi gravado em `Documents\SliceChaser\chaser.xml`.
- [ ] O plugin aparece em **Effects** como **Slice Chaser**.

## sHUNTER (GUI)

- [ ] `sHunter.exe` abre com o tema escuro e sem dependências externas.
- [ ] A barra superior mostra `sHUNTER`, o wordmark SOUZ, slices, resolução,
      nome do XML, status e versão.
- [ ] **Detectar** encontra o preset ativo do Resolume.
- [ ] Arrastar um `.xml` para a janela carrega os slices.
- [ ] O menu lateral alterna entre Origem, Sequências, Saída e Log.
- [ ] Os chips de sequência alternam o canvas; **Todas** mostra as 6 abas.
- [ ] O chip **Meus slices** monta a ordem clicando nos slices do canvas (cada clique
      vira um passo, com o número da ordem no slice).
- [ ] Clicar de novo no mesmo slice remove o passo; **Limpar** apaga a seleção.
- [ ] A sequência Meus slices sobrevive a fechar e reabrir o sHUNTER.
- [ ] O canvas desenha os polígonos reais e destaca o passo certo em laranja.
- [ ] O transporte toca/pausa (`Espaço`), avança/volta (`←`/`→`) e troca de
      sequência.
- [ ] Clicar num botão de passo ou arrastar o slider fino seleciona o passo.
- [ ] O rodapé do menu lateral mostra o wordmark SOUZ e a versão.
- [ ] **Inverter Y** muda a orientação do canvas e do XML.
- [ ] **Alterar** troca o caminho de saída e **Abrir pasta** abre o Explorer.
- [ ] **Gerar chaser.xml** grava o arquivo no caminho escolhido.
- [ ] O log mostra slices, resolução, passos e erros em cores distintas.
- [ ] Fechar e reabrir mantém o caminho, modo, grade, flip e painel ativo.

## Carregamento e máscara

- [ ] Aplicar o efeito em um clip mostra o conteúdo apenas dentro dos slices.
- [ ] Fora dos slices, a saída é preta (`Outside = Black`).
- [ ] `Outside = Transparent` deixa o alpha 0 fora dos slices.
- [ ] Um slice com máscara poligonal (não retangular) é recortado corretamente.
- [ ] O topo e a base da tela correspondem ao topo e à base do Input Map
      (sem flip vertical).

## Step e sequências

- [ ] `Sequence = 0` usa a primeira sequência do XML.
- [ ] Animar `Step` com **BPM Sync** troca os slices no tempo.
- [ ] Animar `Step` com **Timeline** percorre todos os passos.
- [ ] `Step` no fim (1.0) mostra o último passo, não um passo vazio.
- [ ] Um passo vazio no XML apaga a tela (blackout).
- [ ] `Sequence` mostra o nome correto no display do Resolume.
- [ ] `Slice = 0` mostra todos os slices da sequência.
- [ ] `Slice = 1..N` mostra só aquele slice; o display mostra o nome dele.
- [ ] Duas instâncias com `Slice` diferentes no mesmo XML não se atrapalham.

## Scaling

- [ ] `Mask` recorta sem mover o conteúdo.
- [ ] `Fill` mantém o aspect e corta o excesso no slice.
- [ ] `Stretch` preenche o slice deformando o conteúdo.
- [ ] Slice largo (ex.: 2:1) e slice alto (ex.: 1:2) se comportam como esperado.

## Fade e echoes

- [ ] `Sustain = 1`, `Release = 0` corta seco entre passos.
- [ ] `Sustain = 0.2`, `Release = 0.8` faz fade visível.
- [ ] `Echoes = 2` mantém o passo anterior visível durante o atual.
- [ ] `Echoes = 8` não deixa lixo visual nem opacidade negativa.

## Reload e integração

- [ ] Salvar um novo Advanced Output, rodar o gerador e clicar `Reload`
      atualiza os slices sem reiniciar o Arena.
- [ ] `SLICECHASER_XML` apontando para outro arquivo é respeitado.
- [ ] MIDI/OSC mapeia `Step`, `Sequence` e `Reload`.
- [ ] Salvar um preset e recarregar restaura os valores.
- [ ] Duas instâncias com sequências diferentes funcionam ao mesmo tempo.
- [ ] Remover o efeito não deixa outros clips pretos (estado GL restaurado).

## Resolução e performance

- [ ] 1920×1080 a 60 fps.
- [ ] 3840×2160 sem erro de textura.
- [ ] Composição em retrato (1080×1920).
- [ ] Stage com 100+ slices carrega em tempo aceitável.
- [ ] Trocar a resolução da composição ao vivo não quebra o mapa de slices.

## Encerramento

- [ ] Fechar o Arena com o efeito ativo não trava.
- [ ] Reabrir o projeto salvo mantém o efeito, a sequência e os valores.
