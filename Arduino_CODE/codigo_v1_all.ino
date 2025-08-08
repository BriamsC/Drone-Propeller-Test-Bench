#include <WiFi.h>
#include <WebServer.h>
#include <SPIFFS.h>
#include <ArduinoJson.h>
#include <HX711.h> // Incluir la librería HX711

// Configuración de WiFi
const char* ssid = "Tu_SSID";
const char* password = "Tu_PASSWORD";

// Crear un servidor web en el puerto 80
WebServer server(80);

// Variables globales
bool grabando = false;
File archivoDatos;
int potenciaMotor = 0; // Valor PWM para el motor

// Pines de los sensores y control del motor
const int pinPWM = 25; // Pin PWM para controlar el motor
const int pinRPM = 34; // Pin para leer RPM (módulo infrarrojo)
const int pinVoltaje = 35; // Pin para leer voltaje (módulo de voltaje)
const int pinCorriente = 32; // Pin para leer corriente (módulo de corriente)
const int pinVibracion = 33; // Pin para leer vibraciones (transductor piezoeléctrico)
const int pinRuido = 36; // Pin para leer ruido (módulo de micrófono)

// Pines para el HX711 (celda de carga)
const int pinDT = 26; // Pin DT (Data) del HX711
const int pinSCK = 27; // Pin SCK (Clock) del HX711
HX711 celdaCarga; // Crear una instancia del HX711

// Factor de escala para la celda de carga (ajustar según calibración)
float factorEscala = 2280.f; // Ejemplo: 2280 para una celda de 1 kg

// Variables para cálculos
unsigned long tiempoAnteriorRPM = 0;
int pulsosRPM = 0;
float voltaje = 0.0;
float corriente = 0.0;
float potencia = 0.0;
float vibraciones = 0.0;
float ruido = 0.0;
float empuje = 0.0;

// Configuración de PWM
const int canalPWM = 0;   // Canal PWM (0-15 en ESP32)
const int frecuencia = 5000; // Frecuencia en Hz
const int resolucion = 8;  // Resolución de 8 bits (0-255)

// Página web incrustada
const char* paginaWeb = R"=====(
<!DOCTYPE html>
<html>
<head>
  <title>Control de Motor</title>
  <script src="https://cdn.plot.ly/plotly-latest.min.js"></script>
</head>
<body>
  <h1>Control de Motor</h1>
  <button onclick="iniciarGrabacion()">Iniciar Grabación</button>
  <button onclick="terminarGrabacion()">Terminar Grabación</button>
  <button onclick="descargarArchivo()">Descargar Archivo</button>
  <br><br>
  <label for="potencia">Potencia del Motor (0-100%):</label>
  <input type="number" id="potencia" min="0" max="100">
  <button onclick="ajustarPotencia()">Ajustar</button>
  <br><br>
  <div id="graficos"></div>

  <script>
    const graficos = document.getElementById('graficos');
    const datos = {
      tiempo: [], rpm: [], voltaje: [], corriente: [], potencia: [], vibraciones: [], ruido: [], empuje: []
    };

    function iniciarGrabacion() {
      fetch('/iniciar').then(response => response.text()).then(console.log);
    }

    function terminarGrabacion() {
      fetch('/terminar').then(response => response.text()).then(console.log);
    }

    function descargarArchivo() {
      window.location.href = '/descargar';
    }

    function ajustarPotencia() {
      const porcentaje = document.getElementById('potencia').value;
      if (porcentaje >= 0 && porcentaje <= 100) {
        fetch(`/ajustar?potencia=${porcentaje}`)
          .then(response => response.text())
          .then(console.log)
          .catch(error => console.error("Error:", error));
      } else {
        alert("El porcentaje debe estar entre 0 y 100");
      }
    }

    function actualizarGraficos() {
      fetch('/datos').then(response => response.json()).then(data => {
        datos.tiempo.push(new Date().toLocaleTimeString());
        datos.rpm.push(data.rpm);
        datos.voltaje.push(data.voltaje);
        datos.corriente.push(data.corriente);
        datos.potencia.push(data.potencia);
        datos.vibraciones.push(data.vibraciones);
        datos.ruido.push(data.ruido);
        datos.empuje.push(data.empuje);

        const traces = [
          { x: datos.tiempo, y: datos.rpm, name: 'RPM' },
          { x: datos.tiempo, y: datos.voltaje, name: 'Voltaje' },
          { x: datos.tiempo, y: datos.corriente, name: 'Corriente' },
          { x: datos.tiempo, y: datos.potencia, name: 'Potencia' },
          { x: datos.tiempo, y: datos.vibraciones, name: 'Vibraciones' },
          { x: datos.tiempo, y: datos.ruido, name: 'Ruido' },
          { x: datos.tiempo, y: datos.empuje, name: 'Empuje' }
        ];

        Plotly.newPlot(graficos, traces, { title: 'Datos del Motor' });
      });
    }

    setInterval(actualizarGraficos, 1000); // Actualizar gráficos cada segundo
  </script>
</body>
</html>
)=====";

// Prototipos de funciones
void handleRoot();
void handleIniciar();
void handleTerminar();
void handleDescargar();
void handleAjustar();
void handleDatos();
void contarPulsosRPM();
int calcularRPM();
float leerVoltaje();
float leerCorriente();
float leerVibraciones();
float leerRuido();
float leerEmpuje();

// Función para contar pulsos del sensor de RPM
void contarPulsosRPM() {
  pulsosRPM++;
}

// Función para calcular RPM
int calcularRPM() {
  unsigned long tiempoActual = millis();
  unsigned long intervalo = tiempoActual - tiempoAnteriorRPM;
  if (intervalo >= 1000) { // Calcular RPM cada segundo
    int rpm = (pulsosRPM * 60) / 2; // Suponiendo 2 pulsos por vuelta
    pulsosRPM = 0;
    tiempoAnteriorRPM = tiempoActual;
    return rpm;
  }
  return -1; // Aún no ha pasado un segundo
}

// Función para leer voltaje
float leerVoltaje() {
  int valor = analogRead(pinVoltaje);
  return (valor * 3.3 / 4095) * 10; // Ajustar según el divisor de voltaje
}

// Función para leer corriente
float leerCorriente() {
  int valor = analogRead(pinCorriente);
  return (valor * 3.3 / 4095 - 1.65) * 1000 / 185; // Ajustar según el sensor de corriente
}

// Función para leer vibraciones
float leerVibraciones() {
  int valor = analogRead(pinVibracion);
  return valor * 3.3 / 4095; // Ajustar según el transductor
}

// Función para leer ruido
float leerRuido() {
  int valor = analogRead(pinRuido);
  return 20 * log10(valor * 3.3 / 4095); // Convertir a decibelios
}

// Función para leer empuje con el HX711
float leerEmpuje() {
  if (celdaCarga.is_ready()) {
    float lectura = celdaCarga.get_units(3); // Leer el valor promedio de 3 lecturas
    return lectura; // El valor ya está en gramos (ajustado por el factor de escala)
  }
  return 0.0; // Si no hay datos, retornar 0
}

// Función para manejar la ruta raíz (/)
void handleRoot() {
  server.send(200, "text/html", paginaWeb);
}

// Función para manejar la ruta /iniciar
void handleIniciar() {
  grabando = true;
  archivoDatos = SPIFFS.open("/datos.csv", "w");
  archivoDatos.println("Tiempo,RPM,Voltaje,Corriente,Potencia,Vibraciones,Ruido,Empuje");
  server.send(200, "text/plain", "Grabación iniciada");
}

// Función para manejar la ruta /terminar
void handleTerminar() {
  grabando = false;
  archivoDatos.close();
  server.send(200, "text/plain", "Grabación terminada");
}

// Función para manejar la ruta /descargar
void handleDescargar() {
  File file = SPIFFS.open("/datos.csv", "r");
  if (file) {
    server.sendHeader("Content-Type", "text/csv");
    server.sendHeader("Content-Disposition", "attachment; filename=datos.csv");
    server.streamFile(file, "text/csv");
    file.close();
  } else {
    server.send(500, "text/plain", "Error al abrir el archivo");
  }
}

// Función para manejar la ruta /ajustar
void handleAjustar() {
  if (server.hasArg("potencia")) {
    int porcentaje = server.arg("potencia").toInt(); // Recibir el porcentaje
    if (porcentaje >= 0 && porcentaje <= 100) { // Validar el rango
      potenciaMotor = (porcentaje * 255) / 100; // Convertir a PWM
      ledcWrite(canalPWM, potenciaMotor); // Ajustar PWM
      server.send(200, "text/plain", "Potencia ajustada a " + String(porcentaje) + "%");
    } else {
      server.send(400, "text/plain", "El porcentaje debe estar entre 0 y 100");
    }
  } else {
    server.send(400, "text/plain", "Falta el parámetro 'potencia'");
  }
}

// Función para manejar la ruta /datos
void handleDatos() {
  // Leer sensores y realizar cálculos
  int rpm = calcularRPM();
  voltaje = leerVoltaje();
  corriente = leerCorriente();
  potencia = voltaje * corriente;
  vibraciones = leerVibraciones();
  ruido = leerRuido();
  empuje = leerEmpuje();

  // Crear JSON con los datos
  StaticJsonDocument<200> json;
  json["rpm"] = rpm;
  json["voltaje"] = voltaje;
  json["corriente"] = corriente;
  json["potencia"] = potencia;
  json["vibraciones"] = vibraciones;
  json["ruido"] = ruido;
  json["empuje"] = empuje;

  // Enviar JSON
  String respuesta;
  serializeJson(json, respuesta);
  server.send(200, "application/json", respuesta);

  // Guardar datos si está grabando
  if (grabando) {
    archivoDatos.printf("%lu,%d,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f\n", millis(), rpm, voltaje, corriente, potencia, vibraciones, ruido, empuje);
  }
}

// Configuración del servidor web
void setup() {
  // Iniciar Serial
  Serial.begin(115200);

  // Iniciar WiFi
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(1000);
    Serial.println("Conectando a WiFi...");
  }
  Serial.println("Conectado a WiFi");
  Serial.println(WiFi.localIP());

  // Iniciar SPIFFS (para almacenar el archivo de datos)
  if (!SPIFFS.begin()) {
    Serial.println("Error al iniciar SPIFFS");
    return;
  }

  // Configurar rutas del servidor web
  server.on("/", handleRoot);
  server.on("/iniciar", handleIniciar);
  server.on("/terminar", handleTerminar);
  server.on("/descargar", handleDescargar);
  server.on("/ajustar", handleAjustar);
  server.on("/datos", handleDatos);

  // Iniciar servidor
  server.begin();
  Serial.println("Servidor web iniciado");

  // Configurar PWM
ledcAttach(pinPWM, frecuencia, resolucion);

  // Configurar interrupción para el sensor de RPM
  attachInterrupt(digitalPinToInterrupt(pinRPM), contarPulsosRPM, RISING);

  // Inicializar el HX711
  celdaCarga.begin(pinDT, pinSCK);
  celdaCarga.set_scale(factorEscala); // Ajustar el factor de escala
  celdaCarga.tare(); // Establecer la tara (peso en 0)
}

// Loop principal
void loop() {
  server.handleClient(); // Manejar solicitudes del servidor web
}