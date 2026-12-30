# Build do homebrew CloudSave

Execute no diretório CloudSave com Python 3.11 ou posterior, tar e o pacote Python certifi instalado.

```powershell
python -m pip install certifi==2026.7.22
python native/build.py
```

O script baixa o [SDK ps5-payload-dev na revisão dfcd88c](https://github.com/ps5-payload-dev/sdk/commit/dfcd88c5b30c6afd60a8ee771e46fef23e6a6aa0), mbedTLS 3.6.8 e, no Windows x64, LLVM-MinGW 20250910. Ele verifica os arquivos por SHA-256 e usa apenas a pasta native/.cache para as dependências. O Windows precisa de cerca de 1 GB para os arquivos temporários. Em Linux, instale clang e ld.lld com suporte ao alvo x86_64-sie-ps5. O build foi conferido no Windows com Clang 21.1.1. O build gera os ELFs na pasta `native`. O serviço completo se chama `CloudSave.elf`. O instalador separado `CloudSaveMedia.elf` registra o ícone e `CloudSaveCheck.elf` testa apenas a notificação. O build não envia arquivos ao console.

O SDK vem da [compilação do projeto no GitHub Actions](https://github.com/ps5-payload-dev/sdk/actions/runs/51266289783), via nightly.link. O script verifica os dois ZIPs por SHA-256. O artefato pode expirar. Para recompilar depois disso, preserve o ZIP original em `native/.cache/sdk-dfcd88c.zip`. O cache da versão 0.50 não tem o suporte à versão 14.42 e fica separado.

## Funcionamento

O instalador CloudSaveMedia usa o serviço de instalação do sistema para registrar exclusivamente o título `CSAV07079` como atalho de Mídia. O [manifesto](media/param.json) contém o endereço fixo `http://127.0.0.1:7079/tv`. A pasta `/user/app/CSAV07079/sce_sys` recebe somente o manifesto e o ícone. O registro não substitui um título divergente. O recibo `/data/CloudSave/media-CSAV07079.ok` evita a repetição após sucesso. Uma falha de registro permite nova tentativa na próxima execução com os arquivos intactos. O modelo de atalho segue o [exemplo de app de navegador](https://github.com/kvnhrt/ps5-browser-app) e a API do [exemplo de instalação do SDK](https://github.com/ps5-payload-dev/sdk/tree/dfcd88c5b30c6afd60a8ee771e46fef23e6a6aa0/samples/install_app). O ícone é gerado a partir do desenho do próprio painel com `python native/render_icon.py` e Chrome.

| mediaError | Operação |
| --- | --- |
| 100 ou 101 | Abertura da pasta de aplicativos ou da pasta de estado |
| 102 | Título ocupado ou arquivos divergentes. Outra instalação é preservada. |
| 103 ou 104 | Criação das pastas ou gravação dos arquivos |
| 105 ou 106 | Inicialização do serviço de instalação ou registro do título |
| 107 | Leitura ou gravação do recibo local |
| 108 ou 109 | Biblioteca de comunicação ou instalação indisponível |
| 110 | Função de inicialização indisponível |
| 111 | Função de registro indisponível nessa versão do sistema |
| 112 | Função de encerramento indisponível |

O processo principal não carrega as bibliotecas de instalação. O instalador escreve `/data/CloudSave/media.log`, separado do `startup.log` do serviço. O painel consulta a última linha completa do log de instalação. O resultado anterior não é reutilizado durante uma nova tentativa.

O executável opcional **CloudSaveMediaRescan.elf** é compilado separadamente. Se a função individual estiver disponível, ele usa essa função. Quando a função individual não existe, o instalador opcional usa o registro geral do sistema. A operação pode incluir outros aplicativos pendentes. Essa diferença entre firmwares também está [documentada pelo projeto elf-launcher para 14.42](https://github.com/X-F1REBALL-X/elf-launcher). Não execute esse arquivo sem concordar com o registro geral. A compilação normal do instalador individual e o servidor não possuem essa chamada.

- O servidor abre a porta 7079 em todas as interfaces IPv4 e confere os endereços locais e remotos de cada conexão. A cada inicialização, ele gera um código aleatório de 12 caracteres usando blocos verificados do gerador do sistema. A rota /health não exibe dados de usuário e não precisa de pareamento.
- Após o registro do ícone, o app orienta o usuário a abrir Mídia para ver o código. Se o registro ainda não foi concluído, o código aparece na primeira linha da notificação. A primeira configuração pode abrir a tela da TV automaticamente quando não há jogo ativo. O menu Mídia permite voltar à tela.
- O servidor exige conexão real de loopback entre dois endereços `127.0.0.1`, Host e Origin correspondentes e um cabeçalho próprio no POST a `/pair/console`. Essa tela local recebe o código administrativo e monta o QR com o IPv4 da rede doméstica. Qualquer software local com acesso ao loopback é parte do ambiente de confiança.
- Na rede, o POST a `/pair/notify` solicita outra notificação, no máximo uma vez a cada 30 segundos. A resposta não inclui o código. O QR usa o código no fragmento da URL, removido da barra de endereços pelo cliente. O código continua válido até o serviço reiniciar.
- O painel usa HTTP local. Use uma rede doméstica de confiança, sem redirecionar a porta para a internet. O app não modifica a inicialização do console.
- O cliente de nuvem usa mbedTLS com verificação obrigatória da cadeia, do nome e das datas, raízes Mozilla incluídas via certifi, sem seguir redirecionamentos. A lista de raízes é incorporada na compilação. Recompile periodicamente com certifi atualizado. Verifique a data do PS5 e a conectividade com o provedor de nuvem.
- A compilação e a inspeção de símbolos não comprovam funcionamento em hardware. A validação no PS5 precisa incluir abertura da tela, acesso a arquivos, consentimento no provedor e envio de um backup piloto com comparação do ZIP.

Se o IPv4 ainda não estiver disponível, a tela exibe o código e oferece **Tentar novamente**. As notificações de pareamento seguem o idioma do sistema entre português, espanhol e inglês.

## Vínculo e diagnóstico

O POST autenticado a `/api/checkCloud` solicita uma verificação de quatro endereços fixos pelo console. A tarefa de autorização consulta um destino por vez, dando prioridade às trocas de código já agendadas. Sem enviar credenciais, o teste aceita HTTP 2xx, 400, 401 ou 403 após a validação TLS. A resposta resumida fica em memória, no campo `cloudCheck` de `/api/status`. O teste não gera códigos, não grava arquivos e não muda o DNS. O tempo de espera pode aumentar se a resolução de nomes do sistema demorar.

A resposta de `/api/client` valida o formato e confirma a gravação. O POST a `/api/link` inicia o fluxo de dispositivo. Cada tentativa recebe um número para que o cancelamento em outra tela não interrompa um vínculo mais recente. Erros do provedor e de rede são convertidos em identificadores locais. O painel não recebe o segredo do cliente, o código privado do dispositivo nem os tokens. O serviço grava cada atualização em um arquivo privado exclusivo e sincroniza o conteúdo antes de substituir o estado anterior.

## Consulta de jogos e usuários

O programa solicita o ID do aplicativo ao serviço de sistema do console. Com um ID positivo, o programa consulta o título e impede a cópia dos saves do próprio título enquanto ele está em execução. Um erro, uma mudança de aplicativo durante a leitura ou um título ilegível também adiam a cópia. A versão atual considera o console ocioso quando duas consultas retornam zero. É preciso confirmar esse valor no firmware de destino. A função lastAppId() fornece o último ID para diagnóstico. O perfil é identificado pelo ID local hexadecimal e o nome é consultado no serviço de usuários. Em caso de falha na consulta do nome, a interface usa o ID como identificação.

## Componentes

- [SDK de homebrew PS5 dfcd88c](https://github.com/ps5-payload-dev/sdk/commit/dfcd88c5b30c6afd60a8ee771e46fef23e6a6aa0)
- [LLVM-MinGW 20250910](https://github.com/mstorsjo/llvm-mingw/releases/tag/20250910)
- [Mbed TLS 3.6.8](https://github.com/Mbed-TLS/mbedtls/releases/tag/mbedtls-3.6.8), licença em mbedTLS-LICENSE.txt
- [certifi](https://github.com/certifi/python-certifi), raízes da [Mozilla](https://www.mozilla.org/en-US/MPL/2.0/)
