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

#define TRIGGER_PIN 23

#define ENCODER_A  25 //right pin
#define ENCODER_B  26 //left pin 
#define BUTTON_PIN 27

#define LED_RED 18 
#define LED_YELLOW 19
#define LED_GREEN 21

// deep sleep
#define INACTIVITY_TIMEOUT_MS 30000 
unsigned long lastActivityTime = 0;


// Create web server on port 80
WebServer server(80);
Preferences preferences;

//display
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

String ssid = "";
String password = "";
String stop_id = ""; 
bool isAPMode = false; 
unsigned long lastMTAUpdate = 0;

struct BusInfo {
  String route;
  int minutesAway;
  String presentableDistance;
};

BusInfo busList[10];       // Array to store up to 10 buses
int totalBuses = 0;        // How many buses are currently in the array
int displayIndex = 0;      // Which bus we are currently looking at
bool needsScreenUpdate = true; 
int lastStateA;            // For tracking encoder rotation

void goToDeepSleep() {
  Serial.println("5 minutes of inactivity. Entering Deep Sleep...");
  digitalWrite(LED_RED, LOW);
  digitalWrite(LED_YELLOW, LOW);
  digitalWrite(LED_GREEN, LOW);
  display.clearDisplay();
  display.display();
  display.ssd1306_command(SSD1306_DISPLAYOFF);
  esp_sleep_enable_ext0_wakeup((gpio_num_t)BUTTON_PIN, 0); 
  esp_deep_sleep_start();
}

// Connect to Wifi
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

// Function to start ESP32 as a Hotspot 
void startAPMode() {
  isAPMode = true;

  // Start broadcasting the hotspot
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
    
    // Restart the ESP32
    ESP.restart();
  } else {
    server.send(400, "text/plain", "Bad Request: Missing SSID or Password");
  }
}

time_t parseISO8601(String isoStr) {
  int y, m, d, hr, min, sec;
  if (sscanf(isoStr.c_str(), "%d-%d-%dT%d:%d:%d", &y, &m, &d, &hr, &min, &sec) == 6) {
    struct tm t;
    t.tm_year = y - 1900;
    t.tm_mon = m - 1;     
    t.tm_mday = d;
    t.tm_hour = hr;
    t.tm_min = min;
    t.tm_sec = sec;
    t.tm_isdst = -1;      
    return mktime(&t);    
  }
  return 0;
}

void ledUpdate(int arrivalTime) {
  if (totalBuses == 0 || arrivalTime < 0) {
    digitalWrite(LED_RED, LOW);
    digitalWrite(LED_YELLOW, LOW);
    digitalWrite(LED_GREEN, LOW);
    return;
  }

  if (arrivalTime  < 15) {
    digitalWrite(LED_RED, HIGH);
    digitalWrite(LED_YELLOW, LOW);
    digitalWrite(LED_GREEN, LOW);
  }
  else if (arrivalTime >= 15 && arrivalTime <= 20) {
    digitalWrite(LED_RED, LOW);
    digitalWrite(LED_YELLOW, HIGH);
    digitalWrite(LED_GREEN, LOW);    
  }
  else {
    digitalWrite(LED_RED, LOW);
    digitalWrite(LED_YELLOW, LOW);
    digitalWrite(LED_GREEN, HIGH);    
  }
}



void setup() {
  
  //connection to wifi
  Serial.begin(115200);

  lastActivityTime = millis();

  //button for wifi
  pinMode(TRIGGER_PIN, INPUT_PULLUP);

  //Rotary Encoder
  pinMode(ENCODER_A, INPUT_PULLUP);
  pinMode(ENCODER_B, INPUT_PULLUP);
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  lastStateA = digitalRead(ENCODER_A);

  //LED
  pinMode(LED_RED, OUTPUT);
  pinMode(LED_YELLOW, OUTPUT);
  pinMode(LED_GREEN, OUTPUT);
  digitalWrite(LED_RED, LOW);
  digitalWrite(LED_YELLOW, LOW);
  digitalWrite(LED_GREEN, LOW);

  preferences.begin("wifi-gate", false);
  
  // Read saved Wi-Fi credentials
  ssid = preferences.getString("ssid", "");
  password = preferences.getString("password", "");
  stop_id = preferences.getString("id", "");

  Serial.println("\n--- ESP32 Wi-Fi Manager ---");
  
  // Check if the physical button/pin is being held LOW on boot
  if (digitalRead(TRIGGER_PIN) == LOW) {
    Serial.println("Trigger pin detected LOW on boot! Entering Configuration Mode...");
    startAPMode();
  } 
  else if (ssid != "") {
    connectToSavedWiFi();
  } 
  else {
    Serial.println("No Wi-Fi credentials found. Starting Configuration Mode...");
    startAPMode();
  }

  // Start the display
  Wire.begin(CUSTOM_SDA, CUSTOM_SCL);
  if(!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) { 
    for(;;);
  }
  display.ssd1306_command(SSD1306_DISPLAYON);
  display.clearDisplay();
  display.setTextColor(WHITE);
  display.setTextSize(1);
  display.setCursor(0,0);
  display.println("Connecting...");
  display.display();

}

void loop() {
  server.handleClient();

  // Wi-Fi Reset Button (TRIGGER_PIN)
  if (digitalRead(TRIGGER_PIN) == LOW) {
    display.clearDisplay();
    display.setCursor(0,0);
    display.println("AP Mode: 192.168.4.1");
    display.display();
    WiFi.disconnect(true, true); 
    delay(500); 
    startAPMode();
    delay(1000); 
  }

  // Rotary Encoder Rotation
  static int rawPulseCount = 0; // Tracks every micro-change
  int currentStateA = digitalRead(ENCODER_A);
  
  if (currentStateA != lastStateA) {
    lastActivityTime = millis();
    if (digitalRead(ENCODER_B) != currentStateA) {
      rawPulseCount++; 
    } else {
      rawPulseCount--; 
    }
    
    // sensitivity
    int newDisplayIndex = rawPulseCount / 2; 

    if (newDisplayIndex != displayIndex) {
      displayIndex = newDisplayIndex;
      
      // Clamp the index so we don't scroll past available buses
      if (displayIndex < 0) {
        displayIndex = 0;
        rawPulseCount = 0; 
      }
      if (totalBuses > 0 && displayIndex >= totalBuses) {
        displayIndex = totalBuses - 1;
        rawPulseCount = (totalBuses - 1) * 2; // Keep raw count in sync
      }
      
      needsScreenUpdate = true;
    }
  }
  lastStateA = currentStateA;

  // 3. Encoder Button Press (Force Refresh)
  if (digitalRead(BUTTON_PIN) == LOW) {
    lastActivityTime = millis();
    display.clearDisplay();
    display.setCursor(0,0);
    display.println("Manual Refresh...");
    display.display();
    
    lastMTAUpdate = 0; // Triggers API call on next loop
    delay(300); // Simple debounce so it doesn't trigger 100 times
  }

  // API Logic
  if (!isAPMode && WiFi.status() == WL_CONNECTED && (millis() - lastMTAUpdate >= 30000 || lastMTAUpdate == 0 )) {
    lastMTAUpdate = millis(); 
    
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
        
        totalBuses = 0; // Reset count for the new data

        for (JsonObject visit : visits) {
          if (totalBuses >= 10) break; // Hard limit to 10 buses

          JsonObject journey = visit["MonitoredVehicleJourney"];
          String progress = journey["ProgressStatus"] | "";
          if (progress.indexOf("layover") >= 0 || progress.indexOf("prevTrip") >= 0) continue;
          
          String expectedTimeStr = journey["MonitoredCall"]["ExpectedArrivalTime"] | "";
          if (expectedTimeStr == "") continue;
          
          time_t busEpoch = parseISO8601(expectedTimeStr);
          int minutesAway = (busEpoch - serverEpoch) / 60;
          String route = journey["PublishedLineName"][0] | journey["PublishedLineName"] | "Unknown";
          
          // Extract the Presentable Distance field
          String distance = journey["MonitoredCall"]["Extensions"]["Distances"]["PresentableDistance"] | "";

          // Save to array
          busList[totalBuses].route = route;
          busList[totalBuses].minutesAway = minutesAway;
          busList[totalBuses].presentableDistance = distance;
          totalBuses++;
        }

        // Failsafe: If buses disappeared during refresh, snap index back to a valid range
        if (displayIndex >= totalBuses && totalBuses > 0) {
          displayIndex = totalBuses - 1; 
        } else if (totalBuses == 0) {
          displayIndex = 0;
        }

        needsScreenUpdate = true;
      }
    }
    http.end(); 
    delete client;
  }

  // Screen Update Logic 
  if (needsScreenUpdate) {
    display.clearDisplay();
    display.setCursor(0, 0);

    if (totalBuses == 0) {
      display.println("No upcoming buses");
      ledUpdate(-1);
    } else {
      // Header 
      display.print("Bus ");
      display.print(displayIndex + 1);
      display.print(" of ");
      display.println(totalBuses);
      display.println("---------------------");

      // Bus Info
      display.print("Route: ");
      display.println(busList[displayIndex].route);
      
      display.print("Arrives: ");
      display.print(busList[displayIndex].minutesAway);
      display.println(" min");
      Serial.println(busList[displayIndex].minutesAway);

      ledUpdate(busList[displayIndex].minutesAway);

      if (busList[displayIndex].presentableDistance != "") {
        display.println(busList[displayIndex].presentableDistance);
      }
    }
    
    display.display();
    needsScreenUpdate = false; 
  }
  if (millis() - lastActivityTime >= INACTIVITY_TIMEOUT_MS) {
    goToDeepSleep();
  }
}