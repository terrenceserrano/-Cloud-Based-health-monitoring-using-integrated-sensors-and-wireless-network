/* below codes with "#include" are the libraries used */
#include <Meeo.h>
#include <NTPtimeESP.h>
#include <Wire.h>
#include <Adafruit_ADS1015.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_TSL2561_U.h>

Adafruit_ADS1115 ads; /* this is used for naming the ADC */
#define RELAY_PIN D3  /* connection of the relay to the nodeMCU */

NTPtime NTPch("ch.pool.ntp.org");  /* server used to get time and date data */

/* SSID and password is for the WIFI and for the NTP library,
   you may change the SSID and password to you wifi credentials
*/
char *ntpssid     = "Kasoooy";
char *ntppass  = "WALANGP@SSWORD99";

/* Namespace and accesskey is used to access Meeo
   SSID and password is for the wifi, you may
   change the SSID and password to you wifi credentials
*/
String nameSpace = "ts-p2t8vha9";
String accessKey = "user_OFIYj7bYZnEHXysJ";
String ssid = "Kasoooy";
String pass = "WALANGP@SSWORD99";

/* the following lines are used for the data channel in Meeo */
String lampChannel = "data-lamp-a";

String solarChannel = "solar-panel-voltage-a";
String batteryChannel = "battery-level-a";
String lampStateChannel = "lamp-state-a";
String lampCheckChannel = "lamp-check-a";
String lampLightChannel = "lamp-light-a";
String ambientLightChannel = "ambient-light-a";

/* variable used as data holders */
String lampCheck, lampState, lampData;

unsigned long previous = 0;

int currentHour;

unsigned long timeIntervalMinute = 1; /* this is in minute format. edit this part with your desired interval in minutes */
unsigned long timeIntervalSeconds = timeIntervalMinute * 60;
int timeInterval = timeIntervalSeconds * 1000;

strDateTime dateTime;  /* used for naming, making easier calls for data reading */

/* this boolean variables are only used for checking */
boolean isDayPosted = false;
boolean isNightPosted = false;

/* used for setting the sensor address as well as its unique ID */
Adafruit_TSL2561_Unified tsl = Adafruit_TSL2561_Unified(TSL2561_ADDR_FLOAT, 12345);

/* this block of code is where initialization starts this is where you setup your serial monitor,
   libraries and modules setup and establishing connection to Meeo. This block of code runs only
   once, at the beginning after powering up the board so it may take some time to get sensor readings. */
void setup() {
  Serial.begin(115200);
  setupADC();
  setupNTPtimeESP();
  setupTSL2561();
  pinMode(RELAY_PIN, OUTPUT);

  Meeo.setEventHandler(meeoEventHandler);
  Meeo.begin(nameSpace, accessKey, ssid, pass);
  readHour();
}

/* this is the program life cycle */
void loop() {
  Meeo.run();

  /* below variables are used as a holder for sensor data as well as mapped values */
  sensors_event_t event;
  tsl.getEvent(&event);

  int ambientLight = event.light;
  int solarPanelVoltageRaw = readSolarPanelVoltage();
  int batteryVoltageRaw = readBatteryVoltage();
  int lampLightReadingRaw = readLight();

  float batteryVoltage = mapf(batteryVoltageRaw, 0.00, 851, 0.00, 12.78);
  float batteryLevel = mapf(batteryVoltage, 0.00, 12.78, 0.00, 100);

  if (batteryLevel >= 100.00) {
    batteryLevel = 100;
  }

  float solarPanelVoltage = mapf(solarPanelVoltageRaw, 0.00, 14600, 0.00, 12.78);

  if (solarPanelVoltage > 12.78 ) {
    solarPanelVoltage = 12.78;
  }

  int lampLightLux = map(lampLightReadingRaw, 0, 14287, 0, 2500);
  /* below block of code is used for sending data over to Meeo */
  if (millis() - previous >= timeInterval) {
    previous = millis();
    readHour();

    /* adding up all the data into 1 string variable to easily send it to Meeo */

    if (currentHour >= 18 || currentHour <= 5) { /*to check if it is nighttime*/
      if (!isNightPosted) { /* checking if the bulb is already turned on*/
        lampState = "ON";       /* setting lampstate as on if it is nighttime */
        isNightPosted = true;
        isDayPosted = false;
      }
      Serial.println("NIGHT");
      pinMode(D3, OUTPUT); /* turning the bulb off*/
      if (lampLightReadingRaw >= 10000) {
        lampCheck = "WORKING";      /* setting lampCheck as working if the bulb is detected*/
      } else {
        lampCheck = "NOT WORKING";  /* setting lampCheck as not working if the bulb is not detected*/
      }
    } else if (currentHour >= 6 || currentHour <= 17) { /* to check if it is daytime*/
      if (!isDayPosted) { /* checking if the bulb is already turned off*/
        lampState = "OFF";  /* setting lampstate as off if it is daytime */
        isDayPosted = true;
        isNightPosted = false;
      }
      Serial.println("DAY");
      pinMode(D3, INPUT); /* turning the bulb on*/
    }
    /* this line of code is for adding each reading into a single variable */
    lampData = lampCheck + "," + lampState + "," + batteryLevel + "," + solarPanelVoltage;
    
    /* these lines of codes are for the publishing of data into the mqtt channels thru meeo. */
    Meeo.publish(solarChannel, String(solarPanelVoltage), false, false);
    Meeo.publish(batteryChannel, String(batteryLevel), false, false);
    Meeo.publish(lampStateChannel, lampState, false, false);
    Meeo.publish(lampCheckChannel, lampCheck, false, false);
    Meeo.publish(lampLightChannel, String(lampLightLux) , false, false);
    Meeo.publish(ambientLightChannel, String(ambientLight), false, false);
    Meeo.publish(lampChannel, lampData, false, false);  /* function used to send data over to Meeo */

  }
  WiFi.mode(WIFI_OFF);    /* used for turning the wifi connection off */
  WiFi.forceSleepBegin(); /* this line is where you put the esp into modem sleep */
  delay(timeInterval); /* this line is the delay used for the interval in between modem sleep and waking up */

  WiFi.forceSleepWake(); /* this line is for waking up the ESP module. */ 
  delay(1); /* delay is used for the waking up method to kick in. */
  WiFi.mode(WIFI_STA); /*enabling the wifi connectivity function of the board*/
}

/* below function is used to check the status
   of the connection to Meeo
*/
void meeoEventHandler(MeeoEventType event) {
  switch (event) {
    case WIFI_DISCONNECTED:
      Serial.println("Not Connected to WiFi");
      break;
    case WIFI_CONNECTING:
      Serial.println("Connecting to WiFi");
      break;
    case WIFI_CONNECTED:
      Serial.println("Connected to WiFi");
      break;
    case MQ_DISCONNECTED:
      Serial.println("Not Connected to MQTT Server");
      break;
    case MQ_CONNECTED:
      Serial.println("Connected to MQTT Server");
      break;
    case MQ_BAD_CREDENTIALS:
      Serial.println("Bad Credentials");
      break;
    case AP_MODE:
      Serial.println("AP Mode");
      break;
    default:
      break;
  }
}

/* below functions are used for setting up libraries/modules
   like the 16-bit ADC and establishing connection to the
   NTP server for getting accurate time from the internet
*/
void setupADC()
{
  ads.setGain(GAIN_TWOTHIRDS);
  ads.begin();
}

void setupNTPtimeESP() {
  WiFi.mode(WIFI_STA);
  WiFi.begin (ntpssid, ntppass);
  while (WiFi.status() != WL_CONNECTED) {
    Serial.print(".");
    delay(500);
  }
  Serial.println("WiFi connected");
}

/* below function is used to convert a large raw data into desired output*/
float mapf(double val, double in_min, double in_max, double out_min, double out_max) {
  return (val - in_min) * (out_max - out_min) / (in_max - in_min) + out_min;
}

/* below functions are used to read sensor data and get time data(hour) */
int readSolarPanelVoltage() {
  int solarPanelVoltageReading = ads.readADC_SingleEnded(0);
  return solarPanelVoltageReading;
}

int readBatteryVoltage() {
  int batteryVoltageReading = analogRead(A0);
  return batteryVoltageReading;
}

int readLight() {
  int lightReading = ads.readADC_SingleEnded(2);
  return lightReading;
}

String readHour() {
  dateTime = NTPch.getNTPtime(7, 1);

  if (dateTime.valid) {
    currentHour = dateTime.hour;
  }
  Serial.println(currentHour);
}

void setupTSL2561(void)
{
  tsl.enableAutoRange(true);            /* Auto-gain ... switches automatically between 1x and 16x */
  tsl.setIntegrationTime(TSL2561_INTEGRATIONTIME_101MS);  /* reading resolution and speed */
}
