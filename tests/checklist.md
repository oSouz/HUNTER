# Checklist manual — RGB Split Glitch no Resolume Arena

Execute após copiar o DLL para `Documents\Resolume Arena\Extra Effects\` e
reiniciar o Arena. Marque cada item.

## Carregamento
- [ ] O efeito aparece em **Effects** com o nome **RGB Split Glitch**.
- [ ] Aplica em um clip e a imagem é processada (sem tela preta).
- [ ] O log do Arena não mostra erro de shader.
- [ ] Adicionar/remover o efeito várias vezes não trava.

## Parâmetros
- [ ] Os 11 controles aparecem com os ranges corretos.
- [ ] `SplitAmount` move os canais; `Angle` gira a direção no modo Uniform.
- [ ] `Mode = Radial` usa `CenterX/CenterY` como centro.
- [ ] `Glitch` e `Blocks` produzem faixas horizontais deslocadas.
- [ ] `Scanlines` e `Noise` são visíveis e proporcionais.
- [ ] `Speed = 0` congela a animação do glitch.
- [ ] `Mix = 0` retorna exatamente a imagem original.

## Integração
- [ ] MIDI/OSC mapeia cada parâmetro.
- [ ] Salvar um preset e recarregar restaura todos os valores.
- [ ] Undo/redo do Arena não deixa o efeito em estado inválido.
- [ ] O efeito funciona em uma camada com alpha (sem halo branco).
- [ ] Duas ou três instâncias simultâneas funcionam.

## Resolução e performance
- [ ] 1920×1080 a 60 fps sem queda perceptível.
- [ ] 3840×2160 sem erro e com custo aceitável.
- [ ] Composição em retrato (ex.: 1080×1920).
- [ ] Mudar a resolução da composição ao vivo não quebra o efeito.
- [ ] Após remover o efeito, outros clips continuam renderizando normal
      (estado GL restaurado).

## Encerramento
- [ ] Fechar o Arena com o efeito ativo não trava.
- [ ] Reabrir o Arena e o projeto salvo mantém o efeito e os valores.
