#include <WiFi.h>  
#include <Firebase_ESP_Client.h>
#include <addons/RTDBHelper.h>
#define DATABASE_URL ""

FirebaseData fbdo;
FirebaseAuth auth;
FirebaseConfig configF;
char ssid[] = "";
char pass[] = "";

#include <Arduino.h>
#include <Ticker.h>
Ticker ticker;
bool fingerReady = false;
#define BUZZ 5

#include <SoftwareSerial.h>
SoftwareSerial lcd(25,26);
SoftwareSerial STM(27,14);

#include <Adafruit_Fingerprint.h>
#define mySerial Serial2
Adafruit_Fingerprint finger = Adafruit_Fingerprint(&mySerial);
int id=0; 

#include "DHT.h"
DHT dht1(18, DHT11);
DHT dht2(19, DHT11);
DHT dht3(21, DHT11);
int gas1=0, gas2=0, gas3=0;
float t1,h1,t2,h2,t3,h3;
int st1=0, st2=0, st3=0, st4=0, st5=0, st6=0;
int sp1=0, sp2=0, sp3=0, sp4=0, sp5=0, sp6=0;
int checkWarn = 0;
int ckID = -2;

void blink() {
  digitalWrite(BUZZ, !digitalRead(BUZZ));
}
void tick(int x=1, int y=90)
{
  while (x--)
  {
    digitalWrite(BUZZ,1); delay(y);
    digitalWrite(BUZZ,0); delay(y);
  }
}
void getIDfinger()
{
  if (ckID <= 0)
  {
    uint8_t p = finger.getImage();
    if (p != FINGERPRINT_OK)  ckID = -2;
    else
    {
      p = finger.image2Tz();
      if (p != FINGERPRINT_OK)  ckID = -1;
      else
      {
        p = finger.fingerFastSearch();
        if (p != FINGERPRINT_OK)  ckID = 0;
        else ckID = finger.fingerID; 
      }
    }
  }
}
void setup() {
  Serial.begin(9600);
  lcd.begin(9600);
  pinMode(BUZZ,OUTPUT); tick();

  finger.begin(57600); 
  fingerReady = finger.verifyPassword();
  if (!fingerReady) {
    lcd_print("t0.txt=\"# Finger Not Found #\"");
    Serial.println("Fingerprint reader unavailable");
    tick(1,1000);
  }
  ///////////////////////////////////////////////////////////////////
    WiFi.begin(ssid, pass);
    Serial.print("Connecting to Wi-Fi");
    WiFi.setAutoReconnect(true);
    // Continue local sensing while the station connects.
    Serial.printf("Firebase Client v%s\n\n", FIREBASE_CLIENT_VERSION);
    configF.database_url = DATABASE_URL;
    configF.signer.test_mode = true;
    Firebase.begin(&configF, &auth);
    Firebase.reconnectWiFi(true);
    Firebase.setDoubleDigits(5);
    
  dht1.begin();
  dht2.begin();
  dht3.begin();
  STM.begin(9600);
   
  tick(3,80);
  ticker.detach();

}

static bool validControl(const char *data, size_t len) {
  if (len != 11) return false;
  for (size_t i = 0; i < len; ++i) {
    if (i % 2 ? data[i] != '-' : (data[i] != '0' && data[i] != '1')) return false;
  }
  return true;
}

static bool parseGas(const char *data, size_t len, int *out) {
  if (len != 8 || data[2] != ',' || data[5] != ',') return false;
  int values[3];
  for (int i = 0; i < 3; ++i) {
    char a = data[i*3], b = data[i*3+1];
    if (a == ' ') a = '0'; // Legacy STM32 uses %2d.
    if (a < '0' || a > '9' || b < '0' || b > '9') return false;
    values[i] = (a-'0')*10 + b-'0';
  }
  for (int i = 0; i < 3; ++i) out[i] = values[i];
  return true;
}

void loop() {
  STM.listen();
  STM.println("CHECK"); delay(20);
  if (STM.available())
  {
    Serial.println("-------------------------");
    String rev = STM.readStringUntil('\n');
    int gas[3];
    if (parseGas(rev.c_str(), rev.length(), gas)) {
      gas1 = gas[0];
      gas2 = gas[1];
      gas3 = gas[2];
    }
  }

  h1 = dht1.readHumidity(); 
  t1 = dht1.readTemperature();
  h2 = dht2.readHumidity();
  t2 = dht2.readTemperature();
  h3 = dht3.readHumidity();
  t3 = dht3.readTemperature();

  char str[80];
  snprintf(str, sizeof str, "%4.1f*C %4.1f%% %2d%%",t1,h1,gas1);
  lcd_print("t0.txt=\"" + String(str) + "\"");
  snprintf(str, sizeof str, "%4.1f*C %4.1f%% %2d%%",t2,h2,gas2);
  lcd_print("t1.txt=\"" + String(str) + "\"");
  snprintf(str, sizeof str, "%4.1f*C %4.1f%% %2d%%",t3,h3,gas3);
  lcd_print("t2.txt=\"" + String(str) + "\"");

  const bool online = WiFi.status() == WL_CONNECTED && Firebase.ready();
  if (online)
  {
    snprintf(str, sizeof str, "%4.1f-%4.1f-%02d-%4.1f-%4.1f-%02d-%4.1f-%4.1f-%02d",t1,h1,gas1,t2,h2,gas2,t3,h3,gas3);
    Firebase.RTDB.setString(&fbdo, F("/Sensor"), String(str));
    if (Firebase.RTDB.getString(&fbdo, "/Control")) {
      String data = fbdo.to<String>();
      if (validControl(data.c_str(), data.length())) {
        st1 = data[0]-'0';
        st2 = data[2]-'0';
        st3 = data[4]-'0';
        st4 = data[6]-'0';
        st5 = data[8]-'0';
        st6 = data[10]-'0';
      }
    }
  }

  static bool buzzing = false;
  if (gas1>20 || gas2>20 || gas3>20 || t1>36 || t2>36 || t3>36)
  {
    if (!buzzing) ticker.attach(0.1, blink);
    buzzing = true;
    checkWarn = 1;
    if (online) {
      if (gas1>20) Firebase.RTDB.setString(&fbdo, F("/Warning"), "Cảnh_báo_khí_gas_Phòng_Khách!");
      else if (gas2>20) Firebase.RTDB.setString(&fbdo, F("/Warning"), "Cảnh_báo_khí_gas_Phòng_Ngủ!");
      else if (gas3>20) Firebase.RTDB.setString(&fbdo, F("/Warning"), "Cảnh_báo_khí_gas_Phòng_Bếp!");
      else if (t1>36) Firebase.RTDB.setString(&fbdo, F("/Warning"), "Cảnh_báo_nhiệt_độ_cao_Phòng_Khách!");
      else if (t2>36) Firebase.RTDB.setString(&fbdo, F("/Warning"), "Cảnh_báo_nhiệt_độ_cao_Phòng_Ngủ!");
      else if (t3>36) Firebase.RTDB.setString(&fbdo, F("/Warning"), "Cảnh_báo_nhiệt_độ_cao_Phòng_Bếp!");
    }
  }
  else
  {
    ticker.detach();
    buzzing = false;
    digitalWrite(BUZZ,0);
    if (checkWarn && online)
    {
      if (Firebase.RTDB.setString(&fbdo, F("/Warning"), F("_"))) checkWarn = 0;
    }
  }
  
  lcd.listen();
  if (lcd.available())
  {
    String rev = lcd.readStringUntil('\n');
    Serial.println(rev);
    bool recognized = true;
    if (rev.indexOf("Led1ON")!=-1)  st1=1;
    else if (rev.indexOf("Led1OFF")!=-1) st1=0;
    else if (rev.indexOf("Led2ON")!=-1)  st2=1;
    else if (rev.indexOf("Led2OFF")!=-1) st2=0;
    else if (rev.indexOf("Led3ON")!=-1)  st3=1;
    else if (rev.indexOf("Led3OFF")!=-1) st3=0;
    else if (rev.indexOf("FanON")!=-1)   st4=1;
    else if (rev.indexOf("FanOFF")!=-1)  st4=0;
    else if (rev.indexOf("OpenGATE")!=-1)  st5=1;
    else if (rev.indexOf("CloseGATE")!=-1) st5=0;
    else if (rev.indexOf("OpenDOOR")!=-1)  st6=1;
    else if (rev.indexOf("CloseDOOR")!=-1) st6=0;
    else recognized = false;

    String da = String(st1)+"-"+String(st2)+"-"+String(st3)+"-"+String(st4)+"-"+String(st5)+"-"+String(st6);
    if (recognized && online) Firebase.RTDB.setString(&fbdo, F("/Control"), da);
  }

  // Keep blocking fingerprint UART calls out of the timer task.
  static unsigned long lastScan = 0;
  if (fingerReady && millis() - lastScan >= 200) {
    lastScan = millis();
    getIDfinger();
  }
  if (ckID > 0) // đúng vân tay theo ID
  {
    Serial.println("Finger ID: "+String(ckID));
    st6 = 1; // mở cửa
    tick(2,80);
    String da = String(st1)+"-"+String(st2)+"-"+String(st3)+"-"+String(st4)+"-"+String(st5)+"-"+String(st6);
    if (online) Firebase.RTDB.setString(&fbdo, F("/Control"), da);
    ckID = -2;
  }

///////////////////////////////////////////////////////////////////
  if (st1 != sp1)
  {
    tick(1,60);
    if (st1==1) {STM.println("Led1ON"); lcd_print("b0.bco=2016");}
    else        {STM.println("Led1OFF"); lcd_print("b0.bco=50712");}
    sp1 = st1;
  }
  if (st2 != sp2)
  {
    tick(1,60);
    if (st2==1) {STM.println("Led2ON"); lcd_print("b1.bco=2016");}
    else        {STM.println("Led2OFF"); lcd_print("b1.bco=50712");}
    sp2 = st2;
  }
  if (st3 != sp3)
  {
    tick(1,60);
    if (st3==1) {STM.println("Led3ON"); lcd_print("b2.bco=2016");}
    else        {STM.println("Led3OFF"); lcd_print("b2.bco=50712");}
    sp3 = st3;
  }
  if (st4 != sp4)
  {
    tick(1,60);
    if (st4==1) {STM.println("FanON"); lcd_print("b3.bco=2016");}
    else        {STM.println("FanOFF"); lcd_print("b3.bco=50712");}
    sp4 = st4;
  }
  if (st5 != sp5)
  {
    tick(1,60);
    if (st5==1) {STM.println("OpenGATE"); lcd_print("b5.bco=2016");}
    else        {STM.println("CloseGATE"); lcd_print("b5.bco=50712");}
    sp5 = st5;
  }
  if (st6 != sp6)
  {
    tick(1,60);
    if (st6==1) {STM.println("OpenDOOR"); lcd_print("b4.bco=2016");}
    else        {STM.println("CloseDOOR"); lcd_print("b4.bco=50712");}
    sp6 = st6;
  }

}

void lcd_print(String ss)
{
  lcd.print(ss);
  lcd.write(0xFF); lcd.write(0xFF); lcd.write(0xFF);
}
