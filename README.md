# Sentinel

Simulador de comunicação entre quatro aparelhos virtuais. A tela de 240 × 320 usa LVGL 9.4 e SDL2. Os quatro participantes vivem no mesmo processo. Use uma janela por vez. O histórico é compartilhado em disco e as janelas não sincronizam os controles em tempo real.

## Executar no Ubuntu ou WSLg

Use CMake 3.22 ou superior e SQLite 3.38 ou superior. A primeira configuração baixa o LVGL e requer internet. O ESP-IDF é dispensável para o simulador.

```bash
sudo apt install build-essential git cmake ninja-build libsdl2-dev fonts-dejavu-core libsqlite3-dev python3
./tools/test.sh
./tools/run.sh
```

## Navegação

As setas horizontais alternam entre Equipe, Chat, Mapa, Alertas e Ajustes. As verticais selecionam itens. Enter confirma, Backspace volta e Esc fecha a janela quando a navegação está no nível principal. Fora do editor, Tab troca de participante, L alterna o link e 1, 2 ou 3 muda a escala.

- **Equipe** registra um check-in no grupo.
- **Chat** abre a lista do grupo e dos três contatos. Cada linha mostra o total sem leitura. Um ponto âmbar na aba sinaliza novidades.
- **Mapa** informa que não há posição disponível. Não há fonte de GPS no simulador.
- **Alertas** lista as pendências e o estado dos participantes. Enter seleciona a primeira conversa com mensagens não lidas, se houver.
- **Ajustes** permite trocar o aparelho ativo ou ligar e desligar seu link pelos botões.

## Enviar e ler

1. Em CORVO, pressione → para abrir Chat. Selecione Grupo ou um contato com ↑ e ↓. Enter abre a conversa.
2. Pressione Enter em Escrever. Confira o destinatário na parte superior. Digite pelo PC e envie com Ctrl+Enter. O limite é de 120 bytes em UTF-8, com letras latinas do português, números e pontuação simples.
3. No teclado virtual, use as quatro setas e Enter para selecionar as teclas. A última linha alterna o alfabeto, insere espaço, apaga, abre frases rápidas ou envia. Frases insere o texto para revisão antes do envio.
4. Esc volta sem enviar. Cada conversa preserva seu rascunho em memória para o participante ativo até fechar a janela. Backspace apaga o último caractere no editor.
5. Depois de enviar para ALFA, pressione Tab para assumir ALFA e abra CORVO na lista. A mensagem não aparece no grupo ou em outros aparelhos.

Na conversa, as mensagens próprias ficam à direita. ↑ seleciona mensagens antigas, ↓ avança até Escrever. Enter abre os detalhes da mensagem selecionada. Use Backspace para retornar. As setas horizontais também voltam um nível fora do teclado.

## Histórico e recibos

A fração ao lado de EU mostra leituras confirmadas sobre entregas. As prévias exibem até 44 caracteres. Para textos maiores, a leitura só é registrada ao abrir os detalhes. A leitura indica exibição, sem garantia de que a pessoa leu o conteúdo.

- **Sem entrega** indica que o participante estava desconectado no envio. Não há retransmissão.
- **Entregue** indica que a mensagem chegou ao destinatário e ainda não houve confirmação de leitura.
- **Lida** inclui o horário local da primeira exibição completa. Se o leitor estava desconectado, a confirmação é publicada na reconexão.

Os envios diretos têm histórico e recibos exclusivos dos dois participantes na interface. Não há criptografia nem autenticação entre aparelhos. Quem acessa o PC pode trocar de participante ou ler o banco local. Use dados de teste.

O histórico fica em SQLite, sem descarte por quantidade, em `$XDG_DATA_HOME/Sentinel/Simulator/history.sqlite3` ou, por padrão, `~/.local/share/Sentinel/Simulator/history.sqlite3`. Mensagens de versões anteriores permanecem no grupo. Os testes usam bancos isolados. A presença e a conexão são estados da sessão. Ao iniciar, os quatro participantes voltam conectados.

O simulador não transmite por rádio. A integração com o SDK do HighBoy e a validação no aparelho continuam pendentes.

## Identidade visual

O rosto frontal do corvo é a assinatura visual de CORVO. A abertura dura 4,1 segundos. As ondas atravessam a serra, o rosto se forma, os olhos vermelhos se abrem e surge o nome Sentinel. A barra indica a duração da animação.

Use B para rever a abertura sem perder a sessão. Enter ou espaço pula a animação. Esc encerra o simulador.

O desenho em [assets/corvo.px](assets/corvo.px) representa o rosto simétrico do corvo em 36 × 27 pixels. Após editar, execute `python3 tools/brand.py` para atualizar o [emblema vetorial](assets/sentinel.svg) e a matriz usada pelo LVGL. As cores estão em `tools/brand.py`.

Para exportar os quadros da abertura a 20 fps, crie o diretório `build/frames` e execute `SENTINEL_PREVIEW="$PWD/build/frames" ./tools/test.sh`. O simulador desenha a cena em tempo real e dispensa os arquivos de prévia.

## Painel Equipe

O cabeçalho identifica o aparelho ativo. Online inclui o aparelho ativo quando conectado. Check-ins conta os participantes conectados que confirmaram presença. Pendentes conta apenas os participantes conectados que ainda não fizeram check-in. Os quatro segmentos seguem a ordem da lista. Verde indica presença confirmada, âmbar indica pendência e cinza indica ausência de link. Os avisos de entrega ficam visíveis por 1,6 segundo. A lista reflete o estado global da simulação, inclusive ao desligar o link local. L alterna o link do aparelho selecionado. O simulador não mede intensidade de sinal nem recebe dados de GPS.
