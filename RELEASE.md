## CloudSave 0.2.0 Beta 2 · Inicialização e diagnóstico

Esta versão trata falhas que podiam impedir o acesso à porta 7079. A causa exata observada no PS5 ainda não foi confirmada em hardware.

1. Feche os jogos. Se a beta anterior estiver ativa, encerre-a antes do teste. Não apague a pasta de dados.
2. Carregue o novo **CloudSave.elf**. Procure a notificação **CloudSave beta 2**.
3. No celular, conectado à mesma rede do console, abra `http://IP-DO-PS5:7079/health`. Se aparecer `READY`, abra `http://IP-DO-PS5:7079` e use o código da notificação.
4. Se a conexão for recusada, confira `/data/CloudSave/startup.log`. Informe somente a etapa e o número do erro ou se o arquivo não existe. Não compartilhe o código da notificação, o QR ou o arquivo de estado.

### Alterações

- O servidor começa a escutar antes de consultar os perfis e não depende de uma interface de rede específica. O acesso fica restrito a endereços privados, locais ou de loopback.
- A geração do código e o TLS usam a fonte de aleatoriedade do sistema com validação do tamanho da resposta. A dependência de libSceRandom foi removida.
- O painel mantém diagnósticos básicos em caso de falha de armazenamento, leitura da configuração ou criação das tarefas. Se a geração do código falhar, os dados privados ficam bloqueados.
- A tentativa de abrir o QR no navegador do console não bloqueia o atendimento HTTP.

### Validação

O servidor foi testado por HTTP local com a porta ocupada, cabeçalhos de origem inválidos, configuração corrompida e falhas simuladas de inicialização. A execução no PS5 e os envios a contas reais ainda precisam de validação. Preserve uma cópia independente dos saves.

[Guia em português](https://github.com/brunosmoraes/PS5-Cloudsave/blob/v0.2.0-beta.2/README.md) · [English](https://github.com/brunosmoraes/PS5-Cloudsave/blob/v0.2.0-beta.2/docs/EN.md) · [Español](https://github.com/brunosmoraes/PS5-Cloudsave/blob/v0.2.0-beta.2/docs/ES.md)
