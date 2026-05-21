const ws = new WebSocket("ws://127.0.0.1:3000");
ws.binaryType = "arraybuffer";

const boardDiv = document.getElementById("board");
const statusDiv = document.getElementById("status");
let mySymbol = null;
const a1 = document.getElementById("a1");
const a2 = document.getElementById("a2");
const cells = [];

// Create board cells
for (let i = 0; i < 9; i++) {
    const cell = document.createElement("div");
    cell.classList.add("cell");
    cell.dataset.index = i;

    cell.addEventListener("click", () => {
        if (ws.readyState === WebSocket.OPEN && mySymbol && !cell.classList.contains("disabled")) {
            ws.send(JSON.stringify({ move: i + 1 }));
        }
    });

    boardDiv.appendChild(cell);
    cells.push(cell);
}

// Get mode and roomID from URL
const params = new URLSearchParams(window.location.search);
const mode = params.get("mode");
const roomID = params.get("roomID");
console.log(mode);
// Send mode/roomID after WS open
ws.onopen = () => {
    if (mode === "1") ws.send('{"mode":1}'); // random
    else if (mode === "2") ws.send('{"mode":2}'); // create
    else if (mode === "3") {
        ws.send('{"mode":3}');
        ws.send(`{"roomID":${roomID}}`);
    }
    statusDiv.innerText = "Connected.";
};

// Handle messages
ws.onmessage = (ev) => {
    const buf = new Uint8Array(event.data); // 11-byte board buffer
    // Convert to string (for JSON-safe usage)
    const boardStr = String.fromCharCode(...buf);
    const json_msg =JSON.parse(boardStr);
    // console.log(json_msg.data);
    // console.log(json_msg.datatype);
    // Symbol assignment
    if (json_msg.datatype === "symbol") {
        mySymbol = json_msg.data[0];
        statusDiv.innerText = `You are: ${json_msg.data[0]}`;
        return;
    }
    if (json_msg.datatype === "roomID") {
        a2.innerText="RoomID: "+json_msg.data;
    }
    // Game update
    if (json_msg.datatype === "board") {
        for (let i = 0; i < 9; i++) {
            const ch = json_msg.data[i];
            // console.log(ch);
            cells[i].innerText = (ch === 'X' || ch === 'O') ? ch : '';
            if (ch === 'X' || ch === 'O') cells[i].classList.add("disabled");
            else cells[i].classList.remove("disabled");
        }

        const turn = json_msg.data[9];
        const status = json_msg.data[10];
        // console.log(status)
        if (status === 'C') {
            console.log(mySymbol+turn);
            if (turn === mySymbol) a1.innerText = `Your turn (${mySymbol})`;
            else a1.innerText = `Opponent's turn (${turn})`;
        } else if (status === 'W') {
            a1.innerText = mySymbol === turn ? "You have won" : "You have lost";
            cells.forEach(c => c.classList.add("disabled"));
        } else if (status === 'D') {
            a1.innerText = "Draw!";
            cells.forEach(c => c.classList.add("disabled"));
        }
    }
};

ws.onclose = () => {
    statusDiv.innerText = "Disconnected from server";
    cells.forEach(c => c.classList.add("disabled"));
};

ws.onerror = (err) => {
    console.error("WS error:", err);
    statusDiv.innerText = "WebSocket error!";
};

// ws.onmessage = (ev) => {
//     const buf = new Uint8Array(ev.data);
//     console.log(buf.length);
//     // Symbol assignment
//     if (buf.length === 1) {
//         mySymbol = String.fromCharCode(buf[0]);
//         statusDiv.innerText = `You are: ${mySymbol}`;
//         return;
//     }

//     // Game update
//     if (buf.length === 11) {
//         for (let i = 0; i < 9; i++) {
//             const ch = String.fromCharCode(buf[i]);
//             cells[i].innerText = (ch === 'X' || ch === 'O') ? ch : '';
//             if (ch === 'X' || ch === 'O') cells[i].classList.add("disabled");
//             else cells[i].classList.remove("disabled");
//         }

//         const turn = String.fromCharCode(buf[9]);
//         const status = String.fromCharCode(buf[10]);

//         if (status === 'C') {
//             if (turn === mySymbol) a1.innerText = `Your turn (${mySymbol})`;
//             else a1.innerText = `Opponent's turn (${turn})`;
//         } else if (status === 'W') {
//             a1.innerText = mySymbol === turn ? "You have lost" : "You have won";
//             cells.forEach(c => c.classList.add("disabled"));
//         } else if (status === 'D') {
//             a1.innerText = "Draw!";
//             cells.forEach(c => c.classList.add("disabled"));
//         }
//     }
// };
