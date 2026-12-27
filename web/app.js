'use strict';

const $ = id => document.getElementById(id);
const sheet = $('sheet'), body = $('sheetBody');
const tokenKey = 'cloudsave.session';
const isTV = location.pathname.replace(/\/$/, '') === '/tv';
const tokenFormat = /^[A-Z0-9]{12}$/;
let key = location.hash.slice(1).toUpperCase();
let state, selected, pending = false, showingAll = false, currentRequest = 0;
let expiresTimer, toastTimer, refreshTimer, linkFor;
if (location.hash) history.replaceState(null, '', location.pathname);
try {
  if (!key && !isTV) key = sessionStorage.getItem(tokenKey) || '';
  if (tokenFormat.test(key)) sessionStorage.setItem(tokenKey, key);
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
function enter(message) {
  ++currentRequest;
  $('refreshBtn').disabled = false;
  key = '';
  state = undefined;
  clearTimeout(refreshTimer);
  try { sessionStorage.removeItem(tokenKey); } catch {}
  if (sheet.open) sheet.close();
  $('gate').classList.remove('tv');
  $('pairing').hidden = true;
  $('pairing').replaceChildren();
  gate('Conecte seu celular', message || 'Escaneie o QR Code da TV ou digite o código de acesso. Use uma rede confiável. Este acesso permite gerenciar todos os perfis.');
  if ($('signIn')) return;
  const form = node('form'), input = node('input');
  form.id = 'signIn';
  input.autocomplete = 'off';
  input.autocapitalize = 'characters';
  input.spellcheck = false;
  input.required = true;
  input.placeholder = 'Código de acesso';
  input.setAttribute('aria-label', 'Código de acesso de 12 caracteres');
  input.maxLength = 16;
  input.addEventListener('input', () => {
    input.value = input.value.toUpperCase().replace(/[\s-]/g, '');
    input.setCustomValidity('');
  });
  form.append(input, node('button','Conectar','primary'));
  form.onsubmit = event => {
    event.preventDefault();
    if (!tokenFormat.test(input.value)) {
      input.setCustomValidity('Use as 12 letras e números do código.');
      input.reportValidity();
      return;
    }
    key = input.value;
    try { sessionStorage.setItem(tokenKey,key); } catch {}
    input.value = '';
    form.remove();
    start();
  };
  $('gateTitle').parentNode.append(form);
}
function start() {
  if (!tokenFormat.test(key)) return enter();
  if (isTV) {
    $('gate').classList.add('tv');
    const url = location.origin + '/#' + key;
    gate('Continue no celular', 'Na mesma rede do PS5, escaneie o QR Code ou acesse ' + location.origin + ' e digite o código. Use uma rede confiável. O código dá acesso a todos os perfis.', 'Configurar nesta tela', () => location.replace(url));
    $('pairing').hidden = false;
    const code = node('strong',key);
    code.id = 'pairingCode';
    const image = node('div', null, 'qr');
    $('pairing').replaceChildren();
    if (qr(image,url)) $('pairing').append(image);
    $('pairing').append(node('p','Código de acesso'),code);
    $('gateButton').focus({preventScroll:true});
    return;
  }
  gate('Conectando…', 'Buscando os perfis do console.');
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
      enter('Código inválido ou expirado. Abra o CloudSave no console e use um novo código.');
      throw new Error('Acesso expirado.');
    }
    const result = response.status===204 ? {} : await response.json();
    if (!response.ok || result.error) throw new Error(result.error || 'Não foi possível concluir a operação.');
    return result;
  } catch (e) {
    if (e instanceof TypeError || e instanceof SyntaxError || e.name==='AbortError') {
      throw new Error('Sem resposta do CloudSave. Confira a conexão com o console e tente novamente.');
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
    if (!Array.isArray(result.profiles) || !result.console) throw new Error('Dados do console indisponíveis.');
    const previous = state;
    state = result;
    if (linkFor && state.profiles.some(p=>p.id===linkFor && p.linked)) {
      sheet.close();
      flash('OneDrive vinculado com sucesso.');
    }
    if (!previous || JSON.stringify(previous)!==JSON.stringify(result) || $('alert').dataset.failure) render();
  } catch (e) {
    if (!key || request !== currentRequest) return;
    if (!state) gate('Falha na conexão',e.message,'Tentar novamente',refresh);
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
function nameOf(profile) { return profile.name || 'Perfil '+profile.id; }
function person(el,profile) {
  const copy=node('span');
  const games=profile.games===1?'1 jogo':profile.games+' jogos';
  const sameName=state.profiles.some(p=>p.id!==profile.id && nameOf(p)===nameOf(profile));
  copy.append(node('strong',nameOf(profile)),node('small',games+(sameName?' · '+profile.id:'')));
  el.replaceChildren(avatar(profile),copy);
}
function current() {return state.profiles.find(p=>p.id===selected);}
function connection(online,name) {
  const label=(name||'PS5')+(online?' online':' offline');
  const connection=$('console').parentElement;
  connection.setAttribute('role','status');
  connection.setAttribute('aria-label',label);
  connection.title=label;
  $('console').replaceChildren(node('span',label,'wideStatus'),node('span',online?'Online':'Offline','compactStatus'));
}
function dateText(time) {
  if (!time) return '';
  const d = new Date(Number(time) ? (+time < 1e12 ? +time*1000 : +time) : time);
  return Number.isNaN(+d)?String(time):d.toLocaleString('pt-BR',{day:'2-digit',month:'short',hour:'2-digit',minute:'2-digit'});
}
function render() {
  $('gate').hidden=$('brandTag').hidden=true;
  $('toolbar').hidden=$('dashboard').hidden=false;
  const {console:ps,profiles,cloudReady}=state;
  const focus=document.activeElement.dataset.profile;
  $('led').classList.toggle('online',ps.online);
  connection(ps.online,ps.name);
  const warning=$('alert');
  delete warning.dataset.failure;
  warning.hidden=false;
  warning.replaceChildren();
  if (!ps.online) warning.append(node('span',state.message || 'O PS5 está offline. Abra o Prospero Manager no console.'),button('Tentar de novo','link',refresh));
  else if (!ps.automatic) warning.append(node('span','O backup automático do Prospero está desligado para todos os perfis.'),button('Configurar','link',()=>confirmAutomatic(true)));
  else if (state.message) warning.textContent=state.message;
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
    $('profilePicker').setAttribute('aria-label','Selecionar perfil. Atual: '+nameOf(profile));
  } else $('profiles').append(node('p','Sem perfis disponíveis.'));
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
  if (!profile) hero('Nenhum perfil',ps.online?'Abra um jogo e crie um save para começar.':'Conecte o console para carregar os perfis.','Atualizar',refresh);
  else if (!cloudReady) hero('Configure o OneDrive','Cadastre o ID do aplicativo Microsoft para conectar sua conta.','Configurar OneDrive',setupClient);
  else if (!profile.linked) hero('Conecte sua conta','Vincule o OneDrive para guardar os saves de '+nameOf(profile)+' na nuvem.','Vincular OneDrive',()=>linkIntro(profile));
  else if (!profile.enabled) hero('Envio pausado','O OneDrive está vinculado a '+nameOf(profile)+'. O envio dos saves está desligado.','Ativar envio',()=>settings());
  else if (!ps.online || !ps.automatic) hero('OneDrive vinculado',!ps.online?'Aguardando o console para verificar novos saves.':'Ative o backup no Prospero para gerar novas cópias dos seus saves.','Gerenciar backup',settings);
  else hero('Envio ativado',profile.lastSync?'Último envio em '+dateText(profile.lastSync)+'.':'Aguardando o primeiro envio de '+nameOf(profile)+'.','Gerenciar backup',settings);
  historyRows();
}
function historyRows(){
  const rows=(state.history || []).filter(row=>current() && row.profile===selected);
  const statuses={ok:'Enviado',sent:'Enviado',uploaded:'Enviado',success:'Enviado',done:'Enviado',error:'Falha',failed:'Falha',pending:'Pendente',queued:'Na fila',uploading:'Enviando'};
  $('rows').replaceChildren();
  $('empty').hidden=rows.length>0;
  $('more').hidden=rows.length<=5;
  $('more').textContent=showingAll?'Ver menos':'Ver todos';
  rows.slice(0,showingAll?rows.length:5).forEach(row=>{
    const el=node('div',null,'row'), details=node('div');
    const profile=state.profiles.find(p=>p.id===row.profile);
    details.append(node('strong',row.title),node('small',[profile?nameOf(profile):row.profile,dateText(row.time)].filter(Boolean).join(' · ')));
    const status=statuses[String(row.status).toLowerCase()] || row.status;
    el.append(icon('gamepad'),details,node('span',status,'badge '+(status==='Enviado'?'good':status==='Falha'?'bad':'')));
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
function settings() {
  const p=current(), automatic=state.console.automatic;
  const items=[];
  if (p) items.push(account(p));
  items.push(toggle('Backup no Prospero','Vale para todos os perfis no PS5.',automatic,()=>confirmAutomatic(!automatic)));
  if (!state.cloudReady) items.push(button('Configurar OneDrive','secondary',setupClient));
  else if (p && p.linked) {
    items.push(toggle('Enviar ao OneDrive','Somente para este perfil.',p.enabled,event=>{
      if (p.enabled) return submit(event.currentTarget,'settings',{id:p.id,enabled:false},'Envio pausado.');
      dialog('Ativar envio ao OneDrive?',account(p),
        node('p','A conta vinculada receberá os novos saves e os arquivos ZIP já disponíveis deste perfil, inclusive os criados antes do vínculo.'),
        button('Ativar envio','primary',click=>submit(click.currentTarget,'settings',{id:p.id,enabled:true},'Envio ativado.')),
        button('Voltar','secondary',settings));
    }));
    items.push(button('Desvincular OneDrive','secondary danger',()=>{
      dialog('Desvincular OneDrive?',account(p),node('p','O histórico e os ZIPs pendentes ficarão no console. Os envios para essa conta serão interrompidos. As cópias já salvas no OneDrive continuarão lá.'),
        button('Desvincular','secondary danger',event=>submit(event.currentTarget,'unlink',{id:p.id},'Conta desvinculada.')),button('Voltar','secondary',settings));
    }));
  } else if (p) items.push(button('Vincular OneDrive','secondary',()=>linkIntro(p)));
  if (state.cloudReady && !state.profiles.some(profile=>profile.linked)) {
    items.push(button('Corrigir ID do aplicativo','secondary',setupClient));
  }
  items.push(button('Sair deste aparelho','link',()=>enter('Para voltar, escaneie o QR Code ou use o código de acesso.')));
  dialog('Ajustes',...items);
}
function confirmAutomatic(enabled) {
  dialog((enabled?'Ativar':'Pausar')+' backup local?',
    node('p','A alteração vale para todos os perfis do PS5. O Prospero mantém até 5 arquivos ZIP por jogo no armazenamento interno ou no USB definido nos ajustes dele.'),
    node('p',enabled?'Depois de fechar um jogo, aguarde o Prospero concluir a cópia local.':'O Prospero deixará de criar novos backups automáticos.'),
    button(enabled?'Ativar para todos':'Pausar para todos','primary',event=>submit(event.currentTarget,'automatic',{enabled},enabled?'Backup automático ativado.':'Backup automático pausado.')),
    button('Cancelar','secondary',()=>sheet.close()));
}
function setupClient() {
  const input=node('input');
  input.id='clientId';
  input.placeholder='xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx';
  input.maxLength=36;
  input.autocomplete='off';
  input.spellcheck=false;
  input.setAttribute('aria-label','ID do aplicativo Microsoft');
  const admin=external('Abrir Microsoft Entra ↗','https://entra.microsoft.com/','link');
  dialog('ID do aplicativo Microsoft',node('p','Use o ID público do aplicativo registrado no Microsoft Entra. Você só pode alterá-lo quando não houver vínculos ativos ou em andamento. Nunca informe uma senha ou segredo.'),admin,input,
    button('Salvar ID','primary',event=>{
      const clientId=input.value.trim();
      if (!/^[0-9a-f]{8}(-[0-9a-f]{4}){3}-[0-9a-f]{12}$/i.test(clientId)) {
        error('Confira os 36 caracteres do ID, incluindo os hífens.');
        input.focus();
        return;
      }
      submit(event.currentTarget,'client',{clientId},'ID do aplicativo salvo.');
    }));
}
function linkIntro(p){
  dialog('Vincular OneDrive',account(p),node('p','Gere um código de uso temporário e entre na Microsoft com a conta que receberá os saves deste perfil.'),
    button('Gerar código','primary',event=>submit(event.currentTarget,'link',{id:p.id},'',result=>link(result,p))));
}
function link(result,p) {
  const url=new URL(result.url);
  if (url.protocol!=='https:' || !['microsoft.com','www.microsoft.com'].includes(url.host) || url.username || url.password || !/^\/devicelogin\/?$/i.test(url.pathname) || url.search || url.hash || !result.code) {
    throw new Error('Resposta de login inválida. Tente novamente.');
  }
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
      copy.setAttribute('aria-label','Código copiado');
    } catch {error('Selecione e copie o código manualmente.');}
  });
  copy.append(icon('copy'));
  copy.setAttribute('aria-label','Copiar código');
  code.append(node('code',result.code),copy);
  const countdown=node('p',null,'countdown');
  const end=Number(result.expires);
  const deadline=end>1e12 ? end : end>1e9 ? end*1000 : Date.now()+(end || 900)*1000;
  linkFor=p.id;
  dialog('Confirme na Microsoft',node('p','Copie o código, entre na Microsoft e volte aqui para confirmar o vínculo de '+nameOf(p)+'.'),image,code,external('Abrir Microsoft ↗',url.href),countdown);
  const tick=()=>{
    const left=Math.max(0,Math.ceil((deadline-Date.now())/1000));
    countdown.textContent='Aguardando confirmação · '+Math.floor(left/60)+':'+String(left%60).padStart(2,'0');
    if (!left) {
      clearInterval(expiresTimer);
      linkFor=null;
      dialog('Código expirado',node('p','Gere um novo código para tentar outra vez.'),button('Tentar novamente','primary',()=>linkIntro(p)));
    }
  };
  expiresTimer=setInterval(tick,1000);
  tick();
}
document.addEventListener('visibilitychange',()=>{
  if (!document.hidden && state && key) refresh();
});
document.addEventListener('pointerdown',()=>document.body.classList.remove('keyboard'));
document.addEventListener('keydown',event=>{
  document.body.classList.add('keyboard');
  if (event.target.tagName==='INPUT' || !['ArrowDown','ArrowUp','ArrowLeft','ArrowRight'].includes(event.key)) return;
  const container=sheet.open?sheet:document;
  const choices=[...container.querySelectorAll('button:not(:disabled),input,a[href]')].filter(el=>el.getClientRects().length);
  if (!choices.length) return;
  const index=choices.indexOf(document.activeElement);
  const step=['ArrowDown','ArrowRight'].includes(event.key)?1:-1;
  event.preventDefault();
  choices[index===-1?0:(index+step+choices.length)%choices.length].focus();
});
start();
