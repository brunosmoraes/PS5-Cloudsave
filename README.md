# PS5 CloudSave

O CloudSave roda no PS5 e envia os backups do [Prospero Manager](https://github.com/notmaj0r/ProsperoMgr) para o **OneDrive pessoal de cada jogador**. A configuração é feita no navegador do celular ou do computador. Depois de configurar, você pode fechar a página e desligar o PC.

**[Baixar CloudSave.elf](https://github.com/brunosmoraes/PS5-Cloudsave/raw/refs/heads/main/dist/CloudSave.elf)** · [SHA-256](dist/SHA256SUMS) · [Primeiro acesso](#primeiro-acesso) · [Configurar o OneDrive](#configurar-o-onedrive) · [Compilar](native/README.md)

> [!WARNING]
> **Versão 0.1 experimental.** A leitura do inventário foi validada com um PS5 real. A execução do ELF no console, a recuperação após reinício e o envio real ao OneDrive ainda precisam de validação. Mantenha uma cópia independente dos seus saves.

![Painel do CloudSave com seleção de perfil, estado do OneDrive e últimos backups](docs/painel.png)

<details>
<summary>Ver a interface no celular e a tela de pareamento na TV</summary>

<p align="center">
  <img src="docs/acesso.png" width="36%" alt="Entrada pelo código de acesso no celular">
  <img src="docs/celular.png" width="36%" alt="Painel de um jogador no celular">
</p>

![Tela de pareamento com QR Code de demonstração](docs/tv.png)

As capturas usam perfis e códigos fictícios. Use o QR Code exibido no seu console.

</details>

## Como funciona

1. Ao fechar um jogo, o Prospero aguarda o fim das gravações e cria um ZIP local se o backup automático estiver ativo.
2. A cada minuto, o CloudSave procura novos ZIPs. Ele separa os arquivos por perfil e jogo, confere a integridade e calcula o SHA-256 do conteúdo. Se os dados forem iguais aos de uma versão já enviada, evita o reenvio.
3. Cada perfil ativado envia apenas seus próprios arquivos à pasta do aplicativo na conta vinculada. O histórico só registra sucesso quando o OneDrive confirma o nome, o tamanho e o identificador do arquivo.
4. Se a internet cair, o ZIP permanece na fila local. Quando os serviços voltam a funcionar, o CloudSave tenta enviar novamente.

Após um reinício, o serviço também compara as datas dos saves e dos backups. Para perfis com envio ativo e backup automático habilitado, ele tenta recuperar alterações posteriores ao vínculo que ficaram sem ZIP. Essa verificação aguarda o fechamento do jogo e depende do relógio do console.

## Primeiro acesso

Você precisa de um PS5 com suporte a homebrew, do Prospero Manager com a API de saves disponível e de um celular ou computador na mesma rede local.

| Serviço | Endereço | Uso |
| --- | --- | --- |
| Prospero Manager | `http://IP-DO-PS5:7070` | Inventário e backups locais |
| CloudSave | `http://IP-DO-PS5:7079` | Perfis, OneDrive e histórico |
| Pareamento | `http://IP-DO-PS5:7079/tv` | Mostrar o QR em uma sessão autorizada |

1. Com o Prospero ativo, carregue o [CloudSave.elf](https://github.com/brunosmoraes/PS5-Cloudsave/raw/refs/heads/main/dist/CloudSave.elf) pelo gerenciador de homebrew do console.
2. No primeiro uso, o CloudSave tenta abrir a tela de pareamento na TV. Escaneie o QR Code ou abra o endereço da notificação no celular e digite o código de 12 caracteres.
3. Confira os perfis. Em **Ajustes → Backup no Prospero**, confirme se deseja ativar a cópia local. Essa alteração vale para todos os jogadores e preserva os destinos e o tempo de espera do Prospero.
4. Teste com um jogo antes de vincular a nuvem. Altere um save, feche o jogo e aguarde o ZIP aparecer no histórico do Prospero.

Os dois serviços precisam estar em execução. A versão 0.1 não altera a inicialização do PS5. Depois de um reinício, carregue ambos novamente ou use a inicialização automática do seu gerenciador após testar a estabilidade.

## Configurar o OneDrive

### Registro do aplicativo

Esta versão não inclui um ID de aplicativo Microsoft. O responsável pela instalação ou distribuição faz o registro uma vez. Os jogadores vinculam suas contas separadamente.

1. No [Microsoft Entra](https://entra.microsoft.com/), crie um registro de aplicativo que aceite contas pessoais Microsoft.
2. Em **Autenticação**, habilite os [fluxos de cliente público](https://learn.microsoft.com/en-us/entra/identity-platform/scenario-desktop-app-registration) para permitir a entrada por código de dispositivo.
3. Adicione a permissão delegada `Files.ReadWrite.AppFolder` do Microsoft Graph. Ela limita o acesso à [pasta do aplicativo](https://learn.microsoft.com/en-us/graph/onedrive-sharepoint-appfolder). O CloudSave solicita também `offline_access` para renovar a sessão.
4. Copie o **ID do aplicativo (cliente)**. No painel, selecione **Configurar OneDrive** e cole esse ID público. Não crie nem envie um segredo de cliente.

### Vínculo por jogador

1. Selecione o perfil do PS5 e toque em **Vincular OneDrive → Gerar código**.
2. Abra a página oficial da Microsoft, confira o nome do aplicativo e entre com a conta que receberá os saves. A senha é digitada somente na Microsoft.
3. Volte ao painel e confirme **Ativar envio**. O primeiro envio inclui os ZIPs já disponíveis para esse perfil, inclusive os anteriores ao vínculo.
4. Faça um teste com um save pequeno. Confira o histórico do painel, baixe o ZIP do OneDrive e valide seu conteúdo antes de depender dessa cópia.

Os nomes dos ZIPs incluem o ID local do jogador, o ID do jogo e o hash do conteúdo. A versão atual não remove versões antigas da nuvem, não restaura saves e ainda não integra o Google Drive.

## Privacidade e armazenamento

- **O código de acesso administra todos os perfis.** Ele muda a cada início do serviço. Mantenha-o privado e use **Sair deste aparelho** em navegadores compartilhados.
- O painel usa HTTP na rede local. Use uma rede confiável e não exponha as portas 7070 e 7079 à internet. A comunicação com a Microsoft usa HTTPS com verificação de certificado.
- O diretório `/data/CloudSave` guarda a fila, o histórico e a configuração. O arquivo `state.json` contém tokens de renovação com permissões restritas e **sem criptografia em repouso**. Aplicativos privilegiados podem lê-lo. Nunca publique esse arquivo.
- Desvincular interrompe novos envios e remove a credencial local. O histórico, os ZIPs pendentes antigos e as cópias já enviadas permanecem armazenados. Para revogar o consentimento, use a conta Microsoft.
- Monitore o espaço livre no console e no OneDrive. Os arquivos preservam o formato original do console e podem continuar vinculados à conta de origem.

## Diagnóstico rápido

| Sintoma | O que verificar |
| --- | --- |
| A porta 7079 não responde | Confira a notificação de início, o IP atual e se o celular está na mesma rede do PS5. |
| O painel não mostra perfis | Abra o Prospero na porta 7070 e verifique se há saves na seção **Saves**. |
| O código foi recusado | Use o código da inicialização mais recente. O código local e o da Microsoft são diferentes. |
| O histórico está vazio | Confirme que o Prospero gerou um ZIP e que o envio está ativo no perfil correto. |
| Um envio permanece pendente | Verifique a conexão, a data do console, o espaço disponível e o vínculo do OneDrive. |

## Desenvolvimento e testes

O [guia de compilação](native/README.md) detalha o SDK e as dependências. Para conferir o binário distribuído sem recompilar, execute `python qa/verify_elf.py dist/CloudSave.elf` na raiz do repositório.

Para compilar e testar no Windows, siga esta ordem. Os testes de interface usam Chrome, Playwright, Pillow e zxing-cpp.

```powershell
python -m pip install certifi==2026.7.22 playwright pillow zxing-cpp
python native/build.py
python qa/archive_smoke.py
python qa/service_smoke.py
python qa/verify_elf.py
python qa/web_smoke.py --qr
python package_release.py
```

| Verificação | Resultado da versão 0.1 |
| --- | --- |
| Leitura do inventário pela API do Prospero | Validada com console real |
| Isolamento de perfis, chaves de PS4, arquivos corrompidos e deduplicação | Testados com ZIPs sintéticos |
| Interface responsiva e leitura dos dois QR Codes | Testadas em navegador com dados fictícios |
| Autorização, fila offline, reinício do serviço e upload em blocos | Testados com respostas simuladas |
| ELF, recursos web incorporados e certificados | Verificados estaticamente |
| Execução nativa, recuperação após reinício do console e upload real | Pendentes de teste em hardware |

Consulte os [componentes de terceiros](THIRD-PARTY.md) e a [licença da biblioteca TLS](native/mbedTLS-LICENSE.txt). Ao relatar um problema, informe as versões do console e do Prospero e remova códigos, tokens e dados pessoais das capturas.
