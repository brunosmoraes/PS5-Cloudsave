'use strict';

const $ = id => document.getElementById(id);
const sheet = $('sheet'), body = $('sheetBody');
const languages=['pt-BR','en','es'];
let locale=({pt:'pt-BR',es:'es'})[navigator.language.slice(0,2)] || 'en';
try {
  const saved=localStorage.getItem('cloudsave.language');
  if (languages.includes(saved)) locale=saved;
} catch {}
function t(pt,en,es){return locale==='pt-BR'?pt:locale==='es'?es:en;}
function translate(){
  document.documentElement.lang=locale;
  $('language').value=locale;
  $('localeCode').textContent=locale.slice(0,2).toUpperCase();
  const label=(el,text)=>{el.title=text;el.setAttribute('aria-label',text);};
  label($('language'),t('Idioma','Language','Idioma'));
  label($('refreshBtn'),t('Atualizar','Refresh','Actualizar'));
  label($('settingsBtn'),t('Ajustes','Settings','Ajustes'));
  label($('closeBtn'),t('Fechar','Close','Cerrar'));
  $('services').setAttribute('aria-label',t('Serviço de nuvem','Cloud provider','Servicio en la nube'));
  document.querySelector('aside').setAttribute('aria-label',t('Perfis do console','Console profiles','Perfiles de la consola'));
  document.querySelector('#dashboard h1').textContent=t('Meus saves','My saves','Mis partidas');
  document.querySelector('.profilesHead h2').textContent=t('Perfis','Profiles','Perfiles');
  $('historyTitle').textContent=t('Últimos backups','Recent backups','Copias recientes');
  $('empty').querySelector('h3').textContent=t('Nenhum backup registrado','No backups yet','Aún no hay copias');
  $('empty').querySelector('p').textContent=t('As cópias deste perfil aparecerão aqui.','This profile’s backups will appear here.','Aquí aparecerán las copias de este perfil.');
  $('manual').textContent=t('Backup na nuvem','Cloud backup','Copia en la nube');
  $('localBackup').textContent=t('Testar cópia local','Test local backup','Probar copia local');
}
$('language').onchange=event=>{
  locale=event.target.value;
  try {localStorage.setItem('cloudsave.language',locale);} catch {}
  translate();
  $('toast').hidden=true;
  if (state) return render();
  const old=$('signIn')?.querySelector('input')?.value;
  $('signIn')?.remove();
  start();
  if(old&&$('signIn')) $('signIn').querySelector('input').value=old;
};
const cloudHosts={
  googleLogin:'oauth2.googleapis.com', googleDrive:'www.googleapis.com',
  msLogin:'login.microsoftonline.com', msDrive:'graph.microsoft.com'
};
function blockedDNS(login,drive){
  return t(
    'O DNS do PS5 retornou 0.0.0.0. Confira se algum filtro de DNS bloqueia '+login+' ou '+drive+'.',
    'The PS5 DNS lookup returned 0.0.0.0. Check whether a DNS filter blocks '+login+' or '+drive+'.',
    'El DNS de la PS5 devolvió 0.0.0.0. Comprueba si algún filtro DNS bloquea '+login+' o '+drive+'.'
  );
}
function notice(code){
  const messages={
    auth_expired:t('O código expirou. Gere outro.','Code expired. Generate a new one.','Código caducado. Genera otro.'),
    auth_failed:t('Falha na autorização. Confira os dados do aplicativo e as permissões.','Authorization failed. Check app credentials and permissions.','Error de autorización. Comprueba los datos de la aplicación y los permisos.'),
    google_api_key:t('Você colou uma chave de API. No Google Cloud, copie o ID e o segredo de um cliente OAuth para TVs.','You pasted an API key. In Google Cloud, copy the ID and secret of an OAuth client for TVs.','Pegaste una clave de API. En Google Cloud, copia el ID y el secreto de un cliente OAuth para TV.'),
    google_client:t('Cole o ID do cliente OAuth para TVs. Ele termina em .apps.googleusercontent.com.','Paste the OAuth client ID for TVs. It ends in .apps.googleusercontent.com.','Pega el ID del cliente OAuth para TV. Termina en .apps.googleusercontent.com.'),
    google_secret:t('Copie o segredo do mesmo cliente OAuth do Google. Confira se o valor está completo e sem espaços.','Copy the secret from the same Google OAuth client. Check for missing characters or spaces.','Copia el secreto del mismo cliente OAuth de Google. Comprueba que esté completo y sin espacios.'),
    ms_client:t('No Microsoft Entra, copie o ID do aplicativo (cliente). Ele tem 36 caracteres, incluindo os quatro hífens.','In Microsoft Entra, copy the Application (client) ID. It has 36 characters, including four hyphens.','En Microsoft Entra, copia el ID de aplicación (cliente). Tiene 36 caracteres, incluidos los cuatro guiones.'),
    storage_open:t('O PS5 não conseguiu abrir o arquivo de configuração. Verifique as permissões da pasta do CloudSave.','The PS5 could not open the settings file. Check the CloudSave folder permissions.','La PS5 no pudo abrir el archivo de configuración. Revisa los permisos de la carpeta de CloudSave.'),
    storage_write:t('O PS5 não conseguiu gravar os ajustes. Confira o espaço livre no console.','The PS5 could not write the settings. Check free space on the console.','La PS5 no pudo escribir los ajustes. Comprueba el espacio libre en la consola.'),
    storage_sync:t('O PS5 não conseguiu confirmar a gravação. Verifique o armazenamento do console e tente de novo.','The PS5 could not confirm the write. Check console storage and try again.','La PS5 no pudo confirmar la escritura. Revisa el almacenamiento de la consola y vuelve a intentarlo.'),
    storage_commit:t('O PS5 não conseguiu substituir o arquivo de configuração. Confira as permissões e tente novamente.','The PS5 could not replace the settings file. Check permissions and try again.','La PS5 no pudo reemplazar el archivo de configuración. Revisa los permisos y vuelve a intentarlo.'),
    auth_client:t('O serviço recusou os dados do aplicativo. Confira o ID, o tipo de cliente e, no Google, o segredo do mesmo cliente.','The provider rejected the app credentials. Check the ID, client type and, for Google, the matching client secret.','El servicio rechazó las credenciales. Comprueba el ID, el tipo de cliente y, para Google, el secreto del mismo cliente.'),
    auth_scope:t('O serviço recusou as permissões solicitadas. Revise as permissões do aplicativo para acessar os arquivos.','The provider rejected the requested permissions. Review the app’s file access permissions.','El servicio rechazó los permisos solicitados. Revisa los permisos de acceso a archivos de la aplicación.'),
    auth_denied:t('Acesso negado. Confira se a conta pode usar o aplicativo e autorize o acesso com um novo código.','Access denied. Check that your account can use the app and approve access with a new code.','Acceso denegado. Comprueba que tu cuenta pueda usar la aplicación y autoriza el acceso con un código nuevo.'),
    auth_link:t('O serviço retornou um link de autorização inválido. Gere outro código.','The provider returned an invalid authorization link. Generate a new code.','El servicio devolvió un enlace de autorización no válido. Genera otro código.'),
    auth_slow:t('O serviço pediu uma pausa. Aguarde alguns minutos antes de tentar novamente.','The provider requested a pause. Wait a few minutes before trying again.','El servicio solicitó una pausa. Espera unos minutos antes de volver a intentarlo.'),
    auth_refresh:t('Não foi possível manter o acesso à conta. Vincule a conta novamente e autorize o acesso contínuo.','CloudSave could not keep access to the account. Link it again and allow continued access.','CloudSave no pudo mantener el acceso a la cuenta. Vuelve a vincularla y autoriza el acceso continuo.'),
    auth_public:t('No Microsoft Entra, abra Autenticação e ative “Permitir fluxos de cliente público”. Depois, gere outro código.','In Microsoft Entra, open Authentication and enable “Allow public client flows”. Then generate a new code.','En Microsoft Entra, abre Autenticación y activa “Permitir flujos de cliente público”. Luego genera otro código.'),
    auth_http:t('O serviço de autorização retornou um erro. Aguarde um momento e tente de novo.','The authorization service returned an error. Wait a moment and try again.','El servicio de autorización devolvió un error. Espera un momento y vuelve a intentarlo.'),
    net_dns:t('O PS5 não conseguiu localizar o serviço. Confira o DNS do console e os filtros da rede.','The PS5 could not resolve the service address. Check the console’s DNS and network filters.','La PS5 no pudo resolver la dirección del servicio. Revisa el DNS de la consola y los filtros de red.'),
    net_google_zero:blockedDNS(cloudHosts.googleLogin,cloudHosts.googleDrive),
    net_ms_zero:blockedDNS(cloudHosts.msLogin,cloudHosts.msDrive),
    net_connect:t('O PS5 não conseguiu se conectar ao serviço. Confira se a rede permite acesso à internet pelo console.','The PS5 could not reach the service. Check that the network allows the console to access the internet.','La PS5 no pudo conectarse al servicio. Comprueba que la red permita el acceso a internet desde la consola.'),
    net_tls:t('O PS5 não conseguiu iniciar uma conexão segura. Confira a data, a hora e os filtros da rede.','The PS5 could not start a secure connection. Check the date, time and network filters.','La PS5 no pudo iniciar una conexión segura. Revisa la fecha, la hora y los filtros de red.'),
    net_clock:t('Confira a data, a hora e o fuso horário do PS5 e tente novamente.','Check the PS5 date, time and time zone, then try again.','Revisa la fecha, la hora y la zona horaria de la PS5 y vuelve a intentarlo.'),
    net_cert:t('O PS5 não conseguiu validar o certificado do serviço. Confira a data do console e os filtros HTTPS da rede.','The PS5 could not verify the service certificate. Check the console date and network HTTPS filters.','La PS5 no pudo validar el certificado del servicio. Comprueba la fecha de la consola y los filtros HTTPS de la red.'),
    net_io:t('A conexão com o serviço foi interrompida. Confira a rede do PS5 e tente de novo.','The connection to the service was interrupted. Check the PS5 network and try again.','Se interrumpió la conexión con el servicio. Revisa la red de la PS5 y vuelve a intentarlo.'),
    linked:t('Conta vinculada. Ative o envio para o perfil escolhido.','Account linked. Enable uploads for the selected profile.','Cuenta vinculada. Activa las subidas para el perfil elegido.'),
    network:t('Confira a conexão com a internet.','Check your internet connection.','Comprueba tu conexión a internet.'),
    queue:t('Há envios pendentes.','Uploads are pending.','Hay subidas pendientes.'),
    invalid:t('Não foi possível validar a cópia.','Backup verification failed.','No se pudo verificar la copia.'),
    storage:t('Verifique o espaço livre no console e na nuvem.','Check available space on the console and in the cloud.','Comprueba el espacio disponible en la consola y en la nube.'),
    scan:t('Verificando os saves.','Checking saves.','Buscando partidas.'),
    waiting:t('Aguardando o jogo fechar e o save terminar de gravar.','Waiting for the game to close and finish saving.','Esperando a que el juego se cierre y termine de guardar.'),
    startup:t('Falha ao iniciar','Startup failed','Error de inicio')+' - '+(state?.health?.stage||'BOOT')+' ('+(state?.health?.code??0)+')',
    unsupported:t('Não foi possível identificar o jogo aberto.','Could not identify the running game.','No se pudo identificar el juego en ejecución.')+' · appId '+(state?.console?.appId ?? state?.appId ?? '—'),
    client_invalid:t('Confira os dados do aplicativo.','Check your app credentials.','Comprueba los datos de la aplicación.'),
    client_locked:t('O aplicativo tem vínculos ativos ou em andamento.','An account is linked or signing in.','Hay cuentas vinculadas o iniciando sesión.'),
    no_client:t('Configure o aplicativo primeiro.','Set up the app first.','Configura la aplicación primero.'),
    profile_missing:t('Perfil não encontrado.','Profile not found.','Perfil no encontrado.'),
    already_linked:t('Desvincule a conta anterior primeiro.','Unlink the previous account first.','Desvincula primero la cuenta anterior.'),
    not_linked:t('Vincule uma conta primeiro.','Link an account first.','Vincula una cuenta primero.'),
    bad_request:t('Confira os dados e tente novamente.','Check your entries and try again.','Revisa los datos e inténtalo de nuevo.'),
    busy:t('Console ocupado. Tente novamente.','Console busy. Try again.','Consola ocupada. Inténtalo de nuevo.'),
    offline:t('PS5 offline. Abra o CloudSave no console.','PS5 offline. Open CloudSave on your console.','PS5 sin conexión. Abre CloudSave en la consola.'),
    saved:t('Ajustes salvos.','Settings saved.','Ajustes guardados.')
  };
  return Object.prototype.hasOwnProperty.call(messages,code)?messages[code]:t('Não foi possível concluir a operação.','Couldn’t complete the request.','No se pudo completar la operación.');
}
const providers={onedrive:'OneDrive',google:'Google Drive'};
const choicesByProfile=new Map();
function providerOf(p){
  if(p?.linked) return p.provider==='Google Drive'?'google':'onedrive';
  if(p?.pendingLink) return p.pendingLink.provider;
  return choicesByProfile.get(p?.id) || (state.googleReady&&!state.cloudReady?'google':'onedrive');
}
function ready(service){return service==='google'?state.googleReady:state.cloudReady;}
function company(service){return service==='google'?'Google':'Microsoft';}
function openSetup(service){return t('Configurar ','Set up ','Configurar ')+providers[service];}
function linkTitle(service){return t('Vincular ','Link ','Vincular ')+providers[service];}

translate();
const tokenKey = 'cloudsave.session';
const isTV = () => location.pathname.replace(/\/$/, '') === '/tv';
const localTV = () => isTV() && location.hostname === '127.0.0.1';
const tokenFormat = /^[A-Z0-9]{12}$/;
let key = localTV() ? '' : location.hash.slice(1).toUpperCase();
let state, selected, pending = false, showingAll = false, currentRequest = 0;
let expiresTimer, toastTimer, refreshTimer, linkFor, cloudWatch, cloudTimeout;
if (location.hash) history.replaceState(null, '', location.pathname);
try {
  if (!key && !localTV()) key = sessionStorage.getItem(tokenKey) || '';
  if (!isTV() && tokenFormat.test(key)) sessionStorage.setItem(tokenKey, key);
} catch { /* Armazenamento privado indisponível. */ }

function node(tag, text, className) {
  const el = document.createElement(tag);
  if (text != null) el.textContent = text;
  if (className) el.className = className;
  return el;
}
function button(text, className, handler) {
  const el = node('button', text, className);
  el.type = 'button';
  el.onclick = handler;
  return el;
}
function icon(name) {
  const svg = document.createElementNS('http://www.w3.org/2000/svg','svg');
  svg.setAttribute('class','ic');
  svg.setAttribute('aria-hidden','true');
  const use = document.createElementNS(svg.namespaceURI, 'use');
  use.setAttribute('href','#'+name);
  svg.append(use);
  return svg;
}
function external(title, url, cls = 'primary') {
  const a = node('a', title, cls);
  a.target = '_blank';
  a.href = url;
  a.rel = 'noreferrer noopener';
  return a;
}
function qr(container, value) {
  if (typeof window.qrcode !== 'function') return false;
  const graphic = window.qrcode(0, 'M');
  graphic.addData(value);
  graphic.make();
  // Only the bundled QR library generates this markup; no server-provided HTML.
  const svg = graphic.createSvgTag({cellSize:5,margin:20,scalable:true});
  const image = new DOMParser().parseFromString(svg, 'image/svg+xml').documentElement;
  if (image.localName !== 'svg') return false;
  container.replaceChildren(image);
  return true;
}
function gate(title, subtitle, action, onClick) {
  $('dashboard').hidden = $('toolbar').hidden = true;
  $('gate').hidden = $('brandTag').hidden = false;
  $('gateTitle').textContent = title;
  $('gateText').textContent = subtitle;
  $('gateButton').hidden = !action;
  $('gateButton').textContent = action;
  $('gateButton').onclick = onClick;
}
function clearTV(){
  $('gate').classList.remove('tv');
  for (const id of ['pairing','manualPair','pairPrivacy','retryPair']) {
    $(id).hidden=true;
    $(id).replaceChildren();
  }
  $('gateButton').onclick=null;
}
async function pairRequest(endpoint) {
  const controller=new AbortController();
  const timer=setTimeout(()=>controller.abort(),10000);
  try {
    const response=await fetch('/pair/'+endpoint,{
      method:'POST',headers:{'X-CloudSave-Pair':'1'},cache:'no-store',redirect:'error',
      referrerPolicy:'no-referrer',credentials:'omit',signal:controller.signal
    });
    if(response.status===429) return {limited:true};
    if(response.status!==200) throw new Error();
    const data=await response.json();
    if(endpoint==='notify') return {ok:data.ok===true};
    if(typeof data.key!=='string'||!tokenFormat.test(data.key)||typeof data.origin!=='string')throw new Error();
    return {key:data.key,origin:data.origin};
  } finally {clearTimeout(timer);}
}
function notificationControls(form) {
  const feedback=node('p');
  feedback.id='notifyFeedback';
  feedback.setAttribute('role','status');
  feedback.hidden=true;
  const request=button(t('Mostrar código no PS5','Show code on PS5','Mostrar código en la PS5'),'secondary',async()=>{
    request.disabled=true;
    feedback.hidden=false;
    feedback.textContent=t('Enviando solicitação…','Requesting code…','Solicitando código…');
    try {
      const result=await pairRequest('notify');
      if (result.limited) {
        feedback.textContent=t('Aguarde 30 segundos entre pedidos.','Wait 30 seconds between requests.','Espera 30 segundos entre solicitudes.');
      } else if(result.ok) {
        feedback.textContent=t('Veja o código na notificação do PS5.','Check the PS5 notification for your code.','Busca el código en la notificación de la PS5.');
      } else throw new Error();
    } catch {
      feedback.textContent=t('Não foi possível exibir o código. Confira o PS5 e tente novamente.','Couldn’t show the code. Check your PS5 and try again.','No se pudo mostrar el código. Revisa la PS5 y vuelve a intentarlo.');
    } finally {request.disabled=false;}
  });
  request.id='notifyBtn';
  form.append(request,feedback);
}
function enter(message) {
  ++currentRequest;
  $('refreshBtn').disabled = false;
  key = '';
  state = undefined;
  clearTimeout(refreshTimer);
  try { sessionStorage.removeItem(tokenKey); } catch {}
  if (sheet.open) sheet.close();
  clearTV();
  gate(t("Conecte seu celular","Connect your phone","Conecta tu móvil"), message || t('Escaneie o QR Code da TV ou digite o código. Use uma rede confiável. Este acesso permite gerenciar todos os perfis.','Scan the TV QR code or enter the code. Use a trusted network. This gives access to all profiles.','Escanea el QR del televisor o introduce el código. Usa una red de confianza. Podrás gestionar todos los perfiles.'));
  if ($('signIn')) return;
  const form = node('form'), input = node('input');
  form.id = 'signIn';
  input.autocomplete = 'off';
  input.autocapitalize = 'characters';
  input.spellcheck = false;
  input.required = true;
  input.placeholder = t("Código de acesso","Access code","Código de acceso");
  input.setAttribute('aria-label', t("Código de acesso de 12 caracteres","12-character access code","Código de acceso de 12 caracteres"));
  input.maxLength = 16;
  input.addEventListener('input', () => {
    input.value = input.value.toUpperCase().replace(/[\s-]/g, '');
    input.setCustomValidity('');
  });
  const connect=node('button',t("Conectar","Connect","Conectar"),'primary');
  connect.type='submit';
  form.append(input,connect);
  notificationControls(form);
  form.onsubmit = event => {
    event.preventDefault();
    if (!tokenFormat.test(input.value)) {
      input.setCustomValidity(t("Use as 12 letras e números do código.","Enter all 12 letters and numbers.","Introduce las 12 letras y números del código."));
      input.reportValidity();
      return;
    }
    key = input.value;
    if(!isTV()) try {sessionStorage.setItem(tokenKey,key);} catch {}
    input.value = '';
    form.remove();
    start();
  };
  $('gateTitle').parentNode.append(form);
}
function lanOrigin(origin) {
  const match=/^http:\/\/(\d{1,3}\.\d{1,3}\.\d{1,3}\.\d{1,3}):7079$/.exec(origin);
  if(!match)return '';
  const parts=match[1].split('.').map(Number);
  if(parts.some(n=>n>255)||parts.join('.')!==match[1])return '';
  const [a,b]=parts;
  return a===10 || (a===172 && b>=16 && b<=31) || (a===192 && b===168) ? origin : '';
}
function showTV(origin){
  const panel=$('manualPair'), display=$('pairing'), image=node('div',null,'qr');
  image.id='pairingQR';
  let hasQR=false;
  if(origin)try{hasQR=qr(image,origin+'/#'+key);}catch{/* Manual entry still works. */}
  $('gate').classList.add('tv');
  const intro=hasQR
    ?t('Na mesma rede do PS5, escaneie o QR Code ou use o endereço e o código abaixo.','On the same network as your PS5, scan the QR code or use the address and code below.','En la misma red que la PS5, escanea el QR o usa la dirección y el código de abajo.')
    :origin?t('No celular, abra o endereço abaixo e digite o código.','On your phone, open this address and enter the code.','Abre esta dirección en tu móvil e introduce el código.')
      :t('Conecte o PS5 e o celular à mesma rede. Tente novamente para ver o endereço e o QR Code.','Connect your PS5 and phone to the same network. Try again to see the address and QR code.','Conecta la PS5 y tu móvil a la misma red. Vuelve a intentarlo para ver la dirección y el QR.');
  gate(t('Continue no celular','Continue on your phone','Continúa en tu móvil'),intro,
    t('Configurar nesta tela','Set up on this screen','Configurar en esta pantalla'),()=>{
      clearTV();
      history.replaceState(null,'','/');
      try{sessionStorage.setItem(tokenKey,key);}catch{}
      start();
    });
  panel.hidden=display.hidden=$('pairPrivacy').hidden=false;
  if(origin) {
    const address=node('strong',origin);
    address.id='pairingAddress';
    panel.append(node('span',t('Endereço','Address','Dirección')),address);
  } else {
    $('retryPair').hidden=false;
    $('retryPair').textContent=t('Tentar novamente','Try again','Reintentar');
    $('retryPair').onclick=start;
  }
  const code=node('strong',key.match(/.{4}/g).join(' '));
  code.id='pairingCode';
  panel.append(node('span',t('Código de acesso','Access code','Código de acceso')),code);
  $('pairPrivacy').textContent=t('Este código dá acesso a todos os perfis. Mantenha-o privado.','This code gives access to every profile. Keep it private.','Este código da acceso a todos los perfiles. Mantenlo en privado.');
  if(hasQR) display.append(image);
  else display.append($('gate').querySelector('.cloudArt').cloneNode(true));
  $('gateButton').focus({preventScroll:true});
}
async function loadTV() {
  clearTV();
  const request=++currentRequest;
  gate(t('Conectando…','Connecting…','Conectando…'),t('Preparando o pareamento.','Preparing to pair.','Preparando la vinculación.'));
  try {
    if (localTV()) {
      const data=await pairRequest('console');
      if(request!==currentRequest)return;
      if(!data.key) throw new Error();
      key=data.key;
      showTV(lanOrigin(data.origin));
    } else {
      const result=await api('status');
      if(request!==currentRequest)return;
      if(!result.console||!Array.isArray(result.profiles))throw new Error();
      try{sessionStorage.setItem(tokenKey,key);}catch{}
      showTV(location.origin);
    }
  } catch {
    if(request!==currentRequest)return;
    clearTV();
    gate(t('Pareamento indisponível','Pairing unavailable','Vinculación no disponible'),
      t('Confira se o CloudSave está ativo no PS5.','Check that CloudSave is running on your PS5.','Comprueba que CloudSave está activo en la PS5.'),
      t('Tentar novamente','Try again','Reintentar'),start);
  }
}
function start() {
  if (localTV()) return loadTV();
  if (!tokenFormat.test(key)) return enter();
  if (isTV()) return loadTV();
  gate(t("Conectando…","Connecting…","Conectando…"), t("Buscando os perfis do console.","Loading console profiles.","Buscando los perfiles de la consola."));
  refresh();
}

async function api(path, data) {
  const options = {method:data?'POST':'GET',headers:{'X-CloudSave':key},cache:'no-store',redirect:'error',referrerPolicy:'no-referrer'};
  if (data) {
    options.headers['Content-Type']='application/json';
    options.body=JSON.stringify(data);
  }
  const abort = new AbortController();
  const timeout = setTimeout(()=>abort.abort(),30000);
  try {
    const response = await fetch('/api/'+path, {...options,signal:abort.signal});
    if (response.status===401 || response.status===403) {
      enter(t("Código inválido ou expirado. Abra o CloudSave no console e use um novo código.","Invalid or expired code. Open CloudSave on your console to get a new one.","Código incorrecto o caducado. Abre CloudSave en la consola para obtener otro."));
      throw new Error(t("Acesso expirado.","Access expired.","Acceso caducado."));
    }
    const result = response.status===204 ? {} : await response.json();
    if (!response.ok || result.error) throw new Error(notice(result.error));
    return result;
  } catch (e) {
    if (e instanceof TypeError || e instanceof SyntaxError || e.name==='AbortError') {
      throw new Error(t("Sem resposta do CloudSave. Confira a conexão com o console e tente novamente.","CloudSave is not responding. Check your connection and try again.","CloudSave no responde. Comprueba la conexión y vuelve a intentarlo."));
    }
    throw e;
  } finally { clearTimeout(timeout); }
}
function flash(text) {
  clearTimeout(toastTimer);
  $('toast').textContent = text;
  $('toast').hidden = false;
  toastTimer = setTimeout(()=>$('toast').hidden=true,4000);
}
function error(text) {
  const el = sheet.open ? $('sheetError') : $('alert');
  el.hidden = false;
  el.textContent = text;
  if (sheet.open) el.scrollIntoView({block:'nearest'});
}
function scheduleRefresh(){
  clearTimeout(refreshTimer);
  if (state && key) refreshTimer=setTimeout(refresh,cloudWatch ? 2500 : linkFor ? 3800 : 25000);
}
async function refresh() {
  clearTimeout(refreshTimer);
  const request = ++currentRequest;
  $('refreshBtn').disabled = true;
  try {
    const result = await api('status');
    if (!key || request !== currentRequest) return;
    if (!Array.isArray(result.profiles) || !result.console) throw new Error(t("Dados do console indisponíveis.","Console data unavailable.","Datos de la consola no disponibles."));
    const previous = state;
    state = result;
    if (cloudWatch && sheet.open) cloudWatch(state.cloudCheck);
    if (linkFor && sheet.open) {
      const {id,provider,generation}=linkFor, profile=state.profiles.find(p=>p.id===id);
      const failure=profile?.linkError ?? state.linkError;
      if (profile?.linked) {
        stopLink();
        sheet.close();
        flash(t("Conta vinculada.","Account linked.","Cuenta vinculada."));
      } else if (failure?.id===id && failure.provider===provider && failure.error) {
        stopLink();
        if (profile) linkIntro(profile,provider);
        else dialog(linkTitle(provider));
        error(notice(failure.error));
      } else if (generation!=null && (profile?.pendingLink?.generation!==generation || profile.pendingLink.provider!==provider)) {
        stopLink();
        sheet.close();
        flash(t('Este código não está mais ativo.','This code is no longer active.','Este código ya no está activo.'));
      }
    }
    if (!previous || JSON.stringify(previous)!==JSON.stringify(result) || $('alert').dataset.failure) render();
  } catch (e) {
    if (!key || request !== currentRequest) return;
    if (!state) gate(t("Falha na conexão","Connection failed","Error de conexión"),e.message,t("Tentar novamente","Try again","Reintentar"),refresh);
    else {
      $('alert').dataset.failure='1';
      $('led').classList.remove('online');
      connection(false, 'PS5');
      $('alert').hidden=false;
      $('alert').textContent=e.message;
    }
  } finally {
    if (request===currentRequest) {
      $('refreshBtn').disabled = false;
      scheduleRefresh();
    }
  }
}
async function submit(source, path, data, message, onComplete) {
  if (pending) return;
  source.disabled = pending = true;
  $('sheetError').hidden = true;
  try {
    const result = await api(path,data);
    if (!key) return;
    if (!source.isConnected || (!sheet.open && body.contains(source))) {
      if (path==='link'||path==='cancelLink') await refresh();
      return;
    }
    if (onComplete) onComplete(result);
    else {
      if (sheet.open && body.contains(source)) sheet.close();
      flash(message);
    }
    await refresh();
  } catch (e) {
    if (key) error(e.message);
    if (key && path==='cancelLink') await refresh();
  }
  finally { pending = source.disabled = false; }
}

const avatarShapes = [
  'M20 3 37 32H3ZM20 14l-7 12h14Z',
  'M6 10 10 6l10 10L30 6l4 4-10 10 10 10-4 4-10-10-10 10-4-4 10-10Z',
  'M5 5h30v30H5Zm6 6v18h18V11Z',
  'M20 4a16 16 0 1 0 0 32 16 16 0 0 0 0-32m0 6a10 10 0 1 1 0 20 10 10 0 0 1 0-20',
  'M20 2 38 20 20 38 2 20Zm0 9-9 9 9 9 9-9Z'
];
function avatar(profile) {
  const index = Math.max(0,state.profiles.indexOf(profile)) % avatarShapes.length;
  const el=node('span',null,'avatar tone'+index);
  const svg=document.createElementNS('http://www.w3.org/2000/svg','svg');
  svg.setAttribute('viewBox','0 0 40 40');
  svg.setAttribute('aria-hidden','true');
  const path=document.createElementNS(svg.namespaceURI,'path');
  path.setAttribute('fill-rule','evenodd');
  path.setAttribute('d',avatarShapes[index]);
  svg.append(path);
  el.append(svg);
  return el;
}
function nameOf(profile) { return profile.name || t("Perfil ","Profile ","Perfil ")+profile.id; }
function person(el,profile) {
  const copy=node('span');
  const games=profile.games===1?t("1 jogo","1 game","1 juego"):profile.games+t(" jogos"," games"," juegos");
  const sameName=state.profiles.some(p=>p.id!==profile.id && nameOf(p)===nameOf(profile));
  copy.append(node('strong',nameOf(profile)),node('small',games+(sameName?' · '+profile.id:'')));
  el.replaceChildren(avatar(profile),copy);
}
function current() {return state.profiles.find(p=>p.id===selected);}
function connection(online,name) {
  const label=(name||'PS5')+(online?t(" online"," online"," en línea"):t(" offline"," offline"," sin conexión"));
  const connection=$('console').parentElement;
  connection.setAttribute('role','status');
  connection.setAttribute('aria-label',label);
  connection.title=label;
  $('console').replaceChildren(node('span',label,'wideStatus'),node('span',online?t("Online","Online","En línea"):t("Offline","Offline","Sin conexión"),'compactStatus'));
}
function dateText(time) {
  if (!time) return '';
  const d = new Date(Number(time) ? (+time < 1e12 ? +time*1000 : +time) : time);
  return Number.isNaN(+d)?String(time):d.toLocaleString(locale,{day:'2-digit',month:'short',hour:'2-digit',minute:'2-digit'});
}
function render() {
  $('gate').hidden=$('brandTag').hidden=true;
  $('toolbar').hidden=$('dashboard').hidden=false;
  const {console:ps,profiles}=state;
  const focus=document.activeElement.dataset.profile;
  $('led').classList.toggle('online',ps.online);
  connection(ps.online,ps.name);
  const warning=$('alert');
  delete warning.dataset.failure;
  warning.hidden=false;
  warning.replaceChildren();
  if (!ps.online) warning.append(node('span',notice(state.message || 'offline')),button(t('Tentar de novo','Try again','Reintentar'),'link',refresh));
  else if (state.message && state.message!=='linked') warning.textContent=notice(state.message);
  else if (!ps.automatic) warning.append(node('span',t('Backup automático desativado para todos os perfis.','Automatic backups are off for all profiles.','Copias automáticas desactivadas para todos los perfiles.')),button(t('Configurar','Set up','Configurar'),'link',()=>confirmAutomatic(true)));
  else warning.hidden=true;
  if (!current()) selected=profiles[0]?.id;
  const profile=current();
  $('profileCount').textContent=profiles.length;
  $('profiles').replaceChildren();
  $('profilePicker').hidden=!profile;
  $('profilePicker').setAttribute('aria-expanded','false');
  if (profile) {
    person($('profilePicker'),profile);
    $('profilePicker').append(icon('down'));
    $('profilePicker').setAttribute('aria-label',t("Selecionar perfil. Atual: ","Switch profile. Current profile: ","Cambiar de perfil. Perfil actual: ")+nameOf(profile));
  } else $('profiles').append(node('p',t("Sem perfis disponíveis.","No profiles available.","No hay perfiles disponibles.")));
  profiles.forEach(p=>{
    const option=button(null,'person',()=>{
      const mobile=$('profilePicker').getAttribute('aria-expanded')==='true';
      selected=p.id;
      showingAll=false;
      render();
      if (mobile) $('profilePicker').focus();
    });
    option.dataset.profile=p.id;
    option.setAttribute('aria-pressed',String(p===profile));
    person(option,p);
    if (p===profile) option.append(icon('check'));
    $('profiles').append(option);
    if (focus===String(p.id)) option.focus({preventScroll:true});
  });
  const hero=(title,desc,label,fn)=>{
    $('heroTitle').textContent=title;
    $('heroDesc').textContent=desc;
    $('actionText').textContent=label;
    $('action').onclick=fn;
  };
  const provider=providerOf(profile), service=providers[provider];
  for (const id of Object.keys(providers)) {
    const el=$(id);
    el.hidden=!profile || ((profile.linked||!!profile.pendingLink)&&id!==provider);
    el.disabled=!!(profile?.linked||profile?.pendingLink);
    el.setAttribute('aria-pressed',String(id===provider));
    el.onclick=()=>{choicesByProfile.set(profile.id,id); render();};
  }
  const noGames=!profile?.titles?.length;
  $('manual').hidden=noGames||!profile.linked||!profile.enabled;
  $('localBackup').hidden=noGames;
  $('manual').onclick=()=>backup(profile,false);
  $('localBackup').onclick=()=>backup(profile,true);
  const manage=t('Gerenciar backup','Manage backups','Gestionar copias');
  if (state.message==='startup') hero(t('Diagnóstico','Diagnostics','Diagnóstico'),notice('startup'),$('refreshBtn').title,refresh);
  else if (!profile) hero(t('Nenhum perfil','No profiles','Sin perfiles'),ps.online?t('Abra um jogo e crie um save para começar.','Start a game and save your progress to get started.','Abre un juego y guarda una partida para empezar.'):notice('offline'),$('refreshBtn').title,refresh);
  else if (!profile.linked&&profile.pendingLink) hero(t('Vínculo pendente','Pending authorization','Vinculación pendiente'),
    t('Conclua a autorização no ','Finish signing in to ','Completa la autorización en ')+service+t(' com o código gerado ou cancele para reconfigurar o aplicativo.',' with the code you received, or cancel to change the app settings.',' con el código generado o cancela para cambiar los ajustes de la aplicación.'),
    cancelLinkTitle(),e=>cancelLink(e.currentTarget,profile.id,profile.pendingLink));
  else if (!profile.linked&&!ready(provider)) hero(t('Configure sua conta','Set up your account','Configura tu cuenta'),t('Cadastre o aplicativo para conectar sua conta ao ','Register the app to connect your account to ','Registra la aplicación para conectar tu cuenta a ')+service+'.',openSetup(provider),()=>setupClient(provider));
  else if (!profile.linked) hero(t('Conecte sua conta','Connect your account','Conecta tu cuenta'),t('Guarde os saves de ','Back up saves for ','Guarda las partidas de ')+nameOf(profile)+t(' no ',' on ',' en ')+service+'.',linkTitle(provider),()=>linkIntro(profile,provider));
  else if (!profile.enabled) hero(t('Envio pausado','Uploads paused','Subidas en pausa'),nameOf(profile)+t(' está vinculado ao ',' is linked to ',' está vinculado a ')+service+'.',t('Ativar envio','Enable uploads','Activar subidas'),()=>enable(profile));
  else if (!ps.online || !ps.automatic) hero(service+t(' vinculado',' linked',' vinculado'),!ps.online?notice('offline'):t('Ative o backup automático ou escolha um jogo para enviar agora.','Turn on automatic backups or select a game to back up now.','Activa las copias automáticas o elige un juego para hacer una copia ahora.'),manage,settings);
  else hero(t('Envio ativado','Uploads enabled','Subidas activadas'),profile.lastSync?t('Último envio em ','Last upload on ','Última subida el ')+dateText(profile.lastSync)+'.':t('Aguardando o primeiro envio de ','Waiting for the first upload for ','Esperando la primera subida de ')+nameOf(profile)+'.',manage,settings);
  historyRows();
}
function historyRows(){
  const rows=(state.history || []).filter(row=>current() && row.profile===selected);
  const sent=t('Enviado','Uploaded','Subido'), failed=t('Falha','Failed','Error');
  const statuses={ok:sent,sent,uploaded:sent,success:sent,done:sent,error:failed,failed,pending:t('Pendente','Pending','Pendiente'),queued:t('Na fila','Queued','En cola'),uploading:t('Enviando','Uploading','Subiendo'),local:t('Só no PS5','PS5 only','Solo en PS5')};
  $('rows').replaceChildren();
  $('empty').hidden=rows.length>0;
  $('more').hidden=rows.length<=5;
  $('more').textContent=showingAll?t("Ver menos","Show less","Ver menos"):t("Ver todos","Show all","Ver todo");
  rows.slice(0,showingAll?rows.length:5).forEach(row=>{
    const el=node('div',null,'row'), details=node('div');
    const profile=state.profiles.find(p=>p.id===row.profile);
    details.append(node('strong',row.title),node('small',[profile?nameOf(profile):row.profile,dateText(row.time)].filter(Boolean).join(' · ')));
    if(row.status==='local') details.append(node('small','/data/CloudSave/local'));
    const status=statuses[String(row.status).toLowerCase()] || row.status;
    el.append(icon('gamepad'),details,node('span',status,'badge '+(status===sent?'good':status===failed?'bad':'')));
    $('rows').append(el);
  });
}
$('profilePicker').onclick=()=>{
  const open=$('profilePicker').getAttribute('aria-expanded')==='true';
  $('profilePicker').setAttribute('aria-expanded',String(!open));
};
$('more').onclick=()=>{showingAll=!showingAll;historyRows();};
$('refreshBtn').onclick=refresh;
$('settingsBtn').onclick=settings;
$('closeBtn').onclick=()=>sheet.close();
function stopLink(){
  clearInterval(expiresTimer);
  linkFor=null;
}
sheet.onclose=()=>{stopLink();stopCloudWatch();body.replaceChildren();};
function dialog(title,...children){
  $('sheetTitle').textContent=title;
  $('sheetError').hidden=true;
  body.replaceChildren(...children);
  if (!sheet.open) sheet.showModal();
  sheet.scrollTop=0;
  $('closeBtn').focus({preventScroll:true});
}
function account(p) {
  const el=node('div',null,'account');
  person(el,p);
  return el;
}
function toggle(title,description,checked,action) {
  const row=node('div',null,'formLine'), text=node('div');
  text.append(node('h3',title),node('p',description));
  const control=button(null,'switch',action);
  control.setAttribute('role','switch');
  control.setAttribute('aria-label',title);
  control.setAttribute('aria-checked',String(checked));
  row.append(text,control);
  return row;
}
function field(label,input) {
  const el=node('label',label,'field');
  el.append(input);
  return el;
}
function backup(p,local) {
  const game=node('select');
  game.id='gameTitle';
  for(const title of p.titles){
    const option=node('option',title.name&&title.name!==title.id?title.name+' · '+title.id:title.id);
    option.value=title.id;
    game.append(option);
  }
  const hint=local?t('O arquivo ficará apenas no PS5 em /data/CloudSave/local. Esta cópia não será enviada à nuvem.','This copy stays on your PS5 in /data/CloudSave/local. It will never be uploaded.','La copia se guardará solo en la PS5 en /data/CloudSave/local. No se subirá a la nube.'):t('O envio será feito após fechar o jogo e concluir a gravação do save. Destino','The upload will start once the game is closed and the save is stable. Destination','La subida comenzará cuando se cierre el juego y termine de guardarse la partida. Destino')+' · '+p.provider;
  dialog($(local?'localBackup':'manual').textContent,account(p),field(t('Escolha um jogo','Choose a game','Elige un juego'),game),node('p',hint),
    button(t('Adicionar à fila','Add to queue','Añadir a la cola'),'primary',e=>submit(e.currentTarget,'backup',{id:p.id,title:game.value,...(local?{local:true}:{})},t('Backup na fila.','Backup queued.','Copia en cola.'))));
}
function enable(p){
  dialog(t('Ativar envio ao ','Enable uploads to ','¿Activar subidas a ')+p.provider+'?',account(p),
    node('p',t('O envio automático acompanha as mudanças a partir da ativação. Para um save existente, escolha o backup manual de um jogo.','Automatic uploads track changes from now on. For an existing save, select a game and request a manual backup.','Las subidas automáticas detectarán los cambios a partir de ahora. Para una partida existente, elige un juego y solicita una copia manual.')),
    button(t('Ativar envio','Enable uploads','Activar subidas'),'primary',e=>submit(e.currentTarget,'settings',{id:p.id,enabled:true},notice('saved'))));
}
function settings(){
  const p=current(), automatic=state.console.automatic, items=[];
  if(p) items.push(account(p));
  if(p?.pendingLink&&!p.linked) items.push(cancelLinkButton(p.id,p.pendingLink));
  items.push(toggle(t('Backup automático','Automatic backups','Copias automáticas'),t('Vale para todos os perfis do PS5.','Applies to all PS5 profiles.','Afecta a todos los perfiles de la PS5.'),automatic,()=>confirmAutomatic(!automatic)));
  items.push(button(t('Espera após fechar o jogo','Delay after closing a game','Espera al cerrar el juego')+' · '+(state.console.settleSeconds??5)+' s','secondary',()=>confirmAutomatic(automatic,true)));
  if(p?.linked){
    items.push(toggle(t('Enviar ao ','Upload to ','Subir a ')+p.provider,t('Somente para este perfil.','Only for this profile.','Solo para este perfil.'),p.enabled,e=>p.enabled?submit(e.currentTarget,'settings',{id:p.id,enabled:false},notice('saved')):enable(p)));
    const unlink=t('Desvincular','Unlink','Desvincular');
    items.push(button(unlink+' '+p.provider,'secondary danger',()=>dialog(unlink+' '+p.provider+'?',account(p),
      node('p',t('O histórico e os ZIPs pendentes ficarão no PS5. Os envios para essa conta serão interrompidos. As cópias na nuvem continuarão lá.','History and pending ZIP files will stay on your PS5. Uploads to this account will stop. Cloud backups will remain in place.','El historial y los ZIP pendientes quedarán en la PS5. Las subidas a esta cuenta se detendrán. Las copias en la nube se conservarán.')),
      button(unlink,'secondary danger',e=>submit(e.currentTarget,'unlink',{id:p.id},t('Conta desvinculada.','Account unlinked.','Cuenta desvinculada.'))))));
  }
  for(const id of Object.keys(providers)){
    if(!ready(id)) items.push(button(openSetup(id),'secondary',()=>setupClient(id)));
    else {
      if(p&&!p.linked&&!p.pendingLink) items.push(button(linkTitle(id),'secondary',()=>linkIntro(p,id)));
      items.push(...editClientControls(id));
    }
  }
  items.push(button(testTitle(),'secondary',testConnection));
  items.push(button(t('Sair deste aparelho','Sign out on this device','Cerrar sesión en este dispositivo'),'link',()=>enter()));
  dialog($('settingsBtn').title,...items);
}
function testTitle(){return t('Testar conexão','Test connection','Probar conexión');}
function stopCloudWatch(){
  if(!cloudWatch) return;
  cloudWatch=null;
  clearTimeout(cloudTimeout);
  scheduleRefresh();
}
function testConnection(){
  const names={
    googleLogin:t('Login do Google','Google sign-in','Acceso a Google'), googleDrive:providers.google,
    msLogin:t('Login da Microsoft','Microsoft sign-in','Acceso a Microsoft'), msDrive:providers.onedrive
  };
  const list=node('div',null,'cloudResults');
  list.setAttribute('role','status');
  let rendered;
  const startLabel=t('Iniciar teste','Start test','Iniciar prueba');
  const start=button(startLabel,'primary',async()=>{
    $('sheetError').hidden=true;
    markRunning();
    showResults(null);
    try {
      await api('checkCloud',{});
      if(!sheet.open || !start.isConnected) return;
      watch();
      await refresh();
    } catch(e) {
      if(!sheet.open || !start.isConnected) return;
      finish();
      error(e.message);
    }
  });
  function markRunning(){
    start.disabled=true;
    start.textContent=t('Testando no PS5…','Testing on PS5…','Probando en la PS5…');
  }
  function showResults(check){
    const snapshot=JSON.stringify(check||null);
    if(snapshot===rendered) return;
    rendered=snapshot;
    const failures=new Map(),rows=[];
    for(const [id,name] of Object.entries(names)){
      const row=node('div',null,'cloudTarget'), target=node('div');
      const result=check?.results?.[id];
      target.append(node('strong',name),node('small',cloudHosts[id]));
      const status=node('span',check?.running===false?t('Sem resultado','No result','Sin resultado'):t('Aguardando','Waiting','En espera'));
      if(result==='ok'){
        status.className='good';
        status.textContent='HTTPS OK';
      } else if(result){
        const message=notice(result);
        if(!failures.has(message)) failures.set(message,t('Falha ','Error ','Error ')+(failures.size+1));
        status.className='bad';
        status.textContent=failures.get(message);
      }
      row.append(target,status);
      rows.push(row);
    }
    for(const [message,label] of failures) rows.push(node('p',label+' · '+message,'bad'));
    list.replaceChildren(...rows);
  }
  function finish(){
    stopCloudWatch();
    start.disabled=false;
    start.textContent=t('Testar novamente','Test again','Volver a probar');
  }
  function watch(){
    cloudWatch=check=>{
      if(!check) return;
      showResults(check);
      if(check.running===false) finish();
    };
    cloudTimeout=setTimeout(()=>{
      finish();
      error(t('O teste levou mais de dois minutos. Tente novamente.','The test took more than two minutes. Try again.','La prueba tardó más de dos minutos. Vuelve a intentarlo.'));
    },120000);
  }
  dialog(testTitle(),node('p',t(
    'O PS5 testa a conexão sem usar dados da conta nem enviar saves. “HTTPS OK” confirma apenas o acesso ao endereço.',
    'The PS5 tests the connection without using account data or sending saves. “HTTPS OK” only confirms the address is reachable.',
    'La PS5 prueba la conexión sin usar datos de la cuenta ni enviar partidas. “HTTPS OK” solo confirma el acceso a la dirección.'
  )),start,list);
  showResults(state.cloudCheck);
  if(state.cloudCheck?.running){
    markRunning();
    watch();
    refresh();
  }
}
function confirmAutomatic(enabled,edit=false){
  const delay=node('input');
  Object.assign(delay,{type:'number',id:'settleSeconds',min:'1',max:'120',step:'1',required:true,value:String(state.console.settleSeconds??5)});
  const title=edit?t('Espera após fechar o jogo','Delay after closing a game','Espera al cerrar el juego'):enabled?t('Ativar backup automático?','Enable automatic backups?','¿Activar copias automáticas?'):t('Pausar backup automático?','Pause automatic backups?','¿Pausar las copias automáticas?');
  dialog(title,node('p',t('A alteração vale para todos os perfis. Após fechar o jogo, o CloudSave aguarda a gravação terminar. Use de 1 a 120 segundos. O padrão é 5 segundos.','This affects all profiles. After a game closes, CloudSave waits for saving to finish. Choose 1 to 120 seconds. The default is 5 seconds.','El cambio afecta a todos los perfiles. Al cerrar un juego, CloudSave espera a que termine de guardar. Elige de 1 a 120 segundos. El valor predeterminado es 5 segundos.')),
    field(t('Segundos','Seconds','Segundos'),delay),
    button(edit?t('Salvar','Save','Guardar'):enabled?t('Ativar para todos','Enable for everyone','Activar para todos'):t('Pausar para todos','Pause for everyone','Pausar para todos'),'primary',e=>{
      if(delay.reportValidity())submit(e.currentTarget,'automatic',{enabled,settleSeconds:delay.valueAsNumber},notice('saved'));
    }),button(t('Cancelar','Cancel','Cancelar'),'secondary',()=>sheet.close()));
}
function editClientControls(provider){
  if(state.profiles.some(p=>(p.linked||p.pendingLink)&&providerOf(p)===provider)) return [];
  return [button(t('Editar aplicativo do ','Edit app for ','Editar aplicación de ')+providers[provider],'link',()=>setupClient(provider))];
}
function setupClient(provider){
  const google=provider==='google',input=node('input'),secret=node('input');
  // Validate whole values on save. A maxlength attribute silently cuts pasted credentials.
  Object.assign(input,{id:'clientId',type:'password',placeholder:google?'…apps.googleusercontent.com':'xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx',autocomplete:'off',autocapitalize:'none',spellcheck:false});
  Object.assign(secret,{id:'clientSecret',type:'password',autocomplete:'off',spellcheck:false});
  const intro=google?t(
    'No Google Cloud, ative a Google Drive API. Crie um cliente OAuth do tipo “TVs e dispositivos com entrada limitada” e copie os dois dados desse cliente.',
    'In Google Cloud, enable the Google Drive API. Create an OAuth client for “TVs and Limited Input devices” and copy both values from that client.',
    'En Google Cloud, habilita Google Drive API. Crea un cliente OAuth para “TV y dispositivos de entrada limitada” y copia ambos datos de ese cliente.'
  ):t(
    'No Microsoft Entra, registre um aplicativo que aceite contas pessoais da Microsoft. Em Autenticação, ative “Permitir fluxos de cliente público”.',
    'In Microsoft Entra, register an app that accepts personal Microsoft accounts. Under Authentication, enable “Allow public client flows”.',
    'En Microsoft Entra, registra una aplicación que admita cuentas personales de Microsoft. En Autenticación, activa “Permitir flujos de cliente público”.'
  );
  const help=external(t('Abrir ','Open ','Abrir ')+(google?'Google Cloud':'Microsoft Entra')+' ↗',google?'https://console.cloud.google.com/auth/clients':'https://entra.microsoft.com/','link');
  const hint=google?t('Chaves de API não permitem vincular a conta. Nunca informe sua senha.','API keys cannot link an account. Never enter your password.','Las claves de API no permiten vincular la cuenta. Nunca introduzcas tu contraseña.'):t('Em Visão geral, copie apenas o ID do aplicativo. Não use o ID do objeto, senha ou segredo.','From Overview, copy only the application ID. Do not enter an object ID, password or secret.','En Información general, copia solo el ID de aplicación. No uses el ID de objeto, contraseña ni secreto.');
  const controls=[node('p',intro),help,node('p',hint,'clientHint'),field(google?t('ID do cliente OAuth','OAuth client ID','ID de cliente OAuth'):t('ID do aplicativo (cliente)','Application (client) ID','ID de aplicación (cliente)'),input)];
  if(google)controls.push(field(t('Segredo do cliente Google','Google client secret','Secreto de cliente de Google'),secret),
    node('p',t('O segredo vai ao PS5 por HTTP sem criptografia. Use apenas uma rede privada confiável.','The secret is sent to your PS5 over unencrypted HTTP. Use only a trusted private network.','El secreto se envía a la PS5 por HTTP sin cifrar. Usa solo una red privada de confianza.'),'privacy'));
  dialog(openSetup(provider),...controls,button(t('Salvar','Save','Guardar'),'primary',e=>{
    const clientId=input.value.trim(), clientSecret=secret.value.trim();
    if (google) {
      if (/^AIza/.test(clientId)||/^AIza/.test(clientSecret)) return error(notice('google_api_key'));
      if (clientId.length>255 || !/^[a-zA-Z0-9._-]+\.apps\.googleusercontent\.com$/.test(clientId)) return error(notice('google_client'));
      if (!/^[\x21-\x7e]{1,256}$/.test(clientSecret)) return error(notice('google_secret'));
    } else if (!/^[0-9a-f]{8}(-[0-9a-f]{4}){3}-[0-9a-f]{12}$/i.test(clientId)) return error(notice('ms_client'));
    submit(e.currentTarget,'client',{provider,clientId,...(google?{clientSecret}:{})},notice('saved'));
    secret.value='';
  }));
}
function cancelLinkTitle(){
  return t('Cancelar vínculo pendente','Cancel pending link','Cancelar vinculación pendiente');
}
function cancelLink(source,id,{provider,generation}){
  submit(source,'cancelLink',{id,provider,generation},t('Vínculo pendente cancelado.','Pending link canceled.','Vinculación pendiente cancelada.'));
}
function cancelLinkButton(id,attempt){
  return button(cancelLinkTitle(),'secondary',e=>cancelLink(e.currentTarget,id,attempt));
}
function linkIntro(p,provider){
  choicesByProfile.set(p.id,provider);
  dialog(linkTitle(provider),account(p),node('p',t('Gere um código temporário e entre na conta que receberá os saves deste perfil.','Generate a temporary code and sign in to the account that will receive this profile’s saves.','Genera un código temporal e inicia sesión en la cuenta que recibirá las partidas de este perfil.')),
    button(t('Gerar código','Generate code','Generar código'),'primary',e=>submit(e.currentTarget,'link',{id:p.id,provider},'',result=>link(result,p,provider))),
    ...editClientControls(provider));
}
function link(result,p,provider){
  const name=company(provider);
  let url;
  try {url=new URL(result.url);} catch {throw new Error(notice('auth_link'));}
  const valid=provider==='google'?/^https:\/\/(www\.)?google\.com\/device\/?$/i:/^https:\/\/(www\.)?microsoft\.com\/devicelogin\/?$/i;
  if(!valid.test(url.href)||!result.code)throw new Error(notice('auth_link'));
  const image=node('div',null,'qr');
  image.hidden=!qr(image,url.href);
  const code=node('div',null,'code');
  const copy=button(null,'round',async()=>{
    try {
      if (navigator.clipboard) await navigator.clipboard.writeText(result.code);
      else {
        const range=document.createRange();
        range.selectNodeContents(code.firstChild);
        const selection=window.getSelection();
        selection.removeAllRanges();
        selection.addRange(range);
        if (!document.execCommand('copy')) throw new Error();
        selection.removeAllRanges();
      }
      copy.replaceChildren(icon('check'));
      copy.setAttribute('aria-label',t("Código copiado","Code copied","Código copiado"));
    } catch {error(t("Selecione e copie o código manualmente.","Select and copy the code manually.","Selecciona y copia el código manualmente."));}
  });
  copy.append(icon('copy'));
  copy.setAttribute('aria-label',t("Copiar código","Copy code","Copiar código"));
  code.append(node('code',result.code),copy);
  const countdown=node('p',null,'countdown');
  const end=Number(result.expires);
  const deadline=end>1e12 ? end : end>1e9 ? end*1000 : Date.now()+(end || 900)*1000;
  linkFor={id:p.id,provider,generation:result.generation};
  const cancel=Number.isSafeInteger(result.generation)?[cancelLinkButton(p.id,linkFor)]:[];
  dialog(t('Autorize o acesso','Confirm with '+name,'Confirma en '+name),node('p',t('Copie o código, entre na conta e volte aqui para confirmar o vínculo de ','Copy the code, sign in and return here to confirm the link for ','Copia el código, inicia sesión y vuelve para confirmar la vinculación de ')+nameOf(p)+'.'),image,code,external(t('Abrir ','Open ','Abrir ')+name+' ↗',url.href),countdown,...cancel);
  const tick=()=>{
    const left=Math.max(0,Math.ceil((deadline-Date.now())/1000));
    countdown.textContent=t("Aguardando confirmação · ","Waiting for confirmation · ","Esperando confirmación · ")+Math.floor(left/60)+':'+String(left%60).padStart(2,'0');
    if (!left) {
      stopLink();
      dialog(t("Código expirado","Code expired","Código caducado"),node('p',t("Gere um novo código para tentar outra vez.","Generate a new code to try again.","Genera un código nuevo para volver a intentarlo.")),button(t("Tentar novamente","Try again","Reintentar"),'primary',()=>linkIntro(p,provider)));
    }
  };
  expiresTimer=setInterval(tick,1000);
  tick();
}
// Scanning another QR in a tab that is already open may only change its hash.
window.addEventListener('hashchange',()=>{
  if (!location.hash) return;
  if (!localTV() && tokenFormat.test(location.hash.slice(1).toUpperCase())) {
    location.reload();
  } else history.replaceState(null,'',location.pathname);
});
document.addEventListener('visibilitychange',()=>{
  if (document.hidden) return;
  if (isTV() && (localTV() || key)) start();
  else if (state && key) refresh();
});
document.addEventListener('pointerdown',()=>document.body.classList.remove('keyboard'));
document.addEventListener('keydown',event=>{
  document.body.classList.add('keyboard');
  if (['INPUT','SELECT'].includes(event.target.tagName) || !['ArrowDown','ArrowUp','ArrowLeft','ArrowRight'].includes(event.key)) return;
  const container=sheet.open?sheet:document;
  const choices=[...container.querySelectorAll('button:not(:disabled),input,select,a[href]')].filter(el=>el.getClientRects().length);
  if (!choices.length) return;
  const index=choices.indexOf(document.activeElement);
  const step=['ArrowDown','ArrowRight'].includes(event.key)?1:-1;
  event.preventDefault();
  choices[index===-1?0:(index+step+choices.length)%choices.length].focus();
});
start();
