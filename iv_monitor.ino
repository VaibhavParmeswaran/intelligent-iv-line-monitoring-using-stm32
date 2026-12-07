/*
 * iv_monitor.ino
 * ESP8266 web dashboard and UART receiver for the IV Line Monitoring prototype.
 *
 * Board: ESP8266 (for example, NodeMCU)
 * Framework: Arduino core for ESP8266
 *
 * Configure your Wi-Fi credentials before uploading.
 */

#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <ESP8266mDNS.h>

const char *SSID = "YOUR_WIFI";
const char *PASS = "YOUR_PASSWORD";

ESP8266WebServer server(80);

int rate = 0;
int level = 1;
int state = 0;
unsigned long lastLine = 0;

const char PAGE[] PROGMEM = R"rawliteral(
<!doctype html>
<html>
<head>
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>IV Line Monitor</title>
  <style>
    body {
      font-family: Arial, sans-serif;
      margin: 2rem;
      padding: 1rem;
      border-radius: 12px;
    }
    .panel {
      max-width: 480px;
      margin: auto;
      padding: 1.5rem;
      background: rgba(255,255,255,0.75);
      border-radius: 12px;
    }
  </style>
</head>
<body>
  <div class="panel">
    <h2>IV Line Monitor</h2>
    <div id="status">Waiting for controller data...</div>
  </div>

  <script>
    async function updateStatus() {
      const status = document.getElementById("status");

      try {
        const response = await fetch("/data");
        const data = await response.json();

        if (data.age > 3) {
          status.innerHTML = "No data from controller";
          return;
        }

        const states = ["INIT", "MONITOR", "ALERT", "CLAMPED"];

        status.innerHTML =
          "Drip rate: " + data.rate + " drops/min<br>" +
          "Fluid level: " + (data.level ? "OK" : "LOW") + "<br>" +
          "State: " + (states[data.state] || "UNKNOWN");

        document.body.style.background =
          data.state >= 2 ? "#f99" : "#cfc";
      } catch (error) {
        status.textContent = "Unable to read controller data";
      }
    }

    updateStatus();
    setInterval(updateStatus, 1000);
  </script>
</body>
</html>
)rawliteral";

void setup()
{
    Serial.begin(115200);  // UART link to STM32

    WiFi.begin(SSID, PASS);

    while (WiFi.status() != WL_CONNECTED) {
        delay(200);
    }

    MDNS.begin("ivmonitor");  // Open http://ivmonitor.local

    server.on("/", []() {
        server.send_P(200, "text/html", PAGE);
    });

    server.on("/data", []() {
        String json =
            "{\"rate\":" + String(rate) +
            ",\"level\":" + String(level) +
            ",\"state\":" + String(state) +
            ",\"age\":" + String((millis() - lastLine) / 1000) +
            "}";

        server.send(200, "application/json", json);
    });

    server.begin();
}

void loop()
{
    MDNS.update();
    server.handleClient();

    if (Serial.available()) {
        String line = Serial.readStringUntil('\n');

        if (line.startsWith("$IV,") &&
            sscanf(line.c_str(), "$IV,%d,%d,%d", &rate, &level, &state) == 3) {
            lastLine = millis();
        }
    }
}
