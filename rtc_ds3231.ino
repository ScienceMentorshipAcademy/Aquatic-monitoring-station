
// --- BIBLIOTECAS ---
#include <Wire.h>
#include "RTClib.h"

// --- OBJETOS E VARIÁVEIS EXPORTADAS ---

// Cria o objeto para o RTC
RTC_DS3231 rtc;

// Variáveis que serão "exportadas" para o sketch principal.
// O valor inicial é apenas um placeholder.
String rtcData = "00/00/0000";
String rtcHorario = "00:00:00";
float rtcTemperatura = 0.0;

// --- FUNÇÕES ---

/**
 * @brief Inicializa o módulo RTC.
 * Deve ser chamada dentro da função setup() principal.
 */
void setupRtc() {
  if (!rtc.begin()) {
    addLog("ERR: Modulo RTC DS3231 nao encontrado!");
    return;
  }
  
  addLog("INFO: Modulo RTC DS3231 iniciado.");

  // A linha abaixo ajusta o RTC para a data e hora em que o código foi compilado.
  // IMPORTANTE: Após carregar o código pela PRIMEIRA VEZ, comente a linha abaixo
  // e carregue o código novamente. Isso evita que o horário seja resetado a cada
  // reinicialização do ESP32.
  rtc.adjust(DateTime(F(__DATE__), F(__TIME__)));
}

/**
 * @brief Atualiza as variáveis globais com a data, hora e temperatura atuais do RTC.
 * Deve ser chamada repetidamente no loop() principal.
 */
void updateRtc() {
  if (rtc.lostPower()) {
    addLog("WARN: RTC perdeu energia. O horario pode estar incorreto.");
    // Opcional: tentar reajustar o horário aqui se necessário.
  }
  
  // Lê a data e hora atuais do módulo
  DateTime now = rtc.now();

  // Formata a data (DD/MM/YYYY)
  char dataBuffer[11];
  snprintf(dataBuffer, sizeof(dataBuffer), "%02d/%02d/%04d", now.day(), now.month(), now.year());
  rtcData = String(dataBuffer);

  // Formata o horário (HH:MM:SS)
  char horarioBuffer[9];
  snprintf(horarioBuffer, sizeof(horarioBuffer), "%02d:%02d:%02d", now.hour(), now.minute(), now.second());
  rtcHorario = String(horarioBuffer);

  // Lê a temperatura interna do chip DS3231
  rtcTemperatura = rtc.getTemperature();
}