# Build do homebrew CloudSave

Execute no diretório CloudSave com Python 3.11 ou posterior, tar e o pacote Python certifi instalado.

```powershell
python -m pip install certifi==2026.7.22
python native/build.py
```

O script baixa SDK ps5-payload-dev v0.50, mbedTLS 3.6.8 e, no Windows x64, LLVM-MinGW 20250910. Ele verifica os arquivos por SHA-256 e usa apenas a pasta native/.cache para as dependências. O Windows precisa de cerca de 1 GB para os arquivos temporários. Em Linux, instale clang e ld.lld com suporte ao alvo x86_64-sie-ps5. O build foi conferido no Windows com Clang 21.1.1. O resultado fica em native/CloudSave.elf. Não há envio automático para o console.

## Funcionamento

- O homebrew seleciona o IPv4 do console e a porta 7079. A cada inicialização, ele gera um código aleatório de 12 caracteres com a API de aleatoriedade do sistema.
- Com o serviço pronto, uma notificação exibe o endereço pessoal. Na primeira configuração, se o serviço de sistema confirmar que não há jogo ativo e /data/CloudSave/state.json ainda não existir, o app solicita a abertura da tela /tv com o código no fragmento da URL. O navegador e as notificações dependem do firmware e do processo que executa o ELF.
- Se o navegador interno não abrir, digite o endereço da notificação no telefone conectado à mesma rede. Para exibir o QR no navegador de uma TV, acrescente tv antes do # no mesmo endereço. O código concede administração até o serviço reiniciar. Mantenha-o privado.
- O painel usa HTTP local. Use uma rede doméstica de confiança, sem redirecionar a porta para a internet. O app não modifica a inicialização do console.
- O cliente de nuvem usa mbedTLS com verificação obrigatória da cadeia, do nome e das datas, raízes Mozilla incluídas via certifi, sem seguir redirecionamentos. A lista de raízes é incorporada na compilação. Recompile periodicamente com certifi atualizado. Verifique a data do PS5 e a conectividade com o provedor de nuvem.
- A compilação e a inspeção de símbolos não comprovam funcionamento em hardware. A validação no PS5 precisa incluir abertura da tela, acesso a arquivos, consentimento no provedor e envio de um backup piloto com comparação do ZIP.

Se o console iniciar sem um endereço de rede, o app aguarda o IPv4 local e tenta novamente a cada cinco segundos. Uma notificação avisa após 30 segundos. Enquanto o IPv4 estiver indisponível na partida, o painel e o monitor ainda não iniciam. Uma alteração de endereço depois que o painel estiver ativo exige reiniciar o app. O idioma das notificações segue o sistema em português, espanhol ou inglês, com inglês como padrão.

## Consulta de jogos e usuários

O programa solicita o ID do aplicativo ao serviço de sistema do console. Com um ID positivo, o programa consulta o título e impede a cópia dos saves do próprio título enquanto ele está em execução. Um erro, uma mudança de aplicativo durante a leitura ou um título ilegível também adiam a cópia. A versão atual considera o console ocioso quando duas consultas retornam zero. É preciso confirmar esse valor no firmware de destino. A função lastAppId() fornece o último ID para diagnóstico. O perfil é identificado pelo ID local hexadecimal e o nome é consultado no serviço de usuários. Em caso de falha na consulta do nome, a interface usa o ID como identificação.

## Componentes

- [SDK de homebrew PS5 v0.50](https://github.com/ps5-payload-dev/sdk/tree/v0.50)
- [LLVM-MinGW 20250910](https://github.com/mstorsjo/llvm-mingw/releases/tag/20250910)
- [Mbed TLS 3.6.8](https://github.com/Mbed-TLS/mbedtls/releases/tag/mbedtls-3.6.8), licença em mbedTLS-LICENSE.txt
- [certifi](https://github.com/certifi/python-certifi), raízes da [Mozilla](https://www.mozilla.org/en-US/MPL/2.0/)
