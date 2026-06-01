#include <Wire.h>

// =====================================================
// ESCLAVO - Arduino UNO R3
// Recibe por I2C el estado de LEDs.
// Conectar SDA/SCL del maestro al SDA/SCL del esclavo.
// GND maestro y GND esclavo deben estar unidos.
//
// IMPORTANTE:
// El Arduino Modulino Buzzer de la foto NO va a un pin digital.
// Ese buzzer trabaja por I2C con GND, 3.3V, SDA y SCL.
// El maestro lo controla directo en direccion 0x3C.
// =====================================================

#define MI_DIRECCION 8

// LEDs en el esclavo
const byte LED_AZUL     = 2;
const byte LED_AMARILLO = 3;
const byte LED_ROJO     = 4;
const byte LED_VERDE    = 5;

volatile byte estadoLedsRecibido = 0;

void recibirDatos(int cantidad);
void aplicarLEDs(byte estado);

void setup() {
  Wire.begin(MI_DIRECCION);
  Wire.onReceive(recibirDatos);

  pinMode(LED_AZUL, OUTPUT);
  pinMode(LED_AMARILLO, OUTPUT);
  pinMode(LED_ROJO, OUTPUT);
  pinMode(LED_VERDE, OUTPUT);

  aplicarLEDs(0);
}

void loop() {
  byte estadoLocal;

  noInterrupts();
  estadoLocal = estadoLedsRecibido;
  interrupts();

  aplicarLEDs(estadoLocal);
}

void recibirDatos(int cantidad) {
  if (Wire.available()) {
    estadoLedsRecibido = Wire.read();
  }

  // Limpia bytes extra si llegan por error.
  while (Wire.available()) {
    Wire.read();
  }
}

void aplicarLEDs(byte estado) {
  digitalWrite(LED_AZUL,     (estado & 0b0001) ? HIGH : LOW);
  digitalWrite(LED_AMARILLO, (estado & 0b0010) ? HIGH : LOW);
  digitalWrite(LED_ROJO,     (estado & 0b0100) ? HIGH : LOW);
  digitalWrite(LED_VERDE,    (estado & 0b1000) ? HIGH : LOW);
}
