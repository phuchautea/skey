import {loadPage} from './dom.mjs';
import assert from 'node:assert/strict';
const {nodes, document, box, type} = await loadPage('SKey-Lab');
// Virtual keyboards send a placeholder keydown before the actual text.
for (const placeholder of [{key:'Unidentified'}, {key:'Process', keyCode:229, isComposing:false}]) {
  type('a');
  box.handlers.keydown({...placeholder, preventDefault() { assert.fail('placeholder consumed'); }});
  let consumed = false;
  box.handlers.beforeinput({inputType:'insertText', data:'s', cancelable:true,
    preventDefault() { consumed = true; }});
  assert.equal(consumed, true);
  assert.equal(box.value, 'á', placeholder.key);
  nodes.clear.onclick();
}
type('Tooi yeeu tieengs Vieetj!');
assert.equal(box.value, 'Tôi yêu tiếng Việt!');
assert.equal(nodes.rows.rows.length, 8);
nodes.clear.onclick();
type('iaw');
type(['Backspace', 's']);
assert.equal(box.value, 'ía');
type(['Escape']);
assert.equal(box.value, 'ias');
box.handlers.keydown({key:'Escape', preventDefault() { assert.fail('second Escape was consumed'); }});
assert.equal(box.value, 'ias');
nodes.clear.onclick();
box.value = '🚀!?';
box.selectionStart = 2;
box.selectionEnd = 3;
type('as');
assert.equal(box.value, '🚀á?');
box.selectionStart = box.selectionEnd = 0;
document.handlers.selectionchange();
type('f');
assert.equal(box.value, 'f🚀á?');
nodes.clear.onclick();
type('search street Telex qusy ');
assert.equal(box.value, 'search street Telex quý ');
type('bafc');
assert.equal(box.value, 'search street Telex quý bàc');
type('!');
assert.equal(box.value, 'search street Telex quý bafc!');
nodes.clear.onclick();
nodes.vni.onclick();
type('To6i ye6u tie61ng Vie65t!');
assert.equal(box.value, 'Tôi yêu tiếng Việt!');
nodes.samples.children[3].onclick();
assert.equal(box.value, 'Tôi yêu tiếng Việt! đường');
nodes.clear.onclick();
type('b'.repeat(32) + 'a1 a1');
assert.equal(box.value, 'b'.repeat(32) + 'a1 á');
for (const [button, output] of [[nodes.simple1,'w tw ư '],[nodes.simple2,'w tư ư '],[nodes.telex,'ư tư ư ']]) {
  nodes.clear.onclick();
  button.onclick();
  type('w tw uw ');
  assert.equal(box.value, output);
}
console.log('Simulated editor passed all four modes, sample, selection, Escape, Backspace, overflow');
