#include <SwimSocketClient.h>

const String getEventName(const String msg) {
	return msg.substring(4, msg.indexOf("\"",4));
}

const String getEventPayload(const String msg) {
	String result = msg.substring(msg.indexOf("\"",4)+2,msg.length()-1);
	if(result.startsWith("\"")) {
		result.remove(0,1);
	}
	if(result.endsWith("\"")) {
		result.remove(result.length()-1);
	}
	return result;
}

void SwimSocketClient::webSocketEvent(WStype_t type, uint8_t * payload, size_t length) {
	String msg;
	switch(type) {
		case WStype_DISCONNECTED:
			SWIM_SOCKET_DEBUG("[SIoC] WebSocket Disconnected!\n");
            _packets.clear(); // Clear queue to prevent memory leak
			trigger("disconnect", NULL, 0);
			break;
		case WStype_CONNECTED:
			SWIM_SOCKET_DEBUG("[SIoC] WebSocket Connected, sending Connect packet\n");
			_webSocket.sendTXT("40"); // Socket.IO Connect to root namespace
			break;
		case WStype_TEXT:
			msg = String((char*)payload);
			if(msg.startsWith("42")) {
				trigger("play", msg.c_str(), length);
			} else if(msg.startsWith("2")) {
				_webSocket.sendTXT("3"); // Respond to Ping with Pong
			} else if(msg.startsWith("40")) {
				SWIM_SOCKET_DEBUG("[SIoC] Socket.IO Connected\n");
				trigger("connect", NULL, 0);
			} else if(msg.startsWith("41")) {
				SWIM_SOCKET_DEBUG("[SIoC] Socket.IO Server requested disconnect\n");
				trigger("disconnect", NULL, 0);
			}
			break;
		case WStype_BIN:
		break;
	}
}

void SwimSocketClient::begin(const char* host, const int port, const char* url) {
	_webSocket.begin(host, port, url);
    initialize();
}

void SwimSocketClient::initialize() {
    _webSocket.onEvent(std::bind(&SwimSocketClient::webSocketEvent, this, std::placeholders::_1, std::placeholders::_2, std::placeholders::_3));
	_lastPing = millis();
}

void SwimSocketClient::loop() {
	_webSocket.loop();
	for(auto packet=_packets.begin(); packet != _packets.end();) {
		if(_webSocket.sendTXT(*packet)) {
			SWIM_SOCKET_DEBUG("[SIoC] packet emitted\n");
			packet = _packets.erase(packet);
		} else {
			++packet;
		}
	}

	if(millis() - _lastPing > PING_INTERVAL) {
		_webSocket.sendTXT("2");
		_lastPing = millis();
	}
}

void SwimSocketClient::on(const char* event, std::function<void (const char * payload, size_t length)> func) {
	_events[event] = func;
}

void SwimSocketClient::emit(const char* event, const char * payload) {
	String msg = String("42[\"");
	msg += event;
	msg += "\"";
	if(payload) {
		msg += ",";
		msg += payload;
	}
	msg += "]";
	_packets.push_back(msg);
}

void SwimSocketClient::trigger(const char* event, const char * payload, size_t length) {
	auto e = _events.find(event);
	if(e != _events.end()) {
		e->second(payload, length);
	}
}

void SwimSocketClient::disconnect()
{
	_webSocket.disconnect();
	trigger("disconnect", NULL, 0);
}
