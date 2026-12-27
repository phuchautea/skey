// Exercise event dispatch in the actual inline demo script without a browser.
// This small model implements only the DOM operations used by the playground.
import {readFileSync} from 'node:fs';
import {runInNewContext} from 'node:vm';
import assert from 'node:assert/strict';

export class Element {
  dataset = {};
  _value = '';
  get value() { return this._value; }
  set value(text) { this._value = text; this.selectionStart = this.selectionEnd = text.length; }
  selectionStart = 0;
  selectionEnd = 0;
  rows = [];
  children = [];
  handlers = {};
  classList = { add() {} };
  setAttribute(name, value) { this[name] = value; }
  addEventListener(event, fn) { this.handlers[event] = fn; }
  append(...items) { this.children.push(...items); }
  replaceChildren(...items) { this.children = items; this.rows = []; }
  insertRow() { const row = new Element(); this.rows.push(row); return row; }
  deleteRow(i) { this.rows.splice(i, 1); }
  insertCell() { const cell = new Element(); this.append(cell); return cell; }
  focus() {}
  setRangeText(text, from, to, mode) {
    assert.equal(mode, 'end');
    assert.ok(0 <= from && from <= to && to <= this.value.length);
    this.value = this.value.slice(0, from) + text + this.value.slice(to);
    this.selectionStart = this.selectionEnd = from + text.length;
  }
}

export async function loadPage(name, globals = {}) {
  const html = readFileSync('build/demo/' + name + '.html', 'utf8');
  const ids = [...html.matchAll(/ id="(\w+)"/g)].map(m => m[1]);
  assert.equal(ids.length, new Set(ids).size);
  const nodes = Object.fromEntries(ids.map(id => [id, new Element()]));
  const document = new Element();
  document.documentElement = new Element();
  document.getElementById = id => nodes[id];
  document.createElement = () => new Element();
  await runInNewContext(html.match(/<script>([\s\S]+?)<\/script>/)[1], {
    document, atob, WebAssembly, URLSearchParams, ...globals
  });
  assert.equal(nodes.editor.disabled, false);
  const box = nodes.editor;
  function type(keys) {
    for (const key of keys) {
      let eaten = false;
      box.handlers.keydown({key, preventDefault() { eaten = true; }});
      if (!eaten) {
        assert.equal(key.length, 1);
        box.setRangeText(key, box.selectionStart, box.selectionEnd, 'end');
        box.handlers.input();
      }
      document.handlers.selectionchange();
    }
  }
  return {nodes, document, box, type};
}
