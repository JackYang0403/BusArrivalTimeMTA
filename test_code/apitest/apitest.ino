#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>
#include <time.h> 
#include "secrets.h"

// config
const char* ssid = secret_wifi;
const char* password = secret_pwd;
String api_key = secret_api_key;
String stop_id = secret_stop_id; 

// Helper function to convert "2026-06-03T12:58:39" to Unix seconds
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

void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("Connecting to Wi-Fi");
  WiFi.begin(ssid, password);
  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED & attempts < 20) {
    delay(500);
    Serial.print(".");
    attempts++;
  }
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("\nFailed to connect!");
    Serial.println(WiFi.status()); // prints error code
} else {
    Serial.println("\nConnected!");
}
}

void loop() {
  if (WiFi.status() == WL_CONNECTED) {
    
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
        // get curr time from mta api
        String serverTimeStr = doc["Siri"]["ServiceDelivery"]["ResponseTimestamp"] | "";
        time_t serverEpoch = parseISO8601(serverTimeStr);

        JsonArray visits = doc["Siri"]["ServiceDelivery"]["StopMonitoringDelivery"][0]["MonitoredStopVisit"];
        
        Serial.println("\n--- Buses if I Leave Now ---");
        int count = 0;
        
        for (JsonObject visit : visits) {
          if (count >= 3) break; 
          
          JsonObject journey = visit["MonitoredVehicleJourney"];
          String progress = journey["ProgressStatus"] | "";
          
          if (progress.indexOf("layover") >= 0 || progress.indexOf("prevTrip") >= 0) {
            continue; 
          }
          
          String expectedTimeStr = journey["MonitoredCall"]["ExpectedArrivalTime"] | "";
          if (expectedTimeStr == "") continue;
          
          // NEW: Convert the bus arrival time string and calculate the delta
          time_t busEpoch = parseISO8601(expectedTimeStr);
          long differenceSeconds = busEpoch - serverEpoch;
          int minutesAway = differenceSeconds / 60;
          
          // Generate a display string 
          String arrivalDisplay = String(minutesAway) + " min";
          
          String route = journey["PublishedLineName"][0] | "Unknown";
          String dest = journey["DestinationName"][0] | "Unknown";
          if (minutesAway >= 15) {
            Serial.println("Route: " + route);
            Serial.println("Destination: " + dest);
            Serial.println("Arrival: " + arrivalDisplay);
            Serial.println("------------------------------");
          
            count++;
          }
        }
      } else {
        Serial.print("JSON Failed to parse: ");
        Serial.println(error.c_str());
      }
    } else {
      Serial.print("HTTP Error Code: ");
      Serial.println(httpCode);
    }
    
    http.end(); 
    delete client;
  }
  
  delay(30000); 
}