// ============================================================================
// app.js — Frontend logic for the ESP32-S3 HID Typer web interface
//
// Responsibilities:
//   - Manage the WebSocket connection + auth handshake (command_parser.h
//     protocol on the firmware side)
//   - Local (client-side) character/word count + ETA estimate, computed
//     from the textarea content and the selected WPM, BEFORE a job starts
//   - Send start/pause/resume/stop/set_wpm commands
//   - Render every "status" message the device broadcasts into the
//     progress panel
//   - Never disguise or hide the fact that this is automated input; no
//     code here attempts to defeat detection of automated typing.
// ============================================================================

const els = {
  connDot: document.getElementById('connDot'),
  wsStatusPill: document.getElementById('wsStatusPill'),
  hidStatusPill: document.getElementById('hidStatusPill'),
  deviceStatePill: document.getElementById('deviceStatePill'),

  textInput: document.getElementById('textInput'),
  charCount: document.getElementById('charCount'),
  wordCount: document.getElementById('wordCount'),
  etaText: document.getElementById('etaText'),

  wpmSlider: document.getElementById('wpmSlider'),
  wpmInput: document.getElementById('wpmInput'),

  btnStart: document.getElementById('btnStart'),
  btnPause: document.getElementById('btnPause'),
  btnResume: document.getElementById('btnResume'),
  btnStop: document.getElementById('btnStop'),
  btnClear: document.getElementById('btnClear'),

  messages: document.getElementById('messages'),

  progressFill: document.getElementById('progressFill'),
  progressPercent: document.getElementById('progressPercent'),
  statChars: document.getElementById('statChars'),
  statWpm: document.getElementById('statWpm'),
  statElapsed: document.getElementById('statElapsed'),
  statRemaining: document.getElementById('statRemaining'),
  infoState: document.getElementById('infoState'),
  infoHid: document.getElementById('infoHid'),

  tokenInput: document.getElementById('tokenInput'),
  hostInput: document.getElementById('hostInput'),
  btnConnect: document.getElementById('btnConnect'),
};

let ws = null;
let authed = false;
let reconnectTimer = null;
let pingTimer = null;
let lastKnownState = 'IDLE';

// ---------------------------------------------------------------------------
// Persisted connection settings (device address + token), local-only.
// ---------------------------------------------------------------------------
els.hostInput.value = localStorage.getItem('hidtyper_host') || (location.hostname || 'esp32-typer.local');
els.tokenInput.value = localStorage.getItem('hidtyper_token') || '';

function saveConnSettings() {
  localStorage.setItem('hidtyper_host', els.hostInput.value.trim());
  localStorage.setItem('hidtyper_token', els.tokenInput.value);
}

// ---------------------------------------------------------------------------
// Local counters (character/word/ETA), computed independently of the
// device so the UI is useful even before connecting.
// ---------------------------------------------------------------------------
function currentWpm() {
  return parseInt(els.wpmInput.value, 10) || 60;
}

function updateLocalCounters() {
  const text = els.textInput.value;
  const chars = text.length;
  const words = text.trim().length === 0 ? 0 : text.trim().split(/\s+/).length;

  els.charCount.textContent = `${chars} char${chars === 1 ? '' : 's'}`;
  els.wordCount.textContent = `${words} word${words === 1 ? '' : 's'}`;

  if (chars === 0) {
    els.etaText.textContent = 'ETA —';
    return;
  }
  const wpm = currentWpm();
  const msPerChar = 60000 / (wpm * 5);
  const estMs = chars * msPerChar;
  els.etaText.textContent = `ETA ${formatDuration(estMs)}`;
}

function formatDuration(ms) {
  const totalSec = Math.round(ms / 1000);
  const m = Math.floor(totalSec / 60);
  const s = totalSec % 60;
  if (m === 0) return `${s}s`;
  return `${m}m ${s}s`;
}

els.textInput.addEventListener('input', updateLocalCounters);
els.wpmSlider.addEventListener('input', () => {
  els.wpmInput.value = els.wpmSlider.value;
  updateLocalCounters();
  sendSetWpm();
});
els.wpmInput.addEventListener('input', () => {
  let v = parseInt(els.wpmInput.value, 10);
  if (isNaN(v)) return;
  v = Math.max(5, Math.min(300, v));
  els.wpmSlider.value = v;
  updateLocalCounters();
  sendSetWpm();
});

let wpmDebounce = null;
function sendSetWpm() {
  clearTimeout(wpmDebounce);
  wpmDebounce = setTimeout(() => {
    send({ type: 'set_wpm', wpm: currentWpm() });
  }, 150);
}

// ---------------------------------------------------------------------------
// Messages / toasts
// ---------------------------------------------------------------------------
function showMessage(text, kind) {
  const div = document.createElement('div');
  div.className = `msg-${kind}`;
  div.textContent = text;
  els.messages.prepend(div);
  while (els.messages.childNodes.length > 6) {
    els.messages.removeChild(els.messages.lastChild);
  }
}

// ---------------------------------------------------------------------------
// WebSocket connection
// ---------------------------------------------------------------------------
function connect() {
  saveConnSettings();
  const host = els.hostInput.value.trim();
  const token = els.tokenInput.value;

  if (!host) {
    showMessage('Enter the device address first.', 'error');
    return;
  }

  if (ws) {
    try { ws.close(); } catch (e) { /* ignore */ }
  }

  setWsPill('connecting');
  ws = new WebSocket(`ws://${host}:81/`);

  ws.onopen = () => {
    setWsPill('open');
    authed = false;
    send({ type: 'auth', token });
  };

  ws.onclose = () => {
    setWsPill('closed');
    authed = false;
    setButtonsForState('DISCONNECTED');
    clearInterval(pingTimer);
    reconnectTimer = setTimeout(connect, 3000);
  };

  ws.onerror = () => {
    showMessage('WebSocket error. Check the device address and that it is on the same network.', 'error');
  };

  ws.onmessage = (evt) => {
    let msg;
    try {
      msg = JSON.parse(evt.data);
    } catch (e) {
      return;
    }
    handleServerMessage(msg);
  };
}

function send(obj) {
  if (!ws || ws.readyState !== WebSocket.OPEN) {
    showMessage('Not connected to device.', 'error');
    return;
  }
  ws.send(JSON.stringify(obj));
}

function setWsPill(state) {
  const map = {
    connecting: ['WebSocket: connecting…', false],
    open: ['WebSocket: connected', true],
    closed: ['WebSocket: disconnected — retrying…', false],
  };
  const [text, ok] = map[state];
  els.wsStatusPill.textContent = text;
  els.connDot.classList.toggle('connected', ok);
}

// ---------------------------------------------------------------------------
// Server message handling
// ---------------------------------------------------------------------------
function handleServerMessage(msg) {
  switch (msg.type) {
    case 'auth_ok':
      authed = true;
      showMessage('Authenticated with device.', 'ok');
      clearInterval(pingTimer);
      pingTimer = setInterval(() => send({ type: 'ping' }), 15000);
      break;

    case 'status':
      renderStatus(msg);
      break;

    case 'ack':
      // Silent — the resulting status message reflects the new state.
      break;

    case 'error':
      showMessage(msg.message, 'error');
      break;

    case 'pong':
      break;

    default:
      break;
  }
}

function renderStatus(s) {
  lastKnownState = s.state;
  els.deviceStatePill.textContent = `State: ${s.state}`;
  els.infoState.textContent = s.state;
  els.infoHid.textContent = s.hidMounted ? 'Mounted (ready)' : 'Not mounted';
  els.hidStatusPill.textContent = `HID: ${s.hidMounted ? 'ready' : 'not mounted'}`;

  const pct = Math.max(0, Math.min(100, s.percent || 0));
  els.progressFill.style.width = `${pct}%`;
  els.progressPercent.textContent = `${pct.toFixed(1)}%`;

  els.statChars.textContent = `${s.typedChars} / ${s.totalChars}`;
  els.statWpm.textContent = Math.round(s.wpm || 0);
  els.statElapsed.textContent = formatDuration(s.elapsedMs || 0);
  els.statRemaining.textContent = (s.state === 'TYPING' || s.state === 'PAUSED')
    ? formatDuration(s.remainingMs || 0)
    : '—';

  setButtonsForState(s.state);
}

function setButtonsForState(state) {
  const disableAll = state === 'DISCONNECTED' || state === 'ERROR' || state === 'IDLE' || state === 'CONNECTED';

  els.btnStart.disabled = disableAll || !(state === 'READY' || state === 'COMPLETED' || state === 'STOPPED');
  els.btnPause.disabled = disableAll || state !== 'TYPING';
  els.btnResume.disabled = disableAll || state !== 'PAUSED';
  els.btnStop.disabled = disableAll || !(state === 'TYPING' || state === 'PAUSED');

  // After a run finishes, ask the device to return to READY so Start
  // re-enables cleanly instead of requiring a manual refresh.
  if (state === 'COMPLETED' || state === 'STOPPED') {
    setTimeout(() => send({ type: 'reset' }), 400);
  }
}

// ---------------------------------------------------------------------------
// Button wiring
// ---------------------------------------------------------------------------
els.btnStart.addEventListener('click', () => {
  const text = els.textInput.value;
  if (text.length === 0) {
    showMessage('Nothing to type — the text box is empty.', 'error');
    return;
  }
  send({ type: 'start', text, wpm: currentWpm() });
});

els.btnPause.addEventListener('click', () => send({ type: 'pause' }));
els.btnResume.addEventListener('click', () => send({ type: 'resume' }));
els.btnStop.addEventListener('click', () => send({ type: 'stop' }));

els.btnClear.addEventListener('click', () => {
  if (lastKnownState === 'TYPING' || lastKnownState === 'PAUSED') {
    showMessage('Stop the current job before clearing the text.', 'error');
    return;
  }
  els.textInput.value = '';
  updateLocalCounters();
});

els.btnConnect.addEventListener('click', connect);

// ---------------------------------------------------------------------------
// Init
// ---------------------------------------------------------------------------
updateLocalCounters();
setButtonsForState('DISCONNECTED');
connect();
