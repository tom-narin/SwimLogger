#include <Arduino.h>
/**
 * @file main.cpp
 * @brief ESP32 SwimLogger Firmware
 * 
 * Features:
 * - Dynamic WiFi & Server IP config via WiFiManager
 * - Live 1-second timer sync via Socket.IO
 * - Button-triggered Lap and Session management
 * - Long-press (5s) on Stop button to reset WiFi
 */

#include <WiFi.h>
#include <ESP32Ping.h>
#include <LittleFS.h>
#include <SwimSocketClient.h>
#include <WiFiManager.h>
#include <Preferences.h>
#include "AudioTools.h"
#include "AudioCodecs/CodecMP3MAD.h"
#include "AudioLibs/AudioBoardStream.h"
#include "AudioLibs/AudioSourceLittleFS.h"

// Global Settings stored in NVS (Non-Volatile Storage)
char socket_server[40] = "192.168.1.121"; 
int socket_port = 3000;

Preferences preferences;
WiFiManager wm;
SwimSocketClient socket; 
String deviceID;

// Audio Hardware Objects
AudioBoardStream *kit = nullptr;
AudioSourceLittleFS *source = nullptr;
MP3DecoderMAD *decoder = nullptr;
AudioPlayer *player = nullptr;

// Pin Definitions for AI-Thinker Audio Kit
const int START_LAP_BUTTON_PIN = 23; 
const int FINAL_STOP_BUTTON_PIN = 18;
const int RED_LED_PIN          = 22;
const int PA_ENABLE_PIN        = 21;

// Timing State Variables
bool timerRunning = false;
unsigned long sessionStartTime = 0;
unsigned long lastLapTime = 0;
int lapCount = 0;

/**
 * Plays an MP3 file from LittleFS
 * @param name Filename without extension
 */
void playMP3(const char* name) {
    char path[32];
    if (name[0] == '/') {
        snprintf(path, sizeof(path), "%s", name);
    } else {
        snprintf(path, sizeof(path), "/%s.mp3", name);
    }
    
    if (player->isActive()) player->stop();
    player->setAutoNext(false);
    player->setPath(path);
}

/**
 * Sends a JSON event to the Socket.IO server
 */
void sendSocketEvent(const char* event, String payload) {
    if (WiFi.status() == WL_CONNECTED) {
        String json = "{\"id\":\"" + deviceID + "\", " + payload + "}";
        socket.emit(event, json.c_str());
    }
}

/**
 * Handles Start and Lap button logic
 */
void triggerStartLap() {
    unsigned long now = millis();
    if (!timerRunning) {
        // Initial Start
        timerRunning = true;
        sessionStartTime = now;
        lastLapTime = now;
        lapCount = 0;
        sendSocketEvent("session_start", "\"timestamp\":" + String(now));
        playMP3("start");
    } else {
        // Lap Recorded
        lapCount++;
        unsigned long dur = now - lastLapTime;
        lastLapTime = now;
        sendSocketEvent("lap_completed", "\"lap\":" + String(lapCount) + ", \"duration\":" + String(dur));
        
        // Play lap number audio
        if (lapCount <= 20) {
            char filename[10];
            snprintf(filename, sizeof(filename), "lap%02d", lapCount);
            playMP3(filename);
        } else {
            playMP3("lap");
        }
    }
}

/**
 * Handles Final Stop button logic
 */
void triggerStop() {
    if (timerRunning) {
        unsigned long now = millis();
        lapCount++;
        unsigned long lastDur = now - lastLapTime;
        unsigned long totalTime = now - sessionStartTime;
        sendSocketEvent("session_stop", "\"final_lap\":" + String(lastDur) + ", \"total\":" + String(totalTime));
        timerRunning = false;
        playMP3("stop");
    }
}

// Button callback wrappers
void onStartLap(bool pressed, int pin, void* ref) { if (pressed) triggerStartLap(); }
void onStop(bool pressed, int pin, void* ref) { if (pressed) triggerStop(); }

void setup() {
    Serial.begin(115200);
    delay(1000);
    Serial.println("\n--- SwimLogger System Boot ---");

    // Load saved Server IP from memory
    preferences.begin("swim", false);
    String savedIP = preferences.getString("server_ip", "192.168.1.121");
    strncpy(socket_server, savedIP.c_str(), sizeof(socket_server));

    // Generate unique Device ID from MAC
    uint8_t mac[6];
    WiFi.macAddress(mac);
    char idBuf[13];
    snprintf(idBuf, sizeof(idBuf), "%02X%02X%02X", mac[3], mac[4], mac[5]);
    deviceID = "Swimmer-" + String(idBuf);
    Serial.println("Device ID: " + deviceID);

    pinMode(RED_LED_PIN, OUTPUT);
    digitalWrite(RED_LED_PIN, LOW); 
    pinMode(PA_ENABLE_PIN, OUTPUT);
    digitalWrite(PA_ENABLE_PIN, HIGH);

    if (!LittleFS.begin(true)) Serial.println("LittleFS Error");

    // Configure WiFiManager Setup Portal
    WiFiManagerParameter custom_server_ip("server", "Socket.IO Server IP", socket_server, 40);
    wm.addParameter(&custom_server_ip);
    wm.setSaveConfigCallback([&]() {
        strncpy(socket_server, custom_server_ip.getValue(), sizeof(socket_server));
        preferences.putString("server_ip", socket_server);
        Serial.println(">>> Config Saved. New Server IP: " + String(socket_server));
    });

    wm.setConfigPortalTimeout(180); // 3 minute timeout for portal
    if (!wm.autoConnect("SwimLogger-Setup")) {
        Serial.println("Failed to connect or hit timeout. Rebooting...");
        delay(3000);
        ESP.restart();
    }

    Serial.println("\nSUCCESS: WiFi connected.");
    
    // Initialize Socket.IO connection
    Serial.printf("Attempting to connect to Socket.IO Server at: %s:%d\n", socket_server, socket_port);
    socket.begin(socket_server, socket_port);
    socket.on("connect", [](const char * payload, size_t length) {
        Serial.println(">>> SUCCESS: Socket.IO Connected to Dashboard!");
        
        // Auto-join message on successful connection
        uint8_t mac[6];
        WiFi.macAddress(mac);
        char idBuf[13];
        snprintf(idBuf, sizeof(idBuf), "%02X%02X%02X", mac[3], mac[4], mac[5]);
        String deviceID = "Swimmer-" + String(idBuf);
        String joinMsg = "{\"type\":\"swimmer\", \"id\":\"" + deviceID + "\"}";
        socket.emit("join", joinMsg.c_str());
    });
    
    // Audio Kit Initialization
    kit = new AudioBoardStream(AudioKitEs8388V1);
    source = new AudioSourceLittleFS("/", ".mp3");
    decoder = new MP3DecoderMAD();
    player = new AudioPlayer(*source, *kit, *decoder);

    AudioLogger::instance().begin(Serial, AudioLogger::Warning);
    auto cfg = kit->defaultConfig(TX_MODE);
    cfg.sample_rate = 44100;
    cfg.channels = 2;
    cfg.bits_per_sample = 16;
    kit->begin(cfg);
    
    kit->setPAPower(true);
    player->setVolume(1.0);
    player->setAutoNext(false); 

    // Register Button Actions
    kit->addAction(START_LAP_BUTTON_PIN, onStartLap);
    kit->addAction(FINAL_STOP_BUTTON_PIN, onStop);

    playMP3("ready");
}

void loop() {
    socket.loop(); // Handle Socket.IO networking
    if (player && player->isActive() && !player->copy()) player->stop(); // Update audio stream
    if (kit) kit->processActions(); // Handle button presses

    static unsigned long lastWiFiCheck = 0;
    static unsigned long lastBlink = 0;
    static unsigned long lastTimeUpdate = 0;
    static unsigned long lastPingCheck = 0;
    static unsigned long stopBtnPressStart = 0;
    unsigned long now = millis();

    // WiFi Config Mode Reset: Hold STOP button for 5 seconds
    if (digitalRead(FINAL_STOP_BUTTON_PIN) == LOW) {
        if (stopBtnPressStart == 0) stopBtnPressStart = now;
        if (now - stopBtnPressStart > 5000) {
            Serial.println(">>> RESET: Entering Config Mode...");
            wm.resetSettings(); // Wipes WiFi credentials
            ESP.restart();      // Reboot into portal
        }
    } else {
        stopBtnPressStart = 0;
    }
    
    // Live Timer Update (Send to dashboard every 1s)
    if (timerRunning && (now - lastTimeUpdate >= 1000)) {
        lastTimeUpdate = now;
        unsigned long elapsed = now - sessionStartTime;
        sendSocketEvent("time_update", "\"elapsed\":" + String(elapsed));
    }

    // WiFi Stability Check: Ping gateway every 30s
    if (now - lastPingCheck > 30000) {
        lastPingCheck = now;
        if (WiFi.status() == WL_CONNECTED) {
            IPAddress gateway = WiFi.gatewayIP();
            if (!Ping.ping(gateway, 1)) {
                Serial.println("WiFi Gateway Unreachable. Reconnecting...");
                WiFi.disconnect();
            }
        }
    }

    // Health Log (RSSI monitoring)
    if (now - lastWiFiCheck > 10000) {
        lastWiFiCheck = now;
        if (WiFi.status() == WL_CONNECTED) {
            Serial.printf("Connection Health: WiFi RSSI: %d dBm\n", WiFi.RSSI());
        } else {
            Serial.printf("Connection Health: WiFi NOT CONNECTED (Status: %d)\n", WiFi.status());
        }
    }

    // LED Status Blinking
    unsigned long blinkInterval = 0;
    if (timerRunning) {
        blinkInterval = 125; // Fast blink: Session running
    } else if (WiFi.status() == WL_CONNECTED) {
        blinkInterval = 500; // Slow blink: Ready
    }

    if (blinkInterval > 0) {
        if (now - lastBlink >= blinkInterval) {
            lastBlink = now;
            digitalWrite(RED_LED_PIN, !digitalRead(RED_LED_PIN));
        }
    } else {
        if (digitalRead(RED_LED_PIN) == HIGH) digitalWrite(RED_LED_PIN, LOW);
    }
}
