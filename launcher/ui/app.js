'use strict';
const { invoke } = window.__TAURI__.core;
const $ = id => document.getElementById(id);
const say = (id, text) => { if ($(id).textContent !== text) $(id).textContent = text; };
const choose = (name, extensions) => invoke('plugin:dialog|open', {
  options: { multiple: false, directory: false, filters: [{ name, extensions }] }
});
let current, oldSkin, pickedPng, offlineList, snapshotSequence = 0;
let editingJar = false, checkingJar = false, changingOffline = false;
let switchingBackend = false, starting = false;
let offlineError = '', accountError = '', jarError = '', backendError = '', playError = '';

function showView(view, focusId) {
  for (const page of document.querySelectorAll('.view')) page.hidden = page.id !== 'view-' + view;
  for (const nav of document.querySelectorAll('[data-view]')) {
    if (nav.dataset.view === view) nav.setAttribute('aria-current', 'page');
    else nav.removeAttribute('aria-current');
  }
  const target = (focusId && $(focusId)) || $('view-' + view).querySelector('h1');
  target.focus({preventScroll: true});
  window.scrollTo(0, 0);
}

document.querySelectorAll('[data-view],[data-open]').forEach(button => {
  button.onclick = () => showView(button.dataset.view || button.dataset.open, button.dataset.focus);
});

function drawSkin(url, slim) {
  if (oldSkin === String(url) + slim) return;
  const key = oldSkin = String(url) + slim;
  const ctx = $('skin').getContext('2d');
  ctx.clearRect(0, 0, 16, 32);
  if (!url) return;
  const image = new Image();
  image.onload = () => {
    if (oldSkin !== key) return;
    ctx.imageSmoothingEnabled = false;
    const modern = image.height === 64;
    const arm = slim ? 3 : 4;
    const blit = (sx, sy, w, h, x, y) => ctx.drawImage(image, sx, sy, w, h, x, y, w, h);
    const mirror = (sx, sy, w, h, x, y) => {
      ctx.save(); ctx.translate(x + w, y); ctx.scale(-1, 1);
      blit(sx, sy, w, h, 0, 0); ctx.restore();
    };
    blit(8, 8, 8, 8, 4, 0);
    blit(20, 20, 8, 12, 4, 8);
    blit(44, 20, arm, 12, 4 - arm, 8);
    blit(4, 20, 4, 12, 4, 20);
    if (modern) {
      blit(36, 52, arm, 12, 12, 8); blit(20, 52, 4, 12, 8, 20);
      blit(20, 36, 8, 12, 4, 8); blit(44, 36, arm, 12, 4 - arm, 8);
      blit(52, 52, arm, 12, 12, 8); blit(4, 36, 4, 12, 4, 20);
      blit(4, 52, 4, 12, 8, 20);
    } else {
      mirror(44, 20, arm, 12, 12, 8); mirror(4, 20, 4, 12, 8, 20);
    }
    blit(40, 8, 8, 8, 4, 0);
  };
  image.src = url;
}

function render(s) {
  const accountLocked = s.running || s.working || changingOffline;
  const profileMode = s.using_microsoft ? 'Microsoft 账号' : '离线档案';
  const resourceState = s.resources_ready ? '已就绪' : '待配置';
  say('homeProfile', s.active_name);
  say('homeProfileMode', profileMode);
  say('homeBackend', s.backend === 'vulkan' ? 'Vulkan' : 'OpenGL');
  say('homeResources', resourceState);
  $('homeResources').classList.toggle('warn', !s.resources_ready);
  say('identity', s.active_name);
  say('identityMode', profileMode);
  const key = s.offline.names.join(',');
  if (key !== offlineList) {
    $('offlineSelect').replaceChildren(...s.offline.names.map(name => new Option(name, name)));
    offlineList = key;
  }
  if (!changingOffline) $('offlineSelect').value = s.offline.selected;
  $('offlineSelect').disabled = $('addOffline').disabled = $('selectOffline').disabled = accountLocked;
  $('removeOffline').disabled = accountLocked || s.offline.selected === 'Steve';
  $('selectOffline').hidden = !s.using_microsoft;
  say('offlineStatus', offlineError || '可用于单人世界和不要求正版验证的服务器。');
  $('offlineStatus').classList.toggle('error', Boolean(offlineError));
  $('skinPlaceholder').hidden = Boolean(s.profile_skin);
  $('skin').hidden = !s.profile_skin;
  drawSkin(s.profile_skin, s.slim);

  say('microsoftIdentity', s.account ? '已登录：' + s.account : '未登录');
  say('accountStatus', accountError || s.account_status);
  $('accountStatus').classList.toggle('error', Boolean(accountError));
  $('selectMicrosoft').hidden = !s.account || s.using_microsoft;
  $('selectMicrosoft').disabled = accountLocked;
  say('signIn', s.signing_in ? '取消登录' : s.account ? '退出登录' : '使用 Microsoft 账号登录');
  $('signIn').disabled = s.running || (s.working && !s.signing_in);
  $('config').disabled = s.working || s.running;
  $('refresh').disabled = $('upload').disabled = s.working || s.running || !s.account;
  $('device').hidden = !s.code;
  say('deviceCode', s.code);

  if (!editingJar && !checkingJar) $('jar').value = s.jar;
  if (!switchingBackend) $('backend').value = s.backend;
  $('jar').disabled = $('pick').disabled = s.running || checkingJar;
  $('applyJar').disabled = s.running || checkingJar || !editingJar || !$('jar').value.trim();
  $('backend').disabled = s.running || switchingBackend;
  say('resourceChip', resourceState);
  $('resourceChip').classList.toggle('ready', s.resources_ready);
  $('resourceStatus').classList.toggle('error', Boolean(jarError));
  say('resourceStatus', checkingJar ? '正在检查资源文件…' :
    jarError || (editingJar ? '路径已修改，点击「应用」检查并保存。' : s.resource_status));
  $('backendStatus').classList.toggle('error', Boolean(backendError));
  say('backendStatus', backendError);

  const needsResources = !s.resources_ready;
  const busy = starting || checkingJar || s.running || s.working || changingOffline || switchingBackend;
  $('play').disabled = busy || (!needsResources && !s.can_play);
  $('play').dataset.mode = needsResources ? 'settings' : 'play';
  say('playLabel', s.running ? 'Quartz 运行中' : starting ? '正在启动…' :
    needsResources ? '配置游戏资源' : '启动 Quartz');
  $('statusDot').dataset.state = playError ? 'warn' : busy ? 'busy' : needsResources ? 'warn' : 'ready';
  say('gameStatus', playError || (starting ? '正在启动 Quartz…' :
    s.game_status || (needsResources ? '还未配置游戏资源' : 'Quartz 已就绪')));
}

function repaint() { if (current) render(current); }

async function update() {
  const sequence = ++snapshotSequence;
  try {
    const next = await invoke('snapshot');
    if (sequence === snapshotSequence) {
      current = next;
      render(next);
    }
  } catch (error) {
    if (sequence === snapshotSequence) {
      $('play').disabled = true;
      $('statusDot').dataset.state = 'warn';
      say('gameStatus', String(error));
    }
  }
}

async function changeOffline(kind, name, inDialog = false) {
  if (changingOffline) return;
  offlineError = '';
  changingOffline = true;
  $('saveOffline').disabled = true;
  $('offlineFormStatus').hidden = true;
  repaint();
  try {
    await invoke('change_offline', {change: {kind, name}});
    if (inDialog) $('offlineDialog').close();
  } catch (error) {
    if (inDialog) {
      say('offlineFormStatus', String(error));
      $('offlineFormStatus').hidden = false;
    } else offlineError = String(error);
  } finally {
    await update();
    changingOffline = $('saveOffline').disabled = false;
    repaint();
  }
}

$('offlineSelect').onchange = () => changeOffline('select', $('offlineSelect').value);
$('selectOffline').onclick = () => changeOffline('select', $('offlineSelect').value);
$('removeOffline').onclick = () => changeOffline('remove', $('offlineSelect').value);
$('addOffline').onclick = () => {
  $('offlineName').value = '';
  $('offlineFormStatus').hidden = true;
  $('offlineDialog').showModal();
};
$('offlineForm').onsubmit = event => {
  event.preventDefault();
  changeOffline('add', $('offlineName').value, true);
};

$('jar').oninput = () => {
  editingJar = $('jar').value !== current?.jar;
  jarError = '';
  repaint();
};
async function setJar(jar) {
  if (checkingJar || !jar) return;
  editingJar = checkingJar = true;
  jarError = '';
  $('jar').value = jar;
  repaint();
  try {
    await invoke('set_jar', {jar});
    editingJar = false;
    playError = '';
  } catch (error) { jarError = String(error); }
  finally {
    await update();
    checkingJar = false;
    repaint();
  }
}
$('resourceForm').onsubmit = event => {
  event.preventDefault();
  setJar($('jar').value.trim());
};
$('pick').onclick = async () => {
  try {
    const jar = await choose('Quartz 资源文件', ['jar']);
    if (jar) await setJar(jar);
  } catch (error) {
    jarError = String(error);
    repaint();
  }
};
$('backend').onchange = async () => {
  switchingBackend = true;
  backendError = '';
  repaint();
  try { await invoke('set_backend', {backend: $('backend').value}); }
  catch (error) { backendError = String(error); }
  finally {
    await update();
    switchingBackend = false;
    repaint();
  }
};

$('play').onclick = async () => {
  if (!current) return;
  if (!current.resources_ready) {
    showView('settings', 'jar');
    return;
  }
  starting = true;
  playError = '';
  repaint();
  try { await invoke('play'); }
  catch (error) { playError = String(error); }
  finally {
    await update();
    starting = false;
    repaint();
  }
};

async function accountAction(fn) {
  accountError = '';
  try { await fn(); }
  catch (error) { accountError = String(error); }
  await update();
}

$('signIn').onclick = () => accountAction(() =>
  invoke(current?.signing_in || current?.account ? 'sign_out' : 'sign_in'));
$('loginPage').onclick = () => accountAction(() => invoke('open_device_page'));
$('selectMicrosoft').onclick = () => accountAction(() => invoke('use_microsoft_profile'));
$('refresh').onclick = () => accountAction(() => invoke('update_skin', {path: null, slim: null}));
$('config').onclick = () => accountAction(async () => {
  $('client').value = await invoke('client_id');
  $('configStatus').hidden = true;
  $('configDialog').showModal();
});
$('upload').onclick = () => accountAction(async () => {
  pickedPng = await choose('PNG', ['png']);
  if (pickedPng) {
    $('variant').value = current.slim ? 'slim' : 'classic';
    $('uploadStatus').hidden = true;
    $('uploadDialog').showModal();
  }
});

function setupDialog(formId, dialogId, statusId, save) {
  $(formId).onsubmit = async event => {
    event.preventDefault();
    const submit = event.submitter;
    if (submit) submit.disabled = true;
    $(statusId).hidden = true;
    try {
      await save();
      $(dialogId).close();
      accountError = '';
    } catch (error) {
      say(statusId, String(error));
      $(statusId).hidden = false;
    } finally {
      if (submit) submit.disabled = false;
      await update();
    }
  };
}
setupDialog('configForm', 'configDialog', 'configStatus', () =>
  invoke('configure_client', {id: $('client').value}));
setupDialog('uploadForm', 'uploadDialog', 'uploadStatus', () =>
  invoke('update_skin', {path: pickedPng, slim: $('variant').value === 'slim'}));
document.querySelectorAll('[data-close]').forEach(button =>
  button.onclick = () => $(button.dataset.close).close());
async function poll() {
  await update();
  setTimeout(poll, 400);
}
poll();
