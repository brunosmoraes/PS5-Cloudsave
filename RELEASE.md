## CloudSave 0.2.0 Beta 6 · Google Drive e OneDrive

**Já tem o ícone em Mídia?** Encerre a versão anterior do serviço e execute apenas [CloudSave.elf](https://github.com/brunosmoraes/PS5-Cloudsave/releases/download/v0.2.0-beta.6/CloudSave.elf). Abra **Mídia → CloudSave**. Preserve a pasta de dados e use o novo código exibido na TV.

### Antes de vincular

1. Abra **Ajustes → Testar conexão**. O PS5 verifica o login e o acesso ao serviço de arquivos de cada provedor sem usar as credenciais da conta.
2. Se o resultado for `0.0.0.0`, confira os filtros de DNS da rede para os domínios indicados. O app não altera o DNS.
3. **Salvar** valida o formato e grava os dados no console. **Gerar código** inicia a autorização. O painel passa a informar falhas de rede, gravação, permissões e autorização, inclusive depois de exibir o QR.
4. Para corrigir os dados durante uma tentativa, use **Cancelar vínculo pendente**. Quando o vínculo terminar, ative o envio no perfil.

O painel usa HTTP local. Prefira configurar diretamente no PS5 ou em uma rede privada de confiança. Não compartilhe credenciais, códigos ou QR.

### Primeira instalação

1. Encerre qualquer versão anterior do serviço. Execute [CloudSave.elf](https://github.com/brunosmoraes/PS5-Cloudsave/releases/download/v0.2.0-beta.6/CloudSave.elf) no PS5 e confira se `http://IP-DO-PS5:7079/health` mostra `READY`.
2. Se o ícone já estiver instalado, abra **Mídia → CloudSave**. Caso contrário, execute uma vez [CloudSaveMedia.elf](https://github.com/brunosmoraes/PS5-Cloudsave/releases/download/v0.2.0-beta.6/CloudSaveMedia.elf), que solicita o registro individual do título.
3. Se ocorrer o erro 111, veja a opção para firmware 14.42 abaixo.
4. No console, abra **Mídia → CloudSave** e escolha configurar pelo controle ou pelo celular. Pelo celular também é possível acessar `http://IP-DO-PS5:7079/` e solicitar outra notificação. Use uma rede de confiança. Não compartilhe o código nem o QR.

### Firmware 14.42 e erro 111

No console de teste, o sistema não ofereceu a função de registro individual. O instalador opcional [CloudSaveMediaRescan.elf](https://github.com/brunosmoraes/PS5-Cloudsave/releases/download/v0.2.0-beta.6/CloudSaveMediaRescan.elf) solicita o registro geral do sistema na ausência dessa função. **Isso também pode registrar outros aplicativos pendentes.** Execute uma vez apenas se aceitar esse efeito. Aguarde o fim da operação antes de consultar o menu Mídia.

### O que foi verificado

A beta 5 exibiu o ícone e a página com QR em um PS5 14.42. Na beta 6, testamos separadamente no console o diagnóstico de conexão sem credenciais. Os testes locais cobriram as telas em três idiomas, autorização, recusa, cancelamento, nova tentativa, gravação e envio simulado. O vínculo com contas reais, o fechamento de jogos e o envio de saves no PS5 ainda precisam de validação. Preserve uma cópia independente dos saves.

Após reiniciar o PS5, carregue apenas **CloudSave.elf**. O ícone abre a interface do serviço em execução. **CloudSaveCheck.elf** é apenas um teste opcional de notificação. Confira os arquivos pelo SHA-256 em **SHA256SUMS**.

[Português](https://github.com/brunosmoraes/PS5-Cloudsave/blob/v0.2.0-beta.6/README.md) · [English](https://github.com/brunosmoraes/PS5-Cloudsave/blob/v0.2.0-beta.6/docs/EN.md) · [Español](https://github.com/brunosmoraes/PS5-Cloudsave/blob/v0.2.0-beta.6/docs/ES.md)
