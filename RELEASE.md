## CloudSave 0.2.0 Beta 4 · Mídia e pareamento na TV

**Comece com [CloudSave.elf](https://github.com/brunosmoraes/PS5-Cloudsave/releases/download/v0.2.0-beta.4/CloudSave.elf).** Este arquivo inicia o serviço e tenta registrar um ícone próprio na aba Mídia do PS5. A tela exibe o QR, o endereço e o código de acesso em três grupos de quatro caracteres.

1. Encerre a beta anterior e feche os jogos. Execute o novo CloudSave.elf. Não apague os dados.
2. Abra **Mídia → CloudSave**. Selecione **Configurar nesta tela** ou escaneie o QR com o celular na mesma rede.
3. Se perder a notificação ou não encontrar o ícone, abra `http://IP-DO-PS5:7079/` e toque em **Mostrar código no PS5**. O código aparece na TV. Espere 30 segundos entre pedidos.
4. Em `http://IP-DO-PS5:7079/health`, confira a versão `0.2.0-beta.4` e o campo `media`. O valor `REGISTERED` indica que o sistema aceitou o registro. `PRESENT` indica que os arquivos e o recibo da instalação anterior estão presentes. Se aparecer `ERROR`, anote o valor de `mediaError`.

O ícone abre a interface do serviço em execução. Depois de reiniciar o PS5, carregue o ELF novamente. A tela pode ser fechada durante o monitoramento.

### Outros arquivos

- **CloudSaveService.elf** inicia o serviço sem instalar o ícone. Use como alternativa se o principal não iniciar. Execute uma versão por vez.
- **CloudSaveCheck.elf** apenas mostra uma notificação de diagnóstico e encerra.
- O ZIP **PS5** inclui os três arquivos e os guias. **Fontes** inclui o código e os testes. Confira os downloads em **SHA256SUMS**.

### Validação

Passaram os testes locais do servidor, das notificações simuladas, do registro simulado e dos QR codes em 720p e 1080p nos três idiomas. O registro e a abertura em Mídia no firmware 14.42 ainda precisam de confirmação no PS5, assim como os envios a contas reais. Mantenha uma cópia independente dos saves. Não compartilhe códigos, QR ou arquivos de estado.

[Português](https://github.com/brunosmoraes/PS5-Cloudsave/blob/v0.2.0-beta.4/README.md) · [English](https://github.com/brunosmoraes/PS5-Cloudsave/blob/v0.2.0-beta.4/docs/EN.md) · [Español](https://github.com/brunosmoraes/PS5-Cloudsave/blob/v0.2.0-beta.4/docs/ES.md)
