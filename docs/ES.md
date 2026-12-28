# PS5 CloudSave · Versión de prueba

[Português](../README.md) · [English](EN.md) · [Descargar v0.2.0-beta.5](https://github.com/brunosmoraes/PS5-Cloudsave/releases/tag/v0.2.0-beta.5)

CloudSave funciona en la consola. Cada perfil puede elegir OneDrive o Google Drive. El panel detecta el idioma del navegador y recuerda tu selección de español, portugués de Brasil o inglés.

> **Experimental.** La compilación y las pruebas simuladas se realizaron en un entorno local. Falta confirmar la ejecución con el firmware 14.42 y los envíos a cuentas reales. Conserva una copia independiente. Esta versión no restaura partidas.

**Empieza con CloudSave.elf.** El servicio funciona independientemente del icono de Multimedia. Para agregar el icono, ejecuta CloudSaveMedia.elf una vez. Solo solicita registrar CloudSave y devuelve el error 111 si el sistema no ofrece la función de registro individual. Tras reiniciar la consola, ejecuta solo el servicio antes de abrir el icono. CloudSaveCheck.elf solo prueba las notificaciones.

Si aparece el error 111 en el firmware 14.42, **CloudSaveMediaRescan.elf** ofrece un registro general del sistema cuando falta la función individual. Esto puede registrar otras aplicaciones pendientes. Ejecútalo solo si aceptas ese efecto. El servicio y el instalador individual nunca solicitan el registro general.

1. Cierra los juegos y cualquier versión anterior del servicio. Comprueba el [SHA-256](../dist/SHA256SUMS) y ejecuta CloudSave.elf con tu gestor de homebrew.
2. Abre **Multimedia → CloudSave**. Elige **Configurar en esta pantalla** o escanea el QR del televisor. También puedes abrir `http://IP-DE-LA-PS5:7079/` en la misma red privada y pulsar **Mostrar código en la PS5**. Introduce los tres grupos de cuatro caracteres de la notificación. El código permite administrar todos los perfiles y cambia al reiniciar el servicio.
3. Selecciona un perfil y prueba una copia local de un juego pequeño. Comprueba el ZIP en `/data/CloudSave/local`. La prueba local no requiere cuenta y queda fuera de la cola de envíos.
4. Para probar la nube, configura un cliente OAuth del proveedor elegido, vincula la cuenta del jugador y activa los envíos. La activación registra el estado actual de las partidas como punto de partida.
5. Modifica una partida y cierra el juego completamente. El servicio espera cinco segundos sin cambios antes de copiar. El intervalo se puede ajustar entre 1 y 120 segundos. Comprueba el ZIP en la nube y repite sin hacer cambios para verificar que no se duplique.

Tras reiniciar la consola, vuelve a abrir CloudSave. El servicio revisa la cola y busca cambios pendientes. Requiere una IP local. Si la consola no puede identificar el juego activo, la copia se aplaza hasta obtener una lectura fiable.

## Credenciales

Para OneDrive personal, registra una aplicación que admita cuentas personales, habilita los [flujos de cliente público](https://learn.microsoft.com/es-es/entra/identity-platform/scenario-desktop-app-registration) y añade el permiso delegado de Microsoft Graph `Files.ReadWrite.AppFolder`. Introduce solo el ID público del cliente.

Para Google Drive, habilita la API de Drive, configura el consentimiento y registra un [cliente para televisores y dispositivos de entrada limitada](https://developers.google.com/identity/protocols/oauth2/limited-input-device) con `drive.file`. Añade la cuenta de prueba si procede. Introduce el ID y el secreto de ese cliente dedicado, preferiblemente en la propia consola. Las copias se guardan en **PS5 CloudSave**.

Usa una red de confianza. El panel local utiliza HTTP sin cifrado. No expongas el puerto 7079 ni compartas `/data/CloudSave/state.json`. Las credenciales OAuth se almacenan sin cifrar en el disco. Los envíos a la nube usan HTTPS. Desvincular la cuenta conserva las copias y los ZIP pendientes.

## Diagnóstico

Abre `http://IP-DE-LA-PS5:7079/health` y comprueba la versión `0.2.0-beta.5`. El estado `READY` indica que el servicio está disponible. El campo `media` muestra `REGISTERED` tras registrar el icono o `PRESENT` si ya existía. Si aparece `ERROR`, indica solo el número de `mediaError`. Puedes volver a solicitar la notificación desde tu móvil cada 30 segundos. No compartas el código, el QR ni el archivo de estado.
