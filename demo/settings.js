'use strict';
__EDITOR__
const el = id => document.getElementById(id);
const box = el('editor');
const appearance = window.matchMedia('(prefers-color-scheme: dark)');
const settings = {method:0, enabled:true, modern:false, restore:true, theme:'system',
  simple:0, spell:true, autoRestore:true, freeTone:true, fjwz:false};
const switches = ['enabled','restore','freeTone','spell','autoRestore','fjwz'];
const variants = ['standard','simple1','simple2'];
const themes = ['system','light','dark'];
const sheets = {home:'SKey', preferences:'Tùy chọn', rulesSheet:'Quy tắc gõ', typing:'Gõ thử', keyboardHelp:'Đổi bàn phím', referenceSheet:'Bảng phím'};
let page = 'home', editor;
const historyStack = [];

function readSettings() {
  try {
    const s = JSON.parse(localStorage.getItem('skey.settings'));
    if (!s) return;
    if ([0,1].includes(s.method)) settings.method = s.method;
    if ([0,1,2].includes(s.simple)) settings.simple = s.simple;
    if (themes.includes(s.theme)) settings.theme = s.theme;
    for (const key of [...switches,'modern']) if (typeof s[key] === 'boolean') settings[key] = s[key];
  } catch { /* Local storage is optional for a file URL. */ }
}
function configure(field, value) {
  editor.finish();
  settings[field] = value;
  try { localStorage.setItem('skey.settings', JSON.stringify(settings)); } catch {}
  editor.reset();
  render();
}
function applyTheme() {
  document.documentElement.dataset.theme = settings.theme === 'system' ?
    (appearance.matches ? 'dark' : 'light') : settings.theme;
}
function segment(group, selected) {
  group.forEach((id, i) => el(id).setAttribute('aria-pressed', String(i === selected)));
}
function render() {
  applyTheme();
  segment(themes, themes.indexOf(settings.theme));
  segment(['telex','vni'], settings.method);
  segment(variants, settings.simple);
  el('telex').textContent = settings.simple ? 'Telex ' + settings.simple : 'Telex';
  el('autoRestore').disabled = !settings.spell;
  el('ruleHint').textContent = settings.method ? 'Chọn Telex ở màn hình chính để dùng biến thể đã chọn.' :
    settings.fjwz ? 'Tùy chọn phụ âm giữ nguyên w ở đầu từ.' :
    ['Gõ w được ư, tw được tư.', 'Giữ nguyên w và tw. Gõ uw để viết ư.',
     'Giữ nguyên w ở đầu từ. Gõ tw để viết tư.'][settings.simple];
  segment(['classic','modern'], settings.modern ? 1 : 0);
  el('methodLabel').textContent = settings.enabled ?
    (settings.method ? 'VNI' : el('telex').textContent) + (settings.modern ? ' · Hoà, khoẻ, thuỷ' : ' · Hòa, khỏe, thủy') :
    'Đang tắt tiếng Việt';
  el('modifier').textContent = /Win/.test(globalThis.navigator?.platform || '') ? 'Win' : '⌃';
  for (const id of switches) el(id).setAttribute('aria-checked', String(settings[id]));
  el('keys').textContent = settings.method ? 'tie61ng Vie65t' : settings.freeTone ? 'tieengs Vieejt' : 'tieesng Vieejt';
  el('example').hidden = !settings.enabled;
  box.placeholder = settings.enabled ? 'Gõ thử…' : 'Đang gõ nguyên văn…';
  el('clear').hidden = !box.value;
}
function navigate(next, opener) {
  editor.finish();
  if (opener) historyStack.push({page, opener});
  page = next;
  for (const id of Object.keys(sheets)) el(id).hidden = page !== id;
  el('title').textContent = sheets[next];
  el('more').hidden = el('lights').hidden = next !== 'home';
  el('back').hidden = next === 'home';
  if (next === 'referenceSheet') reference();
  if (next !== 'home') el(next === 'typing' ? 'editor' : 'back').focus();
}
function back() {
  const prior = historyStack.pop();
  if (!prior) return;
  navigate(prior.page);
  prior.opener.focus();
}
function reference() {
  const guide = el('guide');
  guide.replaceChildren();
  el('title').textContent += settings.method ? ' VNI' : ' ' + el('telex').textContent;
  el('guideHint').textContent = settings.enabled ? 'Chọn một tổ hợp để gõ thử.' :
    'Bật tiếng Việt để thử các tổ hợp phím.';
  for (const [telex, vni, result] of [
    ['as','a1','á'],['aa','a6','â'],['af','a2','à'],['aw','a8','ă'],
    ['ar','a3','ả'],['ee','e6','ê'],['ax','a4','ã'],['oo','o6','ô'],
    ['aj','a5','ạ'],['ow','o7','ơ'],['asz','a10','a'],['uw','u7','ư'],
    ['dd','d9','đ'],[settings.freeTone ? 'uowngf' : 'uowfng','uo72ng','ường']
  ]) {
    const keys = settings.method ? vni : telex;
    const button = document.createElement('button');
    const input = document.createElement('kbd'), output = document.createElement('b');
    input.textContent = keys;
    output.textContent = result;
    button.append(input, output);
    button.className = 'pair';
    button.disabled = !settings.enabled;
    button.onclick = () => {
      // Keep the same return path as opening the editor from the menu.
      historyStack[historyStack.length - 1].opener = el('tryTyping');
      navigate('typing');
      editor.replay(keys);
    };
    guide.append(button);
  }
}
async function boot() {
  readSettings();
  applyTheme();
  appearance.addEventListener('change', applyTheme);
  const bytes = Uint8Array.from(atob('__WASM__'), c => c.charCodeAt(0));
  const result = await WebAssembly.instantiate(bytes, {});
  editor = makeEditor(result.instance.exports, box, settings, () => { el('clear').hidden = !box.value; });
  for (const id of switches) el(id).onclick = () => configure(id, !settings[id]);
  for (const id of themes) el(id).onclick = () => configure('theme', id);
  variants.forEach((id, index) => { el(id).onclick = () => configure('simple', index); });
  el('telex').onclick = () => configure('method', 0);
  el('vni').onclick = () => configure('method', 1);
  el('classic').onclick = () => configure('modern', false);
  el('modern').onclick = () => configure('modern', true);
  for (const [id, next] of [['more','preferences'],['advanced','rulesSheet'],['reference','referenceSheet'],
                            ['tryTyping','typing'],['shortcut','keyboardHelp']])
    el(id).onclick = () => navigate(next, el(id));
  el('back').onclick = back;
  document.addEventListener('keydown', event => {
    if (event.key === 'Escape' && !event.defaultPrevented && page !== 'home' && !event.isComposing) {
      event.preventDefault();
      back();
    }
  });
  el('clear').onclick = () => { editor.reset(); box.value = ''; render(); box.focus(); };
  el('example').onclick = () => editor.replay(el('keys').textContent);
  render();
  for (const id of ['telex','vni','classic','modern','enabled','editor','example']) el(id).disabled = false;
}
boot().catch(() => {
  el('status').hidden = false;
  el('status').textContent = 'Không nạp được bộ gõ. Hãy mở tệp trong trình duyệt hỗ trợ WebAssembly.';
  box.disabled = true;
});
