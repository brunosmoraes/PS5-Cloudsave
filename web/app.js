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
function notice(code){
  const messages={
    auth_expired:t('O código expirou. Gere outro.','Code expired. Generate a new one.','Código caducado. Genera otro.'),
    auth_failed:t('Falha na autorização. Confira os dados do aplicativo e as permissões.','Authorization failed. Check app credentials and permissions.','Error de autorización. Comprueba los datos de la aplicación y los permisos.'),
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
let expiresTimer, toastTimer, refreshTimer, linkFor;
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
    if (linkFor && state.profiles.some(p=>p.id===linkFor && p.linked)) {
      sheet.close();
      flash(t("Conta vinculada.","Account linked.","Cuenta vinculada."));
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
      if (state && key) refreshTimer=setTimeout(refresh,linkFor ? 3800 : 25000);
    }
  }
}
async function submit(source, path, data, message, onComplete) {
  if (pending) return;
  source.disabled = pending = true;
  $('sheetError').hidden = true;
  try {
    const result = await api(path,data);
    if (!source.isConnected || !key || (!sheet.open && body.contains(source))) return;
    if (onComplete) onComplete(result);
    else {
      if (sheet.open) sheet.close();
      flash(message);
    }
    await refresh();
  } catch (e) { if (key) error(e.message); }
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
    el.hidden=!profile || (profile.linked&&id!==provider);
    el.disabled=!!profile?.linked;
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
sheet.onclose=()=>{clearInterval(expiresTimer);linkFor=null;body.replaceChildren();};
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
      if(p&&!p.linked) items.push(button(linkTitle(id),'secondary',()=>linkIntro(p,id)));
      if(!state.profiles.some(q=>q.linked&&providerOf(q)===id)) items.push(button(t('Editar aplicativo ','Edit app for ','Editar aplicación de ')+providers[id],'link',()=>setupClient(id)));
    }
  }
  items.push(button(t('Sair deste aparelho','Sign out on this device','Cerrar sesión en este dispositivo'),'link',()=>enter()));
  dialog($('settingsBtn').title,...items);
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
function setupClient(provider){
  const google=provider==='google',input=node('input'),secret=node('input');
  Object.assign(input,{id:'clientId',placeholder:google?'…apps.googleusercontent.com':'xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx',maxLength:google?255:36,autocomplete:'off',spellcheck:false});
  Object.assign(secret,{id:'clientSecret',type:'password',maxLength:256,autocomplete:'off',spellcheck:false});
  const intro=google?t('No Google Cloud, crie um cliente OAuth para TVs e dispositivos com entrada limitada. Use o ID e o segredo do cliente. Nunca informe sua senha do Google.','In Google Cloud, create an OAuth client for TVs and limited input devices. Use the client ID and secret. Never enter your Google password.','En Google Cloud, crea un cliente OAuth para televisores y dispositivos con entrada limitada. Usa el ID y el secreto del cliente. Nunca introduzcas tu contraseña de Google.'):t('Use o ID público do aplicativo registrado no Microsoft Entra. Nunca informe senha ou segredo do aplicativo Microsoft.','Use the public application ID registered in Microsoft Entra. Never enter a password or Microsoft app secret.','Usa el ID público de la aplicación registrada en Microsoft Entra. Nunca introduzcas una contraseña ni el secreto de la aplicación de Microsoft.');
  const help=external(t('Abrir ','Open ','Abrir ')+(google?'Google Cloud':'Microsoft Entra')+' ↗',google?'https://console.cloud.google.com/auth/clients':'https://entra.microsoft.com/','link');
  const controls=[node('p',intro),help,field(google?t('ID do cliente Google','Google client ID','ID de cliente de Google'):t('ID do aplicativo Microsoft','Microsoft application ID','ID de aplicación de Microsoft'),input)];
  if(google)controls.push(field(t('Segredo do cliente Google','Google client secret','Secreto de cliente de Google'),secret),
    node('p',t('O HTTP local não é criptografado. Use apenas uma rede privada confiável. Para evitar enviar o segredo pela rede, configure as credenciais na compilação.','Local HTTP is unencrypted. Use only a trusted private network. To avoid sending the secret over the network, set the credentials at build time.','La conexión HTTP local no está cifrada. Usa solo una red privada de confianza. Para evitar transmitir el secreto por la red, configura las credenciales al compilar.'),'privacy'));
  dialog(openSetup(provider),...controls,button(t('Salvar','Save','Guardar'),'primary',e=>{
    const clientId=input.value.trim(), clientSecret=secret.value.trim();
    if (google?(!/^[a-z0-9._-]+\.apps\.googleusercontent\.com$/i.test(clientId)||!clientSecret):!/^[0-9a-f]{8}(-[0-9a-f]{4}){3}-[0-9a-f]{12}$/i.test(clientId))return error(notice('client_invalid'));
    submit(e.currentTarget,'client',{provider,clientId,...(google?{clientSecret}:{})},notice('saved'));
    secret.value='';
  }));
}
function linkIntro(p,provider){
  choicesByProfile.set(p.id,provider);
  dialog(linkTitle(provider),account(p),node('p',t('Gere um código temporário e entre na conta que receberá os saves deste perfil.','Generate a temporary code and sign in to the account that will receive this profile’s saves.','Genera un código temporal e inicia sesión en la cuenta que recibirá las partidas de este perfil.')),
    button(t('Gerar código','Generate code','Generar código'),'primary',e=>submit(e.currentTarget,'link',{id:p.id,provider},'',result=>link(result,p,provider))));
}
function link(result,p,provider){
  const name=company(provider);
  let url;
  try {url=new URL(result.url);} catch {throw new Error(notice('auth_failed'));}
  const valid=provider==='google'?/^https:\/\/(www\.)?google\.com\/device\/?$/i:/^https:\/\/(www\.)?microsoft\.com\/devicelogin\/?$/i;
  if(!valid.test(url.href)||!result.code)throw new Error(notice('auth_failed'));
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
  linkFor=p.id;
  dialog(t('Autorize o acesso','Confirm with '+name,'Confirma en '+name),node('p',t('Copie o código, entre na conta e volte aqui para confirmar o vínculo de ','Copy the code, sign in and return here to confirm the link for ','Copia el código, inicia sesión y vuelve para confirmar la vinculación de ')+nameOf(p)+'.'),image,code,external(t('Abrir ','Open ','Abrir ')+name+' ↗',url.href),countdown);
  const tick=()=>{
    const left=Math.max(0,Math.ceil((deadline-Date.now())/1000));
    countdown.textContent=t("Aguardando confirmação · ","Waiting for confirmation · ","Esperando confirmación · ")+Math.floor(left/60)+':'+String(left%60).padStart(2,'0');
    if (!left) {
      clearInterval(expiresTimer);
      linkFor=null;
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
