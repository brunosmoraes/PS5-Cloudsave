## Cliente independente para PS5

O console detecta o fechamento ou a troca de jogo, aguarda **5 segundos sem gravações** e prepara uma cópia do save alterado. O intervalo pode variar de 1 a 120 segundos. Cada perfil pode escolher Google Drive ou OneDrive. O painel funciona em português do Brasil, inglês e espanhol. Esta versão dispensa o Prospero Manager e o PC ligado.

**Primeiro teste**

1. Baixe `CloudSave.elf` ou o pacote `CloudSave-0.2.0-beta.1-PS5.zip`. Confira o SHA-256 em `SHA256SUMS`.
2. Com os jogos fechados, carregue o ELF no console. Escaneie o QR da TV ou abra `http://IP-DO-PS5:7079` e informe o código da notificação.
3. Selecione um perfil e faça o teste de cópia local com um jogo pequeno. Confira o ZIP em `/data/CloudSave/local`. Essa etapa não precisa de conta.
4. Para testar envios reais, registre o cliente OAuth do provedor, vincule a conta e ative o envio. As credenciais de aplicativo não acompanham a beta.

**Limitações conhecidas**

- O ELF foi compilado e verificado estaticamente. Fechamento, espera, reinício e upload foram testados com dados e respostas simulados. Ainda é necessário confirmar o funcionamento no firmware 14.42 e o envio real aos dois provedores.
- Se o sistema não informar com segurança qual jogo está aberto, a cópia fica em espera. Mantenha outra cópia dos seus saves. Não há restauração automática.
- O painel usa HTTP local. Use uma rede privada e não compartilhe códigos, credenciais ou o arquivo de estado. O envio aos provedores usa HTTPS.

[Guia em português](https://github.com/brunosmoraes/PS5-Cloudsave/blob/v0.2.0-beta.1/README.md) · [English](https://github.com/brunosmoraes/PS5-Cloudsave/blob/v0.2.0-beta.1/docs/EN.md) · [Español](https://github.com/brunosmoraes/PS5-Cloudsave/blob/v0.2.0-beta.1/docs/ES.md)
