// Define ESP32 Pin Connections
#define ENCODER_A  25
#define ENCODER_B  26
#define BUTTON_PIN 27

int lastStateA;
int counter = 0;

void setup() {
  Serial.begin(115200);

  // Configure pins with internal pull-up resistors
  pinMode(ENCODER_A, INPUT_PULLUP);
  pinMode(ENCODER_B, INPUT_PULLUP);
  pinMode(BUTTON_PIN, INPUT_PULLUP);

  // Read the initial state of ENCODER_A
  lastStateA = digitalRead(ENCODER_A);
}
  
void loop() {
  // 1. Read Rotary Rotation
  int currentStateA = digitalRead(ENCODER_A);

  // If the state changed, a pulse occurred
  if (currentStateA != lastStateA) {
    // If ENCODER_B state is different from ENCODER_A, it's turning Clockwise
    if (digitalRead(ENCODER_B) != currentStateA) {
      counter++;
      Serial.print("Direction: Clockwise | Position: ");
    } else {
      counter--;
      Serial.print("Direction: Counter-Clockwise | Position: ");
    }
    Serial.println(counter);
  }
  
  // Save the current state for the next loop iteration
  lastStateA = currentStateA;

  // 2. Read Button Press (Active LOW because of INPUT_PULLUP)
  if (digitalRead(BUTTON_PIN) == LOW) {
    Serial.println("Button Pressed!");
    delay(200); // Simple debounce delay
  }

  // Small delay to prevent running too intensely
  delay(1);
}