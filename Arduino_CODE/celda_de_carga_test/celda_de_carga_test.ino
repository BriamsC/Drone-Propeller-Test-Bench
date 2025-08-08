#include "HX711.h"

// Definir los pines del HX711
const int LOADCELL_DOUT_PIN = 4;
const int LOADCELL_SCK_PIN = 5;

// Crear una instancia del HX711
HX711 scale;

void setup() {
  Serial.begin(115200); // Velocidad de 115200 baudios
  Serial.println("Inicializando HX711...");

  // Inicializar el HX711
  scale.begin(LOADCELL_DOUT_PIN, LOADCELL_SCK_PIN);
  Serial.println("HX711 inicializado.");

  // Calibrar la báscula (ajusta el valor según tu celda de carga)
  scale.set_scale(2280.f); // Cambia este valor según tu calibración
  scale.tare(); // Establecer la tara
  Serial.println("Báscula calibrada y lista para usar.");
}

void loop() {
  // Verificar si hay datos disponibles para leer
  if (scale.is_ready()) {
    float peso = scale.get_units(3); // Leer el peso con un promedio de 3 lecturas
    if (peso < 0) {
      peso = 0.0; // Ignorar valores negativos (pueden ser ruido)
    }
    Serial.print("Peso: ");
    Serial.print(peso, 1);
    Serial.println(" kg");
  } else {
    Serial.println("Error: No se pudo leer la celda de carga.");
  }

  delay(1000); // Esperar 1 segundo entre lecturas
}