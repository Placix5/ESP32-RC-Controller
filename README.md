# 🏎️ ESP32 RC Controller (Bluetooth Directo)

Este proyecto convierte cualquier coche de radiocontrol (RC) tradicional en un vehículo inteligente controlado directamente desde un mando de consola moderno mediante Bluetooth, utilizando un microcontrolador ESP32.

Elimina la necesidad de emisoras de radiofrecuencia voluminosas y añade características de coches de alta gama: **modos de conducción ajustables** (limitadores de potencia) y **zonas muertas configurables**.

## ✨ Características Principales

* **Cero Lag Perceptible:** Conexión directa Bluetooth (Mando -> ESP32) usando la librería Bluepad32.
* **3 Modos de Conducción:** (Eco, Normal, Sport) para limitar la potencia del motor. Ideal para correr en interiores o para prestárselo a principiantes.
* **Feedback Háptico:** El mando vibra con diferentes intensidades (usando `playDualRumble`) para confirmarte el modo de conducción activo.
* **Zona Muerta (Deadzone):** Mantiene el coche en línea recta perfecta, ignorando la pequeña holgura física del centro del joystick.
* **Seguridad Integrada (Fail-Safe):** El motor se detiene y la dirección se centra automáticamente si el mando se apaga o pierde conexión.

## 🛠️ Hardware Necesario

* **Microcontrolador:** Cualquier placa basada en ESP32 (ESP32 clásico, C3, S3, SuperMini, etc.).
* **Variador de Velocidad (ESC):** Probado con HobbyWing QuicRun 1060 (compatible con cualquier ESC estándar de 50Hz).
* **Servo de Dirección:** MG996R (o similar).
* **Mando Bluetooth:** Mando inalámbrico de Xbox (Modelos One S o Series X/S). También compatible con mandos de PS4/PS5 gracias a Bluepad32.

## 🔌 Esquema de Conexiones

> **⚠️ ADVERTENCIA CRÍTICA:** Los servos como el MG996R y el propio motor consumen mucha corriente. **NUNCA** alimentes el servo o el receptor a través del pin `5V` del ESP32. Usa siempre la salida de 5V (BEC) del propio Variador (ESC) para alimentar el ESP32 y el Servo en paralelo.

| Componente | Pin del Componente | Conexión en el ESP32 | Notas |
| --- | --- | --- | --- |
| **ESC (Variador)** | Señal (Blanco/Naranja) | **GPIO 2** | Control PWM del motor |
|  | 5V (Rojo) | **Pin 5V / VIN** | El ESC alimenta al ESP32 |
|  | GND (Negro/Marrón) | **GND** | Tierra común |
| **Servo (Dirección)** | Señal (Blanco/Naranja) | **GPIO 3** | Control PWM de dirección |
|  | 5V (Rojo) | **5V del ESC** | Toma la energía directa del ESC |
|  | GND (Negro/Marrón) | **GND** | Tierra común |
| **LED de Estado** | Ánodo (+) | **GPIO 8** | *(Opcional)* Con resistencia de 220Ω. Parpadea si busca mando. |

## 💻 Instalación y Configuración del Software

### 1. Preparar Arduino IDE (¡Paso Crítico!)

Para que la conexión Bluetooth del mando funcione, necesitamos instalar un "núcleo" especial del ESP32 modificado para Bluepad32. No basta con el paquete estándar.

1. Ve a `Archivo` > `Preferencias` en tu Arduino IDE.
2. En el campo **"Gestor de URLs Adicionales de Tarjetas"**, debes pegar **ESTAS DOS** direcciones (puedes separarlas por una coma o darle al botoncito de la derecha para ponerlas en líneas distintas):
```text
https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json
https://raw.githubusercontent.com/ricardoquesada/esp32-arduino-lib-builder/master/bluepad32_files/package_esp32_bluepad32_index.json

```


3. Ve a `Herramientas` > `Placa` > `Gestor de Tarjetas`.
4. Busca **"esp32 bluepad32"** e instala el paquete correspondiente.

> 📖 **Recomendación:** Si es tu primera vez instalando esta placa o te da algún error, te insisto en que revises la [Documentación oficial de Bluepad32 para Arduino](https://bluepad32.readthedocs.io/en/latest/plat_arduino/). Viene explicado paso a paso de forma impecable.

### 2. Instalar Librerías Dependientes

Una vez instalada la placa, ve al **Gestor de Librerías** de Arduino (`Programa` > `Incluir Librería` > `Administrar Bibliotecas`) e instala:

* **`Bluepad32`** (por Ricardo Quesada): Gestiona los callbacks y la lógica de los mandos.
* **`ESP32Servo`** (por Kevin Harrington): Genera las señales PWM precisas por hardware para controlar el ESC y el Servo sin temblores.

### 3. Cargar el Código

Sigue estos pasos para subir el código correctamente. **Seleccionar la placa incorrecta es el error más común** y hará que el código no se cargue o que el mando no se conecte:

1. **Conecta tu ESP32** al ordenador mediante un cable USB (asegúrate de que sea un cable que permita transferencia de datos y no solo de carga).
2. Abre el archivo `.ino` de este repositorio en Arduino IDE.
3. Ve al menú `Herramientas` > `Placa`. **¡MUY IMPORTANTE!** Baja por la lista hasta encontrar la sección llamada **`esp32_bluepad32`** (NO uses la sección estándar que dice solo `esp32`).
4. Dentro de la sección `esp32_bluepad32`, selecciona **tu modelo exacto** de microcontrolador.
* *Nota:* Existen muchas variantes (ESP32 Dev Module, ESP32-S3, ESP32-C3, DOIT ESP32... ). Debes elegir el que corresponda exactamente con la placa física que has comprado. Si eliges otro, los pines no coincidirán y el coche no se moverá.
5. Ve a `Herramientas` > `Puerto` y selecciona el puerto COM que corresponda a tu placa (suele ser el que aparece nuevo al enchufarla).
6. Pulsa el botón **"Subir"** (el icono de la flecha hacia la derecha en la esquina superior izquierda). El proceso tardará un poco en compilar y subir. ¡Si dice "Subido completado", ya lo tienes!

## ⚙️ Zona de Configuración (Personalización)

El código está diseñado para ser fácilmente adaptable a otros coches o mandos. Al principio del archivo `.ino` encontrarás la sección `// --- CONFIGURACIÓN ---`. Aquí tienes lo que hace cada variable:

### Dirección y Servo

* `ANGULO_MIN` (65) / `ANGULO_MAX` (115): Limita el giro físico de las ruedas para no forzar el mecanismo de dirección de tu chasis. Ajusta estos valores si tu coche gira demasiado o muy poco.
* `DEAD_ZONE` (40): Es el umbral de la zona muerta. Si sueltas el joystick y el coche no va perfectamente recto, sube este valor (ej. a 50).

### Potencia y Modos de Conducción

El ESC interpreta el valor 90 como Neutro (parado). Hacia 0 acelera (Gas) y hacia 180 frena/recula.

⚙️ Nota sobre la transmisión: Ten en cuenta que el comportamiento del motor dependerá de la disposición de transmisión física que tengas en tu chasis. Si utilizas un número par de engranajes (como un piñón atacando directamente a una corona), el sentido de rotación final se invierte. Sin embargo, si utilizas una correa como transmisión, el sentido de rotación del motor se mantiene en las ruedas.

Si tu coche acelera al frenar y frena al acelerar, no te preocupes. En el código encontrarás un bloque comentado llamado --- CONFIGURACIÓN DE POTENCIA POR MODO INVERTIDO ---. Solo tienes que usar esos valores.

**Aceleración (Gas):**

* `GAS_ECO = 60;` (Lento, ideal interiores)
* `GAS_NORMAL = 30;` (Rápido)
* `GAS_SPORT = 0;` (A fondo, 100% de potencia del ESC)

**Freno / Marcha Atrás:**

* `FRENO_ECO = 120;` (Freno suave)
* `FRENO_NORMAL = 150;` (Freno medio)
* `FRENO_SPORT = 180;` (Clavada de frenos / Atrás a tope)

## 🎮 Controles de Conducción

Una vez que enciendas el coche, el LED del ESP32 parpadeará. Enciende tu mando de Xbox y pulsa el botón de emparejamiento. El LED se quedará fijo y la consola por puerto serie dirá "Mando Conectado".

* **Joystick Izquierdo (Eje X):** Dirección.
* **Gatillo Derecho (RT):** Acelerar.
* **Gatillo Izquierdo (LT):** Frenar / Marcha atrás.
* **Modos de Conducción:** Mantén pulsados simultáneamente los botones **LB + RB durante 2 segundos**. El mando emitirá una vibración y cambiará al siguiente modo.

---

### ¿Quieres profundizar más?

Revisa el archivo [Tutorial.md](enlace) (próximamente) en este repositorio para leer una explicación detallada sobre por qué se ha diseñado la arquitectura del código así, cómo funciona el manejo del tiempo sin bloqueos (`millis()`) y cómo se gestiona la lógica del Bluetooth.

---
