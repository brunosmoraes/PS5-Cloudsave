## CloudSave 0.2.0 Beta 5 · Ícone em Mídia e código na TV

A beta 5 separa o serviço de backup da instalação do ícone. Se o instalador falhar, o painel continua disponível. O ícone abre uma página local com o QR, o código em três blocos e a opção **Configurar nesta tela**.

### Primeira instalação

1. Encerre qualquer versão anterior do serviço. Execute [CloudSave.elf](https://github.com/brunosmoraes/PS5-Cloudsave/releases/download/v0.2.0-beta.5/CloudSave.elf) no PS5 e confira se `http://IP-DO-PS5:7079/health` mostra `READY`.
2. Se o ícone já estiver instalado, abra **Mídia → CloudSave**. Caso contrário, execute uma vez [CloudSaveMedia.elf](https://github.com/brunosmoraes/PS5-Cloudsave/releases/download/v0.2.0-beta.5/CloudSaveMedia.elf), que solicita o registro individual do título.
3. Se ocorrer o erro 111, veja a opção para firmware 14.42 abaixo.
4. No console, abra **Mídia → CloudSave** e escolha configurar pelo controle ou pelo celular. Pelo celular também é possível acessar `http://IP-DO-PS5:7079/` e solicitar outra notificação. Use uma rede de confiança. Não compartilhe o código nem o QR.

### Firmware 14.42 e erro 111

No console de teste, o sistema não ofereceu a função de registro individual. O instalador opcional [CloudSaveMediaRescan.elf](https://github.com/brunosmoraes/PS5-Cloudsave/releases/download/v0.2.0-beta.5/CloudSaveMediaRescan.elf) solicita o registro geral do sistema na ausência dessa função. **Isso também pode registrar outros aplicativos pendentes.** Execute uma vez apenas se aceitar esse efeito. Aguarde o fim da operação antes de consultar o menu Mídia.

### O que foi verificado

No firmware 14.42, o serviço de teste respondeu na porta 7079 e o sistema confirmou o cadastro do aplicativo CloudSave com o ícone esperado. A versão publicada passa a mostrar o último resultado do instalador no diagnóstico e, após o registro, orienta a abrir Mídia. As telas e a leitura dos QR codes foram testadas localmente nos três idiomas. Os envios a contas reais e o fechamento de jogos ainda requerem validação. Preserve uma cópia independente dos saves.

Após reiniciar o PS5, carregue apenas **CloudSave.elf**. O ícone abre a interface do serviço em execução. **CloudSaveCheck.elf** é apenas um teste opcional de notificação. Confira os arquivos pelo SHA-256 em **SHA256SUMS**.

[Português](https://github.com/brunosmoraes/PS5-Cloudsave/blob/v0.2.0-beta.5/README.md) · [English](https://github.com/brunosmoraes/PS5-Cloudsave/blob/v0.2.0-beta.5/docs/EN.md) · [Español](https://github.com/brunosmoraes/PS5-Cloudsave/blob/v0.2.0-beta.5/docs/ES.md)
