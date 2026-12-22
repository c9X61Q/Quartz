'use strict';
const { invoke } = window.__TAURI__.core;
const $ = id => document.getElementById(id);
let current, oldSkin, pickedPng, jarEdited = false, changingJar = false;

async function act(fn) {
  try { await fn(); }
  catch (error) { $('accountStatus').textContent = String(error); }
}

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

let uiError = '';
async function request(action, args) {
  uiError = '';
  try { return await invoke(action, args); }
  catch (error) { uiError = String(error); throw error; }
}
async function update() {
  const s = current = await invoke('snapshot');
  if (!jarEdited && !changingJar) $('jar').value = s.jar;
  if ($('backend') !== document.activeElement) $('backend').value = s.backend;
  $('jar').disabled = $('pick').disabled = $('backend').disabled = s.running;
  $('resourceStatus').textContent = s.resource_status;
  $('accountStatus').textContent = uiError || s.account_status;
  $('gameStatus').textContent = s.game_status;
  $('identity').textContent = s.account ? 'Minecraft 玩家 · ' + s.account : '未登录 · 默认 Steve';
  $('signIn').textContent = s.signing_in ? '取消登录' : s.account ? '退出登录' : '使用 Microsoft 账号登录';
  $('signIn').disabled = s.running || (s.working && !s.signing_in);
  $('config').disabled = s.working || s.running;
  $('refresh').disabled = $('upload').disabled = s.working || s.running || !s.account;
  $('play').disabled = !s.can_play || changingJar || jarEdited;
  $('device').hidden = !s.code;
  $('deviceCode').textContent = s.code;
  drawSkin(s.profile_skin, s.slim);
}

$('jar').addEventListener('input', () => { jarEdited = true; $('play').disabled = true; });
async function setJar(jar) {
  changingJar = true;
  $('play').disabled = true;
  try { await request('set_jar', { jar }); jarEdited = false; }
  finally { changingJar = false; }
}
$('jar').addEventListener('change', () => act(() => setJar($('jar').value.trim())));
const choose = (name, extensions) => invoke('plugin:dialog|open', { options: { multiple: false, directory: false, filters: [{ name, extensions }] } });
$('pick').onclick = () => act(async () => { const jar = await choose('Java Archive', ['jar']); if (jar) await setJar(jar); });
$('backend').onchange = () => act(() => request('set_backend', {backend: $('backend').value}));
$('play').onclick = () => act(async () => { $('play').disabled = true; await request('play'); });
$('config').onclick = () => act(async () => { $('client').value = await invoke('client_id'); $('configDialog').showModal(); });
$('configForm').onsubmit = event => {
  event.preventDefault();
  act(async () => { await request('configure_client', {id: $('client').value}); $('configDialog').close(); });
};
$('signIn').onclick = () => act(() => request(current?.signing_in || current?.account ? 'sign_out' : 'sign_in'));
$('loginPage').onclick = () => act(() => request('open_device_page'));
$('refresh').onclick = () => act(() => request('update_skin', {path: null, slim: null}));
$('upload').onclick = () => act(async () => {
  pickedPng = await choose('PNG', ['png']);
  if (pickedPng) { $('variant').value = current.slim ? 'slim' : 'classic'; $('uploadDialog').showModal(); }
});
$('uploadForm').onsubmit = event => {
  event.preventDefault();
  act(async () => {
    await request('update_skin', {path: pickedPng, slim: $('variant').value === 'slim'});
    $('uploadDialog').close();
  });
};
document.querySelectorAll('[data-close]').forEach(button => button.onclick = () => $(button.dataset.close).close());
async function poll() {
  await act(update);
  setTimeout(poll, 400);
}
poll();
