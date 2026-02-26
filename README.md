# SwimLogger Pro 🏊‍♂️⏱️

A professional-grade, multi-swimmer timing system using ESP32, Socket.IO, and a modern Web Dashboard.

## 🚀 Features
- **Real-time Synchronization**: Live 1-second timer updates from the pool to the dashboard.
- **Auto-Save**: Every session is automatically saved as a unique JSON file (`Swimmer-Session-Date.json`).
- **WiFiManager**: No hardcoded credentials! Change WiFi networks or the Server IP via a mobile setup portal.
- **Smart History**: Archive sessions, rename swimmers, and manage multiple practice groups.
- **Audio Feedback**: Voice prompts for "Start", "Laps", and "Stop" through the ESP32 Audio Kit.

## 🛠 Hardware Setup
- **Microcontroller**: ESP32 (designed for AI-Thinker Audio Kit / ES8388).
- **Buttons**: 
  - **Start/Lap (Pin 23)**: Start the session or record a new lap.
  - **Stop (Pin 18)**: End the session. **Hold for 5 seconds** to enter WiFi Config Mode.
- **Audio**: Connect a speaker or headphones to the onboard jack.

## 📶 WiFi & Server Configuration
1. Power on the device.
2. If it can't connect, or if you **hold the Stop button for 5 seconds**, it creates a hotspot: **"SwimLogger-Setup"**.
3. Connect your phone to this hotspot.
4. Open the configuration page (usually pops up automatically).
5. Enter your WiFi credentials and the **IP Address of your Server** (e.g., your computer's IP or `192.168.43.1` for Phone Hotspots).

## 🖥 Dashboard Usage
1. Open `http://<YOUR_IP>:3000` in any browser.
2. **Rename Swimmers**: Click on a swimmer's ID (e.g., `Swimmer-D8B2E4`) to give them a name.
3. **Auto-Fill Session**: Click the person icon next to "Session Name" to quickly name the session based on active swimmers.
4. **Finish & Save**: Click to archive the current data. It will appear in the History list and save a JSON file to the `mobile_app/saved_sessions` folder.

## 📦 Installation
### ESP32 (Firmware)
1. Install [PlatformIO](https://platformio.org/).
2. Run `pio run --target upload`.

### Dashboard (Server)
1. Install [Node.js](https://nodejs.org/).
2. Navigate to `mobile_app` folder.
3. Run `npm install`.
4. Run `node server.js`.

---
*Developed for professional swim coaching and performance tracking.*
