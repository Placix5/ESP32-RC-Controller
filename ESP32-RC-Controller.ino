#include <Bluepad32.h>
#include <ESP32Servo.h>

// --- CONFIGURACIÓN ---

// Configuración de límites del Servo
const int ANGULO_MIN = 65;  // Izquierda
const int ANGULO_MAX = 115; // Derecha

// Configuración del Servo MG996R
const int PULSO_MIN = 500;
const int PULSO_MAX = 2500;

// Configuración del ESC
const int ESC_NEUTRO = 90;

// Configuración de la zona muerta
const int DEAD_ZONE = 40;

const int PIN_LED = 8;
const int PIN_SERVO = 3;
const int PIN_ESC = 2;

// --- CONFIGURACIÓN DE POTENCIA POR MODO ---
// Definimos hasta dónde llega el gas en cada modo (siendo 0 el máximo gas según tu lógica)
const int GAS_ECO = 60;    // Poca potencia
const int GAS_NORMAL = 30; // Media potencia
const int GAS_SPORT = 0;   // Máxima potencia (Full Gas)

// Definimos hasta dónde llega el freno/marcha atrás (siendo 180 el máximo)
const int FRENO_ECO = 120;
const int FRENO_NORMAL = 150;
const int FRENO_SPORT = 180;

// --- CONFIGURACIÓN DE POTENCIA POR MODO INVERTIDO ---

// Si tu configuración de transmisión hace que el motor gire en modo inverso, prueba a sustituir
// los valores de arriba por estos nuevos valores

/*
// Definimos hasta dónde llega el gas en cada modo (siendo 0 el máximo gas según tu lógica)
const int GAS_ECO = 120;    // Poca potencia
const int GAS_NORMAL = 150; // Media potencia
const int GAS_SPORT = 180;   // Máxima potencia (Full Gas)

// Definimos hasta dónde llega el freno/marcha atrás (siendo 180 el máximo)
const int FRENO_ECO = 60;
const int FRENO_NORMAL = 30;
const int FRENO_SPORT = 0;
*/

// Configuración de modos de conducción
enum ModoConduccion
{
  Eco,
  Normal,
  Sport
};

ModoConduccion modoSeleccionado = Eco;

// --- VARIABLES GLOBALES ---
Controller* activeController = nullptr;
Servo direccionServo;
Servo motorESC;

// Variables para el LED
unsigned long tiempoUltimoParpadeo = 0; // TimeSpan del último parpadeo
bool estadoLedParpadeo = HIGH;          // Estado actual del parpadeo
const int VELOCIDAD_PARPADEO = 300;     // Milisegundos de parpadeo (más bajo = más rápido)

// Variables para el cambio de modo (Botones)
unsigned long tiempoInicioPulsacion = 0;
bool botonesPulsados = false;
const int TIEMPO_PARA_CAMBIAR = 2000; // 2 segundos pulsando para cambiar

// --- BLUEPAD CALLBACKS ---
void onConnectedController(ControllerPtr ctl) {
  // Imprimimos info básica
  ControllerProperties properties = ctl->getProperties();
  Serial.printf("Mando Conectado. ID: %d\n", properties.product_id);
  
  activeController = ctl; // ¡Sin bucles! Asignación directa.
  digitalWrite(PIN_LED, LOW); // Encendemos luz de conexión
}

void onDisconnectedController(ControllerPtr ctl) {
  // Comprobamos si el que se desconecta es el nuestro
  if (activeController == ctl) {
    Serial.println("Mando Desconectado");
    activeController = nullptr; // Lo borramos
    digitalWrite(PIN_LED, HIGH); // Apagamos luz

    // MEDIDA DE SEGURIDAD: Parar motor si se pierde conexión
    motorESC.write(ESC_NEUTRO);
  }
}

// PROTOTIPO DE FUNCIONES
void cambiarModo();

void setup() {

  // Iniciamos el puerto serie
  Serial.begin(115200);

  // Configuramos el led para usarlo de recepción visual
  pinMode(PIN_LED, OUTPUT);

  // Configurar Servo dirección
  direccionServo.setPeriodHertz(50);
  direccionServo.attach(PIN_SERVO, PULSO_MIN, PULSO_MAX);
  direccionServo.write(90); // Centrar al inicio

  // Configuración ESC
  motorESC.setPeriodHertz(50);
  motorESC.attach(PIN_ESC, 1000, 2000);

  // Enviamos la señal de neutro para que no salga disparado
  motorESC.write(ESC_NEUTRO);

  // Iniciar Bluepad32
  BP32.setup(&onConnectedController, &onDisconnectedController);
  BP32.forgetBluetoothKeys();
  BP32.enableVirtualDevice(false);
  Serial.println("EMISOR LISTO.");
}

void loop() {
  BP32.update();
  
  // Si el mando se encuentra conectado, realizamos el tratamiento
  if (activeController && activeController->isConnected()) {
    
    int rawX = activeController->axisX();
    int angulo = 90;

    if (rawX > DEAD_ZONE || rawX < -DEAD_ZONE)
    {
      Serial.printf("Valor en crudo: %d\n", rawX);

      // Leemos los datos
      angulo = map(rawX, -512+DEAD_ZONE, 512-DEAD_ZONE, 0, 180); 
      angulo = constrain(angulo, ANGULO_MIN, ANGULO_MAX);
    }
    

    // Escribimos el angulo en el servo
    direccionServo.write(angulo);

    // Comprobamos si se han pulsado los botones para cambiar el modo de conducción
    if (activeController->r1() && activeController->l1()) {
      if (!botonesPulsados) {
        // Acabamos de empezar a pulsar
        botonesPulsados = true;
        tiempoInicioPulsacion = millis();
      } else {
        // Llevamos un rato pulsando, comprobamos cuánto tiempo
        if (millis() - tiempoInicioPulsacion > TIEMPO_PARA_CAMBIAR && millis() - tiempoInicioPulsacion < TIEMPO_PARA_CAMBIAR + 10) {
           cambiarModo();
        }
      }
    } else {
      botonesPulsados = false;
    }

    // Extraemos el valor de los ggatillos y los convertidos a su correspondiente. 
    // En la librería BluePad, los gatillos son llamados como acelerador y freno
    int gas = activeController->throttle();
    int freno = activeController->brake();

    // Asumimos que si ni el freno ni el gas está pulsado, el ESC debe pararse
    int valorMotor = ESC_NEUTRO;

    // Separamos la actuación en gas y freno para que el coche no pueda hacer las dos cosas a la vez
    if (gas > 0)
    {
      switch(modoSeleccionado)
      {
        case Eco:
          // Si pulsamos R2, vamos hacia adelante (De 90 a 60)
          // Mapeamos 0-1023 a 90-60
          valorMotor = map(gas, 0, 1023, ESC_NEUTRO, GAS_ECO);
        break;
        case Normal:
          // Si pulsamos R2, vamos hacia adelante (De 90 a 30)
          // Mapeamos 0-1023 a 90-30
          valorMotor = map(gas, 0, 1023, ESC_NEUTRO, GAS_NORMAL);
        break;
        case Sport:
          // Si pulsamos R2, vamos hacia adelante (De 90 a 0)
          // Mapeamos 0-1023 a 90-0
          valorMotor = map(gas, 0, 1023, ESC_NEUTRO, GAS_SPORT);
        break;
      }
    }
    else if (freno > 0)
    {
      switch(modoSeleccionado)
      {
        case Eco:
            // Si pulsamos R2, vamos hacia adelante (De 90 a 120)
            // Mapeamos 0-1023 a 90-120
            valorMotor = map(freno, 0, 1023, ESC_NEUTRO, FRENO_ECO);
          break;
          case Normal:
            // Si pulsamos R2, vamos hacia adelante (De 90 a 150)
            // Mapeamos 0-1023 a 90-150
            valorMotor = map(freno, 0, 1023, ESC_NEUTRO, FRENO_NORMAL);
          break;
          case Sport:
            // Si pulsamos R2, vamos hacia adelante (De 90 a 180)
            // Mapeamos 0-1023 a 90-180
            valorMotor = map(freno, 0, 1023, ESC_NEUTRO, FRENO_SPORT);
          break;
      }
    }
    
    // Enviamos la orden al ESC
    motorESC.write(valorMotor);

  } else {
    
    // En caso de que el mando no se haya conectado aún, hacemos que el led
    // integrado del emisor parpadee
    unsigned long tiempoActual = millis();

    if (tiempoActual - tiempoUltimoParpadeo >= VELOCIDAD_PARPADEO) {
      // Guardamos la hora actual
      tiempoUltimoParpadeo = tiempoActual;

      // Invertimos el estado (Si era HIGH pasa a LOW, y viceversa)
      estadoLedParpadeo = !estadoLedParpadeo;
      
      // Aplicamos al LED
      digitalWrite(PIN_LED, estadoLedParpadeo);
    }
  }

  delay(10);
}

// Función auxiliar para cambiar modo
void cambiarModo() {
  switch (modoSeleccionado) {
    case Eco:
      modoSeleccionado = Normal;
      Serial.println("Modo: NORMAL");
      // Activamos la vibración
      activeController->playDualRumble(0,300,0xF0,0xF0);
      break;
    case Normal:
      modoSeleccionado = Sport;
      Serial.println("Modo: SPORT");
      activeController->playDualRumble(0,600,0xFF,0xFF);
      break;
    case Sport:
      modoSeleccionado = Eco;
      Serial.println("Modo: ECO");
      activeController->playDualRumble(0,150,0x80,0x40);
      break;
  }
}
