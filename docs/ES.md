# PS5 CloudSave · Versión de prueba

[Português](../README.md) · [English](EN.md) · [Descargar v0.2.0-beta.3](https://github.com/brunosmoraes/PS5-Cloudsave/releases/tag/v0.2.0-beta.3)

CloudSave funciona en la consola. Cada perfil puede elegir OneDrive o Google Drive. El panel detecta el idioma del navegador y recuerda tu selección de español, portugués de Brasil o inglés.

> **Experimental.** La compilación y las pruebas simuladas se realizaron en un entorno local. Falta confirmar la ejecución con el firmware 14.42 y los envíos a cuentas reales. Conserva una copia independiente. Esta versión no restaura partidas.

Si la versión anterior no arrancó, activa las notificaciones y ejecuta primero **CloudSaveCheck.elf**. Debería mostrar `CloudSave Check 3 OK` y cerrarse. La prueba opcional no abre el puerto 7079 ni accede a las partidas. Ejecuta **CloudSave.elf** por separado para abrir el panel.

1. Cierra los juegos, comprueba el [SHA-256](../dist/SHA256SUMS) y abre CloudSave.elf con tu gestor de homebrew.
2. Escanea el QR de la televisión o abre `http://IP-DE-LA-PS5:7079` en la misma red privada e introduce el código de 12 caracteres de la notificación. Permite administrar todos los perfiles y cambia al reiniciar el servicio.
3. Selecciona un perfil y prueba una copia local de un juego pequeño. Comprueba el ZIP en `/data/CloudSave/local`. La prueba local no requiere cuenta y queda fuera de la cola de envíos.
4. Para probar la nube, configura un cliente OAuth del proveedor elegido, vincula la cuenta del jugador y activa los envíos. La activación registra el estado actual de las partidas como punto de partida.
5. Modifica una partida y cierra el juego completamente. El servicio espera cinco segundos sin cambios antes de copiar. El intervalo se puede ajustar entre 1 y 120 segundos. Comprueba el ZIP en la nube y repite sin hacer cambios para verificar que no se duplique.

Tras reiniciar la consola, vuelve a abrir CloudSave. El servicio revisa la cola y busca cambios pendientes. Requiere una IP local. Si la consola no puede identificar el juego activo, la copia se aplaza hasta obtener una lectura fiable.

## Credenciales

Para OneDrive personal, registra una aplicación que admita cuentas personales, habilita los [flujos de cliente público](https://learn.microsoft.com/es-es/entra/identity-platform/scenario-desktop-app-registration) y añade el permiso delegado de Microsoft Graph `Files.ReadWrite.AppFolder`. Introduce solo el ID público del cliente.

Para Google Drive, habilita la API de Drive, configura el consentimiento y registra un [cliente para televisores y dispositivos de entrada limitada](https://developers.google.com/identity/protocols/oauth2/limited-input-device) con `drive.file`. Añade la cuenta de prueba si procede. Introduce el ID y el secreto de ese cliente dedicado, preferiblemente en la propia consola. Las copias se guardan en **PS5 CloudSave**.

Usa una red de confianza. El panel local utiliza HTTP sin cifrado. No expongas el puerto 7079 ni compartas `/data/CloudSave/state.json`. Las credenciales OAuth se almacenan sin cifrar en el disco. Los envíos a la nube usan HTTPS. Desvincular la cuenta conserva las copias y los ZIP pendientes.

## Conexión rechazada

Busca la notificación `CloudSave beta 3 - Starting / Iniciando` y abre `http://IP-DE-LA-PS5:7079/health`. Si aparece `READY`, vuelve a la página principal y vincula el dispositivo. Si no responde, revisa `/data/CloudSave/startup.log`. Comparte solo la etapa y el error numérico, nunca el código ni el archivo de estado.
