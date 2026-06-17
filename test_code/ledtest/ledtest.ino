// Define the GPIO pins for the LEDs
const int LED_RED = 18;
const int LED_YELLOW = 19;
const int LED_GREEN = 23;

void setup() {
  // Configure the pins as outputs
  pinMode(LED_RED, OUTPUT);
  pinMode(LED_YELLOW, OUTPUT);
  pinMode(LED_GREEN, OUTPUT);
}

void loop() {
  // Turn Red 1 ON, others OFF
  digitalWrite(LED_RED, HIGH);
  digitalWrite(LED_YELLOW, LOW);
  digitalWrite(LED_GREEN, LOW);
  delay(500); // Wait half a second

  // Turn Yellow ON, others OFF
  digitalWrite(LED_RED, LOW);
  digitalWrite(LED_YELLOW, HIGH);
  digitalWrite(LED_GREEN, LOW);
  delay(500);

  // Turn Red 2 ON, others OFF
  digitalWrite(LED_RED, LOW);
  digitalWrite(LED_YELLOW, LOW);
  digitalWrite(LED_GREEN, HIGH);
  delay(500);
}