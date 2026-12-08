#include <Arduino.h>
#include <Adafruit_NeoPixel.h>
#include <WiFi.h>
#include <math.h>
#include <time.h>

// Ajustes de la instalación
constexpr char WIFI_SSID[] = "TU_WIFI";
constexpr char WIFI_PASSWORD[] = "TU_CLAVE";
#if defined(CONFIG_IDF_TARGET_ESP32C3)
constexpr int DATA_PIN = 7;  // ESP32-C3 SuperMini, pin marcado 7
#else
constexpr int DATA_PIN = 18; // ESP32 clásico. Verifica el pin en otras placas.
#endif
constexpr int LEDS_POR_TIRA = 40;
constexpr bool TIRA_2_INVERTIDA = true; // Cableado en U. false si ambas van en el mismo sentido.
constexpr uint32_t DURACION_DEMO_MS = 120000;
constexpr time_t INICIO_DEMO_UTC = 1773964800; // 20 de marzo de 2026 a las 00:00 UTC.
constexpr bool TIRA_RGBW = false;   // true para una SK6812 RGBW en orden GRBW
constexpr bool INVERTIR_SOL = false; // true si el amanecer debe empezar por el otro lado
constexpr float BRILLO_MAX = 0.18f; // Tope PWM por canal, entre 0 y 1.
constexpr double LATITUD = 43.0644;
constexpr double LONGITUD = -2.4898;
constexpr char ZONA_HORARIA[] = "CET-1CEST,M3.5.0/2,M10.5.0/3";

constexpr double RAD = 0.017453292519943295;
constexpr double ALTURA_ALBA = -6.0;
constexpr double ALTURA_HORIZONTE = -0.833;
constexpr time_t RELOJ_VALIDO_DESDE = 1704067200;
static_assert(BRILLO_MAX >= 0.0f && BRILLO_MAX <= 1.0f, "BRILLO_MAX debe estar entre 0 y 1");

Adafruit_NeoPixel leds(
    2 * LEDS_POR_TIRA, DATA_PIN,
    (TIRA_RGBW ? NEO_GRBW : NEO_GRB) + NEO_KHZ800);

struct Sol {
  double altura;
  double anguloHorario;
};

struct Color {
  float r;
  float g;
  float b;
  float w;
};

float limitar(float valor) {
  return fmaxf(0.0f, fminf(1.0f, valor));
}

float suavizar(float valor) {
  const float t = limitar(valor);
  return t * t * (3.0f - 2.0f * t);
}

Color mezclar(const Color &a, const Color &b, float t) {
  return {
      a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t,
      a.b + (b.b - a.b) * t, a.w + (b.w - a.w) * t};
}

// Aproximación NOAA en UTC. El horario de verano solo afecta a la hora mostrada.
Sol posicionSolar(const tm &utc) {
  const int anio = utc.tm_year + 1900;
  const bool bisiesto = anio % 4 == 0 && (anio % 100 != 0 || anio % 400 == 0);
  const double minutos = utc.tm_hour * 60.0 + utc.tm_min + utc.tm_sec / 60.0;
  const double gamma = 360.0 * RAD / (bisiesto ? 366 : 365)
      * (utc.tm_yday + (minutos - 720.0) / 1440.0);
  const double ecuacion = 229.18 * (
      0.000075 + 0.001868 * cos(gamma) - 0.032077 * sin(gamma)
      - 0.014615 * cos(2 * gamma) - 0.040849 * sin(2 * gamma));
  const double declinacion =
      0.006918 - 0.399912 * cos(gamma) + 0.070257 * sin(gamma)
      - 0.006758 * cos(2 * gamma) + 0.000907 * sin(2 * gamma)
      - 0.002697 * cos(3 * gamma) + 0.001480 * sin(3 * gamma);
  const double minutosSolares =
      fmod(minutos + ecuacion + 4.0 * LONGITUD + 1440.0, 1440.0);
  const double angulo = minutosSolares / 4.0 - 180.0;
  const double senoAltura = sin(LATITUD * RAD) * sin(declinacion)
      + cos(LATITUD * RAD) * cos(declinacion) * cos(angulo * RAD);
  return {asin(fmax(-1.0, fmin(1.0, senoAltura))) / RAD, angulo};
}

uint8_t canal(float valor, float intensidad) {
  return static_cast<uint8_t>(lroundf(255.0f * limitar(valor * intensidad)));
}

void pintarLed(int indice, const Color &color, float intensidad) {
  leds.setPixelColor(
      indice, canal(color.r, intensidad), canal(color.g, intensidad),
      canal(color.b, intensidad), canal(color.w, intensidad));
}

void pintarAcuario(const Sol &sol) {
  if (sol.altura <= ALTURA_ALBA) {
    leds.clear();
    return;
  }

  const Color azul = {0.32f, 0.43f, 0.84f, 0};
  const Color rosa = {1.0f, 0.40f, 0.25f, 0};
  const Color dorado = {1.0f, 0.66f, 0.33f, 0};
  const Color blancoCielo = TIRA_RGBW ? Color{0.04f, 0.09f, 0.17f, 0.84f}
                                     : Color{0.84f, 0.92f, 1.0f, 0};
  const Color blancoSolar = TIRA_RGBW ? Color{0.19f, 0.08f, 0.02f, 1.0f}
                                     : Color{1.0f, 0.95f, 0.84f, 0};

  const float alba = suavizar((sol.altura - ALTURA_ALBA) /
                              (ALTURA_HORIZONTE - ALTURA_ALBA));
  const float dia = suavizar((sol.altura - ALTURA_HORIZONTE) / 28.0);
  const float calidez = suavizar((sol.altura - ALTURA_HORIZONTE) / 8.0);
  const float posicion = limitar(0.5f + sol.anguloHorario / 160.0f);
  const Color cielo = mezclar(azul, blancoCielo, dia);
  const Color luzSolar = mezclar(mezclar(rosa, dorado, calidez), blancoSolar, dia);
  const float brilloCielo = 0.08f * alba + 0.52f * dia;
  const float brilloSolar = 0.46f * alba + 0.54f * dia;

  for (int i = 0; i < LEDS_POR_TIRA; ++i) {
    const float x = static_cast<float>(i) / (LEDS_POR_TIRA - 1);
    const float distancia = x - posicion;
    const float foco = expf(-(16.0f - 10.0f * dia) * distancia * distancia);

    // Ambas filas comparten el mismo eje físico. La segunda recibe más luz ambiental.
    const int columna = INVERTIR_SOL ? LEDS_POR_TIRA - 1 - i : i;
    const int segunda = TIRA_2_INVERTIDA ? LEDS_POR_TIRA - 1 - columna : columna;
    pintarLed(columna, mezclar(cielo, luzSolar, foco),
              BRILLO_MAX * (brilloCielo + (brilloSolar - brilloCielo) * foco));
    pintarLed(LEDS_POR_TIRA + segunda, mezclar(cielo, luzSolar, 0.55f * foco),
              BRILLO_MAX * (0.85f * brilloCielo + 0.22f * brilloSolar * foco));
  }
}

void setup() {
  Serial.begin(115200);
  leds.begin();
  leds.clear();
  leds.show();

  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  configTzTime(ZONA_HORARIA, "es.pool.ntp.org", "pool.ntp.org");
  Serial.println("Pulsa d y Enviar para ver un dia completo en dos minutos.");
}

void loop() {
  static bool demo = false;
  static uint32_t inicioDemo = 0;
  static uint32_t ultimaPintada = 0;
  static uint32_t ultimoAviso = 0;
  const uint32_t instante = millis();

  while (Serial.available() > 0) {
    const int comando = Serial.read();
    if (comando == 'd' || comando == 'D') {
      demo = true;
      inicioDemo = instante;
    }
  }

  const uint32_t transcurrido = instante - inicioDemo;
  if (demo && transcurrido >= DURACION_DEMO_MS) {
    demo = false;
    Serial.println("Demo terminada. Vuelta al reloj solar.");
  }

  const uint32_t intervalo = demo ? 40 : 1000;
  if (instante - ultimaPintada < intervalo) {
    delay(5);
    return;
  }
  ultimaPintada = instante;

  const time_t ahora = demo
      ? INICIO_DEMO_UTC + (static_cast<uint64_t>(transcurrido) * 86400 / DURACION_DEMO_MS)
      : time(nullptr);
  if (!demo && ahora < RELOJ_VALIDO_DESDE) {
    leds.clear();
    leds.show();
    if (instante - ultimoAviso >= 5000) {
      ultimoAviso = instante;
      Serial.println("Esperando hora NTP. Revisa el Wi-Fi o prueba la demo con d.");
    }
    return;
  }

  tm utc{};
  gmtime_r(&ahora, &utc);
  const Sol sol = posicionSolar(utc);
  pintarAcuario(sol);
  leds.show();

  if (!demo && instante - ultimoAviso >= 60000) {
    ultimoAviso = instante;
    tm local{};
    localtime_r(&ahora, &local);
    char texto[32];
    strftime(texto, sizeof(texto), "%d/%m/%Y %H:%M:%S", &local);
    Serial.printf("%s | altura solar %.1f grados\n", texto, sol.altura);
  }
}
