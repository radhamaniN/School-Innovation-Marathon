// --- Pin Definitions ---
const int DOOR_SENSOR_PIN = 2;         // Reed switch on door
const int FLUSH_RELAY_PIN = 3;         // Relay for flush pump (active LOW)
const int ENZYME_RELAY_PIN = 4;        // Relay for bio-enzyme submersible pump
const int UV_LED_PIN = 6;              // UV LED
const int AMMONIA_SENSOR_PIN = A0;     // MQ137 ammonia sensor

// --- Timing Constants ---
const unsigned long FLUSH_DURATION = 1000;     // Flush pump run time (ms)
const unsigned long ENZYME_DURATION = 2000;    // Enzyme pump run time (ms)
const unsigned long DEBOUNCE_DELAY = 300;      // Debounce time (ms)
const unsigned long AMMONIA_SAMPLE_INTERVAL = 1000; // Ammonia check interval (ms)
const int AMMONIA_THRESHOLD = 480;             // MQ137 threshold

// --- State Variables ---
bool previousDoorState;
unsigned long lastDebounceTime = 0;
int doorCycleStep = 0;

bool isFlushing = false;
unsigned long flushStartTime = 0;

bool isEnzymeActive = false;
unsigned long enzymeStartTime = 0;

unsigned long lastAmmoniaSampleTime = 0;
bool enzymeTriggeredThisCycle = false;  // ✅ Ensures enzyme triggers only once per UV cycle

void setup() {
  pinMode(DOOR_SENSOR_PIN, INPUT_PULLUP);
  pinMode(FLUSH_RELAY_PIN, OUTPUT);
  pinMode(ENZYME_RELAY_PIN, OUTPUT);
  pinMode(UV_LED_PIN, OUTPUT);

  digitalWrite(FLUSH_RELAY_PIN, HIGH);   // Flush pump OFF
  digitalWrite(ENZYME_RELAY_PIN, HIGH);  // Enzyme pump OFF

  Serial.begin(9600);
  Serial.println("🚽 Auto-Flush + UV + Enzyme Ready");

  previousDoorState = digitalRead(DOOR_SENSOR_PIN);

  if (previousDoorState == HIGH) {
    digitalWrite(UV_LED_PIN, HIGH);
    doorCycleStep = 1;
    Serial.println("💡 UV LED ON (Initial door CLOSED)");
  } else {
    digitalWrite(UV_LED_PIN, LOW);
    doorCycleStep = 0;
    Serial.println("💡 UV LED OFF (Initial door OPEN)");
  }
}

void loop() {
  unsigned long currentTime = millis();
  int currentDoorState = digitalRead(DOOR_SENSOR_PIN);

  handleDoorEvents(currentDoorState, currentTime);
  manageFlushPump(currentTime);
  sampleAmmoniaWhenUVOn(currentTime);
  manageEnzymePump(currentTime);
}

void handleDoorEvents(int currentDoorState, unsigned long currentTime) {
  if (currentDoorState != previousDoorState && (currentTime - lastDebounceTime > DEBOUNCE_DELAY)) {
    lastDebounceTime = currentTime;

    if (currentDoorState == HIGH) {
      doorCycleStep++;
      Serial.print("🚪 Door CLOSED, step #");
      Serial.println(doorCycleStep);

      if (doorCycleStep == 1) {
        digitalWrite(UV_LED_PIN, HIGH);
        Serial.println("💡 UV LED ON (Step #1)");
      }
    } else {
      doorCycleStep++;
      Serial.print("🚪 Door OPENED, step #");
      Serial.println(doorCycleStep);

      if (doorCycleStep == 2) {
        digitalWrite(UV_LED_PIN, LOW);
        enzymeTriggeredThisCycle = false;  // ✅ Reset enzyme trigger flag
        Serial.println("💡 UV LED OFF (Step #2)");
      }

      if (doorCycleStep == 2 || doorCycleStep == 4) {
        digitalWrite(FLUSH_RELAY_PIN, LOW);
        isFlushing = true;
        flushStartTime = currentTime;
        Serial.println("🚰 Flush pump ON");
      }

      if (doorCycleStep >= 4) {
        doorCycleStep = 0;
        Serial.println("🔁 Cycle complete → Counter reset");
      }
    }

    previousDoorState = currentDoorState;
  }
}

void manageFlushPump(unsigned long currentTime) {
  if (isFlushing && (currentTime - flushStartTime >= FLUSH_DURATION)) {
    digitalWrite(FLUSH_RELAY_PIN, HIGH);
    isFlushing = false;
    Serial.println("🚰 Flush pump OFF");
  }
}

void sampleAmmoniaWhenUVOn(unsigned long currentTime) {
  if (digitalRead(UV_LED_PIN) == HIGH && (currentTime - lastAmmoniaSampleTime >= AMMONIA_SAMPLE_INTERVAL)) {
    lastAmmoniaSampleTime = currentTime;
    int ammoniaReading = analogRead(AMMONIA_SENSOR_PIN);
    Serial.print("🧪 Ammonia Level (UV ON): ");
    Serial.println(ammoniaReading);
    delay(1000);  // Optional: stabilize sensor reading

    if (ammoniaReading > AMMONIA_THRESHOLD && !isEnzymeActive && !enzymeTriggeredThisCycle) {
      isEnzymeActive = true;
      enzymeTriggeredThisCycle = true;  // ✅ Prevent retriggering during same UV cycle
      enzymeStartTime = currentTime;
      digitalWrite(ENZYME_RELAY_PIN, LOW);
      Serial.println("🧴 Enzyme pump ON (UV-triggered)");
    }
  }
}

void manageEnzymePump(unsigned long currentTime) {
  if (isEnzymeActive && (currentTime - enzymeStartTime >= ENZYME_DURATION)) {
    isEnzymeActive = false;
    digitalWrite(ENZYME_RELAY_PIN, HIGH);
    Serial.println("🧴 Enzyme pump OFF");
  }
}
