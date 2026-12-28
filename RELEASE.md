## CloudSave 0.2.0 Beta 3 · PS5 14.42

A beta 3 usa a [revisão do SDK que adicionou suporte ao firmware 14.42](https://github.com/ps5-payload-dev/sdk/commit/dfcd88c5b30c6afd60a8ee771e46fef23e6a6aa0). Simplificamos a inicialização do cliente e antecipamos a primeira notificação para antes do acesso à pasta de dados. A causa da falha da beta 2 ainda precisa de confirmação no console.

### Como testar a abertura da porta 7079

1. Feche os jogos e qualquer versão anterior do CloudSave. Mantenha a pasta de dados e ative as notificações.
2. Execute [CloudSaveCheck.elf](https://github.com/brunosmoraes/PS5-Cloudsave/releases/download/v0.2.0-beta.3/CloudSaveCheck.elf). Esse teste opcional deve mostrar `CloudSave Check 3 OK` e encerrar. Ele não abre portas nem acessa saves.
3. Execute o aplicativo [CloudSave.elf](https://github.com/brunosmoraes/PS5-Cloudsave/releases/download/v0.2.0-beta.3/CloudSave.elf). A primeira notificação esperada é `CloudSave beta 3 - Starting / Iniciando`.
4. No celular conectado à mesma rede, abra `http://IP-DO-PS5:7079/health`. Se aparecer `READY`, acesse `http://IP-DO-PS5:7079/` e digite o código de 12 caracteres da segunda notificação.
5. Em caso de falha, informe quais notificações apareceram e a última etapa de `/data/CloudSave/startup.log`, se existir. Mantenha privados os códigos, o QR, a URL de pareamento e o arquivo de estado.

O ZIP **PS5** inclui os dois ELFs. O ZIP **Fontes** contém o código e os testes. O arquivo **SHA256SUMS** permite conferir os quatro downloads.

### Validação

A estrutura dos dois executáveis foi verificada. Os testes locais passaram para HTTP, falhas de inicialização, idiomas, QR, criação de ZIPs e envio simulado aos dois provedores. O teste de notificação só confirma que o programa de diagnóstico executou. O cliente completo em hardware e os envios a contas reais ainda precisam de validação. Preserve uma cópia independente dos saves.

[Guia em português](https://github.com/brunosmoraes/PS5-Cloudsave/blob/v0.2.0-beta.3/README.md) · [English](https://github.com/brunosmoraes/PS5-Cloudsave/blob/v0.2.0-beta.3/docs/EN.md) · [Español](https://github.com/brunosmoraes/PS5-Cloudsave/blob/v0.2.0-beta.3/docs/ES.md)
