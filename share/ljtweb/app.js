/* SPDX-License-Identifier: LGPL-2.1-or-later
 * Copyright (C) 2026 the LJT-Classical project
 * This file is part of LJT-Classical and is released under the same terms as
 * the web server that serves it (modules/control/ljtweb.c): the GNU Lesser
 * General Public License, version 2.1 or (at your option) any later version. */
/* LJT-Classical web app: browse the classical library and play it in the
 * browser. Talks to the ljtweb server (see modules/control/ljtweb.c).
 * Everything the server sends is put on the page with textContent, never as
 * HTML, so a track title cannot inject script. */
'use strict';

const $ = id => document.getElementById(id);

/* ---------------------------------------------------------------- icons */
const ICONS = {
  play: '<path d="M8 5v14l11-7z"/>',
  pause: '<path d="M6 5h4v14H6zm8 0h4v14h-4z"/>',
  prev: '<path d="M6 6h2v12H6zm3.5 6 8.5 6V6z"/>',
  next: '<path d="M16 6h2v12h-2zM6 18l8.5-6L6 6z"/>',
  queue: '<path d="M3 6h13v2H3zm0 5h13v2H3zm0 5h8v2H3zm14-3v6l5-3z"/>',
  close: '<path d="M6.4 5 5 6.4 10.6 12 5 17.6 6.4 19 12 13.4 17.6 19 19 17.6 13.4 12 19 6.4 17.6 5 12 10.6z"/>',
  back: '<path d="M20 11H7.8l5.6-5.6L12 4l-8 8 8 8 1.4-1.4L7.8 13H20z"/>',
  down: '<path d="M7.4 8.6 12 13.2l4.6-4.6L18 10l-6 6-6-6z"/>',
  repeat: '<path d="M7 7h10v3l4-4-4-4v3H5v6h2zm10 10H7v-3l-4 4 4 4v-3h12v-6h-2z"/>',
  repeat1: '<path d="M7 7h10v3l4-4-4-4v3H5v6h2zm10 10H7v-3l-4 4 4 4v-3h12v-6h-2zm-4-2V9h-1l-2 1v1h1.5v4z"/>',
  add: '<path d="M19 13h-6v6h-2v-6H5v-2h6V5h2v6h6z"/>',
  up: '<path d="M1 21h4V9H1zm22-11a2 2 0 0 0-2-2h-6.3l.95-4.57.03-.32c0-.41-.17-.79-.44-1.06L14.2 1 7.6 7.6C7.2 8 7 8.5 7 9v10a2 2 0 0 0 2 2h9c.83 0 1.54-.5 1.84-1.22l3.02-7.05c.09-.23.14-.47.14-.73z"/>',
  down2: '<path d="M15 3H6c-.83 0-1.54.5-1.84 1.22l-3.02 7.05c-.09.23-.14.47-.14.73v2a2 2 0 0 0 2 2h6.31l-.95 4.57-.03.32c0 .41.17.79.44 1.06L9.83 23l6.59-6.59c.36-.36.58-.86.58-1.41V5a2 2 0 0 0-2-2zm4 0v12h4V3z"/>',
  swap: '<path d="M6.99 11 3 15l3.99 4v-3H14v-2H6.99zM21 9l-3.99-4v3H10v2h7.01v3z"/>',
  radio: '<path d="M3.24 6.15C2.51 6.43 2 7.17 2 8v12c0 1.1.89 2 2 2h16c1.11 0 2-.9 2-2V8c0-1.11-.89-2-2-2H8.3l8.26-3.34L15.88 1 3.24 6.15zM7 20c-1.66 0-3-1.34-3-3s1.34-3 3-3 3 1.34 3 3-1.34 3-3 3zm13-8h-2v-2h-2v2H4V8h16v4z"/>',
  info: '<path d="M11 7h2v2h-2zm0 4h2v6h-2zm1-9C6.48 2 2 6.48 2 12s4.48 10 10 10 10-4.48 10-10S17.52 2 12 2zm0 18c-4.41 0-8-3.59-8-8s3.59-8 8-8 8 3.59 8 8-3.59 8-8 8z"/>',
};
function icon(name) {
  const s = document.createElementNS('http://www.w3.org/2000/svg', 'svg');
  s.setAttribute('viewBox', '0 0 24 24');
  s.setAttribute('aria-hidden', 'true');
  s.innerHTML = ICONS[name];            // constant strings above, never server data
  return s;
}
function setIcon(btn, name) {
  if (btn.dataset.icon === name) return;
  btn.dataset.icon = name;
  btn.replaceChildren(icon(name));
}

/* ---------------------------------------------------------------- helpers */
function h(tag, props, ...kids) {
  const e = document.createElement(tag);
  for (const [k, v] of Object.entries(props || {})) {
    if (k === 'class') e.className = v;
    else if (k.startsWith('on')) e.addEventListener(k.slice(2), v);
    else if (v === true) e.setAttribute(k, '');
    else if (v !== false && v != null) e.setAttribute(k, v);
  }
  for (const k of kids.flat()) if (k != null && k !== false) e.append(k);
  return e;
}
function fmt(sec) {
  if (!isFinite(sec) || sec < 0) sec = 0;
  sec = Math.floor(sec);
  const m = Math.floor(sec / 60), s = sec % 60;
  return Math.floor(m / 60) ? `${Math.floor(m / 60)}:${String(m % 60).padStart(2, '0')}:${String(s).padStart(2, '0')}`
                            : `${m}:${String(s).padStart(2, '0')}`;
}
let toastTimer;
function toast(msg) {
  const t = $('toast');
  t.textContent = msg;
  t.hidden = false;
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => { t.hidden = true; }, 3500);
}
/* ---- sign in: the server answers 401 until the password was given once; it
 * then sets a cookie that the browser sends with every request (audio too). */
let loginWait = null;
function signIn() {
  if (loginWait) return loginWait;
  loginWait = new Promise(resolve => {
    const box = $('login'), form = $('login-form'), pw = $('login-password'), msg = $('login-msg');
    box.hidden = false;
    msg.textContent = '';
    setTimeout(() => pw.focus(), 50);
    form.onsubmit = async e => {
      e.preventDefault();
      const bytes = new TextEncoder().encode('ljt:' + pw.value);   /* user name is ignored; UTF-8 like the server expects */
      const basic = btoa(Array.from(bytes, c => String.fromCharCode(c)).join(''));
      $('login-go').disabled = true;
      try {
        const r = await fetch('api/login', { credentials: 'same-origin', headers: { Authorization: `Basic ${basic}` } });
        if (r.ok) { pw.value = ''; box.hidden = true; loginWait = null; onSignedIn(); resolve(); return; }
        msg.textContent = r.status === 401 ? 'Wrong password.' : `The server answered ${r.status}.`;
      } catch (err) { msg.textContent = 'Cannot reach the server.'; }
      $('login-go').disabled = false;
      pw.select();
    };
  });
  return loginWait;
}
/* A track restored from the last visit may have failed to load before the
 * sign-in: load it again, paused, at the saved position. */
function onSignedIn() {
  if (!current() || !active().error) return;
  let t = 0;
  try { t = Number(JSON.parse(localStorage.getItem('ljt.queue')).t) || 0; } catch (e) { /* none */ }
  load(player.index, false, t);
}
async function fetchJson(path) {
  let r = await fetch(path, { credentials: 'same-origin' });
  if (r.status === 401) {
    await signIn();
    r = await fetch(path, { credentials: 'same-origin' });
  }
  if (!r.ok) throw new Error(`The server answered ${r.status}.`);
  const data = await r.json();
  if (data.error) throw new Error(data.error);
  return data;
}
async function api(path) { return (await fetchJson(path)).items; }
/* the two requests that change something: playlists. The header keeps other sites from sending them. */
async function post(path) {
  const go = () => fetch(path, { method: 'POST', credentials: 'same-origin', headers: { 'X-Requested-With': 'ljt' } });
  let r = await go();
  if (r.status === 401) { await signIn(); r = await go(); }
  if (r.status === 403) {
    caps.playlists = false;
    throw new Error('Changing playlists and stations is switched off in the LJT-Classical preferences.');
  }
  if (!r.ok) throw new Error(`The server answered ${r.status}.`);
  return r.json();
}
/* what the server allows (the owner can switch playlist changes off in Preferences) */
const caps = { playlists: false };
async function refreshCaps() {
  try { caps.playlists = !!(await fetchJson('api/ping')).playlists; } catch (e) { /* keep what we knew */ }
}
async function createPlaylist(name) {
  const r = await post(`api/playlists/new?name=${encodeURIComponent(name)}`);
  delete cache.playlists;
  return r.id;
}
async function appendToPlaylist(id, tracks) {
  const ids = tracks.map(t => t.id);
  for (let i = 0; i < ids.length; i += 400)          /* in batches: a request is limited to a few KB */
    await post(`api/playlists/${id}/append?tracks=${ids.slice(i, i + 400).join(',')}`);
  delete cache.playlists;
}
async function apiFull(path) { return fetchJson(path); }   /* the whole answer (items, total) */

const CATEGORIES = ['Symphonies', 'Concertos', 'Chamber music', 'Sonatas', 'Piano & solo pieces',
                    'Variations', 'Orchestral', 'Vocal', 'Sacred & choral', 'Opera & ballet'];
/* same tabs and order as the desktop app */
const KINDS = [['radio', 'Radio'], ['composers', 'Composers'], ['genres', 'Genres'], ['albums', 'Albums'], ['artists', 'Artists'],
               ['conductors', 'Conductors'], ['ensembles', 'Ensembles'], ['tracks', 'Tracks'], ['playlists', 'Playlists']];
const keyOf = i => i.displayName || i.name || i.title || '';

const cache = {};
async function list(kind) {
  if (!cache[kind]) {
    const items = await api(`api/${kind}`);
    items.sort((a, b) => keyOf(a).localeCompare(keyOf(b)));
    cache[kind] = items;
  }
  return cache[kind];
}

/* ---------------------------------------------------------------- radio
 * A radio session plays one "piece" (a work, from its first movement to its last,
 * or a single track) after another, each chosen by the server. The queue holds
 * the movements of the playing piece and, from the moment its last movement starts,
 * the next piece. Each queue entry carries `rp`, the number of its piece in
 * radio.pieces. What the listener does is reported to the server, which keeps a
 * score for each piece and records so it plays what is liked. */
const radio = { on: false, station: 0, name: '', seq: 0, pieces: {}, fetching: null, voted: null };

async function radioGet(path) {
  const d = await fetchJson(path);
  if (!d.tracks || !d.tracks.length) throw new Error('Nothing in this station can be played.');
  d.tracks = d.tracks.filter(t => t.playable !== false);
  if (!d.tracks.length) throw new Error('Nothing in this station can be played in a browser.');
  return d;
}
/* tells the server what happened to a piece; a failure only means a missed note */
async function radioEvent(piece, action, percent) {
  if (!piece) return;
  const url = `api/radio/event?media=${piece.first}&work=${piece.work}&station=${piece.station}` +
              `&action=${action}&percent=${Math.max(0, Math.min(100, Math.round(percent)))}`;
  try {
    const go = () => fetch(url, { method: 'POST', credentials: 'same-origin', headers: { 'X-Requested-With': 'ljt' } });
    let r = await go();
    if (r.status === 401) { await signIn(); r = await go(); }
  } catch (e) { /* offline: not important */ }
}
const radioPiece = t => (t && t.rp != null) ? radio.pieces[t.rp] : null;
/* turns a pick into queue entries of a new piece */
function radioEntries(pick, station) {
  const rp = ++radio.seq;
  radio.pieces[rp] = { work: pick.work, first: pick.tracks[0].id, station, title: pick.title,
                       total: pick.tracks.reduce((n, t) => n + (t.duration || 0), 0), last: pick.tracks.length - 1 };
  const art = pick.tracks[0];
  return pick.tracks.map((t, i) => ({ ...slim({ ...t, sub: t.artist || t.composer || '' }), rp, n: i,
                                      title: t.movementName || t.title, piece: pick.title, art: art.id }));
}
/* the share (0-100) of the playing piece that was heard */
function radioPercent() {
  const t = current(), pc = radioPiece(t);
  if (!pc) return 0;
  let done = 0;
  for (let i = player.index - 1; i >= 0 && player.queue[i].rp === t.rp; i--) done += player.queue[i].duration || 0;
  done += (active().currentTime || 0) * 1000;
  return pc.total ? Math.min(100, done / pc.total * 100) : (t.n / (pc.last + 1)) * 100;
}
function radioNextStart() {                    // queue index where the next piece begins, or -1
  const t = current();
  if (!radio.on || !t || t.rp == null) return -1;
  for (let i = player.index + 1; i < player.queue.length; i++)
    if (player.queue[i].rp !== t.rp) return i;
  return -1;
}
/* asks for the next piece and queues it behind the current one */
function radioFetchNext() {
  if (radio.fetching) return radio.fetching;
  const t = current(), pc = radioPiece(t);
  if (!pc) return Promise.resolve(false);
  const station = radio.station;
  radio.fetching = radioGet(`api/radio/next?station=${station}&work=${pc.work}&media=${pc.first}`)
    .then(pick => {
      if (!radio.on || radio.station !== station) return false;
      player.queue.push(...radioEntries(pick, station));
      preloadNext(); render(); save();
      return true;
    })
    .catch(e => { toast(e.message); return false; })
    .finally(() => { radio.fetching = null; });
  return radio.fetching;
}
/* called when a track becomes the playing one: the last movement of a piece is the
 * moment to fetch what follows, so that it is ready when the movement ends */
function radioTrackStarted() {
  const t = current();
  if (radio.on && t && t.rp != null && t.n === radio.pieces[t.rp].last && radioNextStart() < 0) radioFetchNext();
}
async function startRadio(station, name) {
  try {
    const pick = await radioGet(`api/radio/next?station=${station}`);
    radio.on = true; radio.station = station; radio.name = name; radio.pieces = {}; radio.fetching = null;
    player.queue = radioEntries(pick, station);
    player.failures = 0;
    load(0, true);
  } catch (e) { toast(e.message); }
}
/* leaves the playing piece: `action` says why (skipped / down / another is handled apart) */
async function radioMoveOn(action) {
  const t = current(), pc = radioPiece(t);
  if (!pc) return next(false);
  const heard = radioPercent();
  if (action) radioEvent(pc, action, heard);
  let n = radioNextStart();
  if (n < 0) {
    active().pause();
    if (!(await radioFetchNext())) return;
    n = radioNextStart();
    if (n < 0) return;
  }
  load(n, true);
}
async function radioThumb(up) {
  const t = current(), pc = radioPiece(t);
  if (!pc || !radio.on) return;
  if (up) {
    if (radio.voted === t.rp) return;
    radio.voted = t.rp;
    radioEvent(pc, 'up', radioPercent());
    toast('Liked. You will hear more like this.');
    render();
  } else {
    toast('Noted. Moving on.');
    radioMoveOn('down');
  }
}
async function radioAnother() {
  const t = current(), pc = radioPiece(t);
  if (!pc || !radio.on) return;
  if (!pc.work) { toast('This one has no other recording.'); return; }
  try {
    const pick = await radioGet(`api/radio/another?work=${pc.work}&media=${t.id}`);
    radioEvent(pc, 'another', radioPercent());
    /* replace the playing piece (and nothing after it is dropped) */
    const first = player.queue.findIndex(x => x.rp === t.rp);
    let last = first;
    while (last + 1 < player.queue.length && player.queue[last + 1].rp === t.rp) last++;
    player.queue.splice(first, last - first + 1, ...radioEntries(pick, radio.station));
    load(first, true);
    toast('Another recording');
  } catch (e) { toast(e.message.startsWith('Nothing') ? 'No other recording of this one.' : e.message); }
}

/* "Why this piece?": what the server knows about the piece that is playing */
const WHY_TIME = ['', 'at night', 'in the morning', 'in the afternoon', 'in the evening'];
const WHY_SEASON = ['', 'in winter', 'in spring', 'in summer', 'in autumn'];
const WHY_WEATHER = ['', 'when it is clear', 'when it is cloudy', 'when it is foggy', 'when it rains', 'when it snows', 'in a storm'];
const WHY_WARMTH = ['', 'when it is freezing', 'when it is cold', 'when it is mild', 'when it is warm', 'when it is hot'];
const WHY_DAYLIGHT = ['', 'at night', 'at dawn', 'in daylight', 'at dusk'];
const WHY_CHURCH = ['', 'in Advent', 'at Christmas', 'in Lent', 'in Holy Week', 'in Eastertide'];
const WHY_HOLIDAY = ['', "on New Year's Day", 'on Martin Luther King Jr. Day', "on Presidents' Day", 'on Memorial Day',
  'on Juneteenth', 'on Independence Day', 'on Labor Day', 'on Columbus Day', 'on Veterans, Remembrance or Armistice Day',
  'on Thanksgiving', 'on Christmas Day', 'on Canada Day', 'on Canadian Thanksgiving', 'on Victoria Day', 'on Good Friday',
  'on Easter Monday', 'on Boxing Day', 'on the early May bank holiday', 'on the spring bank holiday',
  'on the summer bank holiday', 'on May Day', 'on Ascension Day', 'on Whit Monday', 'on German Unity Day',
  'on Bastille Day', 'on the Assumption', "on All Saints' Day", 'on Australia Day', 'on Anzac Day', "on the King's Birthday"];
const WHY_MOOD = ['', 'when you are in a calm mood', 'when you are in a cheerful mood', 'when you are in a wistful mood',
                  'when you are in a dramatic mood', 'when you are in an energetic mood', 'when you want to focus'];
function whyCircumstance(f) {
  switch (f.kind) {
    case 0: return WHY_TIME[f.value] || '';
    case 1: return f.value === 2 ? 'at the weekend' : 'on a weekday';
    case 2: return WHY_SEASON[f.value] || '';
    case 3: return WHY_WEATHER[f.value] || '';
    case 4: return WHY_WARMTH[f.value] || '';
    case 6: return WHY_MOOD[f.value] || '';
    case 7: return WHY_DAYLIGHT[f.value] || '';
    case 8: return WHY_CHURCH[f.value] || '';
    case 9: return WHY_HOLIDAY[f.value] || '';
    default: return f.value === 2 ? 'on the phone or in the browser' : 'on the computer';
  }
}
const WHY_ACTIONS = { 1: 'played to the end', 2: 'skipped', 3: 'liked', 4: 'not for me', 5: 'another recording asked for', 6: 'rated by hand' };
const times = m => '\u00D7' + (m / 1000).toFixed(2);
const whenText = sec => new Date(sec * 1000).toLocaleString([], { dateStyle: 'medium', timeStyle: 'short' });

function whyView(d, media) {
  if (!d.found) return [h('p', {}, 'The library knows nothing about this piece yet.')];
  const out = [];
  out.push(h('p', {}, h('b', {}, d.title)));
  const who = [d.composer, d.genre].filter(Boolean).join(' \u00B7 ');
  if (who) out.push(h('p', { class: 'who' }, who));

  out.push(h('h3', {}, 'The score'));
  const stars = (d.stars / 1000).toFixed(1);
  let why = `This recording stands at ${stars} of 5 stars. `;
  if (d.rated > 0) why += `You rated it ${d.rated} star${d.rated === 1 ? '' : 's'} by hand; what you do with it moves the score from there.`;
  else if (d.never) why += 'It has not been played yet, so it gets a boost to be tried.';
  else why += 'It moves up when you finish or like it and down when you skip it or say it is not for you.';
  if (d.recordings > 1) why += ` The work has ${d.recordings} recordings; the radio counts the average of their scores.`;
  out.push(h('p', {}, why));
  const avg = Math.max(d.averageWeight, 1);
  out.push(h('p', {}, `On the score alone, the piece is worth ${times(d.scoreWeight * 1000 / avg)} as much as an average piece of the library.`));

  out.push(h('h3', {}, 'The circumstances now'));
  if (!d.factors.length) {
    out.push(h('p', {}, 'They make no difference yet: there is not enough history about this composer or genre, or the circumstances are switched off in Preferences > Radio.'));
  } else {
    const ul = h('ul', {});
    for (const f of d.factors) {
      const name = whyCircumstance(f);
      const ev = [];
      if (f.composerPlays) ev.push(`${f.composerEnjoyed} of ${f.composerPlays} plays of this composer's pieces were enjoyed`);
      if (f.genrePlays) ev.push(`${f.genreEnjoyed} of ${f.genrePlays} plays in this genre were enjoyed`);
      ul.append(h('li', {}, name.charAt(0).toUpperCase() + name.slice(1) + ': ', h('b', {}, times(f.multiplier)),
        ev.length ? h('div', { class: 'sub' }, ev.join('; ')) : null));
    }
    out.push(ul);
    out.push(h('p', {}, 'Together (never more than double or half): ', h('b', {}, times(d.context))));
  }

  if (d.momentumEvents > 0 && Math.abs(d.momentum - 1000) >= 5) {
    out.push(h('h3', {}, 'This sitting'));
    out.push(h('p', {}, `What the last ${d.momentumEvents} pieces did: `, h('b', {}, times(d.momentum))));
  }

  out.push(h('h3', {}, 'So'));
  out.push(h('p', {}, 'Right now this piece is about ', h('b', {}, times(d.scoreWeight * d.context * (d.momentum || 1000) / (avg * 1000))),
    ' as likely to be chosen as an average piece.'));

  out.push(h('h3', {}, 'History'));
  let hist = `Played to the end ${d.finished}, skipped ${d.skipped}, liked ${d.up}, not for me ${d.down}.`;
  if (d.last > 0) hist += ` Last played ${whenText(d.last)}.`;
  out.push(h('p', {}, hist));
  if (d.recent.length) {
    const ul = h('ul', {});
    for (const e of d.recent) {
      let line = `${whenText(e.time)}: ${WHY_ACTIONS[e.action] || ''}`;
      if (e.action === 2 || e.action === 3 || e.action === 4) line += ` (${Math.round(e.fraction / 10)}% heard)`;
      else if (e.action === 6) line += ` (${Math.round(e.fraction * 5 / 1000)} stars)`;
      ul.append(h('li', {}, line));
    }
    out.push(ul);
  }

  const sel = h('select', { 'aria-label': 'Your rating of this recording' },
    h('option', { value: '0' }, 'None (let the radio decide)'),
    ...[1, 2, 3, 4, 5].map(n => h('option', { value: String(n) }, `${n} star${n === 1 ? '' : 's'}`)));
  sel.value = String(d.rated);
  out.push(h('div', { class: 'rate' }, h('span', {}, 'Your rating:'), sel,
    h('button', { class: 'text', onclick: async () => {
      try {
        const r = await fetch(`api/radio/rate?media=${media}&stars=${sel.value}`,
          { method: 'POST', credentials: 'same-origin', headers: { 'X-Requested-With': 'ljt' } });
        if (!r.ok) throw new Error();
        toast('Rating saved');
        radioWhy();
      } catch (e) { toast('The rating could not be saved.'); }
    } }, 'Save')));
  return out;
}
async function radioWhy() {
  const t = current(), pc = radioPiece(t);
  if (!pc || !radio.on) return;
  $('why-sheet').hidden = false;
  const body = $('why-body');
  if (!body.firstChild) body.replaceChildren(h('p', {}, 'Looking it up...'));
  try {
    const d = await fetchJson(`api/radio/why?work=${pc.work}&media=${t.id}`);
    body.replaceChildren(...whyView(d, t.id));
  } catch (e) { body.replaceChildren(h('p', {}, e.message)); }
}

/* ---------------------------------------------------------------- player */
const player = {
  queue: [],            // {id, title, sub, duration, mime}
  index: -1,
  repeat: 'off',        // off | all | one
  els: [new Audio(), new Audio()],
  cur: 0,
  failures: 0,
  pendingSeek: 0,
};
player.els.forEach(a => { a.preload = 'auto'; });
const active = () => player.els[player.cur];
const spare = () => player.els[1 - player.cur];
const trackUrl = t => `media/${t.id}`;
/* tracks without a cover show the application icon instead of a broken image */
const noArt = new Set();
const artUrl = (t, small) => noArt.has(t.id) ? (small ? 'icon-128.png' : 'icon-256.png')
                                             : `art/${t.id}${small ? '?size=small' : ''}`;
const current = () => player.queue[player.index];

function save() {
  try {
    localStorage.setItem('ljt.queue', JSON.stringify({ q: player.queue, i: player.index, r: player.repeat,
                                                      t: active().currentTime || 0 }));
  } catch (e) { /* storage full or blocked: not important */ }
}

function playTracks(tracks, start = 0) {
  tracks = tracks.filter(t => t.playable !== false);
  if (!tracks.length) { toast('Nothing here can be played in a browser.'); return; }
  radio.on = false;
  player.queue = tracks.map(slim);
  player.failures = 0;
  load(Math.min(start, tracks.length - 1), true);
}
function enqueue(tracks) {
  tracks = tracks.filter(t => t.playable !== false);
  if (!tracks.length) { toast('Nothing here can be played in a browser.'); return; }
  const wasEmpty = player.index < 0;
  player.queue.push(...tracks.map(slim));
  toast(`Added ${tracks.length} track${tracks.length > 1 ? 's' : ''} to the queue`);
  if (wasEmpty) load(0, true); else { preloadNext(); render(); save(); }
}
function slim(t) { return { id: t.id, title: t.movementName || t.title, sub: t.sub || '', composer: t.composer || '', duration: t.duration, mime: t.mime }; }

function load(i, autoplay, seekTo = 0) {
  if (i < 0 || i >= player.queue.length) return;
  player.index = i;
  const a = active();
  aheadReset();
  a.src = trackUrl(current());
  releaseBlob();
  player.pendingSeek = seekTo;
  if (autoplay) a.play().catch(e => playFailed(e));
  render();
  save();
  radioTrackStarted();
}
function playFailed(e) {
  if (e && e.name === 'AbortError') return;
  toast(e && e.name === 'NotAllowedError' ? 'Tap play to start.' : `Cannot play “${(current() || {}).title || ''}”.`);
}
function nextIndex() {
  if (player.repeat === 'one') return player.index;
  if (player.index + 1 < player.queue.length) return player.index + 1;
  return player.repeat === 'all' && player.queue.length ? 0 : -1;
}
/* The next track is downloaded whole into memory while the current one plays, so that
 * a weak connection cannot make the change between tracks stumble (a browser only
 * buffers a few seconds ahead, and does not let the page choose how much). It starts
 * once the current track is buffered to its end, or half played, so the two downloads
 * do not compete. If the download fails the track is streamed as usual. */
let ahead = { id: null, track: null, started: false, ready: false, blob: null, ctrl: null };
let blobInUse = null;                 // object URL of the track now playing, if it came from memory
function releaseBlob() { if (blobInUse) { URL.revokeObjectURL(blobInUse); blobInUse = null; } }
function aheadReset() {
  if (ahead.ctrl) ahead.ctrl.abort();
  if (ahead.blob) URL.revokeObjectURL(ahead.blob);
  ahead = { id: null, track: null, started: false, ready: false, blob: null, ctrl: null };
  spare().removeAttribute('src');
}
function maybePrefetch() {
  if (ahead.id == null || ahead.started) return;
  const a = active(), d = a.duration, b = a.buffered;
  if (!(d > 0)) return;
  const buffered = b.length > 0 && b.end(b.length - 1) >= d - 2;
  if (!buffered && a.currentTime < d / 2) return;
  ahead.started = true;
  const id = ahead.id, t = ahead.track, ctrl = new AbortController();
  ahead.ctrl = ctrl;
  fetch(trackUrl(t), { credentials: 'same-origin', signal: ctrl.signal })
    .then(r => { if (!r.ok) throw new Error(String(r.status)); return r.blob(); })
    .then(blob => {
      if (ahead.id !== id) return;
      ahead.blob = URL.createObjectURL(blob);
      ahead.ready = true;
      spare().src = ahead.blob; spare().load();
    })
    .catch(e => {
      if (e && e.name === 'AbortError') return;
      if (ahead.id !== id) return;
      ahead.ready = true;
      spare().src = trackUrl(t); spare().load();
    });
}
function preloadNext() {
  const n = nextIndex();
  if (n < 0 || n === player.index) { aheadReset(); return; }
  const t = player.queue[n];
  if (ahead.id !== t.id) {
    aheadReset();
    ahead.id = t.id; ahead.track = t;
  }
  maybePrefetch();
}
function next(auto) {
  if (radio.on && current() && current().rp != null) {
    /* a radio session goes from piece to piece: Next skips the rest of this one */
    const t = current(), n = player.index + 1;
    if (!auto) { radioMoveOn('skipped'); return; }
    if (n < player.queue.length && player.queue[n].rp === t.rp) { /* next movement: normal path below */ }
    else {
      radioEvent(radioPiece(t), 'finished', 100);
      if (n >= player.queue.length) { radioMoveOn(null); return; }
    }
  }
  const n = nextIndex();
  if (n < 0) {                          // end of queue
    active().pause();
    if (auto) { active().currentTime = 0; }
    render();
    return;
  }
  if (auto && n !== player.index && ahead.ready && ahead.id === player.queue[n].id) {
    /* the next track is already buffered: swap, for a short gap */
    active().pause();
    active().removeAttribute('src');
    releaseBlob();
    blobInUse = ahead.blob;
    ahead = { id: null, track: null, started: false, ready: false, blob: null, ctrl: null };
    player.cur = 1 - player.cur;
    player.index = n;
    player.pendingSeek = 0;
    active().currentTime = 0;
    active().play().catch(playFailed);
    render(); save();
    preloadNext();
    radioTrackStarted();
    return;
  }
  load(n, true);
}
function prev() {
  /* the radio does not go back to an earlier piece */
  const back = player.queue[player.index - 1];
  if (active().currentTime > 3 || player.index <= 0 ||
      (radio.on && back && current() && back.rp !== current().rp)) { active().currentTime = 0; return; }
  load(player.index - 1, !active().paused);
}
function toggle() {
  const a = active();
  if (player.index < 0) return;
  if (a.paused) a.play().catch(playFailed); else a.pause();
}
function removeAt(i) {
  player.queue.splice(i, 1);
  if (!player.queue.length) { clearQueue(); return; }
  if (i < player.index) player.index--;
  else if (i === player.index) { load(Math.min(i, player.queue.length - 1), !active().paused); return; }
  preloadNext(); render(); save();
}
function clearQueue() {
  radio.on = false;
  player.els.forEach(a => { a.pause(); a.removeAttribute('src'); });
  aheadReset(); releaseBlob();
  player.queue = []; player.index = -1;
  render(); save();
}

player.els.forEach((a, n) => {
  const mine = () => n === player.cur;
  a.addEventListener('ended', () => { if (mine()) next(true); });
  a.addEventListener('playing', () => { if (mine()) { player.failures = 0; preloadNext(); render(); } });
  a.addEventListener('pause', () => { if (mine()) render(); });
  a.addEventListener('timeupdate', () => { if (mine()) { tick(); maybePrefetch(); } });
  a.addEventListener('progress', () => { if (mine()) maybePrefetch(); });
  a.addEventListener('durationchange', () => { if (mine()) tick(); });
  a.addEventListener('loadedmetadata', () => {
    if (mine() && player.pendingSeek) { a.currentTime = player.pendingSeek; player.pendingSeek = 0; }
  });
  a.addEventListener('error', () => {
    if (!mine() || !a.getAttribute('src')) return;
    toast(`Cannot play “${(current() || {}).title || ''}”.`);
    if (++player.failures < player.queue.length) setTimeout(() => next(true), 400);
  });
});

/* iOS Safari only lets an audio element play if it was started by a tap, and
 * the second element would start by itself when a track ends. Give it that
 * permission with a silent clip on the first tap. */
const SILENCE = 'data:audio/wav;base64,UklGRiQAAABXQVZFZm10IBAAAAABAAEARKwAAIhYAQACABAAZGF0YQAAAAA=';
function unlockAudio() {
  const s = spare();
  if (s.getAttribute('src')) return;
  s.src = SILENCE;
  s.play().then(() => s.pause()).catch(() => {}).finally(() => { if (s.src === SILENCE) s.removeAttribute('src'); });
}
for (const ev of ['click', 'touchend'])
  document.addEventListener(ev, unlockAudio, { once: true, capture: true });

/* ---------------------------------------------------------------- player UI */
let lastSave = 0;
function tick() {
  const a = active(), t = current();
  if (!t) return;
  const dur = isFinite(a.duration) && a.duration > 0 ? a.duration : (t.duration || 0) / 1000;
  const pos = a.currentTime || 0;
  $('t-cur').textContent = fmt(pos);
  $('t-dur').textContent = fmt(dur);
  if (document.activeElement !== $('seek')) $('seek').value = dur ? Math.round(pos / dur * 1000) : 0;
  $('mini-progress').firstElementChild.style.width = dur ? `${pos / dur * 100}%` : '0';
  if ('mediaSession' in navigator && dur) {
    try { navigator.mediaSession.setPositionState({ duration: dur, position: Math.min(pos, dur), playbackRate: a.playbackRate }); }
    catch (e) { /* not supported */ }
  }
  if (Date.now() - lastSave > 5000) { lastSave = Date.now(); save(); }
}

function render() {
  let t = current();
  const a = active();
  const playing = t && !a.paused;
  $('mini').hidden = !t;
  document.body.classList.toggle('has-mini', !!t);
  if (t) document.documentElement.style.setProperty('--mini-h', `${$('mini').offsetHeight}px`);
  $('view').style.paddingBottom = t ? '' : '24px';
  setIcon($('mini-play'), playing ? 'pause' : 'play');
  setIcon($('play'), playing ? 'pause' : 'play');
  $('mini-play').setAttribute('aria-label', playing ? 'Pause' : 'Play');
  $('play').setAttribute('aria-label', playing ? 'Pause' : 'Play');
  setIcon($('repeat'), player.repeat === 'one' ? 'repeat1' : 'repeat');
  $('repeat').classList.toggle('on', player.repeat !== 'off');
  $('repeat').setAttribute('aria-label', `Repeat: ${player.repeat}`);
  setIcon($('mini-repeat'), player.repeat === 'one' ? 'repeat1' : 'repeat');
  $('mini-repeat').classList.toggle('on', player.repeat !== 'off');
  $('mini-repeat').setAttribute('aria-label', `Repeat: ${player.repeat}`);
  const inRadio = !!(t && radio.on && t.rp != null);
  $('radio-row').hidden = !inRadio;
  $('radio-line').hidden = !inRadio;
  if (inRadio) {
    const pc = radio.pieces[t.rp];
    $('radio-line').textContent = `Radio · ${radio.name}`;
    $('thumb-up').classList.toggle('on', radio.voted === t.rp);
    t = { ...t, title: t.piece || t.title, sub: [t.sub, pc && pc.last > 0 ? `${t.title} (${t.n + 1} of ${pc.last + 1})` : ''].filter(Boolean).join(' · ') };
  }
  if (t) {
    $('mini-title').textContent = t.title;
    $('mini-sub').textContent = t.sub;
    $('player-title').textContent = t.title;
    $('player-sub').textContent = t.sub;
    for (const id of ['mini-art', 'player-art']) {
      const src = artUrl(t, id === 'mini-art');
      if (!$(id).src.endsWith(src)) $(id).src = src;
    }
    document.title = `${t.title} · LJT-Classical`;
    mediaSession(t);
    tick();
  } else {
    document.title = 'LJT-Classical';
  }
  renderQueue();
  document.querySelectorAll('[data-track]').forEach(r =>
    r.classList.toggle('current', !!t && Number(r.dataset.track) === t.id));
  /* the hover text of the icon buttons is their label (desktop) */
  document.querySelectorAll('button.icon[aria-label]').forEach(b => { b.title = b.getAttribute('aria-label'); });
}

/* Touch screens have no hover: holding a button for half a second shows its
 * label instead (and does not press it). */
(() => {
  let timer = null, shown = false;
  const stop = () => { clearTimeout(timer); timer = null; };
  document.addEventListener('touchstart', e => {
    const b = e.target.closest && e.target.closest('button.icon[aria-label]');
    shown = false;
    if (!b) return;
    timer = setTimeout(() => { shown = true; toast(b.getAttribute('aria-label')); }, 500);
  }, { passive: true });
  for (const ev of ['touchmove', 'touchend', 'touchcancel']) document.addEventListener(ev, stop, { passive: true });
  document.addEventListener('click', e => {
    if (shown) { e.preventDefault(); e.stopPropagation(); shown = false; }
  }, true);
  document.addEventListener('contextmenu', e => {
    if (e.target.closest && e.target.closest('button.icon')) e.preventDefault();
  });
})();

/* ---- context menu: right-click, or press and hold on a touch screen, on a row
 * or cover that stands for some tracks. Same two actions as the desktop menu. */
function tracksFrom(path, sub, keepSub) {
  return async () => (await api(path)).map(t => ({ ...t, sub: keepSub ? sub : (t.artist || t.composer || sub) }));
}
/* a composer: every work, then the tracks that belong to no work */
function composerTracks(id, name) {
  return async () => {
    const works = await api(`api/composers/${id}/works`);
    const parts = await Promise.all([...works.map(w => api(`api/works/${w.id}/tracks`)), api(`api/composers/${id}/tracks`)]);
    return parts.flat().map(t => ({ ...t, sub: t.artist || name }));
  };
}
(() => {
  let box = null, timer = null, touching = false, swallow = false, sx = 0, sy = 0, touchEnd = null, openedAt = 0;
  const body = document.body;
  const close = () => { if (box) { box.remove(); box = null; } body.classList.remove('ctx-open'); };
  const owner = e => {
    const t = e.target;
    if (!t.closest || t.closest('button.icon')) return null;
    const el = t.closest('.row, .card, .section');
    return el && el._menu ? el : null;
  };
  /* the same menu, now listing the playlists (and a field to make a new one) */
  async function pickPlaylist(menu, get) {
    let lists;
    try { delete cache.playlists; lists = await list('playlists'); } catch (err) { close(); toast(err.message); return; }
    const add = async (id, name) => {
      close();
      try {
        const tracks = await get();
        if (!tracks.length) { toast('Nothing to add.'); return; }
        await appendToPlaylist(id, tracks);
        toast(`Added ${tracks.length} track${tracks.length > 1 ? 's' : ''} to \u201c${name}\u201d`);
      } catch (err) { toast(err.message); }
    };
    const input = h('input', { type: 'text', maxlength: '200', placeholder: 'New playlist', 'aria-label': 'Name of a new playlist' });
    const form = h('form', { class: 'ctx-new', onsubmit: async e => {
      e.preventDefault();
      const name = input.value.trim();
      if (!name) return;
      try { const id = await createPlaylist(name); await add(id, name); } catch (err) { close(); toast(err.message); }
    } }, input, h('button', { type: 'submit' }, 'Create'));
    menu.replaceChildren(
      h('div', { class: 'ctx-title', 'data-title': 'Add to playlist' }),
      ...lists.map(p => h('button', { role: 'menuitem', onclick: () => add(p.id, p.name) }, p.name)),
      form);
    menu.classList.add('picker');
    if (menu.style.left) {                     /* the popup got bigger: keep it on screen */
      menu.style.left = `${Math.max(8, Math.min(parseFloat(menu.style.left), innerWidth - menu.offsetWidth - 8))}px`;
      menu.style.top = `${Math.max(8, Math.min(parseFloat(menu.style.top), innerHeight - menu.offsetHeight - 8))}px`;
    }
  }
  function open(el, x, y) {
    close();
    const { title, get } = el._menu;
    const run = fn => async () => {
      close();
      try { fn(await get()); } catch (err) { toast(err.message); }
    };
    const menu = h('div', { class: 'ctx', role: 'menu', onclick: e => e.stopPropagation() },
      h('div', { class: 'ctx-title', 'data-title': title }),
      h('button', { role: 'menuitem', onclick: run(playTracks) }, 'Play'),
      h('button', { role: 'menuitem', onclick: run(enqueue) }, 'Add to queue'),
      caps.playlists ? h('button', { role: 'menuitem', onclick: () => pickPlaylist(menu, get) }, 'Add to playlist\u2026') : null);
    refreshCaps();                              /* the owner may change the setting: know it for the next time */
    /* A phone sends its own "contextmenu" at about the time our hold timer fires, and by then
     * this backdrop is under the finger: only a right-click made well after opening closes it. */
    box = h('div', { class: 'ctx-backdrop', onclick: close, oncontextmenu: e => {
      e.preventDefault();
      if (!touching && Date.now() - openedAt > 600) close();
    } }, menu);
    openedAt = Date.now();
    body.classList.add('ctx-open');
    document.body.append(box);
    if (!matchMedia('(pointer: coarse)').matches) {          /* a popup at the pointer; touch gets a sheet */
      menu.style.left = `${Math.max(8, Math.min(x, innerWidth - menu.offsetWidth - 8))}px`;
      menu.style.top = `${Math.max(8, Math.min(y, innerHeight - menu.offsetHeight - 8))}px`;
    }
    const sel = getSelection(); if (sel) sel.removeAllRanges();
    const first = menu.querySelector('button');
    if (first) first.focus({ preventScroll: true });
  }
  document.addEventListener('contextmenu', e => {
    const el = owner(e);
    if (!el) return;
    e.preventDefault();
    if (box) return;
    clearTimeout(timer); timer = null;
    if (touching) swallow = true;              /* the finger is still down: its release must not click */
    let x = e.clientX, y = e.clientY;
    if (!x && !y) { const r = el.getBoundingClientRect(); x = r.left + 24; y = r.bottom; }   /* the keyboard menu key */
    open(el, x, y);
  });
  document.addEventListener('touchstart', e => {
    touching = true; clearTimeout(touchEnd);
    const el = e.touches.length === 1 ? owner(e) : null;
    if (!el) return;
    sx = e.touches[0].clientX; sy = e.touches[0].clientY;
    body.classList.add('ctx-open');            /* no text selection while the finger is held down */
    timer = setTimeout(() => { timer = null; swallow = true; open(el, sx, sy); }, 500);
  }, { passive: true });
  document.addEventListener('touchmove', e => {
    const t = e.touches[0];
    if (timer && Math.hypot(t.clientX - sx, t.clientY - sy) > 10) { clearTimeout(timer); timer = null; body.classList.remove('ctx-open'); }
  }, { passive: true });
  for (const ev of ['touchend', 'touchcancel']) document.addEventListener(ev, () => {
    clearTimeout(timer); timer = null;
    if (!box) body.classList.remove('ctx-open');
    touchEnd = setTimeout(() => { touching = false; swallow = false; }, 400);
  }, { passive: true });
  document.addEventListener('click', e => {
    if (swallow) { e.preventDefault(); e.stopPropagation(); }
  }, true);
  /* the long press would also select the word under the finger */
  document.addEventListener('selectstart', e => {
    const t = e.target.nodeType === 1 ? e.target : e.target.parentElement;
    if (t && t.closest && t.closest('input')) return;
    if (box || (touching && t && t.closest && t.closest('.row, .card, .section, .ctx-backdrop'))) e.preventDefault();
  });
  document.addEventListener('selectionchange', () => {
    if (document.activeElement && document.activeElement.tagName === 'INPUT') return;
    if (box || body.classList.contains('ctx-open')) { const sel = getSelection(); if (sel && !sel.isCollapsed) sel.removeAllRanges(); }
  });
  document.addEventListener('keydown', e => { if (e.key === 'Escape') close(); });
  addEventListener('hashchange', close);
})();

function mediaSession(t) {
  if (!('mediaSession' in navigator)) return;
  const art = new URL(artUrl(t), location.href).href;
  navigator.mediaSession.metadata = new MediaMetadata({
    /* a car shows only title, artist and album (Bluetooth has no field for a composer), so the
       composer of a work goes in the album slot; music without a composer is passed as before */
    title: t.title, artist: t.sub.split(' – ')[0] || t.composer || '',
    album: t.composer || t.sub.split(' – ')[1] || '',
    artwork: [{ src: art, sizes: '512x512' }],
  });
  navigator.mediaSession.playbackState = active().paused ? 'paused' : 'playing';
}
if ('mediaSession' in navigator) {
  const set = (n, f) => { try { navigator.mediaSession.setActionHandler(n, f); } catch (e) { /* unsupported */ } };
  set('play', toggle); set('pause', toggle);
  set('previoustrack', prev); set('nexttrack', () => next(false));
  set('seekto', d => { active().currentTime = d.seekTime; });
  set('seekbackward', () => { active().currentTime = Math.max(0, active().currentTime - 10); });
  set('seekforward', () => { active().currentTime += 10; });
}

function renderQueue() {
  const ol = $('queue-list');
  $('queue-empty').hidden = player.queue.length > 0;
  if ($('queue').hidden) return;
  ol.replaceChildren(...player.queue.map((t, i) => h('li', {
    class: 'row' + (i === player.index ? ' current' : ''), tabindex: 0,
    onclick: () => load(i, true),
    onkeydown: e => { if (e.key === 'Enter') load(i, true); },
  },
    h('span', { class: 'main' }, h('div', { class: 'name' }, t.title), h('div', { class: 'sub' }, t.sub)),
    h('span', { class: 'count' }, fmt((t.duration || 0) / 1000)),
    h('button', { class: 'icon remove', 'aria-label': 'Remove', onclick: e => { e.stopPropagation(); removeAt(i); } },
      icon('close')))));
}

/* the sheets */
const sheets = ['player', 'queue', 'why-sheet', 'manage-sheet'];
function openSheet(id) { sheets.forEach(s => { $(s).hidden = s !== id; }); renderQueue(); }
function closeSheets() { sheets.forEach(s => { $(s).hidden = true; }); }

/* ---------------------------------------------------------------- views */
function row(opts) {
  const { name, sub, count, num, onclick, disabled, track } = opts;
  const li = h('li', {
    class: 'row' + (disabled ? ' disabled' : ''), tabindex: disabled ? null : 0, role: 'button',
    'data-track': track != null ? track : null,
    onclick: disabled ? null : onclick,
    onkeydown: e => { if (!disabled && (e.key === 'Enter' || e.key === ' ')) { e.preventDefault(); onclick(); } },
  },
    num != null ? h('span', { class: 'num' }, String(num)) : null,
    h('span', { class: 'main' }, h('div', { class: 'name' }, name), sub ? h('div', { class: 'sub' }, sub) : null),
    count ? h('span', { class: 'count' }, count) : null,
    opts.action || null);
  if (opts.menu && !disabled) li._menu = { title: name, get: opts.menu };
  return li;
}
function plural(n, one, many) { return `${n} ${n === 1 ? one : many}`; }
function playButton(label, fn) {
  return h('button', { class: 'icon', 'aria-label': label, onclick: e => { e.stopPropagation(); fn(); } }, icon('play'));
}

function tracksList(tracks, sub, opts = {}) {
  tracks.forEach(t => { t.sub = opts.artist ? (t.artist || '') : sub; });
  const ol = h('ol', {});
  tracks.forEach(t => {
    const ok = t.playable !== false;
    ol.append(row({
      num: opts.numbers === false ? null : (t.movement || t.track || null),
      name: t.movementName || t.title,
      sub: ok ? (opts.artist ? t.artist : null) : 'This format cannot be played in a browser',
      count: fmt((t.duration || 0) / 1000), track: t.id, disabled: !ok,
      onclick: () => playTracks(tracks, tracks.filter(x => x.playable !== false).indexOf(t)),
      menu: async () => [t],
    }));
  });
  return ol;
}
function actionsBar(tracks) {
  return h('div', { class: 'actions' },
    h('button', { class: 'btn primary', onclick: () => playTracks(tracks) }, 'Play'),
    h('button', { class: 'btn', onclick: () => enqueue(tracks) }, 'Add to queue'));
}

function hero(art, title, sub, round) {
  return h('div', { class: 'hero' },
    art ? h('img', { src: art, alt: '', class: round ? 'round' : '', onerror: e => e.target.remove() }) : null,
    h('div', {}, h('div', { class: 't' }, title), sub ? h('div', { class: 's' }, sub) : null));
}
/* a grid of covers: {href, art, title, sub, round} */
function grid(items) {
  if (!items.length) return h('p', { class: 'empty' }, 'Nothing here yet.');
  return h('div', { class: 'grid' }, items.map(i => {
    const a = h('a', { class: 'card', href: i.href },
      h('div', { class: 'cover' + (i.round ? ' round' : '') },
        i.art ? h('img', { src: i.art, alt: '', loading: 'lazy', draggable: 'false', onerror: e => e.target.remove() }) : null),
      h('div', { class: 'ct' }, i.title),
      i.sub ? h('div', { class: 'cs' }, i.sub) : null);
    if (i.menu) a._menu = { title: i.title, get: i.menu };
    return a;
  }));
}
/* Play / Add to queue for a list that is fetched when the button is pressed */
function lazyActions(fetchTracks, sub) {
  const go = async fn => {
    try { fn((await fetchTracks()).map(t => ({ ...t, sub: t.artist || t.composer || sub }))); }
    catch (e) { toast(e.message); }
  };
  return h('div', { class: 'actions' },
    h('button', { class: 'btn primary', onclick: () => go(playTracks) }, 'Play'),
    h('button', { class: 'btn', onclick: () => go(enqueue) }, 'Add to queue'));
}

/* what a station plays, in words */
function describeStation(filterText) {
  let f = {};
  try { f = filterText ? JSON.parse(filterText) : {}; } catch (e) { return ''; }
  const parts = [];
  if (f.genre) parts.push(f.genre);
  if (f.composer) parts.push(f.composer);
  if (f.category !== undefined) parts.push(STATION_KINDS[f.category] || '');
  return parts.length ? parts.join(' \u00B7 ') : 'The whole library';
}
const STATION_KINDS = ['Symphonies', 'Concertos', 'Chamber music', 'Sonatas', 'Piano and solo pieces', 'Variations',
                       'Orchestral', 'Vocal', 'Sacred and choral', 'Opera and ballet', 'Other'];
/* the mood chips: tell the radio how you feel and it learns what you enjoy then; it lapses by itself */
const MOODS = ['Calm', 'Cheerful', 'Wistful', 'Dramatic', 'Energetic', 'Focus'];
async function moodChips() {
  let now = 0;
  try { now = (await fetchJson('api/radio/mood')).mood || 0; } catch (e) { /* the chips still work */ }
  const note = h('p', { class: 'radio-intro' });
  const row = h('div', { class: 'moods', role: 'group', 'aria-label': 'Your mood' });
  const draw = () => {
    row.replaceChildren(...MOODS.map((name, i) => h('button', {
      class: 'btn chip' + (now === i + 1 ? ' on' : ''), 'aria-pressed': String(now === i + 1),
      onclick: async () => {
        const next = now === i + 1 ? 0 : i + 1;      // the mood that is on switches it off
        try { await post(`api/radio/mood?value=${next}`); now = next; draw(); } catch (e) { toast(e.message); }
      } }, name)));
    note.textContent = now > 0
      ? 'The radio is learning what you like when you are in this mood. It lapses by itself after about three hours.'
      : 'Optional. Tell the radio your mood and it learns which music you enjoy in it. It lapses by itself after about three hours.';
  };
  draw();
  return h('div', {}, h('h2', { class: 'radio-head' }, 'Your mood'), row, note);
}

/* the sheet that lists the stations you added, with Remove, and the form that adds one */
let stationsChanged = false;
async function manageStations() {
  $('manage-sheet').hidden = false;
  const body = $('manage-body');
  const draw = async () => {
    try {
      await refreshCaps();
      if (!caps.playlists) {
        body.replaceChildren(h('p', { class: 'radio-intro' }, 'Adding stations from here is switched off. It can be turned on in the ' +
          'LJT-Classical preferences, under Web.'));
        return;
      }
      const own = (await apiFull('api/radio/stations')).items.filter(s => !s.builtin);
      const changed = async () => { stationsChanged = true; await draw(); };
      body.replaceChildren(
        h('h2', { class: 'radio-head' }, 'Your own stations'),
        own.length ? h('ul', { class: 'own-stations' }, own.map(s => h('li', {},
          h('div', {}, h('div', { class: 't' }, s.name), h('div', { class: 'cs' }, describeStation(s.filter))),
          h('button', { class: 'btn small', onclick: async () => {
            if (!confirm(`Remove the station \u201C${s.name}\u201D?`)) return;
            try {
              await post(`api/radio/remove?station=${s.id}`);
              /* as on the desktop: the radio ends, the pieces already queued play out */
              if (radio.on && radio.station === s.id) { radio.on = false; radio.fetching = null; render(); save(); }
              await changed();
            } catch (err) { toast(err.message); }
          } }, 'Remove'))))
          : h('p', { class: 'radio-intro' }, 'You haven\u2019t added any stations yet.'),
        h('h2', { class: 'radio-head' }, 'Add a station'),
        stationForm(changed));
    } catch (e) { body.replaceChildren(h('p', {}, e.message)); }
  };
  body.replaceChildren(h('p', {}, 'Loading...'));
  await draw();
}

/* the form that adds a station: a name and any of genre, composer, kind of work */
function stationForm(done) {
  const name = h('input', { type: 'text', maxlength: '200', placeholder: 'Name', 'aria-label': 'Name of the station' });
  const choice = (label, items) => {
    const sel = h('select', { 'aria-label': label }, h('option', { value: '' }, label));
    items.forEach(([value, text]) => sel.append(h('option', { value }, text)));
    return sel;
  };
  const genre = choice('Any genre', []), composer = choice('Any composer', []);
  const kind = choice('Any kind of work', STATION_KINDS.map((k, i) => [String(i), k]));
  /* the genres and composers of the library, filled in as they arrive */
  const fill = async (sel, kindName) => {
    try {
      (await list(kindName)).map(i => i.name).filter(Boolean)
        .sort((a, b) => a.localeCompare(b)).forEach(n => sel.append(h('option', { value: n }, n)));
    } catch (e) { /* the form still works without the list */ }
  };
  fill(genre, 'genres'); fill(composer, 'composers');
  const add = h('button', { class: 'btn primary', onclick: async () => {
    const n = name.value.trim();
    if (!n) { toast('Give the station a name.'); return; }
    const q = `name=${encodeURIComponent(n)}&genre=${encodeURIComponent(genre.value)}` +
              `&composer=${encodeURIComponent(composer.value)}&category=${kind.value}`;
    try { await post(`api/radio/station?${q}`); done(); }
    catch (e) { toast(/409/.test(e.message) ? 'That name is already used.' : e.message); }
  } }, 'Add');
  return h('div', { class: 'station-form' }, name, genre, composer, kind, add);
}

const view = {
  title(text, back) {
    $('title').textContent = text;
    $('back').hidden = !back;
    document.title = `${text} · LJT-Classical`;
  },
  /* radio: pick a station and it plays one piece after another */
  async radio() {
    this.title('LJT-Classical', false);
    const stations = (await apiFull('api/radio/stations')).items;
    const mood = await moodChips();
    const cards = stations.map(s => {
      const playing = radio.on && radio.station === s.id;
      const card = h('div', { class: 'card station-card' + (playing ? ' playing' : ''), tabindex: 0, role: 'button',
        onclick: () => { unlockAudio(); startRadio(s.id, s.name); },
        onkeydown: e => { if (e.key === 'Enter' || e.key === ' ') { e.preventDefault(); unlockAudio(); startRadio(s.id, s.name); } } },
        h('div', { class: 'cover' }, h('span', { class: 'glyph' }, playing ? '\u25B6' : '\u266B')),
        h('div', { class: 'ct' }, s.name),
        h('div', { class: 'cs' }, describeStation(s.filter)),
        h('div', { class: 'cs' }, `${plural(s.pieces || 0, 'piece', 'pieces')} \u00B7 ${s.played || 0} played`));
      return card;
    });
    return [
      h('p', { class: 'radio-intro' }, 'Pick a station and the music starts. Give a piece a thumbs up or down, or skip it, ' +
         'and the radio learns what you like.'),
      mood,
      h('h2', { class: 'radio-head' }, 'Your stations'),
      h('div', { class: 'grid' }, cards),
      h('p', { class: 'radio-manage' },
        h('button', { class: 'btn manage', onclick: manageStations }, icon('radio'), h('span', {}, 'Manage stations'))),
    ];
  },
  async listing(kind) {
    if (kind === 'radio') return this.radio();
    this.title('LJT-Classical', false);
    if (kind === 'tracks') return this.allTracks();
    const items = await list(kind);
    const filter = h('input', { class: 'filter', type: 'search', placeholder: `Filter ${kind}`, 'aria-label': 'Filter' });
    const holder = h('div', {});
    const fill = () => {
      const q = filter.value.trim().toLowerCase();
      const shown = items.filter(i => !q || keyOf(i).toLowerCase().includes(q) || (i.artist || '').toLowerCase().includes(q));
      if (!shown.length) {
        holder.replaceChildren(h('p', { class: 'empty' }, items.length ? 'No match.' : `Nothing here yet.`));
      } else if (kind === 'albums') {
        holder.replaceChildren(grid(shown.map(i => ({
          href: `#/albums/${i.id}`, art: i.art ? `art/album/${i.id}?size=small` : null, title: i.title,
          sub: [i.artist, i.year || ''].filter(Boolean).join(' · '),
          menu: tracksFrom(`api/albums/${i.id}/tracks`, [i.artist, i.title].filter(Boolean).join(' – '), true),
        }))));
      } else if (kind === 'artists') {
        holder.replaceChildren(grid(shown.map(i => ({
          href: `#/artists/${i.id}`, art: i.art ? `art/artist/${i.id}?size=small` : null, title: i.name,
          sub: plural(i.albums, 'album', 'albums'), round: true,
          menu: tracksFrom(`api/artists/${i.id}/tracks`, i.name),
        }))));
      } else if (kind === 'genres' && shown.some(i => i.art)) {
        holder.replaceChildren(grid(shown.map(i => ({
          href: `#/genres/${i.id}`, art: i.art ? `art/genre/${i.id}?size=small` : null, title: i.name,
          sub: plural(i.tracks, 'track', 'tracks'),
          menu: tracksFrom(`api/genres/${i.id}/tracks`, i.name),
        }))));
      } else {
        const ol = h('ol', {});
        shown.forEach(i => ol.append(row({
          name: keyOf(i), count: plural(i.tracks, 'track', 'tracks'),
          onclick: () => { location.hash = `#/${kind}/${i.id}`; },
          menu: kind === 'composers' ? composerTracks(i.id, i.name)
              : kind === 'tracks' ? null : tracksFrom(`api/${kind}/${i.id}/tracks`, keyOf(i)),
        })));
        holder.replaceChildren(ol);
      }
    };
    filter.addEventListener('input', fill);
    fill();
    return [filter, holder];
  },
  /* every track in the library: searched and paged by the server */
  async allTracks() {
    const filter = h('input', { class: 'filter', type: 'search', placeholder: 'Search tracks', 'aria-label': 'Search tracks' });
    const ol = h('ol', {});
    const status = h('p', { class: 'empty' });
    const more = h('button', { class: 'btn more', onclick: () => load(false) }, 'Load more');
    let loaded = [], total = 0, q = '', token = 0, timer;
    const draw = () => {
      ol.replaceChildren(...loaded.map(t => { t.sub = t.artist || ''; return row({
        name: t.title, sub: t.playable === false ? 'This format cannot be played in a browser' : t.artist,
        count: fmt((t.duration || 0) / 1000), track: t.id, disabled: t.playable === false,
        onclick: () => {
          const ok = loaded.filter(x => x.playable !== false);
          playTracks(ok, ok.indexOf(t));
        },
        menu: async () => [t],
      }); }));
      status.textContent = total ? `${loaded.length} of ${total} tracks` : (q ? 'No match.' : 'No tracks in the library yet.');
      more.hidden = loaded.length >= total;
    };
    const load = async reset => {
      const mine = ++token;
      if (reset) loaded = [];
      try {
        const r = await apiFull(`api/tracks?limit=100&offset=${loaded.length}${q ? `&q=${encodeURIComponent(q)}` : ''}`);
        if (mine !== token) return;
        loaded.push(...r.items);
        total = r.total;
        draw();
      } catch (e) { if (mine === token) status.textContent = e.message; }
    };
    filter.addEventListener('input', () => {
      clearTimeout(timer);
      timer = setTimeout(() => { q = filter.value.trim(); load(true); }, 300);
    });
    await load(true);
    return [filter, ol, h('div', { class: 'actions center' }, more), status];
  },
  async album(id) {
    const albums = await list('albums');
    const a = albums.find(x => x.id === id);
    this.title(a ? a.title : 'Album', true);
    const tracks = await api(`api/albums/${id}/tracks`);
    const sub = a ? `${a.artist} – ${a.title}` : '';
    return [
      hero(`art/album/${id}`, a ? a.title : '', a ? [a.artist, a.year || ''].filter(Boolean).join(' · ') : ''),
      actionsBar(tracks.map(t => ({ ...t, sub }))),
      tracksList(tracks, sub),
    ];
  },
  async artist(id) {
    const artists = await list('artists');
    const a = artists.find(x => x.id === id);
    const name = a ? a.name : 'Artist';
    this.title(name, true);
    const albums = await api(`api/artists/${id}/albums`);
    return [
      hero(a && a.art ? `art/artist/${id}` : null, name, plural(albums.length, 'album', 'albums'), true),
      lazyActions(() => api(`api/artists/${id}/tracks`), name),
      h('h3', { class: 'section' }, 'Albums'),
      grid(albums.map(x => ({ href: `#/albums/${x.id}`, art: x.art ? `art/album/${x.id}?size=small` : null,
                              title: x.title, sub: x.year || '',
                              menu: tracksFrom(`api/albums/${x.id}/tracks`, [x.artist || name, x.title].join(' – '), true) }))),
      h('ol', {}, row({ name: 'All tracks', onclick: () => { location.hash = `#/artists/${id}/tracks`; } })),
    ];
  },
  async artistTracks(id) {
    const artists = await list('artists');
    const a = artists.find(x => x.id === id);
    this.title(`${a ? a.name : 'Artist'}: tracks`, true);
    const tracks = await api(`api/artists/${id}/tracks`);
    return [actionsBar(tracks), tracksList(tracks, '', { artist: true, numbers: false })];
  },
  async genre(id) {
    const genres = await list('genres');
    const g = genres.find(x => x.id === id);
    const name = g ? g.name : 'Genre';
    this.title(name, true);
    const albums = await api(`api/genres/${id}/albums`);
    return [
      lazyActions(() => api(`api/genres/${id}/tracks`), name),
      h('h3', { class: 'section' }, 'Albums'),
      grid(albums.map(x => ({ href: `#/albums/${x.id}`, art: x.art ? `art/album/${x.id}?size=small` : null,
                              title: x.title, sub: x.artist,
                              menu: tracksFrom(`api/albums/${x.id}/tracks`, [x.artist, x.title].filter(Boolean).join(' – '), true) }))),
      h('ol', {}, row({ name: 'All tracks', onclick: () => { location.hash = `#/genres/${id}/tracks`; } })),
    ];
  },
  async genreTracks(id) {
    const genres = await list('genres');
    const g = genres.find(x => x.id === id);
    this.title(`${g ? g.name : 'Genre'}: tracks`, true);
    const tracks = await api(`api/genres/${id}/tracks`);
    return [actionsBar(tracks), tracksList(tracks, '', { artist: true, numbers: false })];
  },
  async playlist(id) {
    const lists = await list('playlists');
    const p = lists.find(x => x.id === id);
    this.title(p ? p.name : 'Playlist', true);
    const tracks = await api(`api/playlists/${id}/tracks`);
    return [actionsBar(tracks), tracksList(tracks, '', { artist: true, numbers: false })];
  },
  async composer(id) {
    const composers = await list('composers');
    const c = composers.find(x => x.id === id);
    const name = c ? (c.displayName || c.name) : 'Composer';
    const full = c ? c.name : name;
    this.title(name, true);
    const works = await api(`api/composers/${id}/works`);
    const out = [];
    const byCat = new Map();
    works.forEach(w => {
      const k = w.category in CATEGORIES ? w.category : 99;
      if (!byCat.has(k)) byCat.set(k, []);
      byCat.get(k).push(w);
    });
    for (const k of [...byCat.keys()].sort((a, b) => a - b)) {
      const heading = h('h3', { class: 'section' }, CATEGORIES[k] || 'Other');
      const inCat = byCat.get(k);
      heading._menu = { title: `${CATEGORIES[k] || 'Other'} – ${name}`, get: async () =>
        (await Promise.all(inCat.map(async w => (await api(`api/works/${w.id}/tracks`))
          .map(t => ({ ...t, sub: `${full} – ${w.title}` }))))).flat() };
      out.push(heading);
      const ol = h('ol', {});
      byCat.get(k).forEach(w => ol.append(row({
        name: w.title, sub: w.catalogue || null, count: plural(w.tracks, 'track', 'tracks'),
        onclick: () => { location.hash = `#/composers/${id}/works/${w.id}`; },
        menu: tracksFrom(`api/works/${w.id}/tracks`, `${full} – ${w.title}`, true),
        action: playButton(`Play ${w.title}`, async () => {
          try { playTracks((await api(`api/works/${w.id}/tracks`)).map(t => ({ ...t, sub: `${full} – ${w.title}` }))); }
          catch (e) { toast(e.message); }
        }),
      })));
      out.push(ol);
    }
    const ol = h('ol', {});
    ol.append(row({ name: 'Tracks without a work', onclick: () => { location.hash = `#/composers/${id}/other`; },
                   menu: tracksFrom(`api/composers/${id}/tracks`, full, true) }));
    const loose = h('h3', { class: 'section' }, 'Individual tracks');
    loose._menu = { title: `Tracks without a work – ${name}`, get: tracksFrom(`api/composers/${id}/tracks`, full, true) };
    out.push(loose, ol);
    if (!works.length) out.unshift(h('p', { class: 'empty' }, 'No works recorded for this composer.'));
    return out;
  },
  async work(cid, wid) {
    const composers = await list('composers');
    const c = composers.find(x => x.id === cid);
    const cname = c ? c.name : '';
    const works = await api(`api/composers/${cid}/works`);
    const w = works.find(x => x.id === wid);
    const title = w ? w.title : 'Work';
    this.title(title, true);
    const tracks = await api(`api/works/${wid}/tracks`);
    const first = tracks.find(t => t.art);
    return [
      h('div', { class: 'hero' },
        first ? h('img', { src: `art/${first.id}`, alt: '' }) : null,
        h('div', {}, h('div', { class: 't' }, title), h('div', { class: 's' }, [cname, w && w.catalogue].filter(Boolean).join(' · ')))),
      actionsBar(tracks.map(t => ({ ...t, sub: `${cname} – ${title}` }))),
      tracksList(tracks, `${cname} – ${title}`),
    ];
  },
  async other(cid) {
    const composers = await list('composers');
    const c = composers.find(x => x.id === cid);
    const name = c ? c.name : '';
    this.title(`${name}: other tracks`, true);
    const tracks = await api(`api/composers/${cid}/tracks`);
    return [actionsBar(tracks.map(t => ({ ...t, sub: name }))), tracksList(tracks, name)];
  },
  async group(kind, id) {
    const items = await list(kind);
    const g = items.find(x => x.id === id);
    const name = g ? g.name : kind === 'conductors' ? 'Conductor' : 'Ensemble';
    this.title(name, true);
    const tracks = await api(`api/${kind}/${id}/tracks`);
    return [actionsBar(tracks.map(t => ({ ...t, sub: name }))), tracksList(tracks, name)];
  },
};

/* ---------------------------------------------------------------- router */
let navToken = 0;
async function route() {
  const token = ++navToken;
  refreshCaps();
  const parts = location.hash.replace(/^#\/?/, '').split('/').filter(Boolean);
  const kind = parts[0] || 'composers';
  const id = parts[1] != null ? Number(parts[1]) : null;
  const tabs = $('tabs');
  tabs.hidden = parts.length > 1;
  [...tabs.children].forEach(b => {
    const on = b.dataset.kind === kind;
    b.setAttribute('aria-selected', String(on));
    if (on && !tabs.hidden) b.scrollIntoView({ inline: 'center', block: 'nearest' });
  });
  const v = $('view');
  v.replaceChildren(h('p', { class: 'empty' }, 'Loading…'));
  closeSheets();
  try {
    let nodes;
    if (!KINDS.some(k => k[0] === kind)) throw new Error('Page not found.');
    if (id == null) nodes = await view.listing(kind);
    else if (Number.isNaN(id)) throw new Error('Page not found.');
    else if (kind === 'composers' && parts[2] === 'works') nodes = await view.work(id, Number(parts[3]));
    else if (kind === 'composers' && parts[2] === 'other') nodes = await view.other(id);
    else if (kind === 'composers') nodes = await view.composer(id);
    else if (kind === 'albums') nodes = await view.album(id);
    else if (kind === 'artists') nodes = parts[2] === 'tracks' ? await view.artistTracks(id) : await view.artist(id);
    else if (kind === 'genres') nodes = parts[2] === 'tracks' ? await view.genreTracks(id) : await view.genre(id);
    else if (kind === 'playlists') nodes = await view.playlist(id);
    else nodes = await view.group(kind, id);
    if (token !== navToken) return;
    v.replaceChildren(...nodes);
    v.scrollTop = 0;
    render();
  } catch (e) {
    if (token !== navToken) return;
    view.title('LJT-Classical', parts.length > 1);
    v.replaceChildren(h('p', { class: 'error' }, e.message || String(e)));
  }
}

/* ---------------------------------------------------------------- start up */
function init() {
  setIcon($('back'), 'back');
  setIcon($('queue-open'), 'queue');
  setIcon($('mini-play'), 'play');
  setIcon($('mini-prev'), 'prev');
  setIcon($('mini-next'), 'next');
  setIcon($('mini-repeat'), 'repeat');
  setIcon($('player-close'), 'down');
  setIcon($('player-queue'), 'queue');
  setIcon($('queue-close'), 'down');
  setIcon($('prev'), 'prev');
  setIcon($('play'), 'play');
  setIcon($('next'), 'next');
  setIcon($('repeat'), 'repeat');
  setIcon($('thumb-up'), 'up');
  setIcon($('thumb-down'), 'down2');
  setIcon($('another'), 'swap');
  $('thumb-up').addEventListener('click', () => radioThumb(true));
  $('thumb-down').addEventListener('click', () => radioThumb(false));
  $('another').addEventListener('click', radioAnother);
  setIcon($('why'), 'info');
  $('why').addEventListener('click', radioWhy);
  setIcon($('manage-close'), 'down');
  $('manage-close').addEventListener('click', () => {
    $('manage-sheet').hidden = true; $('manage-body').replaceChildren();
    if (stationsChanged) { stationsChanged = false; route(); }   // show the changed list behind
  });
  setIcon($('why-close'), 'down');
  $('why-close').addEventListener('click', () => { $('why-sheet').hidden = true; $('why-body').replaceChildren(); });

  $('tabs').replaceChildren(...KINDS.map(([k, label]) => h('button', {
    role: 'tab', 'data-kind': k, onclick: () => { location.hash = `#/${k}`; },
  }, label)));

  for (const id of ['mini-art', 'player-art'])
    $(id).addEventListener('error', () => { const t = current(); if (t && !noArt.has(t.id)) { noArt.add(t.id); render(); } });
  $('back').addEventListener('click', () => history.back());
  $('queue-open').addEventListener('click', () => openSheet('queue'));
  $('player-queue').addEventListener('click', () => openSheet('queue'));
  $('queue-close').addEventListener('click', closeSheets);
  $('queue-clear').addEventListener('click', () => { clearQueue(); closeSheets(); });
  $('mini-open').addEventListener('click', () => openSheet('player'));
  /* swiping up on the bar opens the player, like tapping it: a mostly vertical move of
   * at least 40 px; anything else (a tap, a sideways move) is left alone */
  {
    let sx = 0, sy = 0, tracking = false;
    const mini = $('mini');
    mini.addEventListener('touchstart', e => {
      tracking = e.touches.length === 1;
      if (tracking) { sx = e.touches[0].clientX; sy = e.touches[0].clientY; }
    }, { passive: true });
    mini.addEventListener('touchmove', e => {
      if (!tracking) return;
      const dx = e.touches[0].clientX - sx, dy = e.touches[0].clientY - sy;
      if (dy < -40 && -dy > Math.abs(dx) * 1.5) { tracking = false; openSheet('player'); }
    }, { passive: true });
    for (const ev of ['touchend', 'touchcancel'])
      mini.addEventListener(ev, () => { tracking = false; }, { passive: true });
  }
  $('signout').addEventListener('click', async () => {
    try { await fetch('api/logout', { credentials: 'same-origin' }); } catch (e) { /* offline */ }
    clearQueue(); closeSheets(); location.reload();
  });
  $('player-close').addEventListener('click', closeSheets);
  $('mini-play').addEventListener('click', toggle);
  $('play').addEventListener('click', toggle);
  $('prev').addEventListener('click', prev);
  $('next').addEventListener('click', () => next(false));
  $('mini-prev').addEventListener('click', prev);
  $('mini-next').addEventListener('click', () => next(false));
  const cycleRepeat = () => {
    player.repeat = { off: 'all', all: 'one', one: 'off' }[player.repeat];
    preloadNext(); render(); save();
    toast({ off: 'Repeat off', all: 'Repeat all', one: 'Repeat this track' }[player.repeat]);
  };
  $('repeat').addEventListener('click', cycleRepeat);
  $('mini-repeat').addEventListener('click', cycleRepeat);
  $('seek').addEventListener('input', () => {
    const a = active(), t = current();
    const dur = isFinite(a.duration) && a.duration > 0 ? a.duration : ((t && t.duration) || 0) / 1000;
    if (dur) a.currentTime = $('seek').value / 1000 * dur;
  });
  document.addEventListener('keydown', e => {
    if (e.key === 'Escape') closeSheets();
    if (e.key === ' ' && !/INPUT|BUTTON|TEXTAREA/.test(document.activeElement.tagName) && player.index >= 0) {
      e.preventDefault(); toggle();
    }
  });
  window.addEventListener('hashchange', route);
  window.addEventListener('pagehide', save);

  /* restore the queue of the last visit, paused */
  try {
    const s = JSON.parse(localStorage.getItem('ljt.queue') || 'null');
    if (s && Array.isArray(s.q) && s.q.length && s.i >= 0 && s.i < s.q.length) {
      player.queue = s.q.filter(t => t && Number.isFinite(t.id));
      player.repeat = ['off', 'all', 'one'].includes(s.r) ? s.r : 'off';
      if (player.queue.length) load(Math.min(s.i, player.queue.length - 1), false, Number(s.t) || 0);
    }
  } catch (e) { localStorage.removeItem('ljt.queue'); }

  render();
  route();
}
init();
