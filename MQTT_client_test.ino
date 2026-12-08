//  KONSTANTINOS MAVRODIS ICSDM422004
// Define libraries
//-----------------------------
#include <WiFi.h>
#include <DHTesp.h>  // Library to be used to read the DHT22 sensor
#include <PubSubClient.h>
#include <stdio.h>
//-----------------------------
//-----------------------------


// Define constants and global variables 
//-----------------------------
int TempLimit=0;
int humLimit=0;
int SamplingLimit=0;
/** define DHT */
/*******  global variables for regression   *********/
const int NUM_READINGS = 5; // Number of readings to use for linear regression
float temperatureReadings[NUM_READINGS]; // Array to store temperature readings
float timeReadings[NUM_READINGS]; // Array to store time readings
float humidityReadings[NUM_READINGS];
int currentReadingIndex = 0; // Index of the current reading in the array
float a = 0.0; // Coefficient a of the linear interpolation equation
float b = 0.0; // Coefficient b of the linear interpolation equation
const int MEASUREMENT_INTERVAL = 5000; // 5 seconds
float timer;

/***************************************************************************************************/
#define DHTPIN 23     // Digital pin connected to the DHT sensor
#define DHTTYPE DHT22 
DHTesp  dht;
// MQTT connection parameters
//------
const char* MQTT_USER = "user3"; // *** Replace with your username, e.g. user2, user3 etc. (leave it as it is for the test)
const char* MQTT_CLIENT = "user3";  // *** Must be unique, replace with your username, e.g. user2, user3 etc. (same as MQTT_USER)
const char* MQTT_TOPIC_CONTROL = "control"; // New topic for sending control message
const char* MQTT_TOPIC_DATA = "data"; // New topic for receiving data
const char* MQTT_TOPIC_DATA_CRC = "dataCrc"; // New topic for sending the coded number
const char* MQTT_ADDRESS = "esp-32.zapto.org";
//------
//------

// WiFi connection parameters (WPA security protocol) 
// *** Replace with your onw SSID name and password
//------
const char* WIFI_SSID     = "CCSL_B9";
const char* WIFI_PASSWORD = "ccsl_lab";
//------
//------

char testTopicControl[150], testTopicData[150], testTopicDataCrc[150];
unsigned long measPreviousMillis = 0;
//-----------------------------
//-----------------------------

void callback(char*, byte*, unsigned int);


WiFiClient wifiClient;
PubSubClient client(MQTT_ADDRESS, 1883, callback, wifiClient);


void callback(char* topic, byte* payload, unsigned int length) {
  char p[length + 1];
  memcpy(p, payload, length);
  p[length] = NULL;
  String message(p);
  String topic_str(topic);

  // Print received messages and topics
  //------
  Serial.println("");
  Serial.println("Callback function");
  Serial.println("Topic: ");
  Serial.println(topic);

  Serial.println("Message: ");
  Serial.println(message);
  //------
  //------

  // Check received messages and topics
  //------
  if (topic_str == testTopicControl){
    if(message == "sendConfig"){
      Serial.println("MQTT communication established.");
    }
  }
  if (topic_str == testTopicData) {
      
      int number = message.toInt();  // convert from string to int
      int segments[3] ;
      int divisor = 10000;
      // Iterate through the digits and extract segments
      for (int i = 0; i < 3; i++) {
         segments[i] = (number / divisor) % 100;
         divisor /= 100;
      }
      String encodedNumber = "";
      // Print the segments
      for (int i = 0; i < 3; i++) {
         Serial.print("Number ");
         Serial.print(i + 1);
         Serial.print(": ");
         Serial.println(segments[i]);
         byte crc = computeCRC8(segments[i]);
         encodedNumber +="0" +String(crc);
    }
    TempLimit = segments[1];
    humLimit = segments[2];
    SamplingLimit = segments[0];  // first value is the delay time 
    Serial.println(encodedNumber);
    // Publish the encoded number to the dataCrc topic
    client.publish(testTopicDataCrc, encodedNumber.c_str());
    Serial.println("Encoded number published to dataCrc topic");
    
  }
  else if (topic_str == testTopicControl){
      if (message.equals("startMeasurements")) {
        Serial.println("Received startMeasurements . Begin measurements...");
      // Add your code here to start the measurements
      startMeasurements();

  }
  }
  else if (topic_str == testTopicControl){
    if (message == "updateConfig"){
      Serial.println("updateConfig ");
      delay(2000);
      //reconfiguring values of global variables to initial state in order to do all things from beginning.
      for (int v = 0; v < NUM_READINGS; v++) {
          temperatureReadings[v]=0; 
          timeReadings[v]=0;
      }
      currentReadingIndex=0;
      NUM_READINGS;
      sendConfig();
    }
  }
}

byte computeCRC8(byte byteVal) {
  const byte generator = 0x03;
  byte crc = 0; // Init crc register with 0
  byte inputstream[2] = {byteVal, 0x00}; // Append 8 zero bits to the input byte, byteval einai to byte tis eisodou gia epejergasia inputstream[0]=byteval apothikeuei to byte eisodoy sthn prwti thesi,inputstream[1] = 0x00 prosthiki 8 bit   

  // Handle each bit of input stream by iterating over each bit of each input byte
  for (int byteIndex = 0; byteIndex < 2; byteIndex++) {
    byte b = inputstream[byteIndex];
    for (int bitIndex = 7; bitIndex >= 0; bitIndex--) {
      // Check if MSB is set
      if ((crc & 0x80) != 0) {   // If the result of the bitwise AND operation is non-zero, it means the MSB is set (equal to 1). Conversely, if the result is zero, it means the MSB is not set (equal to 0).
        // MSB set, shift it out of the register
        crc = (crc << 1);
        // Shift in next bit of input stream:
        // If it's 1, set LSB of crc to 1.
        // If it's 0, set LSB of crc to 0.
        crc = ((b & (1 << bitIndex)) != 0) ? (crc | 0x01) : (crc & 0xFE);
        // Perform the 'division' by XORing the crc register with the generator polynomial
        crc = (crc ^ generator);
      } else {
        // MSB not set, shift it out and shift in next bit of input stream. Same as above, just no division
        crc = (crc << 1);
        crc = ((b & (1 << bitIndex)) != 0) ? (crc | 0x01) : (crc & 0xFE);
      }
    }
  }

  return crc;
}

void startMeasurements(){

  float humidity = dht.getHumidity(); //get the temperature and humidity from DHT sensor 
  float temperature = dht.getTemperature();
  Serial.println("Temperature :");
  Serial.println(temperature,1);//display temperature
  Serial.println("Humidity :");
  Serial.println(humidity,1);//display humidity 
  Serial.println("Temperature threshold: ");//display Temperature threshold
  Serial.println(TempLimit);
  Serial.println("Humidity threshold: ");//display Humidity threshold
  Serial.println(humLimit);
  Serial.println("Sampling time: ");
  Serial.println(SamplingLimit);//display Sampling threshold
  Serial.println(" ********************************************************* ");
  if(temperature>TempLimit){
     Serial.println("Temperature High" );
  }
  if(humidity>humLimit){
     Serial.println("Humidity High");  
  }
  delay(SamplingLimit); // delay according SamplingLimit
  timer = SamplingLimit; // init timer according 2 digits from string
  temperatureReadings[currentReadingIndex] = temperature; // add temperature value to array
  timer = timer + SamplingLimit; // increase the working measurement time
  timeReadings[currentReadingIndex] = timer; // add timer value to array
  // Shift the readings in the arrays
  for (int i = NUM_READINGS - 1; i > 0; i--) {
    temperatureReadings[i] = temperatureReadings[i - 1];
    humidityReadings[i] = humidityReadings[i - 1];
  }
  // Add the new readings to the arrays
  temperatureReadings[0] = temperature;
  humidityReadings[0] = humidity;
  currentReadingIndex++;
  // Check if the current reading index exceeds the maximum number of readings
  if (currentReadingIndex >= NUM_READINGS) {
    // Reset the current reading index to 0
    currentReadingIndex = 0;
  }
    // Perform linear regression on the temperature readings
    // Calculate the sums needed for linear regression
    float sumX = 0.0;
    float sumY = 0.0;
    float sumXY = 0.0;
    float sumX2 = 0.0;

    for (int i = 0; i < NUM_READINGS; i++) {
      float x = timeReadings[i] * (MEASUREMENT_INTERVAL / 1000.0); // calculate x
      float y = temperatureReadings[i]; // calculate y
      sumX += x;
      sumY += y;
      sumXY += x * y;  // calculate sum(x*y)
      sumX2 += x * x;  //calculate sum(x^2)
    }

    // Calculate the coefficients a and b of the linear interpolation equation
    a = (NUM_READINGS * sumXY - sumX * sumY) / (NUM_READINGS * sumX2 - sumX * sumX);
    b = (sumY - a * sumX) / NUM_READINGS;

    // Print the coefficients a and b
    Serial.print(" Coefficient a: ");
    Serial.print(a);
    Serial.print(", Coefficient b: ");
    Serial.println(b);
}


void mqttReconnect() {
  // Loop until we're reconnected
  while (!client.connected()) {
    Serial.print("Attempting MQTT connection...");
    // Attempt to connect
    if (client.connect(MQTT_CLIENT, "samos", "samos21")) {
      Serial.println("MQTT connected");
      topicSubscribe();
    } 
    
    else {
      Serial.print("failed, rc=");
      Serial.print(client.state());
      Serial.println(" try again in 5 seconds");
      // Wait 5 seconds before retrying
      delay(5000);
    }
  }
}
// subsrcribe to 3 topics
void topicSubscribe() {
  if(client.connected()) {

    Serial.println("Subscribe to MQTT topics: ");
    Serial.println(testTopicData);
    Serial.println(testTopicControl);
    Serial.println(testTopicDataCrc);
    client.subscribe(testTopicData);
    client.subscribe(testTopicControl);
    client.subscribe(testTopicDataCrc);

    client.loop();
  }  
}

void sendConfig() {
  if (client.connected()) { // if MQTT server coinnected
    client.publish(testTopicControl, "sendConfig"); // send config
    Serial.println("");
    Serial.println("**************************");
    Serial.println("Config message sent");
  }
}


void setup() {
  // put your setup code here, to run once:


  // Connect to WiFi and establish serial connection
  //------
  Serial.begin(115200);
  delay(1000);

  Serial.println();

  Serial.print("Connecting to ");
  Serial.println(WIFI_SSID);

  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  Serial.print("Wait for WiFi...");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println("");
  Serial.println("WiFi Connected");
  Serial.println("IP address: ");
  Serial.println(WiFi.localIP());
  //------
  //------

  // Connect to MQTT broker and subscribe to topics
  //------
  client.setCallback(callback);

  // Define MQTT topic names
  sprintf(testTopicData, "%s/%s", MQTT_USER, MQTT_TOPIC_DATA); //topic userx/data
  sprintf(testTopicControl, "%s/%s", MQTT_USER, MQTT_TOPIC_CONTROL); // topic userx/control
  sprintf(testTopicDataCrc, "%s/%s", MQTT_USER, MQTT_TOPIC_DATA_CRC);  //topic userx/datacrc

  Serial.print("Wait for MQTT broker...");

  // Subscribe to topics and reconnect to MQTT server
  mqttReconnect();
  /* DHT22 */
  dht.setup(DHTPIN, DHTesp::DHT22);
}

void loop() {
  // put your main code here, to run repeatedly:

  unsigned long currentMillis = 0;

  currentMillis = millis();

  // Execute if block every 10000ms and send data
  //------  
  if ((currentMillis - measPreviousMillis) >=  10000) {
    if (client.connected()) { // if MQTT server coinnected
      sendConfig();
      
    }
    measPreviousMillis = currentMillis;
  }
  //------ 
  //------ 

  // Reconnect to WiFi if not connected
  //------
  if (WiFi.status() != WL_CONNECTED) {
    Serial.print("Reconnecting to WiFi...\n");
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  }

  while (WiFi.status() != WL_CONNECTED) {
    Serial.print(".");
    delay(500);
  }
  //------
  //------

  // Reconnect to MQTT broker if not connected
  //------
  if (!client.connected()) {
    mqttReconnect();
  }
  client.loop();
}