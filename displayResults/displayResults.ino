#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>
#include <time.h> 
#include "secrets.h"
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <WebServer.h>
#include <Preferences.h>

// const char* ssid = secret_wifi;
// const char* password = secret_pwd;
String api_key = secret_api_key;
// String stop_id = secret_stop_id; 

#define SCREEN_WIDTH 128 
#define SCREEN_HEIGHT 64 
#define CUSTOM_SDA 17
#define CUSTOM_SCL 16

#define TRIGGER_PIN 21

// Create web server on port 80
WebServer server(80);
Preferences preferences;

String ssid = "";
String password = "";
String stop_id = ""; 
bool isAPMode = false; 
unsigned long lastMTAUpdate = 0;

// Function to handle the Wi-Fi connection routine
void connectToSavedWiFi() {
  isAPMode = false;
  Serial.print("Connecting to saved Wi-Fi: ");
  Serial.println(ssid);
  
  WiFi.begin(ssid.c_str(), password.c_str());
  
  // Wait up to 10 seconds for connection
  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 20) {
    delay(500);
    Serial.print(".");
    attempts++;
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nWi-Fi Connected successfully!");
    Serial.print("IP Address: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("\nFailed to connect to saved Wi-Fi. Starting Configuration Mode...");
    startAPMode();
  }
}

// Function to start ESP32 as a Hotspot (AP Mode)
void startAPMode() {
  isAPMode = true;
  
  // Start broadcasting the network configuration hotspot
  WiFi.softAP("ESP32_Config_AP"); 
  Serial.println("Access Point Started.");
  Serial.print("Connect your phone to 'ESP32_Config_AP' and go to: ");
  Serial.println(WiFi.softAPIP());

  // Define server routing paths
  server.on("/", handleRoot);
  server.on("/save", handleSave);
  server.begin();
}

// The HTML Web Page layout
void handleRoot() {
  String html = "<html><body>"
                "<h2>ESP32 Wi-Fi Setup</h2>"
                "<form action='/save' method='POST'>"
                "SSID (Wi-Fi Name):<br><input type='text' name='wifi_ssid'><br><br>"
                "Password:<br><input type='password' name='wifi_pass'><br><br>"
                "Stop ID:<br><input type='text' name='id'><br><br>"
                "<input type='submit' value='Save & Connect'>"
                "</form></body></html>";
  server.send(200, "text/html", html);
}

// Processing the data submitted by the user on the web page
void handleSave() {
  if (server.hasArg("wifi_ssid") && server.hasArg("wifi_pass")) {
    ssid = server.arg("wifi_ssid");
    password = server.arg("wifi_pass");
    stop_id = server.arg("id");

    // Save strings to Flash memory
    preferences.putString("ssid", ssid);
    preferences.putString("password", password);
    preferences.putString("id", stop_id);
    
    server.send(200, "text/html", "<html><body><h3>Credentials Saved! Restarting ESP32...</h3></body></html>");
    delay(2000);
    
    // Restart the ESP32 to boot up cleanly into the new network
    ESP.restart();
  } else {
    server.send(400, "text/plain", "Bad Request: Missing SSID or Password");
  }
}

time_t parseISO8601(String isoStr) {
  int y, m, d, hr, min, sec;
  // Read the first 6 numerical components, ignoring fractions and timezone offsets
  if (sscanf(isoStr.c_str(), "%d-%d-%dT%d:%d:%d", &y, &m, &d, &hr, &min, &sec) == 6) {
    struct tm t;
    t.tm_year = y - 1900; // Years since 1900
    t.tm_mon = m - 1;     // Months since January (0-11)
    t.tm_mday = d;
    t.tm_hour = hr;
    t.tm_min = min;
    t.tm_sec = sec;
    t.tm_isdst = -1;      // Determine DST automatically
    return mktime(&t);    // Converts to time_t epoch seconds
  }
  return 0;
}

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

void setup() {
  
  //connection to wifi
  Serial.begin(115200);
  pinMode(TRIGGER_PIN, INPUT_PULLUP);

  // Open Flash Memory slot named "wifi-gate" in read/write mode
  preferences.begin("wifi-gate", false);
  
  // Read saved Wi-Fi credentials
  ssid = preferences.getString("ssid", "");
  password = preferences.getString("password", "");
  stop_id = preferences.getString("id", "");

  Serial.println("\n--- ESP32 Wi-Fi Manager ---");
  
  // 1. Check if the physical button/pin is being held LOW on boot
  if (digitalRead(TRIGGER_PIN) == LOW) {
    Serial.println("Trigger pin detected LOW on boot! Entering Configuration Mode...");
    startAPMode();
  } 
  // 2. If no button pressed, try connecting to saved Wi-Fi
  else if (ssid != "") {
    connectToSavedWiFi();
  } 
  // 3. If no credentials exist at all
  else {
    Serial.println("No Wi-Fi credentials found. Starting Configuration Mode...");
    startAPMode();
  }

  // Start I2C and the display
  Wire.begin(CUSTOM_SDA, CUSTOM_SCL);
  if(!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) { 
    for(;;);
  }
  display.clearDisplay();
  display.display();

}

void loop() {
  // Always handle web server requests smoothly without delays blocking it
  server.handleClient();

  // CONSTANTLY CHECK THE BUTTON DURING RUNTIME
  if (digitalRead(TRIGGER_PIN) == LOW) {

    display.clearDisplay();
    display.println("Connect to 'ESP32_Config_AP' and go to: 192.168.4.1");
    display.display();

    Serial.println("\n[Button Pressed!] Resetting Wi-Fi and opening Access Point...");
    
    // Drop the current Wi-Fi connection and clear the internal radio states
    WiFi.disconnect(true, true); 
    delay(500); 
    
    // Launch the configuration portal
    startAPMode();
    
    // Simple debounce delay
    delay(1000); 
  }

  // Non-blocking timer condition: checking if 30 seconds have passed AND we are connected
  if (!isAPMode && WiFi.status() == WL_CONNECTED && (millis() - lastMTAUpdate >= 30000 || lastMTAUpdate == 0)) {
    lastMTAUpdate = millis(); // Mark current timestamp
    
    WiFiClientSecure *client = new WiFiClientSecure;
    client->setInsecure(); 
    
    HTTPClient http;
    String url = "https://bustime.mta.info/api/siri/stop-monitoring.json?key=" + api_key + "&MonitoringRef=" + stop_id + "&version=2";
    
    http.begin(*client, url);
    int httpCode = http.GET();

    if (httpCode == 200) { 
      String payload = http.getString();
      
      JsonDocument doc;
      DeserializationError error = deserializeJson(doc, payload, DeserializationOption::NestingLimit(20));
      
      if (!error) {
        String serverTimeStr = doc["Siri"]["ServiceDelivery"]["ResponseTimestamp"] | "";
        time_t serverEpoch = parseISO8601(serverTimeStr);

        JsonArray visits = doc["Siri"]["ServiceDelivery"]["StopMonitoringDelivery"][0]["MonitoredStopVisit"];
        
        Serial.println("\n--- Earliest Bus I can Catch ---");

        for (JsonObject visit : visits) {
          JsonObject journey = visit["MonitoredVehicleJourney"];
          String progress = journey["ProgressStatus"] | "";
          
          if (progress.indexOf("layover") >= 0 || progress.indexOf("prevTrip") >= 0) {
            continue; 
          }
          
          String expectedTimeStr = journey["MonitoredCall"]["ExpectedArrivalTime"] | "";
          if (expectedTimeStr == "") continue;
          
          time_t busEpoch = parseISO8601(expectedTimeStr);
          long differenceSeconds = busEpoch - serverEpoch;
          int minutesAway = differenceSeconds / 60;
          
          String arrivalDisplay = String(minutesAway) + " min";
          String route = journey["PublishedLineName"][0] | journey["PublishedLineName"] | "Unknown";
          String dest = journey["DestinationName"][0] | journey["DestinationName"] | "Unknown";

          if (minutesAway >= 15) {
            Serial.println("Route: " + route);
            Serial.println("Destination: " + dest);
            Serial.println("Arrival: " + arrivalDisplay);
            Serial.println("------------------------------");
            
            display.clearDisplay();
            display.setTextSize(1);      
            display.setTextColor(WHITE); 
            display.setCursor(0, 0);   
            
            display.println("Earliest Bus:");
            display.println(route + " " + arrivalDisplay);
            display.display();  
            break;
          }
        }
      }
    }
    http.end(); 
    delete client;
  }
}