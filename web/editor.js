// Editing a formula by its structure. Nothing here draws or knows about the calculator.
//
// A formula is text in the language of VoxAlgebra.hpp, always with an exponent in brackets, x^(2),
// and a fraction inside one as [1|2]. Brackets always come in pairs, so the caret is always inside
// something: an exponent stays open until you leave it.
//
// ed is { text, at, sel }: the formula, where typing goes, and which part is chosen, as [start, end]
// or null. Each function returns a new one, or null if that can't be done.
const Editor = (() => {
  const MOST = 400;

  // --- reading. A place where something is still missing is a 'hole'.
  function parse(text) {
    let i = 0;
    const make = (k, s, kids = []) => ({ k, s, e: i, kids });
    const sum = () => { const s = i, all = [product()]; while (text[i] === '+') { ++i; all.push(product()); } return all.length > 1 ? make('sum', s, all) : all[0]; };
    const product = () => {
      const s = i, all = [power()];
      while (i < text.length && !/[+)|\]]/.test(text[i])) {
        const before = i;
        if (text[i] === '*') ++i;
        all.push(power());
        if (i === before) ++i; // Something that doesn't belong. Pass over it.
      }
      return all.length > 1 ? make('product', s, all) : all[0];
    };
    const power = () => {
      const s = i;
      if (text[i] === '-') { ++i; const inside = power(); return make('neg', s, [inside]); }
      let base = atom();
      while (text[i] === '^' && text[i + 1] === '(') { ++i; const up = wrapped('up', 1); base = make('pow', s, [base, up]); }
      return base;
    };
    const wrapped = (k, open) => { const s = i; i += open; const inside = sum(); if (text[i] === ')') ++i; return make(k, s, [inside]); };
    const atom = () => {
      const s = i;
      if (/\d/.test(text[i])) { while (/\d/.test(text[i])) ++i; return make('number', s); }
      if (/[xz]/.test(text[i])) { ++i; return make('letter', s); }
      if (text[i] === '(') return wrapped('group', 1);
      if (text.startsWith('log(', i)) return wrapped('log', 4);
      if (/^S[xz]\(/.test(text.slice(i, i + 3))) return wrapped('integral', 3);
      if (text[i] === '[') {
        ++i;
        const a = i, top = sum(), over = make('over', a, [top]);
        if (text[i] === '|') ++i;
        const b = i, low = sum(), under = make('under', b, [low]);
        if (text[i] === ']') ++i;
        return make('frac', s, [over, under]);
      }
      return make('hole', s);
    };
    return sum();
  }

  // --- the levels to move through
  // list holds what is found by going down, side by side. up is the exponent, if there is one.
  // role says what a part is to whatever holds it: term, factor, base, inside (a negative), over,
  // under or up. owner is the sum, product or fraction that it is directly part of.
  function build(n, parent, role, owner) {
    const m = { k: n.k, s: n.s, e: n.e, n, parent, role, owner, list: [], up: null };
    let from = n; // What is directly inside brackets, an exponent or half a fraction is on the same level
    if (/^(up|over|under|group|log|integral)$/.test(n.k)) {
      from = m.inner = n.kids[0];
      if (/^(group|log|integral)$/.test(n.k) && !/^(sum|product)$/.test(from.k)) { if (from.k !== 'hole') m.list = [build(from, m, 'term', n)]; return m; }
    }
    const kids = { sum: 'term', product: 'factor', neg: 'inside', frac: '' }[from.k];
    if (kids !== undefined) m.list = from.kids.filter(c => c.k !== 'hole').map(c => build(c, m, kids || c.k, from));
    else if (from.k === 'pow') { m.list = [build(from.kids[0], m, 'base', from)]; m.up = build(from.kids[1], m, 'up', from); }
    else if (from.k === 'group' && from !== n) m.list = [build(from, m, 'term', n)];
    return m;
  }
  const tree = text => build(parse(text), null, 'term', null);
  const under = m => m.up ? [...m.list, m.up] : m.list;
  function find(m, s, e) {
    if (m.s === s && m.e === e) return m;
    for (const c of under(m)) if (c.s <= s && e <= c.e) { const f = find(c, s, e); if (f) return f; }
    return null;
  }
  const chosen = ed => ed.sel && find(tree(ed.text), ...ed.sel);
  const insideOf = m => /^(up|group)$/.test(m.k) ? [m.s + 1, m.e - 1] : m.k === 'log' ? [m.s + 4, m.e - 1] : m.k === 'integral' ? [m.s + 3, m.e - 1] : [m.s, m.e];
  const wraps = m => /^(up|over|under|group|log|integral)$/.test(m.k);

  // The innermost brackets, exponent or half of a fraction that the caret is in
  function row(m, at) {
    for (const c of under(m)) {
      const r = row(c, at);
      if (r && (r.parent || wraps(r))) return r;
    }
    const [s, e] = insideOf(m);
    if (!m.parent) return m;
    return wraps(m) && s <= at && at <= e ? m : null;
  }
  // What was typed last: whatever ends at the caret, as small as can be without going inside
  function current(ed) {
    let m = row(tree(ed.text), ed.at);
    const [s, e] = insideOf(m);
    if (wraps(m) && !m.list.length) return ed.at === e && e > s ? m : null;
    if (wraps(m) && /^(pow|neg|frac|group)$/.test(m.inner.k) && !/^(group|log|integral)$/.test(m.k)) return ed.at === e ? m : null;
    if (m.k !== 'sum' && m.k !== 'product' && !wraps(m)) return ed.at === m.e && m.e > m.s ? m : null;
    for (;;) {
      const next = m.list.find(c => c.e === ed.at && c.e > c.s) ?? m.list.find(c => c.s < ed.at && ed.at < c.e && /^(sum|product)$/.test(c.k));
      if (!next) return null;
      m = next;
      if (!/^(sum|product)$/.test(m.k)) return m;
    }
  }
  const exponentOf = m => { // The nearest one: its own, or that of the last part of it that has one
    if (m.role === 'base') return m.parent.up;
    if (m.up) return m.up;
    for (const c of [...m.list].reverse()) { const u = exponentOf(c); if (u) return u; }
    return null;
  };
  const pick = (ed, m) => m.e > m.s ? { ...ed, at: insideOf(m)[1], sel: [m.s, m.e] } : { ...ed, at: m.s, sel: null };
  const put = (ed, at) => ({ ...ed, at, sel: null });

  // --- the arrows. Up goes into an exponent and down into whatever is chosen. Left and right go
  // along a level, and past its end they come back out to what holds it.
  function move(ed, way) {
    const m = chosen(ed);
    if (m) {
      if (way === 'up') { const u = m.k === 'up' ? (m.up ?? exponentOf(m)) : exponentOf(m); return u && u !== m ? pick(ed, u) : null; }
      if (way === 'down') return m.list.length ? pick(ed, m.list[0]) : m.k === 'up' ? put(ed, m.e) : null;
      if (m.k === 'up') return way === 'right' ? put(ed, m.e) : pick(ed, m.parent);
      if (!m.parent) return put(ed, way === 'right' ? ed.text.length : 0);
      const all = m.parent.list, next = all[all.indexOf(m) + (way === 'right' ? 1 : -1)];
      return pick(ed, next ?? m.parent);
    }
    const r = row(tree(ed.text), ed.at), [s, e] = insideOf(r), now = current(ed);
    if (way === 'up') { const u = now && now !== r && exponentOf(now) || now === r && now.k !== 'up' && exponentOf(now) || now?.k === 'up' && now.up; return u ? pick(ed, u) : null; }
    if (way === 'down' && now?.k === 'up' && !now.list.length) return put(ed, now.e);
    if (way === 'down' || way === 'left') {
      if (now) return pick(ed, now);
      if (s === e && r.parent) return drop(ed, r);
      const before = last(r.list.filter(c => c.e <= ed.at));
      if (before) return pick(ed, before);
      return r.parent && way === 'left' ? pick(ed, r.k === 'up' ? r.parent : r) : null;
    }
    if (s === e && r.parent) return drop(ed, r);
    const after = next(r, ed.at);
    if (after) return pick(ed, after);
    if (!r.parent) return ed.at < ed.text.length ? put(ed, ed.text.length) : null;
    if (r.k === 'over') { const u = r.parent.list[1]; return u ? pick(ed, u) : put(ed, r.owner.kids[1].s); }
    if (r.k === 'under') return pick(ed, r.parent);
    if (r.k === 'up' && r.list.length > 1) return pick(ed, r);
    return put(ed, r.e);
  }
  const last = a => a[a.length - 1];
  function next(m, at) { // What starts at the caret or after it, on this level
    for (const c of m.list) {
      if (c.s >= at) return c;
      if (c.e > at && /^(sum|product)$/.test(c.k)) { const n = next(c, at); if (n) return n; }
    }
    return null;
  }
  // Takes away brackets, an exponent or half a fraction with nothing in it
  function drop(ed, m) {
    if (m.k === 'over' || m.k === 'under') {
      const f = m.owner, other = f.kids[m.k === 'over' ? 1 : 0], keep = ed.text.slice(other.s, other.e), r = m.k === 'over' ? `[1|${keep}]` : keep;
      return { text: ed.text.slice(0, f.s) + r + ed.text.slice(f.e), at: f.s + r.length - (m.k === 'over'), sel: null };
    }
    const s = m.k === 'up' ? m.s - 1 : m.s;
    return { text: ed.text.slice(0, s) + ed.text.slice(m.e), at: s, sel: null };
  }

  // Touching chooses the smallest part there, and touching it again takes in more.
  function touch(ed, i) {
    let m = tree(ed.text);
    for (;;) { const c = under(m).find(c => c.s <= i && i < c.e); if (!c) break; m = c; }
    if (ed.sel) for (let k = m; k; k = k.parent) if (k.s === ed.sel[0] && k.e === ed.sel[1]) { m = k.parent; break; }
    return m ? pick(ed, m) : put(ed, ed.text.length);
  }

  // --- typing. Numbers and letters take the place of what is chosen. + × and powers go after it.
  function type(ed, key) {
    if (ed.text.length > MOST) return null;
    let { text, at } = ed;
    const m = chosen(ed), cut = (s, e, r, to) => ({ text: text.slice(0, s) + r + text.slice(e), at: to, sel: null });
    if (m) {
      const [s, e] = insideOf(m), part = text.slice(m.s, m.e), sum = m.n.k === 'sum';
      if (/^[\dxz]$/.test(key)) { if (m.k === 'up') ({ text, at } = cut(s, e, '', s)); else ({ text, at } = cut(m.s, m.e, '', m.s)); }
      else if (key === 'par') return m.k === 'up' ? cut(s, e, `(${text.slice(s, e)})`, e + 2) : cut(m.s, m.e, `(${part})`, m.e + 2);
      else if (key === 'pow') {
        const has = m.role === 'base' ? m.parent.up : m.k === 'pow' ? m.up : null;
        if (has) return pick(ed, has);
        const n = m.inner && m.k !== 'group' ? m.inner : m.n;
        if (/^(sum|product|neg|frac|pow)$/.test(n.k)) return cut(n.s, n.e, `(${text.slice(n.s, n.e)})^()`, n.e + 4);
        at = n.e;
      } else if (key === '×' && sum) return cut(m.s, m.e, `(${part})*`, m.e + 3);
      else at = m.role === 'base' ? m.parent.k === 'pow' ? m.parent.e : insideOf(m.parent)[1] : e;
    }
    const before = text[at - 1] ?? '', ended = /[\dxz)\]]/.test(before);
    const add = (r, on = r.length) => ({ text: text.slice(0, at) + r + text.slice(at), at: at + on, sel: null });
    if (/^\d$/.test(key)) return add(/[xz)\]]/.test(before) ? '*' + key : key);
    if (/^[xz]$/.test(key)) return add(key);
    if (key === 'par') { // Leaves the brackets it is in, if there is something in them. If not, opens new ones.
      const r = row(tree(text), at);
      return /^(group|log|integral)$/.test(r.k) && ended && at === insideOf(r)[1] ? { text, at: r.e, sel: null } : add('()', 1);
    }
    if (!ended) return null;
    if (key === 'pow') { const now = current({ text, at, sel: null }); return now?.k === 'pow' ? { text, at: insideOf(now.up)[1], sel: null } : add('^()', 2); }
    return add({ '+': '+', '×': '*' }[key]);
  }
  function rub(ed) {
    const { text, at } = ed, m = chosen(ed), cut = (s, e, to = s) => ({ text: text.slice(0, s) + text.slice(e), at: to, sel: null });
    if (m) return m.k === 'up' ? cut(...insideOf(m)) : cut(m.s, m.e);
    if (!at) return null;
    if (/[)\]]/.test(text[at - 1])) return put(ed, at - 1); // Goes in, to rub out what is there
    if (/[(|[]/.test(text[at - 1])) {
      const r = row(tree(text), at), [s, e] = insideOf(r);
      if (s === e) return drop(ed, r);
      if (r.k === 'under') return put(ed, at - 1);
      if (r.k === 'group') return { text: text.slice(0, r.s) + text.slice(s, e) + text.slice(r.e), at: r.s, sel: null };
      return put(ed, r.k === 'up' ? r.s - 1 : r.owner?.k === 'frac' ? r.owner.s : r.s);
    }
    return cut(at - 1, at);
  }

  // --- the inverse of a part, whatever that is where it stands
  const raised = m => { for (let k = m; k; k = k.parent) if (k.k === 'up') return true; return false; };
  const held = t => parse(t).k === 'sum' ? `(${t})` : t;
  const join = list => list.reduce((all, t) => !all ? t : all + (/^[\d-]/.test(t) ? '*' : '') + t, '') || '1';
  const times = (a, b) => a === '1' ? b : b === '1' ? a : join([held(a), held(b)]);
  const over = (a, b) => b === '1' ? a : `[${a}|${b}]`;

  // What was chosen may have become part of something, like the only number in an exponent
  function settle(ed) {
    if (!ed?.sel) return ed;
    let m = tree(ed.text);
    for (;;) { const c = under(m).find(c => c.s <= ed.sel[0] && ed.sel[1] <= c.e); if (!c) break; m = c; }
    return pick(ed, m);
  }
  const flip = (ed, derive) => settle(inverse(ed, derive));
  function inverse(ed, derive) {
    const { text } = ed, of = n => text.slice(n.s, n.e);
    let m = chosen(ed) ?? current(ed);
    if (!m) { // Nothing there yet, so only its sign can change
      const { at } = ed, before = text[at - 1] ?? '';
      if (before === '-') return { text: text.slice(0, at - 1) + text.slice(at), at: at - 1, sel: null };
      return /^$|[+(*[|]/.test(before) ? { text: text.slice(0, at) + '-' + text.slice(at), at: at + 1, sel: null } : null;
    }
    while (m.role === 'base' || m.role === 'inside') m = m.parent;
    // Replaces a part, and leaves chosen, or the caret after, what is from a to b in the new one
    const swap = (n, r, a = 0, b = r.length) => ({ text: text.slice(0, n.s) + r + text.slice(n.e), at: n.s + b, sel: ed.sel ? [n.s + a, n.s + b] : null });
    const bare = t => { const n = parse(t); return n.k === 'group' ? t.slice(1, -1) : t; }, one = t => /^(sum|product)$/.test(parse(t).k) ? `(${t})` : t;

    if (m.k === 'integral') { const r = derive(of(m.inner), text[m.s + 1]); return r && swap(m, m.parent ? `(${r})` : r); }
    if (m.k === 'up') { // A power becomes a root
      const c = m.inner, negative = c.k === 'neg', f = negative ? c.kids[0] : c, sign = negative ? '-' : '';
      if (of(f) === '1') return null;
      const r = f.k === 'frac' ? sign + over(of(f.kids[1]), of(f.kids[0])) : `${sign}[1|${of(f)}]`;
      const done = swap(m, `(${r})`);
      return ed.sel ? done : { ...done, at: done.at - 1 - r.endsWith(']') };
    }
    if (m.k === 'over') { const [a, b] = m.owner.kids.map(of); return swap(m.owner, `[${b}|${a}]`, 1, 1 + b.length); }
    if (m.k === 'under') { const [a, b] = m.owner.kids.map(of), r = a === '1' ? b : times(a, one(b)); return swap(m.owner, r, r.length - (a === '1' ? b : one(b)).length); }
    if (m.role === 'factor' || (m.k === 'pow' && m.role !== 'term')) {
      if (m.role === 'factor' && raised(m)) { // In an exponent, it changes sides in a fraction
        const f = of(m.n), others = join(m.owner.kids.filter(c => c !== m.n).map(of));
        if (m.n.k === 'frac') return swap(m, over(of(m.n.kids[1]), of(m.n.kids[0])));
        const h = m.parent;
        if (h.k === 'over' && h.inner === m.owner) { const b = times(of(h.owner.kids[1]), f); return swap(h.owner, `[${others}|${b}]`, others.length + 2 + b.length - held(f).length, others.length + 2 + b.length); }
        if (h.k === 'under' && h.inner === m.owner) { const a = times(of(h.owner.kids[0]), f); return swap(h.owner, over(a, others), others === '1' ? a.length - held(f).length : 1 + a.length - held(f).length, others === '1' ? a.length : 1 + a.length); }
        const r = `[${others}|${bare(f)}]`;
        return swap(m.owner, r, others.length + 2, r.length - 1);
      }
      const turn = n => {
        if (n.k === 'neg') return '-' + turn(n.kids[0]);
        if (n.k !== 'pow') return `${of(n)}^(-1)`;
        const [base, e] = [of(n.kids[0]), of(n.kids[1].kids[0])], c = n.kids[1].kids[0].k;
        return e === '-1' ? base : c === 'neg' ? `${base}^(${e.slice(1)})` : `${base}^(-${c === 'sum' ? `(${e})` : e})`;
      };
      return swap(m, turn(m.n));
    }
    // Something added becomes its negative
    const t = of(m);
    if (t[0] !== '-') return swap(m, '-' + (m.n.k === 'sum' ? `(${t})` : t));
    const plain = m.n.k === 'neg' && m.n.kids[0].k === 'group' ? of(m.n.kids[0].kids[0]) : t.slice(1);
    return swap(m, m.parent && parse(plain).k === 'sum' && m.role !== 'term' ? `(${plain})` : plain);
  }

  // The operator that whatever is being worked on goes by, for showing
  function sign(ed) {
    let m = chosen(ed) ?? current(ed);
    if (!m) {
      const before = ed.text[ed.at - 1] ?? '', r = row(tree(ed.text), ed.at);
      if (before === '-') return '(−)';
      if (before === '*') return raised(r) && r.k === 'under' ? '÷' : '×';
      return before === '+' ? '+' : { up: 'xⁿ', over: '×', under: '÷' }[r.k] ?? '+';
    }
    if (m.role === 'base' || m.role === 'inside') m = m.parent;
    if (m.k === 'integral') return '∫';
    if (m.k === 'up') { const c = m.inner.k === 'neg' ? m.inner.kids[0] : m.inner; return c.k === 'frac' ? 'ⁿ√' : 'xⁿ'; }
    if (m.k === 'over') return '×';
    if (m.k === 'under') return !ed.sel && ed.text.slice(m.owner.kids[0].s, m.owner.kids[0].e) === '1' ? 'ⁿ√' : '÷'; // One over something is a root
    if (m.role === 'factor') {
      const p = m.n.k === 'neg' ? m.n.kids[0] : m.n;
      return p.k === 'pow' && ed.text[p.kids[1].s + 1] === '-' || m.parent.k === 'under' ? '÷' : '×';
    }
    return ed.text[m.s] === '-' ? '(−)' : '+';
  }

  // Before drawing: exponents with nothing in them go
  const tidy = text => text.replaceAll('^()', '');

  return { parse, move, touch, type, rub, flip, sign, tidy };
})();
if (typeof module !== 'undefined') module.exports = Editor;
