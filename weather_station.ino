#include <Wire.h>
#include <SPI.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_BME280.h>
#include <RTClib.h>
#include <LiquidCrystal.h>
#include "previzio_zambretti.h"
;
#define TOTABTH 24  // Total index du tableau de relevés des temperatures
#define HISTOTH 12   // Ecart entre 2 relevés de pression pour trouve le delta

#define ALTI 345    //Altitude de la maison
#define TOTABP 24   // Total index du tableau de relevés des pressions
#define HISTOP 12   // Ecart entre 2 relevés de pression pour trouve le delta
#define TOLERA 300  //300 en condition réel de la tolerence de pression pour definir si il y a variation

unsigned long kBase = 300000;  // 5 minutes
unsigned int kMulti = 12;  // Reperter 12 fois le cycle de 5 minute (1h) pour les relevés de pression

Adafruit_BME280 bme;                  //Objet BME280 en I2C
RTC_DS1307 rtc;                       //Objet RTC en I2C
LiquidCrystal lcd(8, 9, 4, 5, 6, 7);  // Objet écran LCD

// Pour la tepérature et l'humidité
struct TMesureInt  //Structure pour la temperature et humidité
{
  byte nx;   //index de la mesure
  byte hh;   //heure
  byte hm;   //minute
  byte hs;   //seconde
  float te;  //temperature
  float hu;  //humidité
};

TMesureInt tmth[TOTABTH];  // tableau de relevés de la temperature
int8_t xMTH = 0;           //index pour les relevés de la temperature

boolean bACDhistoTH = false;  //Pour la verification du nombre minimal de données pour calculer les ecarts de temperature

float fDeltaTemp = 99.99;
float fDeltaHumid = 99.99;

unsigned long lPrevTimeTH = 0;  // Temps de la mesure de temps precedente

// Pour la pression
struct TMesurePr  //Structure pour la pression
{
  byte nx;   //index de la mesure
  byte hh;   //heure
  byte hm;   //minute
  float pr;  //pression
};

TMesurePr tmp[TOTABP];  // tableau de relevés de la pression
int8_t xMP = 0;         //index pour les relevés de la pression

boolean bACDhistoPr = false;  //Pour la verification du nombre minimal de données pour calculer les ecarts de temperature

long lDeltaPr = 0;
int iZN = 26;

unsigned long lPrevTimePr = 0;



int iTempsAffi = 3000;

void setup() {
  Serial.begin(115200);
  lcd.begin(16, 2);  //Demarrage écran LCD
  Wire.begin();      //Demarrage protocole I2C pour l'horloge et le BME280
  delay(1000);

  bme.begin(0X77);  //Demarrage du BME280 à l'adresse 0x77

  analogWrite(10, 100);
}

void loop() {

  // Mesure et calcule de l'écart de la Temperature et humidite
  unsigned long lCurrentTimeTH = millis();  // permet de faire des relevés avec un certain delai sans attendre les autres taches
  if (lCurrentTimeTH - lPrevTimeTH > kBase)  // temps entre 2 mesures de temperature et d'humidité
  {
    daterTH(xMTH);
    acquerirTH(xMTH);
    restituerTH(xMTH);

    if (bACDhistoTH)  // permet d'attendre d'avoir assez de données pour calculer l'ecart
    {
      int x = reculerTH(xMTH, HISTOTH);
      fDeltaTemp = calculDeltaTemp(x);
      fDeltaHumid = calculDeltaHumid(x);
    }
    positionnerTH(xMTH);

    lPrevTimeTH = lCurrentTimeTH;  //Prepare la valeur suivante pour la prochaine mesure de pression
  }

  unsigned long lCurrentTimePr = millis();  // permet de faire des relevés avec un certain delai sans attendre les autres taches

  if (lCurrentTimePr - lPrevTimePr > (kBase * kMulti))  // temps entre 2 mesures de pression
  {
    daterPr(xMP);
    acquerirPr(xMP);
    restituerPr(xMP);

    if (bACDhistoPr) prevoir();  // permet d'attendre d'avoir assez de données pour faire la prévision

    positionnerPr(xMP);

    lPrevTimePr = lCurrentTimePr;  //Prepare la valeur suivante pour la prochaine mesure
  }

  Affichage();
}

// Recupére les heures , les minutes et les secondes dans le tableau des temperatures et humidité
void daterTH(int8_t index) {
  DateTime now = rtc.now();

  tmth[index].hh = now.hour();
  tmth[index].hm = now.minute();
  tmth[index].hs = now.second();
}

// Récupére la temperature et la stock dans le tableau des temperatures et humidité
void acquerirTH(int8_t xMTH) {
  tmth[xMTH].te = bme.readTemperature();
  tmth[xMTH].hu = bme.readHumidity();
  tmth[xMTH].nx = xMTH;
}

// (Verification) Affiche sur le moniteur les données dans le tableau des temperatures et humidité
void restituerTH(int8_t j) {
  char tampTH[20];  //Creer une memoire tampon de 20 emplacements
  Serial.println("  ");
  sprintf(tampTH, "%03d\t", tmth[j].nx);  //Déplace l'index dans la memoire tampon avec un format specifique, la memoire est efface seccesivement pour liberer de l'espace
  Serial.print(tampTH);
  sprintf(tampTH, "%02d:%02d:%02d\t", tmth[j].hh, tmth[j].hm, tmth[j].hs);
  Serial.print(tampTH);

  dtostrf(tmth[j].te, 6, 2, tampTH);
  Serial.print(tampTH);
  Serial.print("\t");

  dtostrf(tmth[j].hu, 6, 2, tampTH);
  Serial.print(tampTH);
  Serial.print("\t");
}

// Calcul l'écart de temperature sur 30 min
float calculDeltaTemp(int8_t index) {

  float fEcartTemp = tmth[xMTH].te - tmth[index].te;

  Serial.print(" Delta temperature: ");
  Serial.println(fEcartTemp);
  Serial.print("  ");
  return fEcartTemp;
}

// Calcul l'écart de l'humidité sur 30 min
float calculDeltaHumid(int8_t x) {

  float fEcartHumid = tmth[xMTH].hu - tmth[x].hu;

  Serial.print(" Delta humidité: ");
  Serial.println(fEcartHumid);
  Serial.print("  ");
  return fEcartHumid;
}

// calcul et affiche l'index de l'ancienne valeur pour le calcul de l'écart des temperatures et humidité
int reculerTH(int indx, byte saut) {
  int x, recul;
  recul = indx - saut;
  if (recul < 0) x = (TOTABTH) + recul;
  if (recul == 0) x = 0;
  if (recul > 0) x = recul;
  Serial.println("  ");
  Serial.print("xMTH : ");
  Serial.print(indx);
  Serial.print("  Index calculé : ");
  Serial.print(x);
  Serial.print("  recul : ");
  Serial.println(recul);
  return x;
}

// Permet la progression dans le tableau des temperatures et humidité et le retour au debut quand il est plein
void positionnerTH(int8_t index)  // si on utilise xMTH une copie est creer et c'est la copie qui est modifier mais pas la variable elle-meme
{
  if (index == TOTABTH - 1) xMTH = 0;
  else xMTH++;
  if (xMTH >= HISTOTH) bACDhistoTH = true;
}

// Corrige l'index pour l'affichage des variables apres la methode positionner qui est déjà à l'index suivant pres à recevoir les mesures des temperatures et humidité
int8_t indexPresent(int8_t index) {
  if (index == 0) index = TOTABTH - 1;
  else index--;

  return index;
}

// Recupére les heures , les minutes et les secondes dans le tableau des temperatures et humidité
void daterPr(int8_t index) {
  DateTime now = rtc.now();

  tmp[index].hh = now.hour();
  tmp[index].hm = now.minute();
}

// Récupére la pression et la stock dans le tableau des pressions
void acquerirPr(int8_t index) {
  float pression = bme.readPressure() / 100.0F;
  tmp[index].pr = pression / pow(1.0 - ALTI / 44330, 5.30);
  tmp[index].nx = index;
}

// (Verification) Affiche sur le moniteur les données dans le tableau des pressions
void restituerPr(int8_t index) {
  char tampPr[20];  //Creer une memoire tampon de 20 emplacements
  Serial.println("  ");
  Serial.println("------------------------");
  sprintf(tampPr, "%03d\t", tmp[index].nx);  //Déplace l'index dans la memoire tampon avec un format specifique, la memoire est efface seccesivement pour liberer de l'espace
  Serial.print(tampPr);
  sprintf(tampPr, "%02d:%02d\t", tmp[index].hh, tmp[index].hm);
  Serial.print(tampPr);

  dtostrf(tmp[index].pr, 6, 2, tampPr);
  Serial.print(tampPr);
  Serial.println("  ");
  Serial.print("------------------------");
}

void prevoir()  // Prevoit les conditions meteo (ATTENTION : Mesure de la pression en Pascals)
{
  float pr = tmp[xMP].pr * 100;  //Mesure de la pression en Pascals
  lDeltaPr = tendancer(xMP, 3);
  iZN = zambretter(lDeltaPr, (long)pr);
  Serial.print("  ");
  Serial.println(TABZAM[iZN]);
}

long tendancer(int8_t index, int8_t nbr) {
  long moyPrec = 0;
  long moyActu = 0;
  int8_t y = 0;
  float fVal = 0.0;

  y = reculerPr(index, HISTOP);
  for (int a = 0; a < nbr; a++) {
    fVal = tmp[xMP].pr * 100;
    moyPrec += (long)fVal;
    if (y == TOTABP - 1) y = 0;
    else y++;
  }

  moyPrec /= nbr;

  y = reculerPr(index, nbr - 1);  // on recule de 2
  for (int a = 0; a < nbr; a++) {
    fVal = tmp[xMP].pr * 100;
    moyActu += (long)fVal;
    if (y == TOTABP - 1) y = 0;
    else y++;
  }

  moyActu /= nbr;

  lDeltaPr = (moyActu - moyPrec);

  Serial.print("moyPrec = ");
  Serial.print((long)moyPrec);
  Serial.print(" et moyActu = ");
  Serial.print((long)moyActu);
  Serial.print(F(" lDeltaPr = "));
  Serial.println(lDeltaPr);
  return (lDeltaPr);
}

int reculerPr(int index, byte saut) {
  int y, recul;
  recul = index - saut;
  if (recul < 0) y = (TOTABP) + recul;
  if (recul == 0) y = 0;
  if (recul > 0) y = recul;
  Serial.print("xMP : ");
  Serial.print(index);
  Serial.print("  xMP calculé : ");
  Serial.print(y);
  Serial.print("  recul : ");
  Serial.println(recul);
  return y;
}

int zambretter(long delta, long pra) {
  Serial.print("delta reçu : ");
  Serial.print(delta);
  Serial.print(" pra reçu : ");
  Serial.println(pra);

  //PRESSION EN BAISSE
  if (delta < -TOLERA) {
    Serial.print("CHUTE !");
    if (pra >= 105000) return 0;
    if (pra >= 104000) return 1;
    if (pra >= 102400) return 3;
    if (pra >= 101800) return 7;
    if (pra >= 101000) return 14;
    if (pra >= 100400) return 17;
    if (pra >= 99800) return 20;
    if (pra >= 99100) return 21;
    if (pra >= 98500) return 23;
  }

  //PRESSION STABLE
  if (abs(delta) <= TOLERA) {
    Serial.print("STABLE ! ");
    if (pra >= 103300) return 0;
    if (pra >= 102300) return 1;
    if (pra >= 101400) return 4;
    if (pra >= 100800) return 10;
    if (pra >= 100000) return 13;
    if (pra >= 99400) return 15;
    if (pra >= 98900) return 18;
    if (pra >= 98100) return 22;
    if (pra >= 97400) return 23;
    if (pra >= 96000) return 25;
  }

  //PRESSION EN HAUSSE
  if (delta > TOLERA) {
    Serial.print("HAUSSE ! ");
    if (pra >= 103000) return 0;
    if (pra >= 102200) return 1;
    if (pra >= 101200) return 2;
    if (pra >= 100700) return 5;
    if (pra >= 100000) return 6;
    if (pra >= 99500) return 8;
    if (pra >= 99000) return 9;
    if (pra >= 98400) return 11;
    if (pra >= 97800) return 12;
    if (pra >= 97000) return 16;
    if (pra >= 96500) return 19;
    if (pra >= 95900) return 24;
    if (pra >= 94700) return 25;
  }

  return 26;
}

void positionnerPr(int8_t index)  // si on utilise xMP une copie est creer et c'est la copie qui est modifier mais pas la variable elle-meme
{
  if (index == TOTABP - 1) xMP = 0;
  else xMP++;
  if (xMP >= HISTOP) bACDhistoPr = true;
}

// Gere tout l'affichage sur LCD
void Affichage() {
  //Affichage de l'écran pour la température
  lcd.clear();
  lcd.setCursor(3, 0);
  lcd.print("Temperature");
  lcd.setCursor(0, 1);
  lcd.print(tmth[indexPresent(xMTH)].te);
  lcd.print(char(223));
  lcd.print("C ");
  if (fDeltaTemp >= 0) lcd.print("+");
  lcd.print(fDeltaTemp);
  lcd.print(char(223));
  lcd.print("C");
  delay(iTempsAffi);

  //Affichage de l'écran pour l'humidité
  lcd.clear();
  lcd.setCursor(4, 0);
  lcd.print("Humidite");
  lcd.setCursor(1, 1);
  lcd.print(tmth[indexPresent(xMTH)].hu);
  lcd.print("%  ");
  if (fDeltaHumid >= 0) lcd.print("+");
  lcd.print(fDeltaHumid);
  lcd.print("%");
  delay(iTempsAffi);

  //Affichage de l'écran pour la prevision
  lcd.clear();
  lcd.setCursor(3, 0);
  lcd.print("Prevision : ");
  lcd.setCursor(0, 1);
  lcd.print(TABZAM[iZN]);
  delay(iTempsAffi);
}
