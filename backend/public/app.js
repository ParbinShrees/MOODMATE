const connectionPill = document.getElementById('connectionPill');
const connectionText = document.getElementById('connectionText');
const robotScreen = document.getElementById('robotScreen');
const previewFaceName = document.getElementById('previewFaceName');
const previewModeName = document.getElementById('previewModeName');
const messageInput = document.getElementById('messageInput');
const charCount = document.getElementById('charCount');
const toastElement = document.getElementById('toast');

let socket = null;
let reconnectDelay = 1000;
let robotOnline = false;
let currentFace = 'happy';
let currentMode = 'face';
let toastTimer = null;

const faceNames = {
  happy: 'Happy face', sad: 'Sad face', angry: 'Angry face', sleepy: 'Sleepy face',
  surprised: 'Surprised face', excited: 'Sparkle face', love: 'Love face', neutral: 'Wink face'
};
const modeNames = { face: 'Face mode', clock: 'Clock mode', message: 'Note mode' };

function showToast(message) {
  toastElement.textContent = message;
  toastElement.classList.add('show');
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => toastElement.classList.remove('show'), 2600);
}

function setConnection(online, label) {
  robotOnline = online;
  connectionPill.classList.toggle('online', online);
  connectionPill.classList.toggle('offline', !online && label === 'Robot offline');
  connectionText.textContent = label || (online ? 'Robot online' : 'Robot offline');
  connectionPill.setAttribute('aria-label', `MoodMate connection: ${connectionText.textContent}`);
}

function updatePreview() {
  robotScreen.dataset.face = currentFace;
  robotScreen.dataset.mode = currentMode;
  const previewMessage = messageInput.value.trim() || 'You have got this.';
  robotScreen.dataset.message = previewMessage;
  robotScreen.querySelector('.screen-message strong').textContent = previewMessage;
  const screenLabel = currentMode === 'face'
    ? `${faceNames[currentFace] || 'Robot face'} preview`
    : `${modeNames[currentMode] || 'Display'} preview`;
  robotScreen.setAttribute('aria-label', screenLabel);
  previewFaceName.textContent = faceNames[currentFace] || 'Robot face';
  previewModeName.textContent = modeNames[currentMode] || 'Face mode';
  document.querySelectorAll('.face-button').forEach((button) => {
    const active = button.dataset.face === currentFace;
    button.classList.toggle('active', active);
    button.setAttribute('aria-pressed', String(active));
  });
  document.querySelectorAll('.mode-button').forEach((button) => {
    const active = button.dataset.mode === currentMode;
    button.classList.toggle('active', active);
    button.setAttribute('aria-pressed', String(active));
  });
  document.querySelectorAll('.mood-chip').forEach((button) => {
    const active = button.dataset.mood === currentFace;
    button.classList.toggle('active', active);
    button.setAttribute('aria-pressed', String(active));
  });
}

function sendCommand(command) {
  if (!socket || socket.readyState !== WebSocket.OPEN) {
    showToast('Controller is reconnecting. Try again in a moment.');
    return;
  }
  socket.send(JSON.stringify(command));
}

function selectFace(face) {
  currentFace = face;
  currentMode = 'face';
  updatePreview();
  sendCommand({ type: 'set_face', face });
}

function selectMode(mode) {
  currentMode = mode;
  updatePreview();
  sendCommand({ type: 'set_mode', mode });
}

function connect() {
  const backendUrl = new URL(window.MOODMATE_BACKEND_URL || location.origin);
  backendUrl.protocol = backendUrl.protocol === 'https:' ? 'wss:' : 'ws:';
  backendUrl.pathname = '/client';
  backendUrl.search = '';
  backendUrl.hash = '';
  socket = new WebSocket(backendUrl.toString());

  socket.addEventListener('open', () => {
    reconnectDelay = 1000;
    setConnection(robotOnline, robotOnline ? 'Robot online' : 'Waiting for MoodMate');
  });

  socket.addEventListener('message', (event) => {
    let data;
    try { data = JSON.parse(event.data); } catch { return; }

    if (data.type === 'robot_status') {
      setConnection(Boolean(data.online), data.online ? 'Robot online' : 'Robot offline');
      if (data.state) {
        if (data.state.face && faceNames[data.state.face]) currentFace = data.state.face;
        if (data.state.mode && modeNames[data.state.mode]) currentMode = data.state.mode;
        updatePreview();
      }
    } else if (data.type === 'command_result') {
      showToast(data.message || (data.ok ? 'Command sent.' : 'Could not send command.'));
    } else if (data.type === 'state_update') {
      if (data.command?.type === 'set_face') currentFace = data.command.face;
      if (data.command?.type === 'set_mode') currentMode = data.command.mode;
      if (data.command?.type === 'set_message') currentMode = 'message';
      updatePreview();
    }
  });

  socket.addEventListener('close', () => {
    setConnection(false, 'Reconnecting...');
    setTimeout(connect, reconnectDelay);
    reconnectDelay = Math.min(reconnectDelay * 1.7, 10000);
  });

  socket.addEventListener('error', () => {
    setConnection(false, 'Connection issue');
    socket.close();
  });
}

document.querySelectorAll('.face-button').forEach((button) => {
  button.addEventListener('click', () => selectFace(button.dataset.face));
});

document.querySelectorAll('.mode-button').forEach((button) => {
  button.addEventListener('click', () => selectMode(button.dataset.mode));
});

document.querySelectorAll('.mood-chip').forEach((button) => {
  button.addEventListener('click', () => selectFace(button.dataset.mood));
});

messageInput.addEventListener('input', () => {
  charCount.textContent = `${messageInput.value.length} / 84 characters`;
  updatePreview();
});

document.getElementById('sendMessage').addEventListener('click', () => {
  const message = messageInput.value.trim();
  if (!message) {
    showToast('Write a message first.');
    return;
  }
  currentMode = 'message';
  updatePreview();
  sendCommand({ type: 'set_message', message });
});

function updateClockPreview() {
  const now = new Date();
  const time = now.toLocaleTimeString([], { hour: '2-digit', minute: '2-digit', hour12: false });
  const date = now.toLocaleDateString([], { weekday: 'short', day: '2-digit', month: 'short' }).toUpperCase();
  document.querySelector('.screen-clock strong').textContent = time;
  document.querySelector('.screen-clock span').textContent = date;
}

updateClockPreview();
setInterval(updateClockPreview, 15000);
updatePreview();
connect();
