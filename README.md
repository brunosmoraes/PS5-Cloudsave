# PS5 CloudSave

**[Baixar a versão de teste](https://github.com/brunosmoraes/PS5-Cloudsave/releases/tag/v0.2.0-beta.5)** · [English](docs/EN.md) · [Español](docs/ES.md) · [Compilar](native/README.md)

O CloudSave é um cliente independente de backup para PS5 com suporte a homebrew. O próprio console detecta o fechamento do jogo, espera os arquivos estabilizarem e envia os saves alterados para o **OneDrive ou Google Drive** escolhido para cada perfil.

A página aberta pelo ícone mantém o QR e o código visíveis até você sair ou escolher **Configurar nesta tela**. O painel funciona em português do Brasil, inglês e espanhol. Use o navegador do console, do celular ou do PC para configurar. Depois, pode fechar a página. Esta versão dispensa o Prospero Manager e o computador ligado.

> [!WARNING]
> **0.2.0-beta.5 para testes.** O ELF foi compilado e os fluxos foram testados com dados simulados. O servidor respondeu em um PS5 com firmware 14.42. A detecção de jogo fechado e os envios a contas reais do Google Drive e do OneDrive ainda precisam de validação. Preserve uma cópia independente dos saves. A versão não faz restauração.

![Perfis, provedor e histórico no painel web](docs/painel.png)

<details>
<summary>Ver o acesso pelo celular e pela TV</summary>

<p align="center">
  <img src="docs/acesso.png" width="35%" alt="Código de acesso no celular">
  <img src="docs/celular.png" width="35%" alt="Painel de backup no celular">
</p>

![QR de exemplo na televisão](docs/tv.png)

As imagens usam dados fictícios. Para conectar, use o código exibido pelo seu próprio console.

</details>

## Abrir em Mídia no PS5

1. Feche os jogos e encerre a versão anterior. Confira o [SHA-256](dist/SHA256SUMS) do [CloudSave.elf](https://github.com/brunosmoraes/PS5-Cloudsave/releases/download/v0.2.0-beta.5/CloudSave.elf) e execute-o no console. Esse arquivo inicia o serviço. A instalação do ícone passou a ser separada. Não apague a pasta de dados.
2. Depois de instalar o ícone conforme as orientações abaixo, abra **Mídia → CloudSave** para ver o endereço e o código em três grupos de quatro caracteres. Escolha **Configurar nesta tela** ou escaneie o QR com o celular na mesma rede. Se perder a notificação, abra `http://IP-DO-PS5:7079/` e toque em **Mostrar código no PS5**. Aguarde 30 segundos entre pedidos.
3. Selecione o perfil e faça primeiro um **teste de cópia local**. Escolha um jogo pequeno pelo ID, por exemplo um código PPSA ou CUSA. Aguarde o fechamento do jogo e a estabilização. Confira o histórico e o ZIP em `/data/CloudSave/local`. O teste local dispensa credenciais e fica fora da fila da nuvem.
4. Para testar a nuvem, registre o aplicativo no provedor escolhido, vincule a conta do jogador e ative o envio para esse perfil. O monitoramento geral também precisa estar ligado.
5. Abra o jogo, salve uma alteração e feche o jogo por completo. Verifique o histórico, baixe o ZIP da nuvem e confira o conteúdo. Repita sem gravar uma alteração e confirme que não surgiu uma segunda cópia.

Quem atualiza da versão 0.1 deve conferir os vínculos e reativar o envio. Não execute duas versões do serviço ao mesmo tempo.

### Papel do ícone e das outras versões

O ícone abre uma tela local do PS5. Você pode fechá-la e continuar usando o serviço. Após reiniciar o console, execute somente **CloudSave.elf** antes de abrir o ícone. A instalação automática do serviço na inicialização do PS5 não faz parte desta beta.

- **CloudSaveMedia.elf** registra o ícone pelo ID exclusivo do CloudSave. Execute uma vez com o serviço ativo. O instalador não inicia o serviço nem faz backup. Se a função do sistema para registrar um título não estiver disponível, o instalador retorna 111 e o painel web continua funcionando.
- **CloudSaveMediaRescan.elf** é uma opção para o erro 111, observado no firmware 14.42. Na ausência da função individual, esse instalador pede ao sistema o registro geral. **Isso pode registrar outros aplicativos pendentes no PS5.** Execute apenas se concordar com esse efeito. O instalador escreve o manifesto e o ícone do CloudSave. O serviço e o instalador individual nunca pedem o registro geral.
- **CloudSaveCheck.elf** é um teste opcional que apenas solicita a notificação `CloudSave Check 5 OK` e fecha. Ele não inicia o servidor.

## Diagnóstico de Mídia e da porta 7079

Abra `http://IP-DO-PS5:7079/health`. A versão esperada é `0.2.0-beta.5`. Os campos `stage` e `media` são independentes. Se aparecer a versão anterior, encerre-a antes de carregar o novo ELF.

| Valor de `media` | O que significa |
| --- | --- |
| `REGISTERED` | O último registro foi aceito pelo sistema. Confira a aba Mídia. |
| `PRESENT` | Os arquivos do ícone e o registro de sucesso da execução anterior já existem. |
| `PENDING` | O último teste de instalação ainda não registrou o resultado final. Atualize após alguns segundos. |
| `NOT_INSTALLED` | O serviço ainda não encontrou o log do instalador. |
| `ERROR` | Anote o número de `mediaError` e use **Mostrar código no PS5** pelo celular. |

Os [erros de registro](native/README.md) aparecem em `/data/CloudSave/media.log` e ficam separados do estado do serviço. O endereço de diagnóstico não divulga credenciais. O campo `media` registra o resultado do último instalador. Ele não acompanha a remoção manual do ícone.

| Etapa | Interpretação |
| --- | --- |
| `READY` | O servidor e as tarefas do aplicativo iniciaram. Volte à página principal para parear. |
| `SOCKET`, `BIND`, `LISTEN` | Não foi possível abrir a porta. Confira se outra instância já está rodando. |
| `PAIR` | Não foi possível gerar o código com segurança. A API privada permanece bloqueada. |
| `DIRECTORY`, `STORAGE` ou `STATE` | Confira o espaço livre e o acesso à pasta. O arquivo de configuração original é preservado. |
| `AUTH`, `SENDER`, `MONITOR` | O sistema recusou a criação de uma tarefa. Anote o código numérico. |

Se nem a página de diagnóstico abrir, consulte `/data/CloudSave/startup.log`. O último registro indica a última etapa alcançada, quando houve permissão de gravação. Se não houver log, informe quais notificações apareceram ao testar cada ELF. Não envie a URL com o código, QR Code ou `state.json`.

## O que acontece ao fechar o jogo

- O serviço consulta o título em execução a cada segundo. Se a consulta falhar, aguarda uma leitura segura. No firmware de teste, ainda é necessário conferir qual código o sistema devolve sem um jogo aberto.
- Ao detectar o fechamento ou troca de título, verifica o tamanho e a data dos arquivos do perfil. Aguarda **5 segundos por padrão**, ajustáveis de 1 a 120. Se o arquivo mudar durante a espera, a contagem recomeça.
- O cliente cria o ZIP em disco, verifica se o jogo reabriu e compara os dados dos arquivos antes e depois da cópia. O SHA-256 do conteúdo identifica versões já enviadas. Os pares de arquivos de PS4 são verificados antes do envio.
- O primeiro vínculo registra o estado dos saves. A rotina automática acompanha as próximas alterações. Também é possível solicitar uma cópia manual de um jogo.
- Se a rede cair, o ZIP fica na fila do console. Após uma falha, o serviço aguarda um minuto antes de tentar novamente. Ele também verifica alterações periodicamente e compara o inventário salvo ao iniciar.
- Depois de reiniciar o PS5, carregue o CloudSave novamente. O ELF não modifica a inicialização do console. Um reinício durante a gravação do jogo pode impedir a recuperação da última alteração.

## Vincular uma conta

Esta beta não inclui credenciais OAuth de produção. O responsável pela instalação cadastra um aplicativo de cada provedor que for utilizar. Cada jogador autoriza sua própria conta pelo código temporário oficial do provedor. A senha do jogador é digitada somente no site da Microsoft ou do Google.

### OneDrive pessoal

No [Microsoft Entra](https://entra.microsoft.com/), registre um aplicativo que aceite contas pessoais Microsoft. Habilite os [fluxos de cliente público](https://learn.microsoft.com/en-us/entra/identity-platform/scenario-desktop-app-registration) e a permissão delegada do Graph `Files.ReadWrite.AppFolder`. O app solicita `offline_access` para renovar a sessão. Informe no painel apenas o ID público do aplicativo. Os arquivos ficam na [pasta do aplicativo](https://learn.microsoft.com/en-us/graph/onedrive-sharepoint-appfolder).

### Google Drive

No [Google Cloud Console](https://console.cloud.google.com/), habilite a API Google Drive, configure a tela de consentimento e crie um cliente OAuth do tipo **TVs e dispositivos com entrada limitada**. Em modo de teste, inclua a conta que fará o piloto como usuário de teste. Informe o ID e o segredo desse cliente dedicado nas configurações do console. O [fluxo de autorização por dispositivo](https://developers.google.com/identity/protocols/oauth2/limited-input-device) usa o escopo `drive.file`. Os ZIPs ficam na pasta **PS5 CloudSave** do Drive.

> [!IMPORTANT]
> O painel local usa HTTP. Configure o segredo do Google preferencialmente no próprio PS5, em uma rede privada de confiança. Nunca use senhas pessoais, segredos de outros aplicativos ou credenciais de produção compartilhadas.

## Privacidade e limites

- O código de pareamento dá acesso administrativo a todos os perfis. Ele muda ao reiniciar o serviço. Não exponha a porta 7079 à internet. A comunicação com os provedores usa HTTPS com verificação de certificado.
- O arquivo `/data/CloudSave/state.json` guarda a configuração, tokens e, se cadastrado, o segredo do cliente Google. Há restrição de permissões, sem criptografia em repouso. Programas privilegiados no console podem ler o arquivo. Não publique nem compartilhe a pasta.
- Cada perfil usa um provedor por vez. Ao desvincular, a credencial local do perfil é removida. O histórico, os arquivos pendentes antigos, os testes locais e os backups enviados permanecem armazenados. Revogue o acesso também pelo provedor se necessário.
- Mantenha espaço livre no PS5 e na nuvem. O cliente não apaga versões antigas automaticamente. Os arquivos preservam o vínculo original com o usuário e podem depender do console de origem.
- Se um teste falhar, informe a versão do firmware, a etapa e a mensagem exibida. Oculte códigos, nomes de usuário, tokens e detalhes pessoais nas imagens.

## Desenvolvimento

O [guia nativo](native/README.md) descreve a compilação. Para verificar o ELF distribuído, execute `python qa/verify_elf.py dist/CloudSave.elf`. Para compilar, testar e montar os ZIPs no Windows, use Python 3.11 ou posterior e Chrome instalado.

```powershell
python -m pip install certifi==2026.7.22 playwright pillow zxing-cpp
python native/build.py
python qa/archive_smoke.py
python qa/service_smoke.py
python qa/http_smoke.py
python qa/media_smoke.py
python qa/verify_elf.py
python qa/web_smoke.py --qr
python package_release.py
```

Os testes de serviço usam diretórios temporários e respostas HTTP simuladas. Eles cobrem perfis separados, espera com novas gravações, reabertura de jogo, fila offline, reinício, teste local e upload em blocos nos dois provedores. Consulte os [componentes de terceiros](THIRD-PARTY.md) e a [licença do TLS](native/mbedTLS-LICENSE.txt).
