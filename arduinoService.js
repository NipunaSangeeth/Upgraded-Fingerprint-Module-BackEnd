// server/arduinoService.js
const { SerialPort } = require('serialport');
const { ReadlineParser } = require('@serialport/parser-readline');

// CONFIGURATION
const ARDUINO_PORT = '/dev/tty.usbmodem11201'; // CHECK THIS!
const BAUD_RATE = 9600;

let port = null;
let parser = null;

const initSerial = (io) => {
    try {
        port = new SerialPort({ path: ARDUINO_PORT, baudRate: BAUD_RATE });
        parser = port.pipe(new ReadlineParser({ delimiter: '\r\n' }));

        console.log(`🔌 Connecting to Arduino at ${ARDUINO_PORT}...`);

        port.on('open', () => {
            console.log('✅ Serial Port Connected');
            setTimeout(() => console.log('🚀 Arduino Ready'), 2000);
        });

        // HANDLE INCOMING MESSAGES FROM ARDUINO
        parser.on('data', (line) => {
            const msg = line.trim();
            console.log(`[Arduino]: ${msg}`);

            // 1. Instructions (Place finger, Remove finger)
            if (msg.startsWith("MSG:")) {
                io.emit('status_update', msg.substring(4));
            }
            // 2. Enrollment Success
            else if (msg.startsWith("SUCCESS:")) {
                const id = parseInt(msg.split(":")[1]);
                io.emit('enroll_complete', { success: true, fingerId: id });
            }
            // 3. Login Match
            else if (msg.startsWith("MATCH:")) {
                const id = parseInt(msg.split(":")[1]);
                io.emit('scan_match', { fingerId: id });
            }
            // 4. No Match
            else if (msg === "NOMATCH") {
                io.emit('scan_fail', "Fingerprint not recognized");
            }
        });

        port.on('error', (err) => {
            console.error("❌ Serial Error:", err.message);
        });

    } catch (error) {
        console.error("❌ Setup Error. Is Arduino plugged in?");
    }
};

const sendCommand = (command) => {
    if (port) {
        port.write(command + '\n');
        console.log(`[Node -> Arduino]: ${command}`);
    } else {
        console.warn("⚠️ Cannot send command: Port not open");
    }
};

module.exports = { initSerial, sendCommand };