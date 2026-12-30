# PS5 CloudSave · Versión de prueba

[Português](../README.md) · [English](EN.md) · [Descargar v0.2.0-beta.6](https://github.com/brunosmoraes/PS5-Cloudsave/releases/tag/v0.2.0-beta.6)

CloudSave funciona en la consola. Cada perfil puede elegir OneDrive o Google Drive. El panel detecta el idioma del navegador y recuerda tu selección de español, portugués de Brasil o inglés.

> **Experimental.** En una PS5 con firmware 14.42, la beta.5 mostró el icono de Multimedia y la página con el QR y el código de acceso en el televisor. La prueba de conexión de la beta.6 se ejecutó por separado en una PS5. Se simuló el proceso completo de autorización y envío. Falta verificar en la consola la detección del cierre del juego, la vinculación y los envíos a cuentas reales. Conserva una copia independiente. Esta versión no restaura partidas.

**¿Ya tienes el icono en Multimedia?** Cierra el servicio anterior y actualiza solo [CloudSave.elf](https://github.com/brunosmoraes/PS5-Cloudsave/releases/download/v0.2.0-beta.6/CloudSave.elf). Conserva la carpeta de datos y los archivos del icono. Consulta [Credenciales](#credenciales) si necesitas ayuda para vincular una cuenta.

**Empieza con CloudSave.elf.** El servicio funciona independientemente del icono de Multimedia. Para agregar el icono, ejecuta CloudSaveMedia.elf una vez. Solo solicita registrar CloudSave y devuelve el error 111 si el sistema no ofrece la función de registro individual. Tras reiniciar la consola, ejecuta solo el servicio antes de abrir el icono. CloudSaveCheck.elf solo prueba las notificaciones.

Si aparece el error 111 en el firmware 14.42, **CloudSaveMediaRescan.elf** ofrece un registro general del sistema cuando falta la función individual. Esto puede registrar otras aplicaciones pendientes. Ejecútalo solo si aceptas ese efecto. El servicio y el instalador individual nunca solicitan el registro general.

1. Cierra los juegos y cualquier versión anterior del servicio. Comprueba el [SHA-256](../dist/SHA256SUMS) y ejecuta CloudSave.elf con tu gestor de homebrew.
2. Abre **Multimedia → CloudSave**. Elige **Configurar en esta pantalla** o escanea el QR del televisor. También puedes abrir `http://IP-DE-LA-PS5:7079/` en la misma red privada y pulsar **Mostrar código en la PS5**. Introduce los tres grupos de cuatro caracteres que aparecen en el televisor. El código permite administrar todos los perfiles y cambia al reiniciar el servicio.
3. Selecciona un perfil y prueba una copia local de un juego pequeño. Comprueba el ZIP en `/data/CloudSave/local`. La prueba local no requiere cuenta y queda fuera de la cola de envíos.
4. Para probar la nube, configura un cliente OAuth del proveedor elegido, vincula la cuenta del jugador y activa los envíos. La activación registra el estado actual de las partidas como punto de partida.
5. Modifica una partida y cierra el juego completamente. El servicio espera cinco segundos sin cambios antes de copiar. El intervalo se puede ajustar entre 1 y 120 segundos. Comprueba el ZIP en la nube y repite sin hacer cambios para verificar que no se duplique.

Tras reiniciar la consola, vuelve a abrir CloudSave. El servicio revisa la cola y busca cambios pendientes. Requiere una IP local. Si la consola no puede identificar el juego activo, la copia se aplaza hasta obtener una lectura fiable.

## Credenciales

> **El panel local utiliza HTTP sin cifrado.** Si usas un móvil o un PC, el código de acceso y los datos de la aplicación, incluido el secreto de Google, viajan por la red local sin cifrar. Es preferible usar **Configurar en esta pantalla** en la PS5. Usa solo una red privada de confianza. Introduce tu contraseña únicamente en el sitio oficial de Google o Microsoft.

1. En **Ajustes**, elige **Configurar Google Drive** o **Configurar OneDrive**. Introduce los datos de la aplicación que se indican a continuación. **Guardar** comprueba el formato y almacena los datos en la consola. Aún falta vincular la cuenta de cada jugador.
2. Elige el perfil del jugador, pulsa **Vincular Google Drive** o **Vincular OneDrive** y luego **Generar código**. La PS5 solicita un código temporal al proveedor.
3. Abre el sitio del proveedor, introduce el código temporal y autoriza la cuenta que recibirá las partidas. El código de acceso del televisor solo sirve para entrar en el panel de CloudSave.
4. Vuelve al panel, comprueba la vinculación y activa las subidas para el perfil. En **Ajustes**, comprueba que **Copias automáticas** esté activado.

**OneDrive personal.** En [Microsoft Entra](https://entra.microsoft.com/), registra una aplicación que admita cuentas personales de Microsoft. En **Autenticación**, habilita [Permitir flujos de cliente público](https://learn.microsoft.com/en-us/entra/identity-platform/scenario-desktop-app-registration#enable-public-client-flow). Añade el permiso delegado de Microsoft Graph `Files.ReadWrite.AppFolder`. Desde **Información general**, copia solo el **ID de aplicación (cliente)**. CloudSave solicita `offline_access` para renovar el acceso. No se requiere ningún secreto de Microsoft.

**Google Drive.** En [Google Cloud](https://console.cloud.google.com/), habilita la API de Drive, configura el consentimiento y registra un [cliente OAuth para televisores y dispositivos de entrada limitada](https://developers.google.com/identity/protocols/oauth2/limited-input-device). En modo de prueba, añade la cuenta del jugador como usuario de prueba. Introduce el **ID de cliente OAuth** que termina en `.apps.googleusercontent.com` y el **secreto del mismo cliente**. Una clave de API que empieza por `AIza` no permite vincular la cuenta. CloudSave solicita `drive.file` y guarda las copias en **PS5 CloudSave**.

### Probar la conexión de la PS5

En **Ajustes**, inicia la prueba de conexión. La consola comprueba el acceso HTTPS sin usar tu cuenta. Una respuesta confirma la conexión. Aún debes vincular la cuenta. Si el DNS devuelve `0.0.0.0`, la PS5 no tiene una dirección válida para ese destino. Revisa los filtros DNS de `oauth2.googleapis.com` y `www.googleapis.com` para Google Drive o de `login.microsoftonline.com` y `graph.microsoft.com` para OneDrive. Repite la prueba.

Cerrar la ventana del QR mantiene la solicitud activa. Cancela la solicitud pendiente si quieres corregir los datos antes de que caduque el código. Esto no desconecta una cuenta vinculada.

### Errores al vincular la cuenta

| Cuándo aparece el error | Qué comprobar |
| --- | --- |
| Al guardar | Revisa los campos anteriores. Los ID de objeto y de directorio de Microsoft se parecen al ID de cliente. Copia el **ID de aplicación (cliente)**. |
| Cliente rechazado al generar el código o al iniciar sesión | En Google, revisa el tipo de cliente y comprueba que el ID y el secreto correspondan al mismo cliente. En Microsoft, revisa las cuentas personales y los flujos de cliente público. Usa **Editar aplicación** en **Ajustes** antes de solicitar otro código. Puedes editar mientras ningún perfil esté vinculado a ese proveedor. |
| Permiso incorrecto o acceso denegado | Revisa los permisos, la cuenta seleccionada y, si procede, la lista de usuarios de prueba de Google. |
| Código caducado o demasiados intentos | Genera otro código si el anterior caducó. Si el proveedor pide una pausa, espera unos minutos. |
| DNS, fallo de conexión o interrupción | Revisa la conexión a internet de la PS5, el DNS y los filtros de red. El panel del puerto 7079 funciona en la red local aunque la consola no tenga internet. |
| Hora, TLS o certificado | Revisa la fecha, la hora, la zona horaria de la PS5 y los filtros HTTPS. Mantén activada la verificación de certificados. |

No expongas el puerto 7079 ni compartas `/data/CloudSave/state.json`. Las credenciales OAuth se almacenan sin cifrar en el disco. Los envíos a la nube usan HTTPS con verificación de certificados. Desvincular la cuenta conserva las copias y los ZIP pendientes.

## Diagnóstico

Abre `http://IP-DE-LA-PS5:7079/health` y comprueba la versión `0.2.0-beta.6`. El estado `READY` indica que el servicio está disponible. El campo `media` muestra `REGISTERED` tras registrar el icono o `PRESENT` si ya existía. Si aparece `ERROR`, indica solo el número de `mediaError`. Puedes volver a solicitar la notificación desde tu móvil cada 30 segundos. No compartas los códigos, el QR, las credenciales ni el archivo de estado.
