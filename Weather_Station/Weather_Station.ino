// Weather station node (address 02): Arduino Nano + BME280 + nRF24L01.
// Reads temperature, humidity and air pressure and sends them to the base every minute, and whenever the base asks
// (instruction 4).
//
// Wiring (Nano):
//   nRF24L01  VCC 3.3V (10 uF+ capacitor across VCC/GND at the module), GND, CE D7, CSN D8, SCK D13, MOSI D11, MISO D12
//   BME280    VIN 5V, GND, SDA A4, SCL A5. Use a 5V-tolerant board (regulator + level shifter, e.g. "GY-BME280-5V",
//             Adafruit, SparkFun); a 3.3V-only board must not go on the Nano's 5V I2C lines.
//
// Libraries: Adafruit BME280 Library (+ Adafruit Unified Sensor, Adafruit BusIO), RF24, RF24Network.

#include <SPI.h>
#include <Wire.h>
#include <RF24.h>
#include <RF24Network.h>
#include <Adafruit_BME280.h>

//==== RF24 protocol (must match the base, ESP8266_Base_for_All.ino, byte for byte) =====================================

// Base -> node. instruction1: 4 = send a status update now. Other codes are for switching nodes and are ignored here.
typedef struct {
  unsigned long instruction1;
  unsigned long instruction2;
} instructions;

// Node -> base. The weather station fills temperature, humidity and F1 (pressure); the rest stays 0.
typedef struct {
  long isOnline;
  long isON;
  float temperature;           // °F, NAN if the sensor couldn't be read
  float humidity;              // %, NAN if the sensor couldn't be read
  long motion;
  long timerLeft;
  float current;
  unsigned long lastHeartBeat;
  float F1;                    // weather station: sea-level air pressure, hPa (NAN if unavailable)
  float F2, F3, F4, F5;        // spare
  long L1, L2, L3, L4, L5;     // spare
} contactorStationInformation;

static_assert(sizeof(contactorStationInformation) == 72, "RF24 payload must stay 72 bytes to match the base");

const uint8_t RF24_CHANNEL = 90;
const uint16_t THIS_NODE = 02;   // octal
const uint16_t BASE_NODE = 00;

//==== Settings ==========================================================================================================

// Elevation of the sensor, used to convert the measured (station) pressure to sea-level pressure, which is what weather
// reports quote.
const float ELEVATION_M = 238;

const unsigned long REPORT_INTERVAL = 60000;   // the base marks a node offline after 70 s without a message
const unsigned long MIN_REPORT_GAP = 2000;     // ignore update requests that come faster than this
const unsigned long FIRST_REPORT = 2000;       // report soon after power-up so the base sees the node right away
const unsigned long SENSOR_RETRY = 30000;      // try to find a missing BME280 again this often

RF24 radio(7, 8);                // CE, CSN
RF24Network network(radio);
Adafruit_BME280 bme;

bool sensorFound = false;
unsigned long lastSensorAttempt;
unsigned long lastReport;
bool reportedOnce = false;

//************************************************************************************************************************
void setup() {
  Serial.begin(115200);
  SPI.begin();
  if (!radio.begin()) {
    Serial.println(F("nRF24L01 not responding: check wiring and 3.3V supply"));
  }
  radio.setPALevel(RF24_PA_MAX);
  network.begin(RF24_CHANNEL, THIS_NODE);
  startSensor();
  Serial.println(F("Weather station started"));
  lastReport = millis();
}
//************************************************************************************************************************
void loop() {
  network.update();
  while (network.available()) {
    RF24NetworkHeader header;
    instructions message;
    network.read(header, &message, sizeof(message));
    if (message.instruction1 == 4) {
      Serial.println(F("Update requested by base"));
      sendReport();
    }
  }

  if (!sensorFound && millis() - lastSensorAttempt >= SENSOR_RETRY) {
    startSensor();
  }

  unsigned long sinceReport = millis() - lastReport;
  if ((!reportedOnce && sinceReport >= FIRST_REPORT) || sinceReport >= REPORT_INTERVAL) {
    sendReport();
  }
}
//************************************************************************************************************************
// Looks for the BME280 at both I2C addresses (most cheap boards use 0x76, Adafruit's uses 0x77).
void startSensor() {
  lastSensorAttempt = millis();
  static const uint8_t addresses[] = { 0x76, 0x77 };
  bool foundBmp280 = false;
  for (uint8_t address : addresses) {
    sensorFound = bme.begin(address);
    if (sensorFound) break;
    if (bme.sensorID() == 0x58) foundBmp280 = true;   // chip ID of the look-alike BMP280
  }
  if (!sensorFound) {
    if (foundBmp280) Serial.println(F("Found a BMP280, not a BME280: it has no humidity sensor"));
    else Serial.println(F("BME280 not found: check wiring (SDA A4, SCL A5) and that the board runs on 5V"));
    return;
  }
  // Weather-station settings from the datasheet: one measurement per request, then the sensor sleeps. Keeps the chip
  // from warming itself and skewing the temperature.
  bme.setSampling(Adafruit_BME280::MODE_FORCED,
                  Adafruit_BME280::SAMPLING_X1,    // temperature
                  Adafruit_BME280::SAMPLING_X1,    // pressure
                  Adafruit_BME280::SAMPLING_X1,    // humidity
                  Adafruit_BME280::FILTER_OFF);
  Serial.println(F("BME280 ready"));
}
//************************************************************************************************************************
void sendReport() {
  if (reportedOnce && millis() - lastReport < MIN_REPORT_GAP) return;

  contactorStationInformation report = {};
  report.isOnline = true;
  report.temperature = report.humidity = report.F1 = NAN;
  if (sensorFound && bme.takeForcedMeasurement()) {
    float stationPressure = bme.readPressure() / 100.0;   // Pa -> hPa
    report.temperature = bme.readTemperature() * 9.0 / 5.0 + 32;
    report.humidity = bme.readHumidity();
    report.F1 = stationPressure / pow(1.0 - ELEVATION_M / 44330.0, 5.255);   // barometric formula, to sea level
    Serial.print(F("Temperature: ")); Serial.print(report.temperature, 1);
    Serial.print(F(" F, humidity: ")); Serial.print(report.humidity, 0);
    Serial.print(F(" %, pressure: ")); Serial.print(report.F1, 1); Serial.println(F(" hPa"));
  }
  else {
    Serial.println(F("No BME280 reading"));
    sensorFound = false;   // look for it again
  }

  RF24NetworkHeader header(BASE_NODE);
  bool ok = network.write(header, &report, sizeof(report));
  Serial.println(ok ? F("Sent to base") : F("Base didn't acknowledge"));

  lastReport = millis();
  reportedOnce = true;
}
