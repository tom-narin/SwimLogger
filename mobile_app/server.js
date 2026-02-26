/**
 * @file server.js
 * @brief SwimLogger Pro Backend Server
 * 
 * Responsibilities:
 * - Handle Socket.IO connections from ESP32s and Web Dashboards
 * - Track real-time swimmer state and lap data
 * - Automatically save session data to JSON files
 * - Manage session history and renaming
 */

const express = require('express');
const http = require('http');
const { Server } = require('socket.io');
const path = require('path');
const fs = require('fs');

const app = express();
const server = http.createServer(app);
const io = new Server(server, {
    cors: { origin: "*" }
});

// Ensure directory for saved sessions exists
const SESSIONS_DIR = path.join(__dirname, 'saved_sessions');
if (!fs.existsSync(SESSIONS_DIR)) {
    fs.mkdirSync(SESSIONS_DIR);
}

app.use(express.static(path.join(__dirname, 'public')));

let swimmers = {}; // Stores active state for each swimmer
let swimmerNames = {}; // Maps ID to Name for persistence
let sessions = []; // Historical sessions storage

/**
 * Safely parses incoming data from ESP32 (handles both JSON and objects)
 */
const getPayload = (data) => {
    if (typeof data === 'object') return data;
    try {
        return JSON.parse(data);
    } catch (e) {
        console.error("Failed to parse payload:", data);
        return null;
    }
};

io.on('connection', (socket) => {
    console.log('New connection:', socket.id);

    // Initial Join Event (from ESP32 or Dashboard)
    socket.on('join', (data) => {
        const payload = getPayload(data);
        if (payload && payload.type === 'swimmer') {
            console.log(`Swimmer connected: ${payload.id}`);
            
            // Re-use existing swimmer data if they reconnect
            if (!swimmers[payload.id]) {
                swimmers[payload.id] = {
                    id: payload.id,
                    name: swimmerNames[payload.id] || payload.id,
                    status: 'CONNECTED',
                    laps: [],
                    startTime: null,
                    totalTime: 0,
                    lastUpdate: Date.now()
                };
            } else {
                swimmers[payload.id].status = 'CONNECTED';
                swimmers[payload.id].name = swimmerNames[payload.id] || payload.id;
                swimmers[payload.id].lastUpdate = Date.now();
            }
            io.emit('update_all', swimmers);
            io.emit('update_history', sessions);
        } else if (payload && payload.type === 'dashboard') {
            // Send current state to a newly opened dashboard
            socket.emit('update_all', swimmers);
            socket.emit('update_history', sessions);
        }
    });

    // Rename Swimmer (from Dashboard)
    socket.on('rename_swimmer', (data) => {
        const payload = getPayload(data); // { id, newName }
        if (payload && payload.id && payload.newName) {
            swimmerNames[payload.id] = payload.newName;
            if (swimmers[payload.id]) {
                swimmers[payload.id].name = payload.newName;
            }
            io.emit('update_all', swimmers);
        }
    });

    // Archive & Save Session (from Dashboard)
    socket.on('save_session', (data) => {
        const payload = getPayload(data); // { sessionName }
        const sessionTitle = payload.sessionName || "Unnamed Session";
        const timestamp = new Date().toISOString().replace(/[:.]/g, '-').slice(0, 19);
        
        const sessionRecord = {
            name: sessionTitle,
            date: new Date().toISOString(),
            data: JSON.parse(JSON.stringify(swimmers))
        };
        sessions.push(sessionRecord);

        // Save individual JSON files for each swimmer
        Object.keys(swimmers).forEach(id => {
            const s = swimmers[id];
            if (s.laps.length > 0 || s.totalTime > 0) {
                const safeName = (s.name || id).replace(/[^a-z0-9]/gi, '_');
                const safeSession = sessionTitle.replace(/[^a-z0-9]/gi, '_');
                const fileName = `${safeName}-${safeSession}-${timestamp}.json`;
                const filePath = path.join(SESSIONS_DIR, fileName);
                
                const fileData = {
                    swimmerId: id,
                    swimmerName: s.name || id,
                    sessionName: sessionTitle,
                    date: sessionRecord.date,
                    totalTime: s.totalTime,
                    laps: s.laps
                };

                fs.writeFileSync(filePath, JSON.stringify(fileData, null, 2));
                console.log(`>>> Saved session file: ${fileName}`);
            }
        });
        
        // Reset state for new session
        Object.keys(swimmers).forEach(id => {
            swimmers[id].laps = [];
            swimmers[id].totalTime = 0;
            swimmers[id].status = 'CONNECTED';
            swimmers[id].startTime = null;
        });
        
        io.emit('update_all', swimmers);
        io.emit('update_history', sessions);
    });

    // Edit Historical Session Name
    socket.on('rename_session', (data) => {
        const payload = getPayload(data); // { index, newName }
        if (payload && sessions[payload.index]) {
            sessions[payload.index].name = payload.newName;
            io.emit('update_history', sessions);
        }
    });

    // Session Start (from ESP32)
    socket.on('session_start', (data) => {
        const payload = getPayload(data);
        if (payload && swimmers[payload.id]) {
            swimmers[payload.id].status = 'RUNNING';
            swimmers[payload.id].startTime = payload.timestamp;
            swimmers[payload.id].totalTime = 0;
            swimmers[payload.id].laps = [];
            io.emit('update_all', swimmers);
        }
    });

    // 1-Second Time Sync (from ESP32)
    socket.on('time_update', (data) => {
        const payload = getPayload(data);
        if (payload && swimmers[payload.id]) {
            swimmers[payload.id].totalTime = payload.elapsed;
            swimmers[payload.id].lastUpdate = Date.now();
            io.emit('update_all', swimmers);
        }
    });

    // Lap Completion (from ESP32)
    socket.on('lap_completed', (data) => {
        const payload = getPayload(data);
        if (payload && swimmers[payload.id]) {
            swimmers[payload.id].laps.push({
                lap: payload.lap,
                duration: payload.duration
            });
            io.emit('update_all', swimmers);
        }
    });

    // Session Stop (from ESP32)
    socket.on('session_stop', (data) => {
        const payload = getPayload(data);
        if (payload && swimmers[payload.id]) {
            swimmers[payload.id].status = 'STOPPED';
            swimmers[payload.id].totalTime = payload.total;
            io.emit('update_all', swimmers);
        }
    });

    socket.on('disconnect', () => {
        console.log('User disconnected');
    });
});

const PORT = 3000;
server.listen(PORT, '0.0.0.0', () => {
    console.log(`Server running on http://localhost:${PORT}`);
});
