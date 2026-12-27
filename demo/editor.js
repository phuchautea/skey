// One owner of the Wasm state per page. Only replace a range if the
// selection and its original contents still match this composition.
function makeEditor(engine, box, settings, changed, trace = () => {}) {
  let start = -1, word = '', passing = false;
  function reset() {
    // Matches the optional rule flags in include/skey.h. Pages without
    // advanced controls keep the default sk_step path.
    const rules = (settings.method === 0 ? settings.simple || 0 : 0) |
      (settings.spell === false ? 4 : 0) | (settings.autoRestore === false ? 8 : 0) |
      (settings.freeTone === false ? 16 : 0) | (settings.fjwz ? 32 : 0);
    engine.reset(settings.method, settings.modern ? 1 : 0, rules);
    start = -1;
    word = '';
    passing = false;
  }
  function sameRange() {
    return box.selectionStart === box.selectionEnd &&
      box.selectionEnd === start + word.length && box.value.slice(start, box.selectionEnd) === word;
  }
  function step(key, dryRun = false) {
    if (start >= 0 && !sameRange()) reset();
    const action = engine.step(key);
    if (action < 0) { reset(); return false; }
    let next = '';
    for (let i = 0; i < engine.len(); ++i) next += String.fromCodePoint(engine.at(i));
    let displayed = next;
    if (action === 3) { // repair the word and pass the boundary to the host once
      displayed = word.slice(0, word.length - engine.erased());
      for (let i = 0; i < engine.added(); ++i) displayed += String.fromCodePoint(engine.inserted(i));
    }
    trace(key, action, displayed, word, dryRun);
    if ((action === 1 || action === 3) && !dryRun) {
      if (start < 0) start = box.selectionStart;
      box.setRangeText(displayed, start, box.selectionEnd, 'end');
      if (!next) start = -1;
    } else {
      start = -1;
    }
    word = next;
    if (!dryRun) changed(word);
    return action === 1;
  }
  function finish() {
    if (start >= 0 && sameRange()) step(32);
    reset();
    changed('');
  }
  function replay(keys, dryRun = false) {
    reset();
    if (!dryRun) {
      box.focus();
      const cursor = box.selectionStart;
      if (cursor && !/\s/.test(box.value[cursor - 1]))
        box.setRangeText(' ', cursor, box.selectionEnd, 'end');
    }
    for (const key of keys) {
      if (!step(key.codePointAt(0), dryRun) && !dryRun)
        box.setRangeText(key, box.selectionStart, box.selectionEnd, 'end');
    }
    if (dryRun) reset();
  }
  box.addEventListener('keydown', event => {
    passing = false;
    if (event.key === 'Unidentified' || (event.keyCode === 229 && !event.isComposing)) return;
    if (!settings.enabled || event.isComposing ||
        event.ctrlKey || event.metaKey || event.altKey) { reset(); return; }
    if (['Shift','CapsLock'].includes(event.key)) return;
    const key = ({Backspace:8, Escape:27, Enter:13})[event.key] ||
      (/^[ -~]$/.test(event.key) ? event.key.codePointAt(0) : 0);
    if (key === 27 && !settings.restore) { finish(); return; }
    if (!key) { finish(); return; }
    if (step(key)) event.preventDefault();
    else passing = true;
  });
  // Virtual keyboards may provide insertText without a usable keydown.
  box.addEventListener('beforeinput', event => {
    if (passing || !settings.enabled || !event.cancelable || event.isComposing) return;
    if (event.inputType !== 'insertText' || !/^[ -~]$/.test(event.data || '')) return;
    if (step(event.data.codePointAt(0))) event.preventDefault();
    else passing = true;
  });
  box.addEventListener('input', () => {
    if (!passing) reset();
    passing = false;
    changed(word);
  });
  for (const event of ['blur','pointerdown','paste','cut','drop']) box.addEventListener(event, finish);
  for (const event of ['compositionstart','compositionend']) box.addEventListener(event, reset);
  document.addEventListener('selectionchange', () => {
    if (start >= 0 && !sameRange()) { reset(); changed(''); }
  });
  reset();
  return {reset, finish, replay};
}
