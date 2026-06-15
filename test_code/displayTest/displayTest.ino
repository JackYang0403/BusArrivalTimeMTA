#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// Standard ESP32 I2C pins: SCL = 22, SDA = 21
#define SCREEN_WIDTH 128 
#define SCREEN_HEIGHT 64 
#define CUSTOM_SDA 17
#define CUSTOM_SCL 16

// Create the display object (0x3C is the most common I2C address)
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

void setup() {
  // Start I2C and the display
  Wire.begin(CUSTOM_SDA, CUSTOM_SCL);
  if(!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) { 
    for(;;); // Don't proceed if display fails
  }
  
  display.clearDisplay();
  display.setTextSize(2);      // Normal 1:1 pixel scale
  display.setTextColor(WHITE); // Draw white text
  display.setCursor(10, 20);   // Start at top-left corner
  
  display.println("Hello!");
  display.display();           // Actually push everything to the screen
}

void loop() {
  // Nothing needed here for a basic test
}