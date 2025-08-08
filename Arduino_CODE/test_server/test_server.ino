#include <WiFi.h>
#include <WebServer.h>

const char *ssid = "ESP32-AP";
const char *password = "12345678";

WebServer server(80);

void handleRoot() {
    String message = server.arg("message"); // Get "message" parameter
    Serial.println("Received: " + message);
    
    server.send(200, "text/html", "<h1>Message received: " + message + "</h1>");
}

void setup() {
    Serial.begin(115200);
    WiFi.softAP(ssid, password);
    
    server.on("/", handleRoot); // Handle GET request
    server.begin();
    
    Serial.println("Server started!");
}

void loop() {
    server.handleClient();
}
