# Guía Avanzada: Arquitectura de Software y Hardware

Este documento detalla los principios de ingeniería detrás del proyecto. Está diseñado para usuarios que deseen comprender las limitaciones del hardware, modificar la arquitectura del código o aprender conceptos fundamentales de robótica aplicada.

## 1. La Plataforma: ¿Qué es un Microcontrolador?

Para entender las decisiones de diseño del código y los problemas a los que nos enfrentamos (como los bloqueos), primero debemos comprender la naturaleza del "cerebro" que lo ejecuta. En este proyecto utilizamos un **ESP32**, que no es un ordenador tradicional (como un PC o una Raspberry Pi), sino un **microcontrolador**.

Un microcontrolador es, en esencia, un sistema informático completo integrado en un solo chip (SoC, *System on a Chip*). Mientras que un ordenador de escritorio separa el procesador, la memoria RAM, el disco duro y la tarjeta de red en componentes físicos distintos, un microcontrolador agrupa todo esto a una escala minúscula. En un espacio de unos pocos milímetros cuadrados, el ESP32 contiene su propia unidad de procesamiento, su memoria (Flash y RAM) y los periféricos de entrada/salida para comunicarse con el mundo exterior (sensores, motores, etc.), además de incorporar de forma nativa conectividad Wi-Fi y Bluetooth.

### Diferencias clave con un sistema operativo tradicional

La diferencia más crítica para un desarrollador radica en cómo gestiona las tareas. Un ordenador tradicional o una Raspberry Pi cuentan con sistemas operativos muy complejos (como Windows, macOS o Linux) que son **multitarea y concurrentes**. Tienen un "planificador" (scheduler) que reparte el tiempo del procesador entre cientos de programas en segundo plano, dando la ilusión de que todo ocurre a la vez y de forma paralela.

Un microcontrolador, por defecto, carece de este sistema operativo complejo. Su propósito no es ejecutar múltiples aplicaciones ni tener ventanas en segundo plano, sino realizar una tarea de control en tiempo real, de manera rápida, determinista y con un consumo de energía mínimo.

### El ciclo de vida de la ejecución: `setup()` y `loop()`

Al programar el ESP32 utilizando el entorno (framework) de Arduino, el ciclo de vida del software se divide en dos fases fundamentales, lo cual define toda la arquitectura de nuestro programa:

1. **Fase de inicialización (`setup`)**: Al encender o reiniciar la placa, el microcontrolador lee y ejecuta una única vez un bloque de código inicial. Aquí es donde configuramos los "sentidos" del chip: le decimos qué pines actuarán como entradas (para leer sensores) y cuáles como salidas (para mover motores o encender luces), e iniciamos los protocolos de comunicación.
2. **El bucle infinito (`loop`)**: Una vez terminada la configuración, el microcontrolador entra en un bucle principal que nunca termina. En la programación estándar de Arduino para la gran mayoría de configuraciones (especialmente si no se usan tareas de sistemas operativos en tiempo real como FreeRTOS, o si usamos placas de un solo núcleo), el ESP32 funciona de forma estrictamente **secuencial**.

Esto significa que el procesador "lee" y ejecuta el código línea por línea, de arriba a abajo. Tiene que terminar de ejecutar la última orden de ese bucle para volver a saltar a la primera y repetir el proceso miles de veces por segundo.

Aquí es donde radica el mayor desafío: el microcontrolador no puede avanzar a la siguiente línea si no ha terminado la actual. Si una sola instrucción tarda mucho en procesarse (o si le decimos explícitamente que se detenga), el procesador deja de atender al resto del sistema. **Todo el sistema se retrasa**. Esto nos lleva directamente a uno de los problemas más comunes y peligrosos en este tipo de arquitecturas, del cual hablaremos a continuación.

## 2. El Peligro del Bloqueo: La Prohibición de `delay()`

En la programación básica de Arduino, es muy común usar la función `delay(1000)` para hacer que un LED parpadee cada segundo. Sin embargo, en robótica dinámica y vehículos RC, usar `delay()` es un error de diseño crítico.

La función `delay()` es una función de **bloqueo**. Detiene el reloj del procesador y le prohíbe pasar a la siguiente línea de código hasta que transcurra el tiempo indicado.

Si un coche de radiocontrol viaja a 30 km/h y el código se detiene durante 1 segundo (por ejemplo, para procesar la vibración del mando o el parpadeo de un LED), el coche recorrerá más de 8 metros "a ciegas". Durante ese segundo de bloqueo:

* El microcontrolador no puede leer los nuevos datos del Bluetooth.
* No puede actualizar la posición del servo de dirección.
* No puede enviar la orden de frenado al motor.

### La Solución: Control de Tiempo Asíncrono con `millis()`

Para evitar bloqueos, el código utiliza la función `millis()`, que devuelve el número de milisegundos que han pasado desde que la placa se encendió. Actúa como un cronómetro en segundo plano.

```cpp
if (millis() - tiempoInicioPulsacion > TIEMPO_PARA_CAMBIAR && millis() - tiempoInicioPulsacion < TIEMPO_PARA_CAMBIAR + 10) {
    cambiarModo();
}

```

En lugar de congelar el chip esperando a que pasen los 2 segundos necesarios para cambiar de modo de conducción, el código simplemente anota la "hora" a la que el usuario empezó a pulsar los botones (`tiempoInicioPulsacion`). En cada pasada súper rápida del `loop()`, hace una resta matemática para ver si ya han pasado 2 segundos. Si no han pasado, el procesador salta esa línea instantáneamente y sigue controlando la dirección y el motor del vehículo sin interrupciones.

## 3. La Zona Muerta (Deadzone) Inteligente

Los joysticks analógicos utilizan componentes mecánicos (potenciómetros y muelles). Por desgaste o tolerancias de fabricación, rara vez vuelven al valor absoluto `0` cuando el usuario los suelta. Suelen emitir valores residuales constantes (por ejemplo, `5`, `-8`, `12`).

Si estos valores crudos se enviaran directamente al servo, el vehículo tendería a desviarse en las rectas. Para solucionarlo, implementamos una zona muerta mediante software.

```cpp
if (rawX > DEAD_ZONE || rawX < -DEAD_ZONE) {
    angulo = map(rawX, -512+DEAD_ZONE, 512-DEAD_ZONE, 0, 180); 
    angulo = constrain(angulo, ANGULO_MIN, ANGULO_MAX);
}

```

Este bloque de código realiza dos funciones críticas:

1. **Filtrado de ruido:** Ignora cualquier lectura del mando que caiga dentro del umbral definido (por defecto, entre -40 y 40).
2. **Re-escalado dinámico:** Al introducir la variable `DEAD_ZONE` dentro de los límites de la función `map()`, evitamos un salto brusco en la respuesta. El giro comienza de forma suave y proporcional justo en el borde de la zona muerta, aprovechando el 100% del recorrido útil restante del joystick.

## 4. Modulación por Ancho de Pulso (PWM) y Control de Motores

A pesar de recibir comandos digitales modernos vía Bluetooth, el microcontrolador debe comunicarse con los componentes físicos (el Variador ESC y el Servo) utilizando el estándar analógico de la industria del radiocontrol. Para ello, utilizamos PWM.

### ¿Qué es exactamente el PWM?

Un microcontrolador como el ESP32 es un dispositivo puramente digital. Sus pines de salida solo entienden dos estados absolutos: encendido (3.3V) o apagado (0V). No tiene la capacidad física de enviar voltajes intermedios, como 1.5V o 2V.

Para solucionar esto e imitar una señal analógica, se utiliza la Modulación por Ancho de Pulso (PWM, por sus siglas en inglés). La técnica consiste en encender y apagar el pin a una velocidad extrema. Al variar el porcentaje de tiempo que la señal pasa en estado "Alto" frente al tiempo que pasa en estado "Bajo" (lo que se conoce como *Duty Cycle* o Ciclo de Trabajo), se logra engañar a los componentes electrónicos para que perciban un valor intermedio.

### ¿Por qué se utiliza PWM para controlar la velocidad del motor?

En los albores de la electrónica, para que un motor girase más despacio se ponía una resistencia variable en el cable para reducir el voltaje. Este método era terriblemente ineficiente: la energía sobrante se desperdiciaba en forma de calor masivo y el motor perdía casi toda su fuerza (par motor) a bajas velocidades.

El PWM resuelve ambos problemas de forma elegante:

1. **Eficiencia térmica:** Al actuar como un interruptor que solo está totalmente abierto o totalmente cerrado, los transistores internos no absorben la carga, evitando sobrecalentamientos.
2. **Par motor constante:** Cuando el pulso está en estado "Alto", el motor recibe el 100% del voltaje de la batería, aunque sea por una fracción de segundo. Esto garantiza que el motor tenga la fuerza necesaria para mover el vehículo incluso cuando se circula a velocidades muy bajas (como en nuestro modo Eco).

*Nota técnica: En este proyecto, el ESP32 no envía el PWM de potencia directamente al motor. El ESP32 envía un PWM de **señal lógica** (información) al Variador Electrónico (ESC). Es el ESC quien lee esa información y, gracias a sus potentes transistores MOSFET, genera un segundo PWM de **alta potencia** para mover el motor físico.*

### El Estándar PWM en Radiocontrol: La Matemática del Pulso

En la industria del radiocontrol, el PWM no se usa como un simple porcentaje de voltaje, sino como un estricto protocolo de comunicación basado en el tiempo.

El estándar dicta que la señal debe tener una frecuencia de **50 Hz**.
Si calculamos la duración del periodo completo de la onda (Periodo = 1 / Frecuencia), obtenemos que 1 / 50 = 0.02 segundos, o lo que es lo mismo, **20 milisegundos**.

Esto significa que el ESP32 envía una "ventana" de información al ESC y al Servo exactamente cada 20 milisegundos. Lo que el ESC lee para saber qué hacer no es el voltaje, sino **cuánto tiempo exacto** permanece la señal en estado "Alto" dentro de esa ventana de 20ms:

* **1000 microsegundos (1 ms):** Pulso corto. Indica rotación máxima hacia un lado o aceleración al 100%.
* **1500 microsegundos (1.5 ms):** Pulso medio. Es el punto neutro absoluto. El servo se centra y el motor se detiene.
* **2000 microsegundos (2 ms):** Pulso largo. Indica rotación máxima hacia el lado opuesto o frenado/marcha atrás al 100%.

### La abstracción de la librería `ESP32Servo`

Manejar microsegundos a nivel de código puede resultar tedioso y propenso a errores. La librería `ESP32Servo` nos abstrae de esta complejidad matemática.

En la fase de configuración (`setup`), inicializamos los componentes definiendo sus límites en microsegundos:

```cpp
motorESC.attach(PIN_ESC, 1000, 2000);

```

A partir de ese momento, la librería nos permite enviar valores mapeados entre 0 y 180 (como si estuviéramos trabajando con ángulos trigonométricos). El microprocesador se encarga de realizar la interpolación en segundo plano. Por este motivo, en nuestra arquitectura de código, el valor definido como `ESC_NEUTRO` es 90 (que equivale matemáticamente a 1500us), y cualquier valor inferior o superior a 90 se traducirá instantáneamente en aceleración o frenado.

## 5. Arquitectura de Seguridad (Fail-Safe) e Interrupciones de Software

La pérdida de conexión en un vehículo radiocontrolado es un escenario crítico. Si el mando agota su batería o el vehículo sale del rango de cobertura Bluetooth, el sistema debe reaccionar en milisegundos de forma predecible y segura para evitar un accidente.

Para gestionar esto, podríamos utilizar una técnica básica de programación llamada *Polling* (monitoreo continuo), que consistiría en incluir una línea en nuestro `loop()` principal preguntando constantemente: *"¿Sigue el mando conectado?"*. Esta técnica es ineficiente, desperdicia ciclos de reloj del procesador y añade latencia al sistema.

En su lugar, este proyecto utiliza una arquitectura basada en eventos mediante **Interrupciones de Software** (conocidas en C++ como *Callbacks*).

### El Concepto de Interrupción y Callback

Una interrupción es un mecanismo que altera el flujo secuencial normal de un programa. En lugar de que el procesador tenga que comprobar activamente si ha ocurrido un evento, el hardware o un subsistema de bajo nivel "interrumpe" al procesador principal para notificarle que el evento ha sucedido.

En nuestro ESP32, la librería Bluepad32 se apoya en el sistema operativo en tiempo real (FreeRTOS) que corre en las entrañas del chip. La pesada tarea de mantener la conexión Bluetooth se ejecuta en segundo plano.

Durante la función `setup()`, nosotros registramos la dirección de memoria de nuestras funciones utilizando el operador `&`:

```cpp
BP32.setup(&onConnectedController, &onDisconnectedController);

```

Con esta instrucción, le estamos diciendo al subsistema Bluetooth: *"No me molestes mientras conduzco. Pero si en algún momento detectas que un mando se enlaza o se pierde, detén lo que esté haciendo el procesador y ejecuta inmediatamente estas funciones"*.

### Ejecución del Fail-Safe en Tiempo Real

Gracias a esta arquitectura, el código incluye la siguiente función de interrupción para gestionar la pérdida de señal:

```cpp
void onDisconnectedController(ControllerPtr ctl) {
  if (activeController == ctl) {
    activeController = nullptr;
    motorESC.write(ESC_NEUTRO);
  }
}

```

En el instante microscópico en que el stack Bluetooth del ESP32 deja de recibir los paquetes periódicos del mando (el protocolo *Keep-Alive*), se dispara esta interrupción de software.

La función `onDisconnectedController` se ejecuta de manera asíncrona. Inmediatamente borra el puntero que enlaza al mando (`nullptr`) y, lo que es más importante, fuerza la señal PWM del Variador Electrónico al valor `ESC_NEUTRO`.

Todo esto ocurre al margen del `loop()` principal. El resultado es un **Fail-Safe instantáneo**: el motor clava los frenos o corta la aceleración antes incluso de que el chasis pueda avanzar un par de centímetros descontrolado, garantizando la integridad de la transmisión mecánica y la seguridad del entorno.
