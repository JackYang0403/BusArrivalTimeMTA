#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>

// Define the trigger pin (Connect this pin to GND to reset Wi-Fi)
#define TRIGGER_PIN 21

// Create web server on port 80
WebServer server(80);
Preferences preferences;

String ssid = "";
String password = "";
bool isAPMode = false; // Flag to keep track of our current operating state

void setup() {
  Serial.begin(115200);
  pinMode(TRIGGER_PIN, INPUT_PULLUP);

  // Open Flash Memory slot named "wifi-gate" in read/write mode
  preferences.begin("wifi-gate", false);
  
  // Read saved Wi-Fi credentials
  ssid = preferences.getString("ssid", "");
  password = preferences.getString("password", "");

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
}

void loop() {
  // Always handle web server requests if the server is running
  server.handleClient();

  // CONSTANTLY CHECK THE BUTTON DURING RUNTIME
  if (digitalRead(TRIGGER_PIN) == LOW) {
    Serial.println("\n[Button Pressed!] Resetting Wi-Fi and opening Access Point...");
    
    // Drop the current Wi-Fi connection and clear the internal radio states
    WiFi.disconnect(true, true); 
    delay(500); // Small pause for the radio hardware to clear safely
    
    // Launch the configuration portal
    startAPMode();
    
    // Simple debounce delay to prevent the button from registering multiple times
    delay(1000); 
  }
}

// --- HELPER FUNCTIONS ---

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
                "<input type='submit' value='Save & Connect'>"
                "</form></body></html>";
  server.send(200, "text/html", html);
}

// Processing the data submitted by the user on the web page
void handleSave() {
  if (server.hasArg("wifi_ssid") && server.hasArg("wifi_pass")) {
    ssid = server.arg("wifi_ssid");
    password = server.arg("wifi_pass");

    // Save strings to Flash memory
    preferences.putString("ssid", ssid);
    preferences.putString("password", password);
    
    server.send(200, "text/html", "<html><body><h3>Credentials Saved! Restarting ESP32...</h3></body></html>");
    delay(2000);
    
    // Restart the ESP32 to boot up cleanly into the new network
    ESP.restart();
  } else {
    server.send(400, "text/plain", "Bad Request: Missing SSID or Password");
  }
}