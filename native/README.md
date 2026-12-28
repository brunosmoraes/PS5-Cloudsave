# Build do homebrew CloudSave

Execute no diretório CloudSave com Python 3.11 ou posterior, tar e o pacote Python certifi instalado.

```powershell
python -m pip install certifi==2026.7.22
python native/build.py
```

O script baixa o [SDK ps5-payload-dev na revisão dfcd88c](https://github.com/ps5-payload-dev/sdk/commit/dfcd88c5b30c6afd60a8ee771e46fef23e6a6aa0), mbedTLS 3.6.8 e, no Windows x64, LLVM-MinGW 20250910. Ele verifica os arquivos por SHA-256 e usa apenas a pasta native/.cache para as dependências. O Windows precisa de cerca de 1 GB para os arquivos temporários. Em Linux, instale clang e ld.lld com suporte ao alvo x86_64-sie-ps5. O build foi conferido no Windows com Clang 21.1.1. Os arquivos gerados são `native/CloudSave.elf` e `native/CloudSaveCheck.elf`. Não há envio automático para o console.

O SDK vem da [compilação do projeto no GitHub Actions](https://github.com/ps5-payload-dev/sdk/actions/runs/51266289783), via nightly.link. O script verifica os dois ZIPs por SHA-256. O artefato pode expirar. Para recompilar depois disso, preserve o ZIP original em `native/.cache/sdk-dfcd88c.zip`. O cache da versão 0.50 não tem o suporte à versão 14.42 e fica separado.

## Funcionamento

O programa de diagnóstico `CloudSaveCheck.elf` apenas solicita a notificação `CloudSave Check 3 OK` e encerra. O servidor é iniciado pelo `CloudSave.elf`. A primeira notificação do servidor é solicitada antes de criar a pasta dos logs.

- O servidor abre a porta 7079 em todas as interfaces IPv4 e confere os endereços locais e remotos de cada conexão. A cada inicialização, ele gera um código aleatório de 12 caracteres usando blocos verificados do gerador do sistema. A rota /health não exibe dados de usuário e não precisa de pareamento.
- Com o serviço pronto, uma notificação exibe o endereço pessoal. Na primeira configuração, se o serviço de sistema confirmar que não há jogo ativo e /data/CloudSave/state.json ainda não existir, o app solicita a abertura da tela /tv com o código no fragmento da URL. O navegador e as notificações dependem do firmware e do processo que executa o ELF.
- Se o navegador interno não abrir, digite o endereço da notificação no telefone conectado à mesma rede. Para exibir o QR no navegador de uma TV, acrescente tv antes do # no mesmo endereço. O código concede administração até o serviço reiniciar. Mantenha-o privado.
- O painel usa HTTP local. Use uma rede doméstica de confiança, sem redirecionar a porta para a internet. O app não modifica a inicialização do console.
- O cliente de nuvem usa mbedTLS com verificação obrigatória da cadeia, do nome e das datas, raízes Mozilla incluídas via certifi, sem seguir redirecionamentos. A lista de raízes é incorporada na compilação. Recompile periodicamente com certifi atualizado. Verifique a data do PS5 e a conectividade com o provedor de nuvem.
- A compilação e a inspeção de símbolos não comprovam funcionamento em hardware. A validação no PS5 precisa incluir abertura da tela, acesso a arquivos, consentimento no provedor e envio de um backup piloto com comparação do ZIP.

O servidor pode iniciar antes de a rede receber um IPv4. Se a notificação exibir IP-PS5, use o endereço atual do console seguido de :7079 e digite o código mostrado. O idioma das notificações segue o sistema em português, espanhol ou inglês.

## Consulta de jogos e usuários

O programa solicita o ID do aplicativo ao serviço de sistema do console. Com um ID positivo, o programa consulta o título e impede a cópia dos saves do próprio título enquanto ele está em execução. Um erro, uma mudança de aplicativo durante a leitura ou um título ilegível também adiam a cópia. A versão atual considera o console ocioso quando duas consultas retornam zero. É preciso confirmar esse valor no firmware de destino. A função lastAppId() fornece o último ID para diagnóstico. O perfil é identificado pelo ID local hexadecimal e o nome é consultado no serviço de usuários. Em caso de falha na consulta do nome, a interface usa o ID como identificação.

## Componentes

- [SDK de homebrew PS5 dfcd88c](https://github.com/ps5-payload-dev/sdk/commit/dfcd88c5b30c6afd60a8ee771e46fef23e6a6aa0)
- [LLVM-MinGW 20250910](https://github.com/mstorsjo/llvm-mingw/releases/tag/20250910)
- [Mbed TLS 3.6.8](https://github.com/Mbed-TLS/mbedtls/releases/tag/mbedtls-3.6.8), licença em mbedTLS-LICENSE.txt
- [certifi](https://github.com/certifi/python-certifi), raízes da [Mozilla](https://www.mozilla.org/en-US/MPL/2.0/)
