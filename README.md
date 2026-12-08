# AcuarioSolar

Iluminación de acuario controlada por un ESP32. El firmware calcula la posición
solar aproximada para la ubicación configurada y reproduce el ciclo de luz
diurna sobre dos tiras direccionables.

## Requisitos

- Visual Studio Code con la extensión PlatformIO IDE, o PlatformIO Core.
- ESP32 clásico o ESP32-C3.
- Dos tramos de 40 LED direccionables RGB (`NEO_GRB`) o RGBW (`NEO_GRBW`).
- Conexión Wi-Fi para sincronizar la hora mediante NTP.

## Configuración

Antes de compilar, revisa los ajustes al principio de
[`src/main.cpp`](src/main.cpp):

- `WIFI_SSID` y `WIFI_PASSWORD`.
- Coordenadas y zona horaria.
- Número de LED por tira y tipo RGB/RGBW.
- Orientación física de la segunda tira y brillo máximo.

Los pines de datos predeterminados son GPIO 18 para ESP32 clásico y GPIO 7 para
ESP32-C3.

## Compilar y cargar

Para un ESP32 clásico:

```console
pio run -e esp32dev -t upload
```

Para un ESP32-C3:

```console
pio run -e esp32c3 -t upload
```

Abre el monitor serie a 115200 baudios:

```console
pio device monitor
```

## Modo demo

Escribe `d` en el monitor serie para comprimir un día solar completo en dos
minutos. Al terminar, el dispositivo vuelve a usar la hora sincronizada por NTP.
