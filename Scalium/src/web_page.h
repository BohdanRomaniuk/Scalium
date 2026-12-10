#pragma once

#include <Arduino.h>

// The whole web interface: one page, no external files, so it also works on the setup
// network where there is no internet. It talks to the API in web.cpp.
static const char kWebPage[] PROGMEM = R"HTML(<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<link rel="icon" href="data:,">
<title>Scalium</title>
<style>
:root{--bg:#14110f;--card:#1f1a17;--line:#3a3029;--text:#f3e9df;--dim:#a8998b;--amber:#ffab4a;--bad:#ff8370}
*{box-sizing:border-box}
body{margin:0;background:var(--bg);color:var(--text);font:16px/1.45 system-ui,-apple-system,"Segoe UI",Roboto,sans-serif}
main{max-width:560px;margin:0 auto;padding:16px}
h1{font-size:24px;margin:8px 0 0;color:var(--amber);font-weight:600}
h2{font-size:13px;letter-spacing:.08em;text-transform:uppercase;color:var(--dim);margin:0 0 12px;font-weight:600}
section{background:var(--card);border:1px solid var(--line);border-radius:14px;padding:16px;margin:14px 0}
p{margin:6px 0}
.dim{color:var(--dim);font-size:14px}
.big{font-size:18px}
.bad{color:var(--bad)}
#stairs{display:flex;gap:3px;margin:14px 0 4px}
#stairs i{flex:1;height:26px;border-radius:4px;background:#2b241f;transition:background .3s}
#stairs i.on{background:var(--amber)}
.ends{display:flex;justify-content:space-between;font-size:13px;color:var(--dim)}
.dot{display:inline-block;width:9px;height:9px;border-radius:50%;background:#55483e;margin-right:6px}
.dot.on{background:var(--amber)}
.dot.bad{background:var(--bad)}
.ev{display:flex;gap:10px;font-size:14px;margin:5px 0}
.ev time{color:var(--dim);white-space:nowrap;font-variant-numeric:tabular-nums}
label{display:flex;flex-wrap:wrap;align-items:center;justify-content:space-between;gap:6px 12px;margin:10px 0}
label span{flex:1}
label small{color:var(--dim)}
.unit{min-width:36px}
input,select,button{font:inherit;color:var(--text);background:#2b241f;border:1px solid var(--line);border-radius:9px;padding:8px 10px}
input[type=number]{width:100px}
input.wide,input[type=text],input[type=password]{width:130px}
input[type=range]{width:150px;padding:0;accent-color:var(--amber)}
input[type=checkbox]{width:22px;height:22px;accent-color:var(--amber)}
select{max-width:100%}
button{cursor:pointer;background:#3a2d20;border-color:#6b4c2a}
button:active{background:#55402a}
.row{display:flex;gap:10px;flex-wrap:wrap}
#toast{position:fixed;left:50%;bottom:18px;transform:translateX(-50%);background:#3a2d20;border:1px solid #6b4c2a;border-radius:10px;padding:8px 16px;opacity:0;transition:opacity .25s;pointer-events:none}
#toast.show{opacity:1}
[hidden]{display:none!important}
</style>
</head>
<body>
<main>
<h1>Scalium</h1>
<p class="dim" id="sub">Staircase lighting</p>

<section id="wifiFirst" hidden>
<h2>Connect to your Wi-Fi</h2>
<p>The controller needs your home Wi-Fi to know the time, and with it sunrise and sunset. Until then it lights the stairs at any hour.</p>
</section>

<section>
<h2>Now</h2>
<p class="big" id="state">Connecting...</p>
<p id="night" class="dim"></p>
<div id="stairs"></div>
<div class="ends"><span>first step</span><span>last step</span></div>
<p id="s0"></p>
<p id="s1"></p>
<p class="dim" id="power"></p>
</section>

<section>
<h2>Light</h2>
<div id="light"></div>
</section>

<section>
<h2>Walking</h2>
<div id="walk"></div>
</section>

<section>
<h2>Night</h2>
<div id="sun"></div>
<p class="dim">Lviv is 49.84, 24.03. A negative number of minutes means before instead of after.</p>
</section>

<section>
<h2>Try it</h2>
<p class="dim">Each button acts as if that sensor had just seen someone. Press one, then the other, to play a whole walk. Works by day as well.</p>
<div class="row">
<button onclick="trigger('first')">Sensor at the first step</button>
<button onclick="trigger('last')">Sensor at the last step</button>
</div>
</section>

<section>
<h2>What happened</h2>
<p class="dim" id="noEvents">Nothing yet. Walk the stairs, or press a button above.</p>
<div id="events"></div>
<p class="dim">What the sensors reported and what was decided, newest first. Worth a look after a walk that did not go as expected.</p>
</section>

<section id="wifi">
<h2>Wi-Fi</h2>
<p id="wifiState" class="dim"></p>
<label><span>Network</span><select id="wifiList" onchange="$('wifiName').value=this.value"><option value="">Press "Search" for a list</option></select></label>
<label><span>Network name</span><input id="wifiName" type="text" maxlength="32" autocapitalize="off" autocomplete="off"></label>
<label><span>Password</span><input id="wifiPass" type="password" maxlength="63" autocomplete="off"></label>
<div class="row"><button onclick="saveWifi()">Save and connect</button><button onclick="scan()">Search</button></div>
</section>

<section>
<h2>System</h2>
<p class="dim" id="sys"></p>
<label><span>New firmware <small>(Scalium_&hellip;.bin)</small></span><input id="fw" type="file" accept=".bin" style="width:170px"></label>
<div class="row"><button onclick="update()">Install firmware</button><button onclick="restart()">Restart</button></div>
<label><span>Password for changes</span><input id="admin" type="password" maxlength="63" autocomplete="new-password"></label>
<div class="row"><button onclick="savePassword()">Set password</button></div>
<p class="dim"><span id="lock"></span> With a password set, the browser asks for the user name "admin" and that password before it changes anything. Saving an empty field removes it.</p>
</section>
</main>
<div id="toast"></div>

<script>
const $ = id => document.getElementById(id);
const HEAD = {'X-Requested-With': 'scalium'};

// [section, key, label, kind, unit or options]
const FIELDS = [
  ['light', 'mode', 'React', 'select', ['To movement, at night', 'To movement, day and night', 'Always on', 'Off']],
  ['light', 'effect', 'Look', 'select', null],
  ['light', 'rotate', 'A different look on every walk', 'check'],
  ['light', 'brightness', 'Brightness', 'range', '%'],
  ['light', 'warmth', 'Warmth of "Warm white"', 'range', '%'],
  ['walk', 'onStepMs', 'Lighting up, per step', 'number', 'ms'],
  ['walk', 'offStepMs', 'Going dark, per step', 'number', 'ms'],
  ['walk', 'quickOff', 'Go dark when the walker reaches the far sensor', 'check'],
  ['walk', 'exitDelayMs', 'Wait after the far sensor', 'number', 'ms'],
  ['walk', 'idleTimeoutS', 'Go dark if nobody arrives within', 'number', 's'],
  ['walk', 'minTravMs', 'Fastest possible walk', 'number', 'ms'],
  ['walk', 'swapSensors', 'Swap the two sensors', 'check'],
  ['sun', 'latE4', 'Latitude', 'degrees'],
  ['sun', 'lonE4', 'Longitude', 'degrees'],
  ['sun', 'sunsetShift', 'Night starts after sunset by', 'number', 'min'],
  ['sun', 'sunriseShift', 'Night ends after sunrise by', 'number', 'min'],
];

let toastTimer;
function toast(text, bad) {
  const t = $('toast');
  t.textContent = text;
  t.className = 'show' + (bad ? ' bad' : '');
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => t.className = '', bad ? 5000 : 1500);
}

async function call(path, body) {
  const options = body === undefined ? {} :
    {method: 'POST', headers: HEAD, body: new URLSearchParams(body)};
  const response = await fetch(path, options);
  if (!response.ok) throw new Error(await response.text() || 'Error ' + response.status);
  return response.json();
}

function post(path, body, done) {
  return call(path, body).then(r => { toast(done || 'Saved'); return r; })
    .catch(e => toast(e.message, true));
}

// ---- settings ----
function buildSettings(data) {
  for (const [section, key, label, kind, extra] of FIELDS) {
    const row = document.createElement('label');
    const text = document.createElement('span');
    text.textContent = label;
    row.appendChild(text);
    const range = data.range[key];
    let input;
    if (kind === 'select') {
      input = document.createElement('select');
      (extra || data.effects).forEach((name, i) => input.add(new Option(name, i)));
    } else {
      input = document.createElement('input');
      input.type = kind === 'check' ? 'checkbox' : kind === 'range' ? 'range' : 'number';
      if (kind === 'degrees') { input.className = 'wide'; input.step = 0.0001; input.min = range[0] / 1e4; input.max = range[1] / 1e4; }
      else if (kind !== 'check') { input.min = range[0]; input.max = range[1]; }
    }
    input.id = 'f_' + key;
    row.appendChild(input);
    if (kind === 'range' || (kind === 'number' && extra)) {
      const unit = document.createElement('small');
      unit.className = 'unit';
      unit.id = 'u_' + key;
      unit.textContent = extra;
      row.appendChild(unit);
    }
    input.onchange = () => {
      let value = kind === 'check' ? (input.checked ? 1 : 0) :
        kind === 'degrees' ? Math.round(input.value * 1e4) : Math.round(input.value);
      if (!Number.isFinite(value)) return;
      post('/api/settings', {[key]: value}).then(r => r && fillSettings(r));
    };
    if (kind === 'range') input.oninput = () => $('u_' + key).textContent = input.value + ' %';
    $(section).appendChild(row);
  }
  fillSettings(data);
}

function fillSettings(data) {
  for (const [, key, , kind] of FIELDS) {
    const input = $('f_' + key), value = data.values[key];
    if (document.activeElement === input && kind !== 'check' && kind !== 'select') continue;
    if (kind === 'check') input.checked = value !== 0;
    else if (kind === 'degrees') input.value = value / 1e4;
    else input.value = value;
    if (kind === 'range') $('u_' + key).textContent = value + ' %';
  }
}

// ---- status ----
const clock = t => new Date(t * 1000).toLocaleTimeString([], {hour: '2-digit', minute: '2-digit'});
const STARTS = {power: 'power-up', restart: 'a restart', crash: 'a crash', watchdog: 'a hang',
  brownout: 'a drop in the supply voltage'};
const ago = s => s < 0 ? 'has not fired yet' : s < 90 ? 'fired ' + s + ' s ago' : 'fired ' + Math.round(s / 60) + ' min ago';

function stateText(s) {
  if (s.reason === 'always_on') return 'Always on';
  if (s.reason === 'off') return 'Switched off';
  if (s.phase === 'active') {
    if (s.twoWay) return 'Both sensors fired close together: lights stay on until all is quiet';
    const way = s.direction > 0 ? 'from the first step to the last' : 'from the last step to the first';
    return (s.occupants > 1 ? s.occupants + ' people' : 'Someone') + ' on the stairs, walking ' + way;
  }
  if (s.phase === 'leaving') return 'The walker has arrived, going dark in a moment';
  if (s.phase === 'switching_off') return 'Going dark behind the walker';
  return s.glowing ? 'Fading out' : 'Dark, waiting for movement';
}

function nightText(s) {
  const next = s.sun && s.sun.next ? clock(s.sun.next.t) : null;
  switch (s.reason) {
    case 'night': return 'It is night: the stairs react to movement.' + (next ? ' Sunrise at ' + next + '.' : '');
    case 'day': return 'It is day: the stairs rest.' + (next ? ' They wake at sunset, ' + next + '.' : '');
    case 'waiting_for_clock': return 'Just started, waiting for the clock.';
    case 'no_clock': return 'The clock is not set (no internet yet), so every hour counts as night.';
    case 'any_time': return 'The stairs react to movement day and night.';
    default: return '';
  }
}

function sensorLine(el, name, d) {
  el.textContent = '';
  const dot = document.createElement('span');
  dot.className = 'dot' + (d.stuck ? ' bad' : d.active ? ' on' : '');
  el.appendChild(dot);
  const state = d.stuck ? 'reports movement without a break (check the wiring and its time knob)' :
    d.active ? 'sees movement' : 'quiet';
  const length = d.pulse && !d.active ? ' for ' + (d.pulse / 1000).toFixed(1) + ' s' : '';
  el.appendChild(document.createTextNode(name + ': ' + state + ', ' + ago(d.ago) + length));
  el.className = d.stuck ? 'bad' : '';
}

function eventText(e) {
  const where = e.end ? 'last' : 'first';
  const fired = 'Sensor at the ' + where + ' step fired';
  switch (e.type) {
    case 'started': return fired + ': lights on from there';
    case 'ignored': return 'Movement ignored' + (e.n > 1 ? ' ' + e.n + ' times' : '') + ': the stairs were resting';
    case 'joined': return fired + ' again: now expecting ' + e.n + ' arrivals at the other end';
    case 'both_ends': return fired + ' too soon to be the same person: lights stay on until all is quiet';
    case 'arrived': return fired + (e.n ? ': one arrived, ' + e.n + ' more expected' : ': walker arrived, going dark shortly');
    case 'arrived_again': return fired + ' again: the wait starts over';
    case 'came_back': return fired + ' during the wait: lights stay on';
    case 'noted': return fired + ': nothing changes, waiting for quiet';
    case 'going_dark': return 'Going dark, starting at the ' + where + ' step';
    case 'timed_out': return 'Nobody arrived at the other end: fading out';
  }
  return e.type;
}

// Event times come as milliseconds on the controller's own clock. They are shown as time
// of day, to a tenth of a second, so the gaps between two sensors can be read off.
let clockOffset = null, lastUp = 0, eventsShown = '';
function showEvents(s) {
  if (clockOffset === null || s.upMs < lastUp) clockOffset = Date.now() - s.upMs;
  lastUp = s.upMs;
  const key = s.events.length + '/' + (s.events.length ? s.events[0].at + '/' + s.events[0].n : '');
  if (key === eventsShown) return;
  eventsShown = key;
  const two = n => String(n).padStart(2, '0');
  $('noEvents').hidden = s.events.length > 0;
  $('events').textContent = '';
  for (const e of s.events) {
    const at = new Date(clockOffset + e.at);
    const row = document.createElement('div');
    row.className = 'ev';
    const time = document.createElement('time');
    time.textContent = two(at.getHours()) + ':' + two(at.getMinutes()) + ':' + two(at.getSeconds()) + '.' + Math.floor(at.getMilliseconds() / 100);
    const text = document.createElement('span');
    text.textContent = eventText(e);
    row.append(time, text);
    $('events').appendChild(row);
  }
}

// What to do next, once new Wi-Fi details have been saved. It stays on the page, because
// after the restart the page is most likely out of the controller's reach, and it goes
// when the controller is heard from again after that restart.
let wifiNote = '';

let stairsBuilt = 0, hadStatus = false;
function showStatus(s) {
  if (stairsBuilt !== s.lit.length) {
    $('stairs').textContent = '';
    for (let i = 0; i < s.lit.length; i++) $('stairs').appendChild(document.createElement('i'));
    stairsBuilt = s.lit.length;
  }
  [...$('stairs').children].forEach((el, i) => el.className = s.lit[i] === '1' ? 'on' : '');
  $('state').textContent = stateText(s);
  $('night').textContent = nightText(s);
  sensorLine($('s0'), 'Sensor at the first step', s.sensors[0]);
  sensorLine($('s1'), 'Sensor at the last step', s.sensors[1]);
  let power = 'Drawing about ' + (s.mA / 1000).toFixed(1) + ' A of ' + (s.limitMa / 1000).toFixed(1) + ' A';
  if (s.limited) {
    const asked = $('f_brightness') ? +$('f_brightness').value : 0;
    power += s.shown / 10 < asked - 0.5 ?
      '. Brightness is held at ' + Math.round(s.shown / 10) + ' %: all that the power supply can give to every step at once.' :
      ' (dimmed a little to stay within the power supply)';
  }
  $('power').textContent = power;
  const w = s.wifi;
  if (s.upMs < lastUp) wifiNote = '';
  $('wifiState').textContent = wifiNote ? wifiNote :
    w.connected ? 'Connected to "' + w.name + '", signal ' + w.rssi + ' dBm, address ' + w.ip :
    !w.name ? 'Not set up yet.' :
    w.setup ? 'Has not managed to join "' + w.name + '". If the name or the password is not right, enter them again below.' :
    'Trying to reach "' + w.name + '"...';
  $('wifiFirst').hidden = !!w.name;
  $('sub').textContent = s.clockSet ? new Date(s.time * 1000).toLocaleString() : 'Staircase lighting';
  const up = s.uptime, h = Math.floor(up / 3600), m = Math.floor(up % 3600 / 60);
  $('sys').textContent = 'Version ' + s.version + ', running for ' + (h ? h + ' h ' : '') + m + ' min, ' + s.walks +
    ' walks. Last started by ' + (STARTS[s.start] || 'something unknown') + '. Free memory ' + Math.round(s.heap / 1024) + ' kB.';
  $('lock').textContent = s.locked ? 'A password is set.' : 'No password is set.';
  showEvents(s);
  $('sys').className = s.start in STARTS && s.start !== 'power' && s.start !== 'restart' ? 'dim bad' : 'dim';
  if (!hadStatus && !w.connected) scan();  // setting up: offer the list straight away
  hadStatus = true;
}

function refresh() {
  call('/api/status').then(showStatus).catch(() => $('state').textContent = 'No answer from the controller...');
}

// ---- actions ----
function trigger(end) { post('/api/trigger', {end}, 'Triggered'); }

function scan() {
  $('wifiList').innerHTML = '<option value="">Searching...</option>';
  const poll = () => call('/api/networks').then(r => {
    if (r.scanning) return setTimeout(poll, 1500);
    const list = $('wifiList');
    list.textContent = '';
    list.add(new Option(r.networks.length ? 'Choose a network' : 'None found', ''));
    for (const n of r.networks) list.add(new Option(n.name + ' (' + n.rssi + ' dBm)', n.name));
  }).catch(() => setTimeout(poll, 3000));
  poll();
}

function saveWifi() {
  const name = $('wifiName').value, password = $('wifiPass').value;
  if (!name) return toast('Enter the network name', true);
  if (password.length > 0 && password.length < 8) return toast('A Wi-Fi password has at least 8 characters', true);
  post('/api/wifi', {name, password}, 'Saved. Restarting and connecting...').then(r => {
    if (!r) return;
    wifiNote = 'Saved. The controller restarts and joins "' + name + '". Join the same network with this phone, ' +
      'then open http://scalium.local. If the network "Scalium-Setup" shows up again within a minute, ' +
      'the name or the password was not right: join it and enter them again.';
    $('wifiState').textContent = wifiNote;
  });
}

function savePassword() {
  post('/api/password', {password: $('admin').value}, $('admin').value ? 'Password set' : 'Password removed');
  $('admin').value = '';
}

function restart() { post('/api/restart', {}, 'Restarting...'); }

function update() {
  const file = $('fw').files[0];
  if (!file) return toast('Choose the firmware file first', true);
  const data = new FormData();
  data.append('firmware', file);
  const request = new XMLHttpRequest();
  request.open('POST', '/update');
  request.setRequestHeader('X-Requested-With', 'scalium');
  request.upload.onprogress = e => toast('Uploading ' + Math.round(100 * e.loaded / e.total) + ' %');
  request.onload = () => request.status === 200 ? toast('Installed. Restarting...') : toast(request.responseText || 'Update failed', true);
  request.onerror = () => toast('Upload failed', true);
  request.send(data);
}

call('/api/settings').then(buildSettings).catch(e => toast(e.message, true));
refresh();
setInterval(refresh, 1000);
</script>
</body>
</html>
)HTML";
