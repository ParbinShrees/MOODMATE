const path = require('path');
const http = require('http');
const express = require('express');
const { WebSocketServer, WebSocket } = require('ws');

const PORT = Number(process.env.PORT || 3000);
const app = express();
const server = http.createServer(app);
const wss = new WebSocketServer({ noServer: true });

app.use(express.static(path.join(__dirname, 'public')));
app.get('/health', (_req, res) => {
  res.json({
    ok: true,
    service: 'MoodMate',
    robotOnline: Boolean(robotSocket && robotSocket.readyState === WebSocket.OPEN),
    state: currentDeviceState
  });
});

let robotSocket = null;
let lastCommand = { type: 'set_face', face: 'happy' };
let currentDeviceState = { online: false, face: 'happy', mode: 'face', displayReady: null };
const browserClients = new Set();

const allowedFaces = new Set(['happy', 'sad', 'angry', 'sleepy', 'surprised', 'excited', 'love', 'neutral']);
const allowedModes = new Set(['face', 'clock', 'message']);

function sendJson(socket, payload) {
  if (socket && socket.readyState === WebSocket.OPEN) {
    socket.send(JSON.stringify(payload));
  }
}

function broadcast(payload) {
  for (const client of browserClients) sendJson(client, payload);
}

function sendCommandToRobot(command) {
  if (!robotSocket || robotSocket.readyState !== WebSocket.OPEN) return false;
  sendJson(robotSocket, command);
  return true;
}

function validCommand(input) {
  if (!input || typeof input !== 'object' || typeof input.type !== 'string') return null;

  if (input.type === 'set_face' && allowedFaces.has(input.face)) {
    return { type: 'set_face', face: input.face };
  }
  if (input.type === 'set_mode' && allowedModes.has(input.mode)) {
    return { type: 'set_mode', mode: input.mode };
  }
  if (input.type === 'set_message' && typeof input.message === 'string') {
    const message = input.message.replace(/[\r\n\u0000-\u001f]/g, ' ').trim().slice(0, 84);
    if (!message) return null;
    return { type: 'set_message', message };
  }
  return null;
}

server.on('upgrade', (request, socket, head) => {
  const pathname = new URL(request.url, `http://${request.headers.host || 'localhost'}`).pathname;
  if (pathname !== '/esp32' && pathname !== '/client') {
    socket.destroy();
    return;
  }
  wss.handleUpgrade(request, socket, head, (ws) => {
    ws.pathname = pathname;
    wss.emit('connection', ws, request);
  });
});

wss.on('connection', (ws) => {
  if (ws.pathname === '/esp32') {
    if (robotSocket && robotSocket.readyState === WebSocket.OPEN) {
      robotSocket.close(4000, 'A newer robot connection replaced this one');
    }
    robotSocket = ws;
    currentDeviceState.online = true;
    sendJson(ws, lastCommand);
    broadcast({ type: 'robot_status', online: true, state: currentDeviceState });
    console.log('ESP32-C3 connected');
  } else {
    browserClients.add(ws);
    sendJson(ws, { type: 'robot_status', online: Boolean(robotSocket && robotSocket.readyState === WebSocket.OPEN), state: currentDeviceState });
    console.log('Mobile/web controller connected');
  }

  ws.on('message', (raw) => {
    let message;
    try {
      message = JSON.parse(raw.toString());
    } catch (_error) {
      return;
    }

    if (ws.pathname === '/client') {
      const command = validCommand(message);
      if (!command) {
        sendJson(ws, { type: 'command_result', ok: false, message: 'Invalid command.' });
        return;
      }
      lastCommand = command;
      const sent = sendCommandToRobot(command);
      sendJson(ws, { type: 'command_result', ok: sent, message: sent ? 'Sent to MoodMate.' : 'Robot is offline. The command is saved and will be sent when it reconnects.' });
      if (command.type === 'set_face') currentDeviceState.face = command.face;
      if (command.type === 'set_mode') currentDeviceState.mode = command.mode;
      if (command.type === 'set_message') currentDeviceState.mode = 'message';
      broadcast({ type: 'state_update', command, robotOnline: sent });
    } else if (ws.pathname === '/esp32') {
      if (message.type === 'device_status') {
        currentDeviceState.online = true;
        if (typeof message.face === 'string' && allowedFaces.has(message.face)) currentDeviceState.face = message.face;
        if (typeof message.mode === 'string' && allowedModes.has(message.mode)) currentDeviceState.mode = message.mode;
        if (typeof message.display_ready === 'boolean') currentDeviceState.displayReady = message.display_ready;
        broadcast({ type: 'robot_status', online: true, state: currentDeviceState });
      }
    }
  });

  ws.on('close', () => {
    if (ws.pathname === '/esp32') {
      if (robotSocket !== ws) return;
      robotSocket = null;
      currentDeviceState.online = false;
      broadcast({ type: 'robot_status', online: false, state: currentDeviceState });
      console.log('ESP32-C3 disconnected');
    } else {
      browserClients.delete(ws);
      console.log('Mobile/web controller disconnected');
    }
  });
});

server.listen(PORT, '0.0.0.0', () => {
  console.log(`MoodMate web app: http://localhost:${PORT}`);
  console.log(`WebSocket endpoints: /client and /esp32 on port ${PORT}`);
  console.log('For phone access, use your laptop Wi-Fi IPv4 address instead of localhost.');
});
