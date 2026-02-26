const { io } = require("socket.io-client");

const socket = io("http://localhost:3000");

const swimmerId = "Mock-Swimmer-01";

socket.on("connect", () => {
    console.log(`Connected as ${swimmerId}`);
    
    // 1. Join
    socket.emit("join", JSON.stringify({ type: "swimmer", id: swimmerId }));

    // 2. Start Session after 1s
    setTimeout(() => {
        console.log("Starting session...");
        socket.emit("session_start", JSON.stringify({ id: swimmerId, timestamp: Date.now() }));
    }, 1000);

    // 3. Send 3 laps every 2s
    let lap = 1;
    const lapInterval = setInterval(() => {
        const duration = 1500 + Math.random() * 500; // ~1.5s - 2.0s
        console.log(`Sending Lap ${lap}: ${duration.toFixed(0)}ms`);
        socket.emit("lap_completed", JSON.stringify({ id: swimmerId, lap: lap, duration: duration }));
        
        lap++;
        if (lap > 3) {
            clearInterval(lapInterval);
            
            // 4. Stop Session
            setTimeout(() => {
                console.log("Stopping session...");
                socket.emit("session_stop", JSON.stringify({ id: swimmerId, total: 6000 }));
                console.log("Test Complete. Disconnecting...");
                socket.disconnect();
                process.exit(0);
            }, 1000);
        }
    }, 2000);
});
