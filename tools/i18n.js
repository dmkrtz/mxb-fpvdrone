#!/usr/bin/env node
// Translation tool of the FPV drone (docs/I18N.md). Node only, no packages.
//   node tools/i18n.js scan            collect the English texts of the source -> tools/i18n/catalog.json   (--check: only compare, exit 1 if it is out of date)
//   node tools/i18n.js check [code..]  lang/<code>.json against the catalog: missing / unused keys, placeholders, capitals, lengths   (exit 1 on errors)
//   node tools/i18n.js todo <code>     todo-<code>.json: the texts that code still lacks, with empty values (translate, then merge)
//   node tools/i18n.js merge <code> <file>   take the filled values of <file> into lang/<code>.json (sorted like the catalog)
// The English text is the key (as in MXB-UI / TrackTalk / Runtime Fixes): lang/<code>.json = { "English text": "translation" }, "{0}" placeholders.
// What counts as a text: i18n::tr("..") / tw(L"..") / TRK("..") / TWK(L"..") in the C++ code, and for the F8 pages of tune.h the strings of the
// JSON the code builds ("label", "text", "tooltip", "group", "options", "list"), the ps[] table, the page names and notes.
// (tools/i18n_test.cpp builds the real F8 description and fails when a text of it is missing here: nothing is forgotten silently.)
'use strict';
const fs = require('fs'), path = require('path');
const root = path.resolve(__dirname, '..');
const catalogFile = path.join(__dirname, 'i18n', 'catalog.json');
const limitsFile = path.join(__dirname, 'i18n', 'limits.json');
const SOURCES = fs.readdirSync(root).filter(f => /\.(h|cpp)$/.test(f) && f !== 'i18n.h').sort();

// ---- C++ tokenizer: string literals (decoded, adjacent ones joined), identifiers, punctuation ----
function tokenize(src) {
  const t = []; let i = 0, line = 1; const n = src.length;
  while (i < n) {
    const c = src[i];
    if (c === '\n') { line++; i++; continue; }
    if (/\s/.test(c)) { i++; continue; }
    if (c === '/' && src[i + 1] === '/') { while (i < n && src[i] !== '\n') i++; continue; }
    if (c === '/' && src[i + 1] === '*') { i += 2; while (i < n && !(src[i] === '*' && src[i + 1] === '/')) { if (src[i] === '\n') line++; i++; } i += 2; continue; }
    if (c === "'") { i++; while (i < n && src[i] !== "'") { if (src[i] === '\\') i++; i++; } i++; t.push({ k: 'chr', line }); continue; }
    if ((c === 'L' && src[i + 1] === '"') || c === '"') {
      const wide = c === 'L'; if (wide) i++; i++;
      let s = '';
      while (i < n && src[i] !== '"') {
        if (src[i] === '\\') {
          const e = src[i + 1]; i += 2;
          if (e === 'n') s += '\n'; else if (e === 't') s += '\t'; else if (e === 'r') s += '\r';
          else if (e === 'x') { let h = ''; while (/[0-9a-fA-F]/.test(src[i])) h += src[i++]; s += String.fromCharCode(parseInt(h, 16)); }
          else if (e === 'u') { s += String.fromCharCode(parseInt(src.substr(i, 4), 16)); i += 4; }
          else if (/[0-7]/.test(e)) { let o = e; while (o.length < 3 && /[0-7]/.test(src[i])) o += src[i++]; s += String.fromCharCode(parseInt(o, 8)); }
          else s += e;
        } else s += src[i++];
      }
      i++;
      const last = t[t.length - 1];
      if (last && last.k === 'str') last.v += s; else t.push({ k: 'str', v: s, line });
      continue;
    }
    if (/[A-Za-z_]/.test(c)) { let j = i; while (j < n && /[A-Za-z0-9_]/.test(src[j])) j++; t.push({ k: 'id', v: src.slice(i, j), line }); i = j; continue; }
    if (/[0-9]/.test(c)) { let j = i; while (j < n && /[0-9A-Za-z_.]/.test(src[j])) j++; t.push({ k: 'num', line }); i = j; continue; }
    t.push({ k: 'p', v: c, line }); i++;
  }
  return t;
}
// literals of the expression that starts after the '(' at index p: up to the top-level ',' or the matching ')'
function argLiterals(t, p, whole) {
  const out = []; let d = 0;
  for (let i = p + 1; i < t.length; i++) {
    const x = t[i];
    if (x.k === 'p') {
      if ('([{'.includes(x.v)) d++;
      else if (')]}'.includes(x.v)) { if (d === 0) break; d--; }
      else if (x.v === ',' && d === 0 && !whole) break;
    } else if (x.k === 'str') out.push(x.v);
  }
  return out;
}
function jsonStr(s) { try { return JSON.parse('"' + s + '"'); } catch (e) { return null; } }

function scanSource(file, src, add) {
  const t = tokenize(src);
  const isTune = file === 'tune.h';
  for (let i = 0; i < t.length; i++) {
    const x = t[i];
    if (x.k === 'id') {
      const nx = t[i + 1], pv = t[i - 1], pv2 = t[i - 2];
      const call = nx && nx.k === 'p' && nx.v === '(';
      if (call && (x.v === 'TRK' || x.v === 'TWK')) argLiterals(t, i + 1).forEach(s => add(s, file));
      else if (call && x.v === 'tr' && pv && pv.v === ':' && pv2 && pv2.v === ':' && t[i - 3] && t[i - 3].v === 'i18n') argLiterals(t, i + 1).forEach(s => add(s, file));
      else if (call && x.v === 'tw' && !(pv && (pv.v === '.' || (pv.v === '>' && pv2 && pv2.v === '-')))) argLiterals(t, i + 1).forEach(s => add(s.split('\x1f')[0], file));
      else if (call && x.v === 'setStatus') argLiterals(t, i + 1).forEach(s => add(s.split('\x1f')[0], file));
    }
    if (!isTune) continue;
    // ---- tune.h: the F8 pages ----
    if (x.k === 'str') {
      // JSON the code builds: "label":"..", "text":"..", "tooltip", "group"
      const re = /"(label|text|tooltip|group)":"((?:[^"\\]|\\.)*)"/g; let m;
      while ((m = re.exec(x.v))) { const v = jsonStr(m[2]); if (v && !v.includes('%') && /[A-Za-z]/.test(v)) add(v, file); }
      const re2 = /"(options|list)":(\[[^\]]*\])/g;
      while ((m = re2.exec(x.v))) { try { JSON.parse(m[2]).forEach(s => typeof s === 'string' && add(s, file)); } catch (e) { } }
      // a whole JSON array of texts (colour names, option lists passed on)
      if (/^\[".*"\]$/.test(x.v)) { try { JSON.parse(x.v).forEach(s => typeof s === 'string' && add(s, file)); } catch (e) { } }
      // a note text in parentheses: +("..")+
      const pv = t[i - 1], nx = t[i + 1], pp = t[i - 2];
      if (pv && pv.v === '(' && nx && nx.v === ')' && pp && pp.v === '+' && x.v.length > 20) add(x.v, file);
    }
    if (x.k === 'id' && (x.v === 'note' || x.v === 'ch' || x.v === 'tg') && t[i + 1] && t[i + 1].v === '(' && t[i - 1] && t[i - 1].v !== '.' && t[i - 1].v !== ':'   // (fx::note is a log line)
      ) {
      const lits = argLiterals(t, i + 1, true);
      if (x.v === 'note') lits.forEach(s => add(s, file));
      else if (lits.length >= 2) add(lits[1], file);   // ch("id","Label",..) - the label (the options are strings of their own)
    }
    // the table ps[]: {"id","Label","page",...} - texts of a visible page only
    if (x.k === 'p' && x.v === '{' && t[i + 1] && t[i + 1].k === 'str' && t[i + 2] && t[i + 2].v === ',' && t[i + 3] && t[i + 3].k === 'str' && t[i + 4] && t[i + 4].v === ',' && t[i + 5] && t[i + 5].k === 'str' && t[i + 6] && t[i + 6].v === ',' && t[i + 7] && t[i + 7].k !== 'str') {
      const page = t[i + 5].v;
      if (['follow', 'jumps', 'look', 'free', 'acro', 'cam', 'ctl', 'man', 'showroom'].includes(page)) add(t[i + 3].v, file);
      // the page names: {"follow","Follower"}
    }
    if (x.k === 'p' && x.v === '{' && t[i + 1] && t[i + 1].k === 'str' && t[i + 2] && t[i + 2].v === ',' && t[i + 3] && t[i + 3].k === 'str' && t[i + 4] && t[i + 4].v === '}' && ['follow', 'jumps', 'look', 'free', 'acro', 'design'].includes(t[i + 1].v)) add(t[i + 3].v, file);
    // arrays of notes
    if (x.k === 'id' && (x.v === 'pilotNotes' || x.v === 'modeNotes') && t[i + 1] && t[i + 1].v === '[' && t[i + 2] && t[i + 2].v === ']') {
      let j = i; while (t[j] && t[j].v !== '{') j++;
      for (let d = 0; t[j]; j++) { if (t[j].v === '{') d++; else if (t[j].v === '}') { d--; if (d === 0) break; } else if (t[j].k === 'str') add(t[j].v, file); }
    }
  }
}

function scan() {
  const cat = {};
  const SKIP = new Set(['Action camera gimbal']);   // table entries that the pages show in another form
  const add = (s, file) => { if (s && /[A-Za-z]/.test(s) && !SKIP.has(s) && !(s in cat)) cat[s] = file; };
  for (const f of SOURCES) scanSource(f, fs.readFileSync(path.join(root, f), 'utf8'), add);
  for (const k of JSON.parse(fs.readFileSync(path.join(__dirname, "i18n/display.json"), "utf8"))) add(k, "display");
  // a few F8 texts are produced from several parts: the page's status line, the profile list
  return cat;
}
function sortedCatalog(cat) { const o = {}; Object.keys(cat).sort((a, b) => a < b ? -1 : a > b ? 1 : 0).forEach(k => o[k] = cat[k]); return o; }
function readCatalog() { return JSON.parse(fs.readFileSync(catalogFile, 'utf8')); }
function langFile(code) { return path.join(root, 'lang', code + '.json'); }
function langCodes() { const d = path.join(root, 'lang'); return fs.existsSync(d) ? fs.readdirSync(d).filter(f => /^[a-z]{2,8}\.json$/.test(f)).map(f => f.slice(0, -5)).sort() : []; }
function ph(s) { return (s.match(/\{\d+\}/g) || []).sort().join(' '); }

function check(codes) {
  const cat = readCatalog(), keys = Object.keys(cat);
  const limits = fs.existsSync(limitsFile) ? JSON.parse(fs.readFileSync(limitsFile, 'utf8')) : {};
  let errors = 0, warnings = 0;
  if (!codes.length) codes = langCodes();
  if (!codes.length) { console.log('no lang/*.json'); return 1; }
  for (const code of codes) {
    let tab;
    try { tab = JSON.parse(fs.readFileSync(langFile(code), 'utf8').replace(/^\uFEFF/, '')); } catch (e) { console.log(`${code}: cannot read lang/${code}.json: ${e.message}`); errors++; continue; }
    const err = (k, m) => { errors++; console.log(`  ERROR ${code}: ${m}: ${JSON.stringify(k).slice(0, 90)}`); };
    const warn = (k, m) => { warnings++; console.log(`  warn  ${code}: ${m}: ${JSON.stringify(k).slice(0, 90)}`); };
    let missing = 0, extra = 0;
    for (const k of keys) {
      const v = tab[k];
      if (v === undefined) { missing++; if (missing <= 5) err(k, 'missing'); continue; }
      if (typeof v !== 'string' || !v.trim()) { err(k, 'empty value'); continue; }
      if (ph(k) !== ph(v)) err(k, `placeholders differ (${ph(k) || '-'} / ${ph(v) || '-'})`);
      if (/["\\\n\r\t]/.test(v)) err(k, 'the translation holds a quote, backslash or line break (use typographic quotes „ “ « »)');
      if (v !== v.trim()) warn(k, 'leading / trailing space');
      const hasLetters = /[A-Za-z]/.test(k), lower = /[a-z]/.test(k.replace(/\{\d+\}/g, ''));
      if (hasLetters && !lower) {   // OSD style: all capitals stay capitals
        if (/ß/.test(v)) err(k, 'ß in capitals (write SS)');
        else if (v !== v.toUpperCase()) err(k, 'the English text is in capitals, the translation must be too');
      }
      if (hasLetters && !lower && !limits[k] && k.length > 10 && [...v].length > Math.ceil(k.length * 1.35)) err(k, `too long for the OSD line (${[...v].length} > ${Math.ceil(k.length * 1.35)}, the English text has ${k.length})`);
      if (limits[k] && [...v].length > limits[k]) err(k, `too long for its place on the OSD (${[...v].length} > ${limits[k]})`);
      if (v === k && k.length > 24 && lower) warn(k, 'same as the English text (not translated?)');
      if (k.length > 30 && v.length > k.length * 2.2) warn(k, `much longer than the English text (${v.length} / ${k.length})`);
    }
    if (missing > 5) console.log(`  ... ${missing - 5} more missing`);
    for (const k of Object.keys(tab)) if (!(k in cat)) { extra++; if (extra <= 5) err(k, 'not in the catalog (unused or the English text changed)'); }
    if (extra > 5) { errors += extra - 5; console.log(`  ... ${extra - 5} more unused`); }
    console.log(`${code}: ${Object.keys(tab).length} texts, ${keys.length} in the catalog, ${missing} missing, ${extra} unused`);
  }
  console.log(`${errors} errors, ${warnings} warnings`);
  return errors ? 1 : 0;
}

const [cmd, ...args] = process.argv.slice(2);
if (cmd === 'scan') {
  const cat = sortedCatalog(scan()), text = JSON.stringify(cat, null, 1) + '\n';
  if (args.includes('--check')) {
    const cur = fs.existsSync(catalogFile) ? fs.readFileSync(catalogFile, 'utf8') : '';
    if (cur !== text) {
      const a = JSON.parse(cur || '{}');
      Object.keys(cat).filter(k => !(k in a)).forEach(k => console.log('new in source: ' + JSON.stringify(k).slice(0, 100)));
      Object.keys(a).filter(k => !(k in cat)).forEach(k => console.log('gone from source: ' + JSON.stringify(k).slice(0, 100)));
      console.log('catalog is out of date: node tools/i18n.js scan'); process.exit(1);
    }
    console.log(`catalog ok (${Object.keys(cat).length} texts)`);
  } else { fs.mkdirSync(path.dirname(catalogFile), { recursive: true }); fs.writeFileSync(catalogFile, text); console.log(`${Object.keys(cat).length} texts -> tools/i18n/catalog.json`); }
} else if (cmd === 'check') process.exit(check(args));
else if (cmd === 'todo' && args[0]) {
  const cat = readCatalog(); let tab = {}; try { tab = JSON.parse(fs.readFileSync(langFile(args[0]), 'utf8')); } catch (e) { }
  const todo = {}; Object.keys(cat).forEach(k => { if (!tab[k]) todo[k] = ''; });
  fs.writeFileSync(path.join(root, `todo-${args[0]}.json`), JSON.stringify(todo, null, 1) + '\n'); console.log(`${Object.keys(todo).length} texts -> todo-${args[0]}.json`);
} else if (cmd === 'merge' && args[1]) {
  const cat = readCatalog(); let tab = {}; try { tab = JSON.parse(fs.readFileSync(langFile(args[0]), 'utf8')); } catch (e) { }
  const add = JSON.parse(fs.readFileSync(args[1], 'utf8')); let n = 0;
  for (const k of Object.keys(add)) if (add[k] && k in cat) { tab[k] = add[k]; n++; }
  const out = {}; Object.keys(cat).forEach(k => { if (tab[k]) out[k] = tab[k]; });
  fs.mkdirSync(path.join(root, 'lang'), { recursive: true }); fs.writeFileSync(langFile(args[0]), JSON.stringify(out, null, 1) + '\n'); console.log(`merged ${n} texts, lang/${args[0]}.json has ${Object.keys(out).length}`);
} else { console.log(fs.readFileSync(__filename, 'utf8').split('\n').slice(1, 10).join('\n').replace(/^\/\/ ?/gm, '')); process.exit(cmd ? 2 : 0); }
