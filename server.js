// server/server.js
const express = require("express");
const http = require("http");
const { Server } = require("socket.io");
const cors = require("cors");
const { initSerial, sendCommand } = require("./arduinoService");
const { users } = require("./database");

const app = express();
app.use(cors());
app.use(express.json());

const server = http.createServer(app);
const io = new Server(server, { cors: { origin: "*" } });

// --- INITIALIZE HARDWARE ---
initSerial(io);

// --- API ROUTES ---

// 1. REGISTER NEW USER (Enrollment)
app.post("/api/enroll/start", (req, res) => {
  const { name, regNo } = req.body;

  // Generate a simple ID for the sensor (1-127)
  // In real app, you'd check which IDs are free in DB
  const sensorSlotId = users.length + 1;

  users.push({
    id: Date.now(),
    name,
    regNo,
    fingerId: sensorSlotId,
    voted: false,
  });

  // Tell Arduino to start enrolling this ID
  sendCommand(`ENROLL:${sensorSlotId}`);

  res.json({
    success: true,
    message: "Enrollment started",
    slotId: sensorSlotId,
  });
});

// 2. ACTIVATE LOGIN MODE (Voting Day)
app.post("/api/mode/login", (req, res) => {
  sendCommand("SEARCH_MODE");
  res.json({ success: true, message: "System is in Login Mode" });
});

// 3. LOGIN CHECK (When Arduino finds a match, frontend asks "Who is this?")
app.post("/api/login/verify", (req, res) => {
  const { fingerId } = req.body;

  const user = users.find((u) => u.fingerId === fingerId);

  if (user) {
    res.json({ success: true, user });
  } else {
    res.status(404).json({
      success: false,
      message: "Fingerprint valid, but User not found in DB",
    });
  }
});

// 4. GET ALL USERS (For Admin Panel)
app.get("/api/users", (req, res) => {
  res.json(users);
});

// 5. CANCEL OPERATION
app.post("/api/cancel", (req, res) => {
  sendCommand("CANCEL");
  res.json({ success: true });
});

// --- START SERVER ---
const PORT = 5001;
server.listen(PORT, () => {
  console.log(`
    🚀 SERVER RUNNING
    -----------------------
    Url: http://localhost:${PORT}
    OS:  Mac/Linux
    -----------------------
    `);
});
