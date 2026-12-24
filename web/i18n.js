/* Home Screen Manager: the menu and the folder page in the chosen language.
 *
 * The pages are written in English. /api/lang answers with the list of the language in use: every English text with its
 * translation ({"English": "Deutsch", ...}). This script translates the page as it is built and everything the page
 * puts on screen later (messages, lists, pop-ups), so the pages themselves stay English.
 *  - A text is looked up as a whole, with its spaces evened out. A text not in the list stays English.
 *  - An element whose content is only text and simple markup (b, i, br, code, a, span ...) is looked up as one piece,
 *    markup included, so a sentence with a bold word is translated as one sentence.
 *  - A list entry with {1}, {2} ... stands for any text there (a number, a name): "{1} folder(s) saved" also covers
 *    "3 folder(s) saved", and the part in {1} is kept (or itself looked up when it is a known text).
 *  - placeholder, title and aria-label are translated too.
 * Names (Home Screen Manager, PlayStation, game names) are never in the lists, so they never change. */
(function () {
  var L = {}, P = [], code = 'en', setting = 'auto', MISSING = {};
  try {
    var x = new XMLHttpRequest();
    x.open('GET', '/api/lang', false); /* before the page is built, so nothing shows in English first */
    x.send(null);
    if (x.status === 200) {
      var j = JSON.parse(x.responseText);
      code = j.code || 'en';
      setting = j.setting || 'auto';
      L = j.texts || {};
    }
  } catch (e) {}
  function esc(s) { return s.replace(/[.*+?^${}()|[\]\\]/g, '\\$&'); }
  for (var k in L) {
    if (!Object.prototype.hasOwnProperty.call(L, k) || !/\{\d\}/.test(k)) continue;
    var parts = k.split(/(\{\d\})/), re = '^', order = [];
    for (var i = 0; i < parts.length; i++) {
      var m = /^\{(\d)\}$/.exec(parts[i]);
      if (m) { re += '([\\s\\S]*?)'; order.push(+m[1]); } else re += esc(parts[i]);
    }
    P.push({re: new RegExp(re + '$'), to: L[k], order: order});
  }
  P.sort(function (a, b) { return b.re.source.length - a.re.source.length; }); /* the most specific first */

  function norm(s) { return s.replace(/\s+/g, ' ').replace(/^ | $/g, ''); }
  function look(n, depth) {
    if (Object.prototype.hasOwnProperty.call(L, n)) return L[n];
    if (depth > 2) return null;
    for (var i = 0; i < P.length; i++) {
      var m = P[i].re.exec(n);
      if (!m) continue;
      var out = P[i].to, ord = P[i].order;
      for (var g = 0; g < ord.length; g++) {
        var part = m[g + 1], t = part ? look(part, depth + 1) : null;
        out = out.split('{' + ord[g] + '}').join(t === null ? part : t);
      }
      return out;
    }
    return null;
  }
  function tr(s, quiet) { /* the translation of s, or null; spaces around it are kept */
    if (!s || code === 'en') return null;
    var n = norm(s);
    if (!n || !/[A-Za-z]/.test(n)) return null;
    var t = look(n, 0);
    if (t === null) { if (!quiet) MISSING[n] = 1; return null; }
    var a = /^\s*/.exec(s)[0], b = /\s*$/.exec(s)[0];
    return a + t + b;
  }
  window.T = function (s) { var t = tr(s); return t === null ? s : t; }; /* for texts that never reach the page */
  window.HSM_LANG = {code: code, setting: setting, missing: MISSING}; /* missing: texts this page showed that the list doesn't have */

  var INLINE = {B: 1, I: 1, EM: 1, STRONG: 1, BR: 1, CODE: 1, A: 1, SPAN: 1, SMALL: 1, U: 1, SUB: 1, SUP: 1, KBD: 1};
  var SKIP = {SCRIPT: 1, STYLE: 1, TEXTAREA: 1, SVG: 1, svg: 1, CODE: 1};
  var ATTRS = ['placeholder', 'title', 'aria-label'];
  function inlineOnly(el) {
    var c = el.childNodes, hasEl = false;
    for (var i = 0; i < c.length; i++) {
      if (c[i].nodeType === 1) {
        if (!INLINE[c[i].nodeName] || c[i].id || (c[i].querySelector && c[i].querySelector('[id]'))) return false;
        hasEl = true;
      }
    }
    return hasEl;
  }
  function doAttrs(el) {
    for (var i = 0; i < ATTRS.length; i++) {
      var v = el.getAttribute && el.getAttribute(ATTRS[i]);
      if (v && v !== el['__t' + i]) {
        var t = tr(v);
        if (t !== null) { el['__t' + i] = t; el.setAttribute(ATTRS[i], t); }
      }
    }
  }
  function doText(n) {
    if (n.__t === n.data) return;
    var t = tr(n.data);
    if (t !== null && t !== n.data) { n.__t = t; n.data = t; }
  }
  function walk(node) {
    var up = node.parentNode;
    if (up && up.nodeType === 1 && up.__h !== undefined && up.__h === up.innerHTML) return; /* put in by us, already translated */
    if (node.nodeType === 3) { if (!up || !SKIP[up.nodeName] && !(up.closest && up.closest('[data-notr]'))) doText(node); return; }
    if (node.nodeType !== 1 || SKIP[node.nodeName] || (node.closest && node.closest('[data-notr]'))) return;
    doAttrs(node);
    if (node.nodeName === 'INPUT' && (node.type === 'button' || node.type === 'submit') && node.value) {
      var tv = tr(node.value);
      if (tv !== null) node.value = tv;
    }
    if (inlineOnly(node) && node.__h !== node.innerHTML) {
      var t = tr(node.innerHTML, 1); /* not found: the parts below are looked up one by one */
      if (t !== null) { node.innerHTML = t; node.__h = node.innerHTML; return; }
    }
    for (var c = node.firstChild; c; c = c.nextSibling) walk(c);
  }
  if (code === 'en') return;
  if (document.documentElement) document.documentElement.setAttribute('lang', code);
  var mo = new MutationObserver(function (list) {
    for (var i = 0; i < list.length; i++) {
      var r = list[i];
      if (r.type === 'childList') {
        for (var a = 0; a < r.addedNodes.length; a++) walk(r.addedNodes[a]);
        if (r.target.nodeType === 1 && inlineOnly(r.target)) walk(r.target);
      } else if (r.type === 'characterData') {
        doText(r.target);
      } else if (r.type === 'attributes') {
        doAttrs(r.target);
      }
    }
  });
  mo.observe(document.documentElement, {childList: true, subtree: true, characterData: true, attributes: true, attributeFilter: ATTRS});
  document.addEventListener('DOMContentLoaded', function () {
    walk(document.body);
    var tt = tr(document.title);
    if (tt !== null) document.title = tt;
  });
})();
