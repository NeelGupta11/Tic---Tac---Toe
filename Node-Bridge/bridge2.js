// bridge.js
const WebSocket = require('ws');
const net = require('net');

const WS_PORT = 3000;            // WebSocket server port (browser connects here)
const TCP_HOST = '127.0.0.1';    // C++ server host
const TCP_PORT = 8080;          // C++ server port

const wss = new WebSocket.Server({ port: WS_PORT }, () => {
  console.log(`WebSocket server listening on ws://localhost:${WS_PORT}`);
});

wss.on('connection', (ws, req) => {
  console.log('New WS client connected. Creating TCP connection to C++ server...');

  // Create a TCP socket that connects to C++ server
  const tcp = net.connect({ host: TCP_HOST, port: TCP_PORT }, () => {
    console.log('TCP connected to C++ server');
  });

  // Forward TCP -> WebSocket (binary)
  tcp.on('data', (data) => {
    // `data` is a Buffer. Send as binary to browser.
    // const buf = new Uint8Array(data.data);
    let data1=JSON.parse(data.toString());
    console.log(data1)

    if (ws.readyState === WebSocket.OPEN) {
      ws.send(data);
    }
  });

  tcp.on('end', () => {
    console.log('TCP connection closed by C++ server');
    if (ws.readyState === WebSocket.OPEN) ws.close();
  });

  tcp.on('error', (err) => {
    console.error('TCP error:', err.message);
    if (ws.readyState === WebSocket.OPEN) ws.close();
  });

  // Forward WebSocket -> TCP
  ws.on('message', (message) => {
    // Browser can send either JSON (text) or binary.
    // console.log(message.toString());
    if (typeof message === 'object') {
      // Expect JSON like: {"move":5}
      try {
        
        const obj = JSON.parse(message);
        if(obj.mode){
          const buf = Buffer.alloc(4);
          buf.writeInt32LE(obj.mode, 0);
        //   console.log(buf);
          tcp.write(buf);
        }
        else if(obj.roomID){
        //   console.log("hello");
          const buf = Buffer.alloc(4);
          buf.writeInt32LE(obj.roomID, 0);
          console.log(buf);
          tcp.write(buf);
        }
        else if (typeof obj.move === 'number') {
          // Convert number to 4-byte little-endian int
          const buf = Buffer.alloc(4);
          buf.writeInt32LE(obj.move, 0);
          tcp.write(buf);
        } else {
          // If some other command, you can handle here
          // e.g. send raw string to TCP if needed:
          // tcp.write(message);
        }
      } catch (e) {
        console.warn('Invalid JSON from WS client:', message);
      }
    } else if(typeof message ==="string"){
      try {
        tcp.write(message);
      } catch (e) {
        console.warn('Invalid JSON from WS client:', message);
      }
    }
    else if (Buffer.isBuffer(message)) {
      // If browser sends binary (e.g., already packed), forward raw
      tcp.write(message);
    } else {
      // Ignore other types
    }
  });

  ws.on('close', () => {
    console.log('WS client disconnected. Closing TCP socket.');
    tcp.end();
  });

  ws.on('error', (err) => {
    console.error('WS error:', err.message);
    tcp.end();
  });
});
