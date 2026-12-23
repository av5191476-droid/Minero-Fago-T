# Software de la sonda minera Fago T

Programa de vuelo, simulador en lazo cerrado y estación de tierra. El programa de vuelo está en C99, sin memoria dinámica ni bibliotecas externas. La estación usa solo Python 3 estándar.

## Empezar

```
make                 # compila con avisos tratados como errores
./sonda              # misión nominal: baja, agarra, perfora seis pozos y llena la bodega
make prueba          # unitarias, 16 escenarios con fallas y ensayo tierra-sonda-tierra
make monte           # 200 misiones con roca y distancia al azar
make memoria         # la campaña con detectores de errores de memoria
python3 pruebas/mutantes.py   # siembra 14 errores y comprueba que se detectan
```

## Mandar órdenes y leer telemetría

```
python3 tierra/estacion.py orden --salida o.bin 1010 param meta_kg 120 , 1020 arma , 1025 modo descenso
./sonda --ordenes o.bin --tm t.bin --csv verdad.csv
python3 tierra/estacion.py lee t.bin --csv estado.csv
```

El reloj de misión empieza en 1000 s. Toda orden que mueve la sonda necesita `arma` en los 60 s anteriores. Ir a modo seguro no la necesita.

## Qué hay en cada carpeta

| Archivo | Función |
|---|---|
| `vuelo/inc/hal.h` | Única frontera con el hardware |
| `vuelo/src/nucleo.c` | Ciclo de 10 Hz, arranque y recuperación tras reinicio |
| `vuelo/src/mision.c` | Modos: crucero, descenso, agarre, perforación, salto, aborto, seguro, completa |
| `vuelo/src/navegacion.c` | Actitud, frenado y desvío lateral |
| `vuelo/src/broca.c` | Avance limitado por el agarre, atascos, deslizamiento |
| `vuelo/src/sensores.c` | Voto de tres altímetros y resumen de los pies |
| `vuelo/src/energia.c`, `termico.c` | Batería, cargas, termostatos con ramal de reserva |
| `vuelo/src/ordenes.c`, `cripto.c` | Tramas TC, firma HMAC-SHA-256, contador contra repeticiones |
| `vuelo/src/telemetria.c` | Paquetes CCSDS en tramas TM de 256 bytes |
| `sim/` | Modelo de la sonda y del asteroide, y escenarios |
| `tierra/estacion.py` | Órdenes y telemetría |

## Interfaz de radio

**Orden:** trama TC (5 bytes) > paquete espacial, APID 0x181 (6 bytes) > contador u32 > operación u8 > datos > firma de 16 bytes > CRC-16. La firma cubre desde la cabecera del paquete hasta los datos.

**Telemetría:** tramas TM de 256 bytes con CRC-16. APID 0x101 es el estado, cada 10 s. APID 0x102 son los eventos.

El identificador de nave 0x1F4 es un ejemplo: el real lo asigna CCSDS (SANA).

## Llevarlo a hardware

1. Implementar las nueve funciones de `hal.h` con los controladores reales.
2. Llamar a `fsw_inicia()` al arrancar y a `fsw_ciclo()` cada 100 ms desde una tarea de RTEMS u otro sistema de tiempo real.
3. Cargar la clave de órdenes en un almacén seguro. La clave de ensayo es pública.
4. Repetir la campaña con el computador de vuelo dentro del lazo.

## Lo que falta para volar

- Navegación óptica: aquí se recibe ya resuelta (posición, velocidad y actitud respecto al sitio).
- Crucero: guiado con el motor iónico y maniobras de trayectoria.
- Cifrado de las órdenes, CFDP para archivos, y repetición automática de tramas (COP-1). Hoy las órdenes van firmadas, no cifradas.
- Agarre y roca salen de un modelo sencillo. Falta calibrarlo con ensayos.
- Revisión independiente, análisis estático MISRA y cobertura exigidos por NPR 7150.2D para Clase B. **Este código no está calificado para vuelo.**
