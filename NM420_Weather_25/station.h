// NM420 Weather 2.5
#include <Arduino.h>
#include <Wire.h>
#include <DHT.h>
#include <WiFi.h>
#include <WebServer.h>
#include <cmath>

constexpr int SDA_PIN=39, SCL_PIN=38, TEMP_EN=40, VEXT_EN=47, DATA_PIN=14, KEY=45;
constexpr uint8_t ADDR=0x38;
DHT dht(DATA_PIN,DHT22);
WebServer web(80);
bool online=false, bus=false;
uint32_t lastKey=0;
char line[250]="Ожидание первого измерения";
struct Reading {
  uint32_t good=0, bad=0;
  float temp=NAN,rh=NAN; char text[96]{};
  void save(const char *err,float t,float h,float maxT) {
    if (!err && (!std::isfinite(t)||!std::isfinite(h)||t < -40||t>maxT||h<0||h>100)) err="RANGE";
    temp=err?NAN:t;rh=err?NAN:h; if (err) {
      ++bad;
      snprintf(text,sizeof text,"ERR %s | ok=%lu err=%lu",err,(unsigned long)good,(unsigned long)bad);
    } else {
      ++good;
      snprintf(text,sizeof text,"%+.1f C   %.1f %% | ok=%lu err=%lu",t,h,(unsigned long)good,(unsigned long)bad);
    }
  }
} inRoom, outside;

bool command(uint8_t cmd,uint8_t param){
  Wire.beginTransmission(ADDR);
  Wire.write(cmd); Wire.write(param); Wire.write((uint8_t)0);
  return Wire.endTransmission()==0;
}
const char *readAHT(float &t,float &h){
  if(!bus) return "I2C_INIT";
  if(!command(0xAC,0x33)) return "NO_ACK";
  delay(85);
  for(int k=0;k<6;k++){
    uint8_t b[7];
    if(Wire.requestFrom(ADDR,(size_t)7)!=7) return "I2C_READ";
    for(auto &v:b) v=Wire.read();
    if(b[0]&0x80){delay(10);continue;}
    if(!(b[0]&8)){command(0xBE,8);return "CAL";}
    uint8_t crc=0xff;
    for(int i=0;i<6;i++){
      crc^=b[i];
      for(int j=0;j<8;j++) crc=(crc&128)?(crc<<1)^0x31:crc<<1;
    }
    if(crc!=b[6]) return "CRC";
    h=((b[1]<<12)|(b[2]<<4)|(b[3]>>4))*100.f/1048576;
    t=(((b[3]&15)<<16)|(b[4]<<8)|b[5])*200.f/1048576-50;
    return nullptr;
  }
  return "BUSY";
}
void sample(){
  float t=NAN,h=NAN;
  auto error=readAHT(t,h);
  inRoom.save(error,t,h,85);
  h=dht.readHumidity();
  t=dht.readTemperature();
  outside.save((std::isnan(t)||std::isnan(h))?"DATA":nullptr,t,h,80);
  snprintf(line,sizeof line,"%lus | AHT20: %s | DHT22: %s",(unsigned long)(millis()/1000),inRoom.text,outside.text);
  Serial.println(line);
}
#include "panel.h"
#include <LittleFS.h>
#include <Preferences.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include "roots.h"
struct Glyph{int w,offset;};
#include "fonts.h"
#include "bold.h"
EpdDriver panel;bool panelReady=false;
Preferences prefs;
String ssid,pass,apKey;
bool disk=false,writeOK=true;
int page=0;
uint32_t apStart=0;
struct Cache {
  uint32_t magic,wakes,fail;
  int page,driver,rssi,offset;
  time_t fetched,attempt,draw,started;
  struct Weather{char date[6];float lo,hi;int code;} day[3];
};
RTC_DATA_ATTR Cache memo;
bool en=false;
String city;
float latitude,longitude,adj[4];
int stepMin,mv=0,percent=-1;
const char* tr(const char* ru,const char* eng){return en?eng:ru;}
void loadSettings(){
 prefs.begin("meteo2",false);
 en=prefs.getBool("en",false);
 ssid=prefs.getString("s",""); pass=prefs.getString("p","");
 city=prefs.getString("city","Магадан");
 latitude=prefs.getFloat("lat",59.56f);longitude=prefs.getFloat("lon",150.81f);
 stepMin=prefs.getInt("step",15);
 if(!prefs.getBool("v24",false)){
   if(stepMin==5){stepMin=15;prefs.putInt("step",15);}
   prefs.putBool("v24",true);
 }
 for(int i=0;i<4;i++)adj[i]=prefs.getFloat(("a"+String(i)).c_str(),0);
}
void battery(){
 digitalWrite(PIN_ADC_EN,HIGH);delay(20);
 analogReadMilliVolts(PIN_BATT_ADC);analogSetPinAttenuation(PIN_BATT_ADC,ADC_11db);
 uint32_t s=0;
 for(int i=0;i<8;i++){s+=analogReadMilliVolts(PIN_BATT_ADC);delay(1);}
 digitalWrite(PIN_ADC_EN,LOW);
 mv=s*BATT_ADC_DIV/8;
 if(mv<2600||mv>4350)return;
 const int v[]={3300,3520,3650,3720,3780,3850,3950,4070,4200};
 const int q[]={0,5,15,30,45,60,75,90,100};
 percent=100;
 for(int i=1;i<9;i++)if(mv<=v[i]){
   percent=constrain((int)map(mv,v[i-1],v[i],q[i-1],q[i]),0,100);break;}
}
void measure(){
 sample();
 for(int i=0;i<2;i++){
   auto &r=i?outside:inRoom;
   if(!isnan(r.temp))r.temp+=adj[2*i];
   if(!isnan(r.rh))r.rh=constrain(r.rh+adj[2*i+1],0.f,100.f);
 }
}
// The journal keeps its original UTC+11 bucket keys across time zone changes.
const int zone=11*3600;
bool synced(){return time(nullptr)>1767225600;}
String stamp(time_t t,const char* fmt="%H:%M"){
  tm local; t+=memo.offset;gmtime_r(&t,&local);char s[40];strftime(s,sizeof s,fmt,&local);return s;
}
String value(float x){return isnan(x)?String("--"):String(x,1);}
struct Point {uint32_t slot; float t[2],h[2];};
Point hist[576]{};
uint32_t latest=0;
String pathFor(uint32_t day){return "/day"+String(day%8);}
// On a cold start without NTP, the newest stored slot still anchors CSV export.
void restoreOffline(){
  for(int i=0;i<8;i++){
    String path=pathFor(i);if(!LittleFS.exists(path))continue;
    File f=LittleFS.open(path);Point p;
    if(f && f.size()>=sizeof p && f.seek((f.size()/sizeof p-1)*sizeof p)
       && f.read((uint8_t*)&p,sizeof p)==sizeof p && p.slot>latest && p.slot/288%8==i)latest=p.slot;
  }
}
void restoreLog(){
  uint32_t today=(time(nullptr)+zone)/86400;
  for(int i=1;i>=0;i--){
    String path=pathFor(today-i);
    if(!LittleFS.exists(path))continue;
    File f=LittleFS.open(path);
    Point p;
    while(f.read((uint8_t*)&p,sizeof p)==sizeof p)
      if(p.slot/288==today-i && p.slot<=(time(nullptr)+zone)/300){
        hist[p.slot%576]=p;latest=p.slot;
      }
  }
}
void record(){
  if(!synced())return;

  uint32_t k=(time(nullptr)+zone)/300;
  if(k<=latest)return;
  Point p{k,{inRoom.temp,outside.temp},{inRoom.rh,outside.rh}};
  hist[k%576]=p;latest=k;
  if(!disk)return;
  String path=pathFor(k/288);
  bool append=false;
  if(LittleFS.exists(path)){
    File old=LittleFS.open(path);Point first;
    append=old.read((uint8_t*)&first,sizeof first)==sizeof first && first.slot/288==k/288;
  }
  File f=LittleFS.open(path,append?FILE_APPEND:FILE_WRITE);
  writeOK=f && f.write((uint8_t*)&p,sizeof p)==sizeof p;
  f.close();
}
struct Day{String date;float lo,hi;int code;};
Day days[3];
time_t fetched=0;
bool forecast(){
  WiFiClientSecure tls;tls.setCACert(roots);tls.setHandshakeTimeout(8);
  HTTPClient http;http.setTimeout(8000);http.useHTTP10(true);
  http.setConnectTimeout(6500);
  if(!http.begin(tls,String("https://api.open-meteo.com/v1/forecast?latitude=")+String(latitude,5)+"&longitude="+String(longitude,5)+"&daily=weather_code,temperature_2m_min,temperature_2m_max&timezone=auto&forecast_days=3"))return false;
  int status=http.GET();Serial.printf("Open-Meteo %d\n",status);
  if(status!=200)return false;
  JsonDocument doc;if(deserializeJson(doc,http.getStream()))return false;
  auto d=doc["daily"];
  Day next[3];
  for(int i=0;i<3;i++){
    String date=d["time"][i].as<String>();
    if(date.length()!=10||!d["temperature_2m_min"][i].is<float>()||!d["temperature_2m_max"][i].is<float>()||!d["weather_code"][i].is<int>())return false;
    next[i]={date.substring(8)+"."+date.substring(5,7),d["temperature_2m_min"][i].as<float>(),d["temperature_2m_max"][i].as<float>(),d["weather_code"][i].as<int>()};
  }
  for(int i=0;i<3;i++)days[i]=next[i];
  int off=doc["utc_offset_seconds"]|memo.offset;
  if(off>=-43200&&off<=50400&&off!=memo.offset){memo.offset=off;prefs.putInt("tz",off);}
  fetched=time(nullptr);return true;
}
void radioOff(){
 WiFi.setAutoReconnect(false);
 WiFi.disconnect(true,false);
 WiFi.mode(WIFI_OFF);
}
void refreshWeather(){
 if(!ssid.length())return;
 WiFi.persistent(false);WiFi.mode(WIFI_STA);WiFi.setAutoReconnect(false);
 WiFi.begin(ssid.c_str(),pass.c_str());
 uint32_t start=millis();
 while(WiFi.status()!=WL_CONNECTED && millis()-start<14000)delay(80);
 bool ok=false;
 if(WiFi.status()==WL_CONNECTED){
  memo.rssi=WiFi.RSSI();
  configTime(0,0,"pool.ntp.org","time.google.com","time.cloudflare.com");
  start=millis();
  while(!synced() && millis()-start<9000)delay(80);
  if(synced())ok=forecast();
 }
 radioOff();
 memo.attempt=time(nullptr);
 if(!ok){memo.fail++;return;}
 memo.fail=0;memo.fetched=fetched;
 for(int i=0;i<3;i++){
   auto &d=memo.day[i];days[i].date.toCharArray(d.date,sizeof d.date);
   d.lo=days[i].lo;d.hi=days[i].hi;d.code=days[i].code;
 }
}
void restoreForecast(){
 fetched=memo.fetched;
 for(int i=0;i<3;i++){auto &d=memo.day[i];days[i]={String(d.date),d.lo,d.hi,d.code};}
}
const char* sky(int c){
  if(en)return c==0?"Clear":c<=2?"Cloudy":c==3?"Overcast":c<=48?"Fog":c<=57?"Drizzle":c<=67?"Rain":c<=77?"Snow":c<=82?"Showers":c<=86?"Snowfall":"Storm";
  return c==0?"Ясно":c<=2?"Облачно":c==3?"Пасмурно":c<=48?"Туман":c<=57?"Морось":c<=67?"Дождь":c<=77?"Снег":c<=82?"Ливень":c<=86?"Снегопад":"Гроза";
}
void label(int x,int y,int size,String s,int color=GxEPD_BLACK){
  auto &a=*_activeDisplay;
  const Glyph* g=size==19?g19:size==16?g16:size==14?g14:size==18?g18:size==24?g24:size==34?g34:g44;
  const uint8_t* b=size==19?b19:size==16?b16:size==14?b14:size==18?b18:size==24?b24:size==34?b34:b44;
  const uint8_t* p=(const uint8_t*)s.c_str();
  while(*p){
    int c=*p++;
    if(c>=192 && *p)c=((c&31)<<6)|(*p++&63);
    int j=c>=32&&c<=126?c-32:c>=1040&&c<=1103?95+c-1040:c==1025?159:c==1105?160:c==176?161:31;
    a.drawBitmap(x,y,b+g[j].offset,g[j].w,(size==19?18:size)*13/10,color);x+=g[j].w;
  }
}
void plot(int sensor,int y,int count){
  auto &a=*_activeDisplay;
  uint32_t start=latest-count+1;
  auto get=[&](uint32_t k){auto &p=hist[k%576];return p.slot==k?p.t[sensor]:NAN;};
  float lo=999,hi=-999;int n=0;
  for(int i=0;i<count;i++){float t=get(start+i);if(!isnan(t)){lo=fmin(lo,t);hi=fmax(hi,t);n++;}}
  label(9,y,18,sensor?tr("Улица","Outside"):tr("Комната","Room"));
  if(!n){label(140,y,18,tr("Нет данных","No samples"));return;}
  label(122,y+3,14,String(tr("мин ","min "))+value(lo)+tr("   макс ","   max ")+value(hi)+" °C");
  // Three ticks in tenths of a degree. Keep the true min/max above the chart.
  const int top=y+31, bottom=y+86, left=56, right=380;
  int lo10=lroundf(lo*10),hi10=lroundf(hi*10);
  int mid10=(lo10+hi10)/2;
  int half=max(5,max(hi10-mid10,mid10-lo10));
  int unit=half<=10?1:half<=30?5:half<=100?10:50;
  half=((half+unit-1)/unit)*unit;
  for(int j=0;j<3;j++){
    int yy=top+(bottom-top)*j/2;
    label(3,yy-9,14,value((mid10+(1-j)*half)/10.f));
    for(int x=left;x<right;x+=7)a.drawFastHLine(x,yy,2,GxEPD_BLACK);
    a.drawFastHLine(left-3,yy,4,GxEPD_BLACK);
  }
  a.drawFastVLine(left,top,bottom-top+1,GxEPD_BLACK);
  int prev=-1,px=0,pi0=-100;
  for(int i=0;i<count;i++){
    int x=left+2+i*(right-left-2)/(count-1);float t=get(start+i);
    if(isnan(t))continue;
    int v=top+lroundf((mid10+half-lroundf(t*10))*(bottom-top)/(2.f*half));
    if(prev>=0&&i-pi0<=stepMin/5)a.drawLine(px,prev,x,v,GxEPD_BLACK);
    a.fillCircle(x,v,1,GxEPD_BLACK);prev=v;px=x;pi0=i;
  }
  for(int i=0;i<5;i++){
    int x=left+i*(right-left)/4;
    a.drawFastVLine(x,bottom+2,3,GxEPD_BLACK);
    label(min(x-22,351),y+92,14,stamp(time_t(start+i*(count-1)/4)*300-zone));
  }
}
#include "icons.h"
String fullDate(time_t now){
  static const char* months[]={"января","февраля","марта","апреля","мая","июня","июля","августа","сентября","октября","ноября","декабря"};
  if(en)return stamp(now,"%d %b %Y");now+=memo.offset;tm t;gmtime_r(&now,&t);
  return String(t.tm_mday)+" "+months[t.tm_mon]+" "+String(1900+t.tm_year);
}
// Separate cutoff for home-page statistics. Never truncate the journal on RESET.
struct RangeStart {uint32_t slot;float first[2];};
RangeStart since{};
void resetRange(){
  since={synced()?uint32_t((time(nullptr)+zone)/300):UINT32_MAX,{inRoom.temp,outside.temp}};
  if(prefs.putBytes("since24",&since,sizeof since)!=sizeof since)writeOK=false;
}
bool resetRequested(esp_reset_reason_t reason,bool manual){
  return !manual && (reason==ESP_RST_POWERON || reason==ESP_RST_EXT);
}
void range24(int sensor,uint32_t slot,float &lo,float &hi){
  lo=hi=NAN;
  if(since.slot==UINT32_MAX || (since.slot && slot>=since.slot && slot-since.slot<288))
    lo=hi=since.first[sensor];
  for(const Point &p:hist){
    if(p.slot<=since.slot)continue;
    if(!p.slot || p.slot>slot || slot-p.slot>=288 || !std::isfinite(p.t[sensor]))continue;
    lo=fminf(lo,p.t[sensor]);hi=fmaxf(hi,p.t[sensor]);
  }
}
void batteryIcon(){
 auto &d=*_activeDisplay;
 d.drawRect(301,10,31,15,GxEPD_WHITE);d.fillRect(332,14,3,7,GxEPD_WHITE);
 if(percent<0)label(311,8,14,"?",GxEPD_WHITE);
 else if(percent<10)label(311,8,14,"!",GxEPD_WHITE);
 else d.fillRect(304,13,25*percent/100,9,GxEPD_WHITE);
}
String shortCity(){
 String name=(en&&city=="Магадан")?"Magadan":city;
 String out;int w=0;
 for(unsigned i=0;i<name.length();){
   int st=i,c=(uint8_t)name[i++];
   if(c>=192&&i<name.length())c=((c&31)<<6)|(name[i++]&63);
   int j=c>=32&&c<=126?c-32:c>=1040&&c<=1103?95+c-1040:31;
   w+=g19[j].w;
   if(w>104)return out+".";
   out+=name.substring(st,i);
 }
 return out;
}
void statusScreen(){
 auto &a=*_activeDisplay;
 String batt=percent<0?"--":String(mv/1000.f,2)+" V   ~"+String(percent)+"%";
 auto row=[&](int i,String key,String val){
   int y=41+i*28;
   label(9,y,14,key);label(182,y,14,val);
 };
 row(0,tr("Аккумулятор","Battery"),batt);
 row(1,tr("Последний прогн.","Last forecast"),fetched?stamp(fetched,"%d.%m %H:%M"):"--");
 row(2,tr("Последняя связь","Last link"),memo.fail?String(tr("Сбой x","Failed x"))+memo.fail:memo.rssi?String(memo.rssi)+" dBm":"--");
 row(3,tr("Опрос / экран","Sample / screen"),String(stepMin)+" / "+String((stepMin==10?20:max(stepMin,15)))+tr(" мин"," min"));
 row(4,"AHT20  /  DHT22",String(isnan(inRoom.temp)?"ERR":"OK")+"  /  "+(isnan(outside.temp)?"ERR":"OK"));
 row(5,tr("Журнал","Log"),disk&&writeOK?String(LittleFS.usedBytes()/1024)+" / "+String(LittleFS.totalBytes()/1024)+" KB":"ERR");
 row(6,tr("Пробуждения","Wake count"),String(memo.wakes)+"   /   "+_activeDriverName);
 row(7,tr("Настройки","Settings"),tr("BOOT на 3 секунды","Hold BOOT for 3 s"));
}
void render(){
  if(panelReady&&_activeDisplay)panel.resumeDriver(memo.driver-1);
  if(!panelReady){
    if(memo.driver)panel.resumeDriver(memo.driver-1);
    else {panel.init(true);if(_activeDisplay)memo.driver=1+(_activeDisplay==&_uc8179?1:_activeDisplay==&_ssd1619a?5:0);}
    panelReady=true;
  }

  if(!_activeDisplay)return;
  auto &a=*_activeDisplay;
  const time_t frame=time(nullptr);
  a.setFullWindow();panel.firstPage();
  do{
    a.fillScreen(GxEPD_WHITE);
    a.fillRect(0,0,400,35,GxEPD_BLACK);
    if(!page)label(6,5,19,shortCity(),GxEPD_WHITE);
    else label(9,7,14,page==1?tr("График 24 ч","24 h chart"):tr("Система 2.5","System 2.5"),GxEPD_WHITE);
    if(synced())label(120,7,16,fullDate(frame),GxEPD_WHITE);
    batteryIcon();
    label(344,7,14,percent<0?String("--%"):String(percent)+"%",GxEPD_WHITE);
    if(online){
      label(15,45,24,tr("Настройки Wi-Fi","Wi-Fi settings"));
      label(15,92,18,"Wi-Fi   NM420-Setup");
      label(15,123,24,String(tr("Пароль   ","Password   "))+apKey);
      label(15,170,24,"http://192.168.4.1");
      label(15,225,14,tr("USER для выхода   /   10 минут","USER to exit   /   10 minutes"));
    }else if(page==2)statusScreen();
    else if(page==1){
      if(latest){plot(0,40,289);plot(1,157,289);}
      else label(12,120,18,tr("Нет записей","No samples"));
    }else{
      for(int j=0;j<2;j++){
        int x=9+j*200;auto &r=j?outside:inRoom;
        label(x,41,18,j?tr("УЛИЦА","OUTSIDE"):tr("КОМНАТА","ROOM"));
        bool neg=std::signbit(r.temp);
        label(x,neg?70:63,neg?34:44,value(r.temp)+"°",j?GxEPD_RED:GxEPD_BLACK);
        float lo,hi;range24(j,(frame+zone)/300,lo,hi);
        int side=j*200+143;
        label(side,39,14,tr("макс","max"));
        label(side,58,14,value(hi)+"°");
        label(side,91,14,tr("мин","min"));
        label(side,110,14,value(lo)+"°");
        bool recent=since.slot&&uint32_t((frame+zone)/300)<uint64_t(since.slot)+288;
        label(side,133,14,recent?tr("<24 ч","<24 h"):tr("24 ч","24 h"));
        label(x,123,18,"RH   "+value(r.rh)+" %");
      }
      a.drawFastVLine(198,45,104,GxEPD_BLACK);
      a.drawFastHLine(9,158,382,GxEPD_BLACK);
      if(fetched && time(nullptr)-fetched<86400){
        label(9,161,14,"Open-Meteo  "+stamp(fetched));
        label(251,161,14,tr("мин / макс °C","min / max °C"));
        for(int i=0;i<3;i++){
          int y=184+i*28;auto &d=days[i];
          label(9,y,18,d.date);weatherIcon(76,y,d.code);label(118,y,18,sky(d.code));
          label(251,y,18,String((int)round(d.lo))+" / "+String((int)round(d.hi)));
        }
      }else label(9,192,18,ssid.isEmpty()?tr("BOOT на 3 секунды","Hold BOOT 3 s"):tr("Ожидание прогноза","Waiting for forecast"));
    }
    a.drawFastHLine(9,273,382,GxEPD_BLACK);
    label(9,278,14,!disk||!writeOK?tr("Ошибка flash","Flash error"):!synced()?tr("Журнал ждёт NTP","Waiting for NTP"):String(tr("Обновлено в ","Updated at "))+stamp(frame));
    if(online)label(315,278,14,"Wi-Fi AP");
    else if(memo.fail)label(278,278,16,tr("Сбой связи","Sync failed"),GxEPD_RED);
  }while(panel.nextPage());
  panel.hibernate();
}
#include "webui.h"
bool restartNow=false;
bool localAP(){
 if(online&&web.client().localIP()==WiFi.softAPIP())return true;
 web.send(403);return false;
}
bool numberArg(String name,float &v,float low,float high){
 String s=web.arg(name);s.trim();s.replace(',','.');
 char *end=nullptr;v=strtof(s.c_str(),&end);
 return s.length()&&end&&!*end&&std::isfinite(v)&&v>=low&&v<=high;
}
void saveSettings(){
 if(!localAP())return;
 String name=web.arg("city"),s=web.arg("s"),p=web.arg("p");
 name.trim();
 if(!s.length())s=ssid;
 if(web.hasArg("open"))p="";else if(!p.length()&&s==ssid)p=pass;
 float lat,lon,cal[4];
 int m=web.arg("step").toInt();
 bool ok=name.length()&&name.length()<=70&&s.length()&&s.length()<=32&&
     (p.isEmpty()||(p.length()>=8&&p.length()<=63))&&
     (m==5||m==10||m==15||m==30||m==60)&&numberArg("lat",lat,-90,90)&&numberArg("lon",lon,-180,180);
 for(int i=0;i<4;i++)ok&=numberArg("a"+String(i),cal[i],i%2?-30:-10,i%2?30:10);
 if(!ok){web.send(400,"text/plain","Invalid settings");return;}
 prefs.putString("s",s);prefs.putString("p",p);
 prefs.putString("city",name);
 prefs.putFloat("lat",lat);prefs.putFloat("lon",lon);
 prefs.putInt("step",m);prefs.putBool("en",web.arg("lang")=="en");
 for(int i=0;i<4;i++)prefs.putFloat(("a"+String(i)).c_str(),cal[i]);
 for(int i=0;i<4;i++)if(prefs.getFloat(("a"+String(i)).c_str())!=cal[i])ok=false;
 if(!ok||prefs.getBool("en",false)!=(web.arg("lang")=="en")||prefs.getString("s")!=s||prefs.getString("p")!=p||prefs.getString("city")!=name||
    prefs.getFloat("lat")!=lat||prefs.getFloat("lon")!=lon||prefs.getInt("step")!=m){
   web.send(500,"text/plain","Flash error");return;}
 web.send(200,"text/plain","OK");restartNow=true;
}
void clearLog(){
 if(!localAP())return;
 if(!disk||web.arg("confirm")!="CLEAR"||web.arg("key")!=apKey){web.send(403);return;}
 bool ok=true;
 for(unsigned i=0;i<8;i++){
   String path=pathFor(i);
   if(LittleFS.exists(path)&&!LittleFS.remove(path))ok=false;
 }
 if(!ok){web.send(500,"text/plain","Incomplete");return;}
 memset(hist,0,sizeof hist);latest=0;writeOK=true;
 measure();resetRange();
 web.send(200,"text/plain","OK");
}
void routes(){
 web.on("/clear",HTTP_POST,clearLog);
 web.on("/",HTTP_GET,[](){if(localAP())web.send_P(200,"text/html; charset=utf-8",ui);});
 web.on("/config",HTTP_GET,[](){
  if(!localAP())return;
  JsonDocument j;j["key"]=apKey;j["lang"]=en?"en":"ru";j["city"]=city;j["lat"]=latitude;j["lon"]=longitude;
  j["step"]=stepMin;j["s"]=ssid;j["tz"]=memo.offset;
  for(int i=0;i<4;i++)j["a"+String(i)]=adj[i];
  j["v"]=mv;j["pct"]=percent;
  j["t"]=inRoom.temp;j["u"]=outside.temp;j["r"]=inRoom.rh;j["h"]=outside.rh;
  String response;serializeJson(j,response);
  web.sendHeader("Cache-Control","no-store");web.send(200,"application/json",response);
 });
 web.on("/save",HTTP_POST,saveSettings);
 web.on("/log.csv",HTTP_GET,[](){
   if(!localAP())return;
   if(!disk||!latest){web.send(503,"text/plain","No log yet");return;}
   web.setContentLength(CONTENT_LENGTH_UNKNOWN);
   web.sendHeader("Content-Disposition","attachment; filename=NM420.csv");web.send(200,"text/csv","");web.sendContent("local_time;room_C;outside_C;room_RH;outside_RH\r\n");
   for(int i=7;i>=0;i--){
     uint32_t day=latest/288-i;String path=pathFor(day);
     if(!LittleFS.exists(path))continue;
     File f=LittleFS.open(path);Point p;String buf;
     while(f.read((uint8_t*)&p,sizeof p)==sizeof p){
       if(p.slot/288!=day)continue;
       buf+=stamp(p.slot*300-zone,"%Y-%m-%d %H:%M");
       for(float v:{p.t[0],p.t[1],p.h[0],p.h[1]}){buf+=";";if(!isnan(v))buf+=String(v,1);}
       buf+="\r\n";if(buf.length()>1024){web.sendContent(buf);buf="";}
     }
     if(buf.length())web.sendContent(buf);
   }
   web.sendContent("");
 });
}
void openPortal(){
 WiFi.persistent(false);WiFi.mode(WIFI_AP);
 char key[10];snprintf(key,sizeof key,"%08lu",(unsigned long)(esp_random()%100000000UL));apKey=key;
 if(!WiFi.softAP("NM420-Setup",key)){WiFi.mode(WIFI_OFF);return;}
 Serial.printf("NM420-Setup %s\n",key);
 online=true;routes();web.begin();
}
constexpr uint32_t magic24=0x420024AB;
const int gates[]={TEMP_EN,VEXT_EN,PIN_ADC_EN,PIN_CODEC_EN,PIN_PA_CTRL};
void shutdown23(){
 if(bus)Wire.end();
 pinMode(DATA_PIN,INPUT);pinMode(SDA_PIN,INPUT);pinMode(SCL_PIN,INPUT);
 for(int p:gates){digitalWrite(p,LOW);gpio_hold_en((gpio_num_t)p);}
 gpio_deep_sleep_hold_en();
 if(digitalRead(0)){
   rtc_gpio_pullup_en(GPIO_NUM_0);
   rtc_gpio_pulldown_dis(GPIO_NUM_0);
   esp_sleep_enable_ext0_wakeup(GPIO_NUM_0,0);
 }
 time_t t=time(nullptr);
 int span=60*stepMin;
 int left=span-(int)((t+zone)%span);
 int hourLeft=3600-int(t%3600);
 int sleepSec=min(left,hourLeft);
 if(!synced())sleepSec=span;
 if(ssid.length()&&synced()&&memo.attempt/3600!=t/3600)sleepSec=2;
 esp_sleep_enable_timer_wakeup(1000000ULL*max(1,sleepSec));
 esp_deep_sleep_start();
}
bool dueSync(time_t now,bool cold){
 if(cold||!memo.attempt||now<memo.attempt)return true;
 return synced()?now/3600!=memo.attempt/3600:now-memo.attempt>=3600;
}
void setup(){
 Serial.begin(115200);
 auto wake=esp_sleep_get_wakeup_cause();
 bool cold=memo.magic!=magic24||esp_reset_reason()!=ESP_RST_DEEPSLEEP;
 gpio_deep_sleep_hold_dis();
 for(int p:gates){
   gpio_hold_dis((gpio_num_t)p);pinMode(p,OUTPUT);digitalWrite(p,LOW);
 }
 rtc_gpio_deinit(GPIO_NUM_0);
 pinMode(0,INPUT_PULLUP);pinMode(KEY,INPUT_PULLUP);
 bool button=wake==ESP_SLEEP_WAKEUP_EXT0;
 bool manual=!digitalRead(KEY);
 loadSettings();
 if(prefs.getBytesLength("since24")==sizeof since)prefs.getBytes("since24",&since,sizeof since);
 if(cold){memo={};memo.magic=magic24;memo.offset=prefs.getInt("tz",zone);}
 memo.wakes++;
 if(button){
   uint32_t start=millis();
   while(!digitalRead(0)&&millis()-start<2600)delay(15);
   if(!digitalRead(0))manual=true;
   if(!manual)memo.page=(memo.page+1)%3;
 }
 page=memo.page;
 bool portal=manual||(cold&&!ssid.length());
 if(portal)page=memo.page=0;
 bool sync=!portal&&ssid.length()&&dueSync(time(nullptr),cold);
 restoreForecast();
 uint32_t powerAt=millis();
 pinMode(DATA_PIN,INPUT);digitalWrite(TEMP_EN,HIGH);digitalWrite(VEXT_EN,HIGH);
 battery();
 disk=LittleFS.begin(!prefs.getBool("made",false),"/littlefs",6,"weather");
 if(disk&&!prefs.getBool("made",false))prefs.putBool("made",true);
 while(millis()-powerAt<250)delay(10);
 bus=Wire.begin(SDA_PIN,SCL_PIN,100000);
 if(bus)Wire.setTimeOut(50);
 dht.begin();
 if(sync)refreshWeather();
 if(!memo.started&&synced())memo.started=time(nullptr);
 // Keep sensor power up during warmup, with radio off on timer wakes.
 uint32_t age=millis()-powerAt;
 if(!sync&&!portal&&!button&&!cold&&age<2150){
   esp_sleep_enable_timer_wakeup(1000ULL*(2200-age));
   esp_light_sleep_start();
 }
 while(millis()-powerAt<2250)delay(20);
 measure();
 if(resetRequested(esp_reset_reason(),manual)||(since.slot==UINT32_MAX&&synced()))resetRange();
 if(disk&&synced())restoreLog();else if(disk&&portal)restoreOffline();
 if(synced()&&((time(nullptr)+zone)/300)%(stepMin/5)==0)record();
 if(portal)openPortal();
 time_t t=time(nullptr);
 int span=(stepMin==10?20:max(stepMin,15))*60;
 bool redraw=cold||button||portal||sync||!memo.draw||t<memo.draw||
              (t+zone)/span!=(memo.draw+zone)/span;
 if(redraw){render();memo.draw=t;}
 if(online){apStart=millis();return;}
 shutdown23();
}
void loop(){
 web.handleClient();
 if(restartNow){delay(450);ESP.restart();}
 static bool armed=false;
 if(digitalRead(KEY))armed=true;
 if((armed&&!digitalRead(KEY))||millis()-apStart>=600000){
   web.stop();WiFi.softAPdisconnect(true);WiFi.mode(WIFI_OFF);online=false;
   if(ssid.length()&&dueSync(time(nullptr),false))refreshWeather();
   measure();if(synced()&&((time(nullptr)+zone)/300)%(stepMin/5)==0)record();render();memo.draw=time(nullptr);shutdown23();
 }
 if(millis()-lastKey>15000){lastKey=millis();measure();
   if(synced()&&((time(nullptr)+zone)/300)%(stepMin/5)==0)record();}
 delay(8);
}
