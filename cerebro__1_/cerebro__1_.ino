#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <DHT.h>
#include <IRremote.hpp>
#include <Keypad.h>

// =====================================================
// CEREBRO / MAESTRO - Arduino UNO R3
// LCD I2C + sensores + teclado 4x4 + IR + HC-SR04
// LEDs van en el Arduino ESCLAVO por I2C.
// Buzzer Arduino Modulino va en el mismo bus I2C, direccion 0x3C.
// =====================================================

// --------------------- I2C ---------------------------
#define SLAVE_ADDR 8
#define LCD_ADDR   0x27     // Si tu LCD no muestra nada, prueba 0x3F.
#define MODULINO_BUZZER_ADDR 0x3C  // Arduino Modulino Buzzer por I2C.

// Comandos internos para el buzzer Modulino
const byte BUZZ_NONE  = 0;
const byte BUZZ_SHORT = 1;
const byte BUZZ_ALARM = 2;
const byte BUZZ_STOP  = 3;

// --------------------- PINES MAESTRO -----------------
#define DHTPIN    2
#define DHTTYPE   DHT11
#define IR_PIN    3
#define TRIG_PIN  4
#define ECHO_PIN  5
#define POT_PIN   A0
#define WATER_PIN A1

// Ajuste del sensor de agua.
// Si pita muy pronto, sube WATER_ALARM_ON.
// Si no pita con agua, baja WATER_ALARM_ON.
const int WATER_ALARM_ON  = 300;
const int WATER_ALARM_OFF = 220;

// Teclado 4x4: D6-D13
const byte FILAS = 4;
const byte COLUMNAS = 4;
byte pinesFilas[FILAS]       = {6, 7, 8, 9};
byte pinesColumnas[COLUMNAS] = {10, 11, 12, 13};

char teclas[FILAS][COLUMNAS] = {
  {'1', '2', '3', 'A'},
  {'4', '5', '6', 'B'},
  {'7', '8', '9', 'C'},
  {'*', '0', '#', 'D'}
};

Keypad teclado = Keypad(makeKeymap(teclas), pinesFilas, pinesColumnas, FILAS, COLUMNAS);
LiquidCrystal_I2C lcd(LCD_ADDR, 16, 2);
DHT dht(DHTPIN, DHTTYPE);

// --------------------- CONTROL IR --------------------
#define BTN_1      0x45
#define BTN_2      0x46
#define BTN_3      0x47
#define BTN_4      0x44
#define BTN_5      0x40
#define BTN_6      0x43
#define BTN_7      0x07
#define BTN_8      0x15
#define BTN_9      0x09
#define BTN_STAR   0x16
#define BTN_0      0x19
#define BTN_HASH   0x0D
#define BTN_UP     0x18
#define BTN_LEFT   0x08
#define BTN_DOWN   0x52
#define BTN_RIGHT  0x5A
#define BTN_OK     0x1C

// --------------------- MENUS -------------------------
const byte MENU_DHT   = 0;
const byte MENU_POT   = 1;
const byte MENU_AGUA  = 2;
const byte MENU_ULTRA = 3;
const byte MENU_LEDS  = 4;
const byte MENU_CALC  = 5;
const byte MENU_TIMER = 6;
const byte MENU_HORA  = 7;
const byte TOTAL_MENUS = 8;

byte menu = MENU_DHT;
bool actualizarPantalla = true;
unsigned long tiempoLCD = 0;
unsigned long tiempoEnvio = 0;
unsigned long mensajeHasta = 0;

// --------------------- LEDS ESCLAVO ------------------
// Bit 0 azul, bit 1 amarillo, bit 2 rojo, bit 3 verde.
byte estadoLeds = 0;
bool serieActiva = false;
byte ledSerie = 0;
unsigned long tiempoSerie = 0;
byte comandoBuzzerPendiente = BUZZ_NONE;
bool buzzerModulinoDetectado = false;
bool alarmaBuzzerActiva = false;
unsigned long alarmaBuzzerHasta = 0;
unsigned long tiempoBuzzerModulino = 0;
bool tonoAlarmaAlto = false;

// --------------------- ALARMA DE AGUA ----------------
int lecturaAgua = 0;
int porcentajeAgua = 0;
bool aguaDetectada = false;
unsigned long tiempoLecturaAgua = 0;
unsigned long tiempoPitidoAgua = 0;
bool tonoAguaAlto = false;

// --------------------- CALCULADORA -------------------
long num1 = 0;
long num2 = 0;
char operacion = 0;
bool num1Ingresado = false;
bool num2Ingresado = false;
bool escribiendoSegundo = false;
bool hayResultado = false;
float resultadoCalc = 0;
float calcNum1 = 0;
float calcNum2 = 0;

// --------------------- TEMPORIZADOR ------------------
unsigned long temporizadorSegundos = 0;
unsigned long temporizadorInicio = 0;   // se conserva para compatibilidad, pero el conteo real usa temporizadorFinMillis
unsigned long temporizadorFinMillis = 0;
bool temporizadorActivo = false;
bool temporizadorTerminado = false;
bool alarmaTimerEnviada = false;

// --------------------- RELOJ SIMPLE ------------------
unsigned long segundosBase = 0;
unsigned long millisBase = 0;
bool horaAjustada = false;

// --------------------- PROTOTIPOS --------------------
void leerIR();
void controlarIR(byte cmd);
void controlarCalcIR(byte cmd);
void leerTeclado();
void leerSerial();
void revisarAlarmaAgua();
void actualizarTemporizador();
void cambiarMenu(byte nuevo);
void menuDesdeNumero(byte numero);
void siguienteMenu();
void anteriorMenu();
void menuDHT();
void menuPot();
void menuAgua();
void menuUltra();
float leerDistancia();
void menuLEDs();
void controlarLEDsIR(byte cmd);
void controlarLEDsTeclado(char t);
void toggleLED(byte n);
void prenderTodosLEDs();
void apagarTodosLEDs();
void activarSerie();
void correrSerie();
void menuCalc();
void controlarCalc(char t);
void calcDigito(byte digito);
bool calcVacia();
void imprimirNumeroCalc(float valor);
void ponerOperacion(char op);
void calcular();
void limpiarCalc();
void menuTimer();
void controlarTimer(char t);
void iniciarTimer();
void resetTimer();
void menuHora();
void imprimir2Digitos(byte n);
void limpiarLinea(byte fila);
bool pantallaBloqueada();
void mostrarMensaje(const __FlashStringHelper* l1, const __FlashStringHelper* l2, unsigned int ms = 850);
void mostrarMensajeLED(byte led, bool encendido);
void pedirBuzzer(byte cmd);
void manejarBuzzerModulino();
void modulinoTone(unsigned long freq, unsigned long duracionMs);
void modulinoWrite32(unsigned long valor);
void enviarEsclavo();

// =====================================================
// SETUP
// =====================================================
void setup() {
  Wire.begin();
  Serial.begin(9600);

  // El Modulino Buzzer usa I2C; no se conecta a D6.
  // Solo se prueba presencia por direccion 0x3C.
  Wire.beginTransmission(MODULINO_BUZZER_ADDR);
  buzzerModulinoDetectado = (Wire.endTransmission() == 0);

  lcd.init();
  lcd.backlight();
  lcd.clear();

  dht.begin();

  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  digitalWrite(TRIG_PIN, LOW);

  // MUY IMPORTANTE:
  // Se desactiva el LED feedback porque IRremote usa D13 por defecto.
  // D13 aqui pertenece al teclado 4x4; si se activa, el teclado falla.
  IrReceiver.begin(IR_PIN, false);

  lcd.setCursor(0, 0);
  lcd.print(F("Sistema listo"));
  lcd.setCursor(0, 1);
  lcd.print(F("UNO R3 maestro"));

  Serial.println(F("================================"));
  Serial.println(F("SISTEMA HMI LISTO - MAESTRO"));
  Serial.println(F("Pines maestro:"));
  Serial.println(F("DHT11 D2 | IR D3 | TRIG D4 | ECHO D5"));
  Serial.println(F("Keypad D6-D13 | POT A0 | AGUA A1"));
  Serial.println(F("LCD por SDA/SCL arriba de AREF"));
  Serial.println(F("Buzzer Modulino I2C direccion 0x3C"));
  Serial.println(F("Agua A1: buzzer ON con lectura >= 300"));
  Serial.println(F("Timer: corre en segundo plano, A start, C pausa, B/*/D reset"));
  Serial.println(F("Calc 4x4: A+ B- Cx D/ #= *=clear; vacia # sale"));
  Serial.println(F("Calc IR: UP+ DOWN- LEFTx RIGHT/ OK= *clear #sale"));
  Serial.println(F("Menus: 1 DHT, 2 POT, 3 AGUA, 4 ULTRA"));
  Serial.println(F("       5 LEDS, 6 CALC, 7 TIMER, 8 HORA"));
  Serial.println(F("Teclado/IR: # o derecha = sig, * o izquierda = ant"));
  Serial.println(F("Hora por Serial: H173045  -> 17:30:45"));
  Serial.println(F("================================"));

  delay(1400);
  lcd.clear();
  actualizarPantalla = true;
}

// =====================================================
// LOOP
// =====================================================
void loop() {
  leerIR();
  leerTeclado();
  leerSerial();

  revisarAlarmaAgua();      // La alarma de agua trabaja aunque no estes en el menu 3.
  actualizarTemporizador(); // El timer trabaja aunque cambies de menu.

  if (serieActiva) correrSerie();

  switch (menu) {
    case MENU_DHT:   menuDHT(); break;
    case MENU_POT:   menuPot(); break;
    case MENU_AGUA:  menuAgua(); break;
    case MENU_ULTRA: menuUltra(); break;
    case MENU_LEDS:  menuLEDs(); break;
    case MENU_CALC:  menuCalc(); break;
    case MENU_TIMER: menuTimer(); break;
    case MENU_HORA:  menuHora(); break;
  }

  manejarBuzzerModulino();
  enviarEsclavo();
  delay(35);
}

// =====================================================
// IR
// =====================================================
void leerIR() {
  if (!IrReceiver.decode()) return;

  if (!(IrReceiver.decodedIRData.flags & IRDATA_FLAGS_IS_REPEAT)) {
    byte cmd = IrReceiver.decodedIRData.command;
    Serial.print(F("IR 0x"));
    Serial.print(cmd, HEX);
    Serial.print(F(" -> "));
    controlarIR(cmd);
  }

  IrReceiver.resume();
}

void controlarIR(byte cmd) {
  // En calculadora el control IR se usa como calculadora, no como cambio directo de menu.
  if (menu == MENU_CALC) {
    controlarCalcIR(cmd);
    return;
  }

  if (cmd == BTN_HASH || cmd == BTN_RIGHT) {
    Serial.println(F("siguiente menu"));
    siguienteMenu();
    return;
  }

  if (cmd == BTN_STAR || cmd == BTN_LEFT) {
    Serial.println(F("menu anterior"));
    anteriorMenu();
    return;
  }

  if (menu == MENU_LEDS) {
    controlarLEDsIR(cmd);
    return;
  }

  if (cmd == BTN_0) menuDesdeNumero(1);
  else if (cmd == BTN_1) menuDesdeNumero(1);
  else if (cmd == BTN_2) menuDesdeNumero(2);
  else if (cmd == BTN_3) menuDesdeNumero(3);
  else if (cmd == BTN_4) menuDesdeNumero(4);
  else if (cmd == BTN_5) menuDesdeNumero(5);
  else if (cmd == BTN_6) menuDesdeNumero(6);
  else if (cmd == BTN_7) menuDesdeNumero(7);
  else if (cmd == BTN_8) menuDesdeNumero(8);
  else if (cmd == BTN_UP) siguienteMenu();
  else if (cmd == BTN_DOWN) anteriorMenu();
  else Serial.println(F("sin funcion"));
}

// =====================================================
// TECLADO 4X4
// =====================================================
void leerTeclado() {
  char t = teclado.getKey();
  if (!t) return;

  Serial.print(F("4x4 "));
  Serial.print(t);
  Serial.print(F(" -> "));

  if (menu == MENU_CALC) {
    controlarCalc(t);
    return;
  }

  if (menu == MENU_TIMER) {
    controlarTimer(t);
    return;
  }

  if (menu == MENU_LEDS) {
    controlarLEDsTeclado(t);
    return;
  }

  if (t == '#') {
    Serial.println(F("siguiente menu"));
    siguienteMenu();
    return;
  }

  if (t == '*') {
    Serial.println(F("menu anterior"));
    anteriorMenu();
    return;
  }

  if (t >= '1' && t <= '8') {
    Serial.println(F("cambio directo"));
    menuDesdeNumero(t - '0');
    return;
  }

  if (t == '0') {
    Serial.println(F("inicio"));
    menuDesdeNumero(1);
    return;
  }

  Serial.println(F("sin funcion"));
}

// =====================================================
// SERIAL
// =====================================================
void leerSerial() {
  if (!Serial.available()) return;

  char d = Serial.read();

  if (d >= '1' && d <= '8') {
    menuDesdeNumero(d - '0');
    return;
  }

  if (d == '0') {
    menuDesdeNumero(1);
    return;
  }

  // Ajuste de hora: H173045 = 17:30:45
  if (d == 'H' || d == 'h') {
    long valor = Serial.parseInt();

    int horas = valor / 10000;
    int minutos = (valor / 100) % 100;
    int segundos = valor % 100;

    if (horas >= 0 && horas < 24 && minutos >= 0 && minutos < 60 && segundos >= 0 && segundos < 60) {
      segundosBase = (unsigned long)horas * 3600UL + (unsigned long)minutos * 60UL + segundos;
      millisBase = millis();
      horaAjustada = true;
      mostrarMensaje(F("Hora ajustada"), F("Serial OK"), 900);
      Serial.println(F("Hora ajustada correctamente"));
    } else {
      mostrarMensaje(F("Hora invalida"), F("Usa H173045"), 1200);
      Serial.println(F("Hora invalida. Usa H173045"));
    }
  }
}

// =====================================================
// CAMBIO DE MENU
// =====================================================
void menuDesdeNumero(byte numero) {
  // Numero visible para usuario: 1 a 8.
  // Internamente los menus van de 0 a 7.
  if (numero < 1) numero = 1;
  if (numero > 8) numero = 8;
  cambiarMenu(numero - 1);
}

void cambiarMenu(byte nuevo) {
  if (nuevo >= TOTAL_MENUS) nuevo = MENU_DHT;
  menu = nuevo;

  mensajeHasta = 0;
  tiempoLCD = 0;
  lcd.clear();
  actualizarPantalla = true;

  Serial.print(F("Menu actual: "));
  Serial.println(menu + 1);
}

void siguienteMenu() {
  byte nuevo = menu + 1;
  if (nuevo >= TOTAL_MENUS) nuevo = 0;
  cambiarMenu(nuevo);
}

void anteriorMenu() {
  if (menu == 0) cambiarMenu(TOTAL_MENUS - 1);
  else cambiarMenu(menu - 1);
}

// =====================================================
// ALARMA DE AGUA EN SEGUNDO PLANO
// =====================================================
void revisarAlarmaAgua() {
  if (millis() - tiempoLecturaAgua < 200 && tiempoLecturaAgua != 0) return;
  tiempoLecturaAgua = millis();

  lecturaAgua = analogRead(WATER_PIN);
  porcentajeAgua = map(lecturaAgua, 0, 1023, 0, 100);

  bool antes = aguaDetectada;

  // Histeresis: evita que el buzzer se active/desactive por ruido del sensor.
  if (!aguaDetectada && lecturaAgua >= WATER_ALARM_ON) {
    aguaDetectada = true;
    tiempoPitidoAgua = 0;
    tonoAguaAlto = false;
  } else if (aguaDetectada && lecturaAgua <= WATER_ALARM_OFF) {
    aguaDetectada = false;
    if (!alarmaBuzzerActiva) modulinoTone(0, 0);
  }

  if (aguaDetectada != antes) {
    actualizarPantalla = true;
    Serial.print(F("Agua: "));
    Serial.println(aguaDetectada ? F("DETECTADA") : F("OK"));
  }
}

// =====================================================
// MENU 1 DHT11
// =====================================================
void menuDHT() {
  if (pantallaBloqueada()) return;
  if (millis() - tiempoLCD < 2000 && !actualizarPantalla) return;

  tiempoLCD = millis();
  actualizarPantalla = false;

  float h = dht.readHumidity();
  float t = dht.readTemperature();

  limpiarLinea(0);
  lcd.print(F("1 DHT11"));

  limpiarLinea(1);
  if (isnan(t) || isnan(h)) {
    lcd.print(F("Error sensor"));
  } else {
    lcd.print(F("T:"));
    lcd.print(t, 1);
    lcd.print(F("C H:"));
    lcd.print(h, 0);
    lcd.print(F("%"));
  }
}

// =====================================================
// MENU 2 POTENCIOMETRO
// =====================================================
void menuPot() {
  if (pantallaBloqueada()) return;
  if (millis() - tiempoLCD < 350 && !actualizarPantalla) return;

  tiempoLCD = millis();
  actualizarPantalla = false;

  int valor = analogRead(POT_PIN);
  int porcentaje = map(valor, 0, 1023, 0, 100);

  limpiarLinea(0);
  lcd.print(F("2 Potenciometro"));

  limpiarLinea(1);
  lcd.print(F("V:"));
  lcd.print(valor);
  lcd.print(F("  "));
  lcd.print(porcentaje);
  lcd.print(F("%"));
}

// =====================================================
// MENU 3 SENSOR DE AGUA
// =====================================================
void menuAgua() {
  if (pantallaBloqueada()) return;
  if (millis() - tiempoLCD < 350 && !actualizarPantalla) return;

  tiempoLCD = millis();
  actualizarPantalla = false;

  limpiarLinea(0);
  if (aguaDetectada) {
    lcd.print(F("3 Agua ALERTA"));
  } else {
    lcd.print(F("3 Agua OK"));
  }

  limpiarLinea(1);
  lcd.print(F("V:"));
  lcd.print(lecturaAgua);
  lcd.print(F(" "));
  lcd.print(porcentajeAgua);
  lcd.print(F("%"));
}

// =====================================================
// MENU 4 ULTRASONICO
// =====================================================
void menuUltra() {
  if (pantallaBloqueada()) return;
  if (millis() - tiempoLCD < 450 && !actualizarPantalla) return;

  tiempoLCD = millis();
  actualizarPantalla = false;

  float d = leerDistancia();

  limpiarLinea(0);
  lcd.print(F("4 HC-SR04"));

  limpiarLinea(1);
  if (d < 0) {
    lcd.print(F("Sin lectura"));
  } else {
    lcd.print(F("Dist:"));
    lcd.print(d, 1);
    lcd.print(F(" cm"));
  }
}

float leerDistancia() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);

  unsigned long duracion = pulseIn(ECHO_PIN, HIGH, 30000UL);
  if (duracion == 0) return -1;

  return duracion * 0.0343 / 2.0;
}

// =====================================================
// MENU 5 LEDS + BUZZER MODULINO
// =====================================================
void menuLEDs() {
  if (pantallaBloqueada()) return;
  if (millis() - tiempoLCD < 350 && !actualizarPantalla) return;

  tiempoLCD = millis();
  actualizarPantalla = false;

  limpiarLinea(0);
  lcd.print(F("5 LEDS + Buzz"));

  limpiarLinea(1);
  if (serieActiva) {
    lcd.print(F("Serie ON  C=off"));
  } else {
    lcd.print(F("1-4 Aon Boff"));
  }
}

void controlarLEDsIR(byte cmd) {
  if (cmd == BTN_1) toggleLED(0);
  else if (cmd == BTN_2) toggleLED(1);
  else if (cmd == BTN_3) toggleLED(2);
  else if (cmd == BTN_4) toggleLED(3);
  else if (cmd == BTN_0 || cmd == BTN_DOWN) apagarTodosLEDs();
  else if (cmd == BTN_OK) prenderTodosLEDs();
  else if (cmd == BTN_UP) activarSerie();
  else if (cmd == BTN_9) {
    pedirBuzzer(BUZZ_SHORT);
    mostrarMensaje(F("Buzzer"), F("Prueba enviada"), 750);
    Serial.println(F("buzzer prueba"));
  }
  else Serial.println(F("sin funcion LED"));
}

void controlarLEDsTeclado(char t) {
  if (t == '1') toggleLED(0);
  else if (t == '2') toggleLED(1);
  else if (t == '3') toggleLED(2);
  else if (t == '4') toggleLED(3);
  else if (t == 'A') prenderTodosLEDs();
  else if (t == 'B' || t == '0') apagarTodosLEDs();
  else if (t == 'C') activarSerie();
  else if (t == 'D') {
    pedirBuzzer(BUZZ_SHORT);
    mostrarMensaje(F("Buzzer"), F("Prueba enviada"), 750);
    Serial.println(F("buzzer prueba"));
  }
  else if (t == '#') siguienteMenu();
  else if (t == '*') anteriorMenu();
  else Serial.println(F("sin funcion LED"));
}

void toggleLED(byte n) {
  serieActiva = false;
  estadoLeds ^= (1 << n);
  mostrarMensajeLED(n, (estadoLeds & (1 << n)) != 0);
  Serial.println(F("toggle LED"));
}

void prenderTodosLEDs() {
  serieActiva = false;
  estadoLeds = 0b1111;
  mostrarMensaje(F("Todos LEDs"), F("Encendidos"), 750);
  Serial.println(F("todos ON"));
}

void apagarTodosLEDs() {
  serieActiva = false;
  estadoLeds = 0b0000;
  pedirBuzzer(BUZZ_STOP);
  mostrarMensaje(F("Todos LEDs"), F("Apagados"), 750);
  Serial.println(F("todos OFF"));
}

void activarSerie() {
  serieActiva = !serieActiva;
  if (!serieActiva) estadoLeds = 0;

  if (serieActiva) mostrarMensaje(F("Serie LED"), F("Activada"), 750);
  else mostrarMensaje(F("Serie LED"), F("Desactivada"), 750);

  Serial.println(F("serie LED"));
}

void correrSerie() {
  if (millis() - tiempoSerie < 280) return;

  tiempoSerie = millis();
  estadoLeds = 1 << ledSerie;
  ledSerie++;
  if (ledSerie > 3) ledSerie = 0;
}

// =====================================================
// MENU 6 CALCULADORA
// Teclado 4x4: A=+  B=-  C=x  D=/  #==  *=borrar
// Control IR: numeros, arriba=+, abajo=-, izquierda=x, derecha=/, OK==, *=borrar, #=salir.
// Para salir con el teclado: estando vacia, # avanza y * regresa.
// =====================================================
void menuCalc() {
  if (pantallaBloqueada()) return;
  if (millis() - tiempoLCD < 250 && !actualizarPantalla) return;

  tiempoLCD = millis();
  actualizarPantalla = false;

  limpiarLinea(0);
  if (calcVacia()) {
    lcd.print(F("6 Calculadora"));
  } else {
    imprimirNumeroCalc(calcNum1);
    if (operacion != 0) lcd.print(operacion);
    if (escribiendoSegundo || num2Ingresado) imprimirNumeroCalc(calcNum2);
  }

  limpiarLinea(1);
  if (hayResultado) {
    lcd.print(F("= "));
    imprimirNumeroCalc(resultadoCalc);
  } else {
    lcd.print(F("A+ B- Cx D/"));
  }
}

void controlarCalc(char t) {
  if (t >= '0' && t <= '9') {
    calcDigito(t - '0');
    Serial.println(F("calc numero"));
    return;
  }

  if (t == 'A') { ponerOperacion('+'); Serial.println(F("calc suma")); return; }
  if (t == 'B') { ponerOperacion('-'); Serial.println(F("calc resta")); return; }
  if (t == 'C') { ponerOperacion('*'); Serial.println(F("calc multi")); return; }
  if (t == 'D') { ponerOperacion('/'); Serial.println(F("calc div")); return; }

  if (t == '#') {
    if (operacion != 0 && num2Ingresado) {
      calcular();
      Serial.println(F("calc igual"));
    } else if (calcVacia() || hayResultado) {
      Serial.println(F("calc salir sig"));
      siguienteMenu();
    } else {
      mostrarMensaje(F("Calculadora"), F("Faltan datos"), 700);
      Serial.println(F("calc faltan datos"));
    }
    return;
  }

  if (t == '*') {
    if (calcVacia()) {
      Serial.println(F("calc salir ant"));
      anteriorMenu();
    } else {
      limpiarCalc();
      mostrarMensaje(F("Calculadora"), F("Borrada"), 500);
      Serial.println(F("calc borrar"));
    }
    return;
  }
}

void controlarCalcIR(byte cmd) {
  if (cmd == BTN_0) { calcDigito(0); Serial.println(F("calc IR 0")); return; }
  if (cmd == BTN_1) { calcDigito(1); Serial.println(F("calc IR 1")); return; }
  if (cmd == BTN_2) { calcDigito(2); Serial.println(F("calc IR 2")); return; }
  if (cmd == BTN_3) { calcDigito(3); Serial.println(F("calc IR 3")); return; }
  if (cmd == BTN_4) { calcDigito(4); Serial.println(F("calc IR 4")); return; }
  if (cmd == BTN_5) { calcDigito(5); Serial.println(F("calc IR 5")); return; }
  if (cmd == BTN_6) { calcDigito(6); Serial.println(F("calc IR 6")); return; }
  if (cmd == BTN_7) { calcDigito(7); Serial.println(F("calc IR 7")); return; }
  if (cmd == BTN_8) { calcDigito(8); Serial.println(F("calc IR 8")); return; }
  if (cmd == BTN_9) { calcDigito(9); Serial.println(F("calc IR 9")); return; }

  if (cmd == BTN_UP)    { ponerOperacion('+'); Serial.println(F("calc IR suma")); return; }
  if (cmd == BTN_DOWN)  { ponerOperacion('-'); Serial.println(F("calc IR resta")); return; }
  if (cmd == BTN_LEFT)  { ponerOperacion('*'); Serial.println(F("calc IR multi")); return; }
  if (cmd == BTN_RIGHT) { ponerOperacion('/'); Serial.println(F("calc IR div")); return; }

  if (cmd == BTN_OK) {
    calcular();
    Serial.println(F("calc IR igual"));
    return;
  }

  if (cmd == BTN_STAR) {
    if (calcVacia()) anteriorMenu();
    else {
      limpiarCalc();
      mostrarMensaje(F("Calculadora"), F("Borrada"), 500);
    }
    Serial.println(F("calc IR borrar"));
    return;
  }

  if (cmd == BTN_HASH) {
    siguienteMenu();
    Serial.println(F("calc IR salir"));
    return;
  }

  Serial.println(F("sin funcion calc"));
}

void calcDigito(byte digito) {
  if (hayResultado) limpiarCalc();

  if (!escribiendoSegundo) {
    if (num1 < 999999L) {
      num1 = (num1 * 10L) + digito;
      if (num1 > 999999L) num1 = 999999L;
    }
    calcNum1 = (float)num1;
    num1Ingresado = true;
  } else {
    if (num2 < 999999L) {
      num2 = (num2 * 10L) + digito;
      if (num2 > 999999L) num2 = 999999L;
    }
    calcNum2 = (float)num2;
    num2Ingresado = true;
  }

  actualizarPantalla = true;
}

void ponerOperacion(char op) {
  if (hayResultado) {
    calcNum1 = resultadoCalc;
    num1 = (long)resultadoCalc;
    num1Ingresado = true;
    hayResultado = false;
  }

  if (!num1Ingresado) {
    mostrarMensaje(F("Calculadora"), F("Falta numero 1"), 800);
    return;
  }

  // Permite corregir la operacion antes de escribir el segundo numero.
  // Ejemplo: 12 A B 3 # termina como 12-3.
  operacion = op;
  escribiendoSegundo = true;

  if (!num2Ingresado) {
    num2 = 0;
    calcNum2 = 0;
  }

  actualizarPantalla = true;
}

void calcular() {
  if (!num1Ingresado || operacion == 0 || !num2Ingresado) {
    mostrarMensaje(F("Calculadora"), F("Faltan datos"), 850);
    return;
  }

  if (operacion == '+') resultadoCalc = calcNum1 + calcNum2;
  else if (operacion == '-') resultadoCalc = calcNum1 - calcNum2;
  else if (operacion == '*') resultadoCalc = calcNum1 * calcNum2;
  else if (operacion == '/') {
    if (calcNum2 == 0) {
      mostrarMensaje(F("Error"), F("Division entre 0"), 1000);
      return;
    }
    resultadoCalc = calcNum1 / calcNum2;
  }

  // El resultado queda listo para encadenar otra operacion.
  calcNum1 = resultadoCalc;
  num1 = (long)resultadoCalc;
  num2 = 0;
  calcNum2 = 0;
  operacion = 0;
  escribiendoSegundo = false;
  num1Ingresado = true;
  num2Ingresado = false;
  hayResultado = true;
  actualizarPantalla = true;
}

void limpiarCalc() {
  num1 = 0;
  num2 = 0;
  calcNum1 = 0;
  calcNum2 = 0;
  operacion = 0;
  num1Ingresado = false;
  num2Ingresado = false;
  escribiendoSegundo = false;
  hayResultado = false;
  resultadoCalc = 0;
  lcd.clear();
  actualizarPantalla = true;
}

bool calcVacia() {
  return !num1Ingresado && !num2Ingresado && operacion == 0 && !hayResultado;
}

void imprimirNumeroCalc(float valor) {
  long entero = (long)valor;

  // Si es entero, se imprime sin decimales para que quepa mejor en LCD 16x2.
  if (valor == (float)entero) {
    lcd.print(entero);
  } else {
    lcd.print(valor, 2);
  }
}

// =====================================================
// MENU 7 TEMPORIZADOR
// Digita segundos, A inicia, B o * borra, # siguiente menu.
// Al terminar manda alarma al buzzer Modulino I2C.
// =====================================================
void menuTimer() {
  if (pantallaBloqueada()) return;
  if (millis() - tiempoLCD < 250 && !actualizarPantalla) return;

  tiempoLCD = millis();
  actualizarPantalla = false;

  limpiarLinea(0);
  lcd.print(F("7 Timer"));

  limpiarLinea(1);
  if (temporizadorTerminado) {
    lcd.print(F("Terminado *=clr"));
  } else if (temporizadorActivo) {
    lcd.print(F("Rest:"));
    lcd.print(temporizadorSegundos);
    lcd.print(F("s C=pause"));
  } else if (temporizadorSegundos > 0) {
    lcd.print(F("Set:"));
    lcd.print(temporizadorSegundos);
    lcd.print(F("s A=start"));
  } else {
    lcd.print(F("Digita seg A>"));
  }
}

void controlarTimer(char t) {
  if (t >= '0' && t <= '9') {
    if (!temporizadorActivo) {
      if (temporizadorTerminado) {
        temporizadorSegundos = 0;
        temporizadorTerminado = false;
        alarmaTimerEnviada = false;
      }

      // Limite de seguridad para que no se desborde la pantalla ni millis().
      if (temporizadorSegundos < 9999UL) {
        temporizadorSegundos = (temporizadorSegundos * 10UL) + (t - '0');
        if (temporizadorSegundos > 9999UL) temporizadorSegundos = 9999UL;
      }

      pedirBuzzer(BUZZ_STOP);
      actualizarPantalla = true;
    }

    Serial.println(F("timer numero"));
    return;
  }

  if (t == 'A') {
    iniciarTimer();
    return;
  }

  if (t == 'B' || t == '*' || t == 'D') {
    resetTimer();
    return;
  }

  if (t == '#') {
    siguienteMenu();
    return;
  }

  if (t == 'C') {
    if (temporizadorActivo) {
      actualizarTemporizador();
      temporizadorActivo = false;
      mostrarMensaje(F("Timer"), F("Pausado"), 650);
      Serial.println(F("timer pausa"));
    } else if (!temporizadorTerminado && temporizadorSegundos > 0) {
      iniciarTimer();
      Serial.println(F("timer reanudar"));
    }
    actualizarPantalla = true;
    return;
  }
}

void iniciarTimer() {
  if (temporizadorSegundos > 0) {
    temporizadorActivo = true;
    temporizadorTerminado = false;
    alarmaTimerEnviada = false;
    temporizadorInicio = millis();
    temporizadorFinMillis = millis() + (temporizadorSegundos * 1000UL);
    pedirBuzzer(BUZZ_STOP);
    mostrarMensaje(F("Timer"), F("Iniciado"), 550);
    Serial.println(F("timer iniciar"));
  } else {
    mostrarMensaje(F("Timer"), F("Pon segundos"), 850);
    Serial.println(F("timer sin tiempo"));
  }

  actualizarPantalla = true;
}

void resetTimer() {
  temporizadorSegundos = 0;
  temporizadorInicio = 0;
  temporizadorFinMillis = 0;
  temporizadorActivo = false;
  temporizadorTerminado = false;
  alarmaTimerEnviada = false;
  pedirBuzzer(BUZZ_STOP);
  lcd.clear();
  actualizarPantalla = true;
  Serial.println(F("timer reset"));
}

void actualizarTemporizador() {
  if (!temporizadorActivo) return;

  unsigned long ahora = millis();

  if ((long)(ahora - temporizadorFinMillis) >= 0) {
    temporizadorSegundos = 0;
    temporizadorActivo = false;
    temporizadorTerminado = true;

    if (!alarmaTimerEnviada) {
      pedirBuzzer(BUZZ_ALARM);
      alarmaTimerEnviada = true;
      actualizarPantalla = true;
    }
    return;
  }

  // Redondeo hacia arriba para que la pantalla muestre 3,2,1,0 correctamente.
  unsigned long restanteMs = temporizadorFinMillis - ahora;
  unsigned long restanteSeg = (restanteMs + 999UL) / 1000UL;

  if (restanteSeg != temporizadorSegundos) {
    temporizadorSegundos = restanteSeg;
    actualizarPantalla = true;
  }
}

// =====================================================
// MENU 8 HORA
// =====================================================
void menuHora() {
  if (pantallaBloqueada()) return;
  if (millis() - tiempoLCD < 450 && !actualizarPantalla) return;

  tiempoLCD = millis();
  actualizarPantalla = false;

  limpiarLinea(0);
  lcd.print(F("8 Hora"));

  limpiarLinea(1);
  if (!horaAjustada) {
    lcd.print(F("Serial H173045"));
    return;
  }

  unsigned long segundosActuales = segundosBase + ((millis() - millisBase) / 1000UL);
  segundosActuales %= 86400UL;

  byte horas = segundosActuales / 3600UL;
  byte minutos = (segundosActuales % 3600UL) / 60UL;
  byte segundos = segundosActuales % 60UL;

  imprimir2Digitos(horas);
  lcd.print(F(":"));
  imprimir2Digitos(minutos);
  lcd.print(F(":"));
  imprimir2Digitos(segundos);
}

void imprimir2Digitos(byte n) {
  if (n < 10) lcd.print(F("0"));
  lcd.print(n);
}

// =====================================================
// LCD / UTILIDADES / I2C ESCLAVO
// =====================================================
void limpiarLinea(byte fila) {
  lcd.setCursor(0, fila);
  lcd.print(F("                "));
  lcd.setCursor(0, fila);
}

bool pantallaBloqueada() {
  if (mensajeHasta == 0) return false;
  if (millis() < mensajeHasta) return true;

  mensajeHasta = 0;
  actualizarPantalla = true;
  return false;
}

void mostrarMensaje(const __FlashStringHelper* l1, const __FlashStringHelper* l2, unsigned int ms) {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print(l1);
  lcd.setCursor(0, 1);
  lcd.print(l2);
  mensajeHasta = millis() + ms;
  actualizarPantalla = true;
}

void mostrarMensajeLED(byte led, bool encendido) {
  lcd.clear();
  lcd.setCursor(0, 0);

  if (led == 0) lcd.print(F("LED azul"));
  else if (led == 1) lcd.print(F("LED amarillo"));
  else if (led == 2) lcd.print(F("LED rojo"));
  else if (led == 3) lcd.print(F("LED verde"));
  else lcd.print(F("LED"));

  lcd.setCursor(0, 1);
  if (encendido) lcd.print(F("Encendido"));
  else lcd.print(F("Apagado"));

  mensajeHasta = millis() + 750;
  actualizarPantalla = true;
}

void pedirBuzzer(byte cmd) {
  // El buzzer de la foto es Modulino I2C, no buzzer directo por pin.
  // Por eso el maestro le manda tonos directo a la direccion 0x3C.
  comandoBuzzerPendiente = cmd;
}

void manejarBuzzerModulino() {
  if (comandoBuzzerPendiente != BUZZ_NONE) {
    byte cmd = comandoBuzzerPendiente;
    comandoBuzzerPendiente = BUZZ_NONE;

    if (cmd == BUZZ_SHORT) {
      alarmaBuzzerActiva = false;
      modulinoTone(2200, 140);
    }

    else if (cmd == BUZZ_ALARM) {
      alarmaBuzzerActiva = true;
      alarmaBuzzerHasta = millis() + 3500UL;
      tiempoBuzzerModulino = 0;
      tonoAlarmaAlto = false;
    }

    else if (cmd == BUZZ_STOP) {
      alarmaBuzzerActiva = false;
      modulinoTone(0, 0);
    }
  }

  if (alarmaBuzzerActiva) {
    if (millis() >= alarmaBuzzerHasta) {
      alarmaBuzzerActiva = false;
      modulinoTone(0, 0);
      return;
    }

    if (millis() - tiempoBuzzerModulino < 230) return;
    tiempoBuzzerModulino = millis();

    tonoAlarmaAlto = !tonoAlarmaAlto;
    if (tonoAlarmaAlto) modulinoTone(2600, 180);
    else modulinoTone(1700, 180);
    return;
  }

  // Alarma de agua: pita mientras el sensor detecte agua.
  // Es mas suave que la alarma del temporizador para que se distingan.
  if (aguaDetectada) {
    if (millis() - tiempoPitidoAgua >= 650) {
      tiempoPitidoAgua = millis();
      tonoAguaAlto = !tonoAguaAlto;
      if (tonoAguaAlto) modulinoTone(2100, 120);
      else modulinoTone(1500, 120);
    }
  }
}

void modulinoTone(unsigned long freq, unsigned long duracionMs) {
  Wire.beginTransmission(MODULINO_BUZZER_ADDR);
  modulinoWrite32(freq);
  modulinoWrite32(duracionMs);
  byte error = Wire.endTransmission();

  buzzerModulinoDetectado = (error == 0);
}

void modulinoWrite32(unsigned long valor) {
  // Protocolo Modulino Buzzer: frecuencia y duracion como 32 bits little-endian.
  Wire.write((byte)(valor & 0xFF));
  Wire.write((byte)((valor >> 8) & 0xFF));
  Wire.write((byte)((valor >> 16) & 0xFF));
  Wire.write((byte)((valor >> 24) & 0xFF));
}

void enviarEsclavo() {
  if (millis() - tiempoEnvio < 80) return;
  tiempoEnvio = millis();

  Wire.beginTransmission(SLAVE_ADDR);
  Wire.write(estadoLeds);
  Wire.write((byte)0);  // Reservado. El buzzer ya no depende del esclavo.
  Wire.endTransmission();
}
