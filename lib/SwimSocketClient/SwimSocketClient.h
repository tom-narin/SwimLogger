#ifndef __SWIM_SOCKET_CLIENT_H__
#define __SWIM_SOCKET_CLIENT_H__

#include <Arduino.h>
#include <map>
#include <vector>
#include <WebSocketsClient.h>

#define SWIM_SOCKET_DEBUG(...) Serial.printf(__VA_ARGS__);

#define PING_INTERVAL 10000 

#define DEFAULT_PORT 80
#define DEFAULT_URL "/socket.io/?EIO=4&transport=websocket"

class SwimSocketClient {
private:
	std::vector<String> _packets;
	WebSocketsClient _webSocket;
	int _lastPing;
	std::map<String, std::function<void (const char * payload, size_t length)>> _events;

	void trigger(const char* event, const char * payload, size_t length);
	void webSocketEvent(WStype_t type, uint8_t * payload, size_t length);
    void initialize();
public:
	void begin(const char* host, const int port = DEFAULT_PORT, const char* url = DEFAULT_URL);
	void loop();
	void on(const char* event, std::function<void (const char * payload, size_t length)>);
	void emit(const char* event, const char * payload = NULL);
	void disconnect();
};

#endif
