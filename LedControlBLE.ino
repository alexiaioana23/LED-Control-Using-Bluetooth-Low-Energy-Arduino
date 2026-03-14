#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>
#include <ArduinoJson.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <map>

#define pin_r 19
#define pin_v 22
#define pin_a 5

// BLE server name
#define bleServerName "dan si alexia"

bool deviceConnected = false;

// Generate a unique UUID for your Bluetooth service
#define SERVICE_UUID "91bad492-b950-4226-aa2b-4ede9fa42f59"
#define CHARACTERISTIC_UUID "ca73b3ba-39f6-4ab3-91ae-186dc9577d99"

// Define a characteristic with the properties: Read, Write (with response), Notify
BLECharacteristic characteristic(
  CHARACTERISTIC_UUID,
  BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_NOTIFY
);
// Define a descriptor characteristic
BLEDescriptor *characteristicDescriptor = new BLEDescriptor(BLEUUID((uint16_t)0x2902));

// Define LEDConfig structure
struct LEDConfig {
  int pin;
  bool pwm;
  int channel;
};

// Map to store LED configurations
std::map<int, LEDConfig> ledConfigs;

// Setup callbacks onConnect and onDisconnect
class MyServerCallbacks: public BLEServerCallbacks {
  void onConnect(BLEServer* pServer) {
    deviceConnected = true;
    Serial.println("Device connected");
  };
  void onDisconnect(BLEServer* pServer) {
    deviceConnected = false;
    Serial.println("Device disconnected");
  }
};

// Setup callbacks for characteristics
class CharacteristicsCallbacks: public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic *characteristic) {
    // Get characteristic value sent from the app
    std::string data = characteristic->getValue();
    Serial.println(data.c_str());

    // Deserialize data using the ArduinoJson library
    String input = data.c_str();
    DynamicJsonDocument request(15000);

    DeserializationError error = deserializeJson(request, input);
    if (error) {
      Serial.print("deserializeJson() failed: ");
      Serial.println(error.c_str());
      return;
    }

    String action = request["action"].as<String>();
    String teamId = request["teamId"].as<String>();
    Serial.println(action);

    if (action == "getLEDs") {
      StaticJsonDocument<128> doc1;
      doc1["color"] = "red";
      doc1["pin"] = pin_r;
      doc1["pwm"] = false;
      doc1["channel"] = 0;
      doc1["id"] = 1;
      doc1["teamId"] = teamId;
      String output1;
      serializeJson(doc1, output1);
      ledConfigs[1] = {pin_r, false, 0};

      StaticJsonDocument<128> doc2;
      doc2["color"] = "green";
      doc2["pin"] = pin_v;
      doc2["pwm"] = false;
      doc2["channel"] = 1;
      doc2["id"] = 2;
      doc2["teamId"] = teamId;
      String output2;
      serializeJson(doc2, output2);
      ledConfigs[2] = {pin_v, false, 1};

      StaticJsonDocument<128> doc3;
      doc3["color"] = "white";
      doc3["pin"] = pin_a;
      doc3["pwm"] = true;
      doc3["id"] = 3;
      doc3["teamId"] = teamId;
      String output3;
      serializeJson(doc3, output3);
      ledConfigs[3] = {pin_a, true, 2};

      Serial.println(output1);
      Serial.println(output2);
      Serial.println(output3);

      characteristic->setValue(output1.c_str());
      characteristic->notify();
      characteristic->setValue(output2.c_str());
      characteristic->notify();
      characteristic->setValue(output3.c_str());
      characteristic->notify();
    }

    if (action == "getValue") {
      int id = request["id"].as<int>();
      StaticJsonDocument<64> doc;
      doc["id"] = id;
      doc["teamId"] = "A28";

      if (id == 1) {
        int value = digitalRead(pin_r);
        doc["value"] = value;
      }

      if (id == 2) {
        int value = digitalRead(pin_v);
        doc["value"] = value;
      }

      if (id == 3) {
        LEDConfig config = ledConfigs[id];
        int dutyCycle = ledcRead(config.channel);
        int value = map(dutyCycle, 0, 255, 0, 100); // Map the value to 0-100
        doc["value"] = value;
      }

      String output;
      serializeJson(doc, output);
      characteristic->setValue(output.c_str());
      characteristic->notify();
    }

    if (action == "setValue") {
      int id = request["id"].as<int>();
      int value = request["value"].as<int>();
      StaticJsonDocument<64> doc;
      doc["id"] = id;
      doc["teamId"] = "A28";

      if (ledConfigs.find(id) != ledConfigs.end()) {
        LEDConfig config = ledConfigs[id];
        if (config.pwm) {
          int dutyCycle = map(value, 0, 100, 0, 255); // Map the value to 0-255
          ledcWrite(config.channel, dutyCycle);
        } else {
          digitalWrite(config.pin, value > 0 ? HIGH : LOW);
        }
        doc["value"] = value;
      } else {
        doc["value"] = -1; // Indicate error
      }

      String output;
      serializeJson(doc, output);
      characteristic->setValue(output.c_str());
      characteristic->notify();
    }

    if (action == "blink") {
      // Implement blink logic for non-PWM LEDs
      int blink_id = request["id"].as<int>();
      float blink_frequency = request["frequency"].as<float>();
      int blink_number = request["number"].as<int>();

      if (ledConfigs.find(blink_id) != ledConfigs.end() && !ledConfigs[blink_id].pwm) {
        int blink_interval = (1.0 / blink_frequency) * 1000 / 2; // Calculate half period in milliseconds
        LEDConfig config = ledConfigs[blink_id];

        for (int i = 0; i < blink_number * 2; ++i) {
          int current_state = digitalRead(config.pin);
          digitalWrite(config.pin, !current_state); // Toggle LED state
          delay(blink_interval);

          // Send blink status update
          StaticJsonDocument<128> doc;
          doc["id"] = blink_id;
          doc["value"] = digitalRead(config.pin);
          doc["blink_number"] = (i + 1) / 2;
          doc["teamId"] = "A28";

          String output;
          serializeJson(doc, output);
          characteristic->setValue(output.c_str());
          characteristic->notify();
        }
      }
    }

    if (action == "sweep") {
      // Implement sweep logic for PWM LEDs
      int sweep_id = request["id"].as<int>();
      int duration = request["duration"].as<int>();
      int sweep_number = request["number"].as<int>();

      if (ledConfigs.find(sweep_id) != ledConfigs.end() && ledConfigs[sweep_id].pwm) {
        LEDConfig config = ledConfigs[sweep_id];
        int total_steps = 100; // Define the resolution of the sweep
        int step_duration = (duration * 1000) / (2 * total_steps); // Time per step for half sweep

        for (int cycle = 0; cycle < sweep_number; ++cycle) {
          // Sweep up
          for (int step = 0; step <= total_steps; ++step) {
            int dutyCycle = map(step, 0, total_steps, 0, 255);
            ledcWrite(config.channel, dutyCycle);
            delay(step_duration);
          }

          // Sweep down
          for (int step = total_steps; step >= 0; --step) {
            int dutyCycle = map(step, 0, total_steps, 0, 255);
            ledcWrite(config.channel, dutyCycle);
            delay(step_duration);
          }

          // Send sweep status update
          StaticJsonDocument<128> doc;
          doc["id"] = sweep_id;
          doc["value"] = 0; // Final value after a full sweep is 0
          doc["sweep_number"] = cycle + 1;
          doc["teamId"] = "A28";

          String output;
          serializeJson(doc, output);
          characteristic->setValue(output.c_str());
          characteristic->notify();
        }
      }
    }
  }
};

void setup() {
  // Start serial communication
  Serial.begin(115200);

  pinMode(pin_r, OUTPUT);
  pinMode(pin_v, OUTPUT);
  pinMode(pin_a, OUTPUT);

  // Configure PWM channels for LED
  ledcSetup(2, 5000, 8); // Channel 2, 5 kHz, 8-bit resolution
  ledcAttachPin(pin_a, 2);

  // Create the BLE Device
  BLEDevice::init(bleServerName);

  // Create the BLE Server
  BLEServer *pServer = BLEDevice::createServer();
  // Set server callbacks
  pServer->setCallbacks(new MyServerCallbacks());

  // Create the BLE Service
  BLEService *bleService = pServer->createService(SERVICE_UUID);

  // Create BLE characteristics and descriptors
  bleService->addCharacteristic(&characteristic);
  characteristic.addDescriptor(characteristicDescriptor);
  // Set characteristic callbacks
  characteristic.setCallbacks(new CharacteristicsCallbacks());

  // Start the service
  bleService->start();

  // Start advertising
  BLEAdvertising *pAdvertising = BLEDevice::getAdvertising();
  pAdvertising->addServiceUUID(SERVICE_UUID);
  pServer->getAdvertising()->start();
  Serial.println("Waiting for a client connection to notify...");
}

void loop() {
  // possible code to be executed for the actions which run periodically
  // (possibly conditioned by an interrupt flag)
}
