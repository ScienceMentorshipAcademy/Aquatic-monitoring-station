//V.10
// --- BIBLIOTECAS ---
#include <WiFi.h>
#include <ESPAsyncWebServer.h>
#include <ArduinoJson.h>
#include <SPI.h>
#include <SdFat.h>
#include <OneWire.h>             // <--- ADICIONE ESTA LINHA
#include <DallasTemperature.h>  // <--- ADICIONE ESTA LINHA
// NÃO incluir Wire.h e RTClib.h aqui - elas estão no rtc_ds3231.ino
#include "chart_js.h"
// --- CONFIGURAÇÕES GERAIS ---

// --- Defina o intervalo de atualização do DASHBOARD e leitura dos sensores ---
#define ATUALIZACAO_DASHBOARD_SEGUNDOS  2
#define ATUALIZACAO_DASHBOARD_MINUTOS   0 // Defina um valor > 0 para usar minutos

// --- Defina o intervalo de gravação de dados no SD Card ---
#define INTERVALO_GRAVACAO_SEGUNDOS 10
#define INTERVALO_GRAVACAO_MINUTOS  0  // Defina um valor > 0 para usar minutos
#define INTERVALO_GRAVACAO_HORAS    0  // Defina um valor > 0 para usar horas

// Lógica para determinar o intervalo de leitura final em milissegundos
#if ATUALIZACAO_DASHBOARD_MINUTOS > 0
  const unsigned long INTERVALO_LEITURA_MS = ATUALIZACAO_DASHBOARD_MINUTOS * 60 * 1000UL;
#else
  const unsigned long INTERVALO_LEITURA_MS = ATUALIZACAO_DASHBOARD_SEGUNDOS * 1000UL;
#endif

// Lógica para determinar o intervalo de gravação final em milissegundos
#if INTERVALO_GRAVACAO_HORAS > 0
  const unsigned long INTERVALO_GRAVACAO_MS = INTERVALO_GRAVACAO_HORAS * 3600 * 1000UL;
#elif INTERVALO_GRAVACAO_MINUTOS > 0
  const unsigned long INTERVALO_GRAVACAO_MS = INTERVALO_GRAVACAO_MINUTOS * 60 * 1000UL;
#else
  const unsigned long INTERVALO_GRAVACAO_MS = INTERVALO_GRAVACAO_SEGUNDOS * 1000UL;
#endif

#define TAMANHO_FILA_SD    10
#define STACK_TAREFA_SD    4096
#define TAMANHO_BUFFER_DOWNLOAD    1024
#define TAMANHO_LINHA_LOG    256  // Aumentado para acomodar timestamp do RTC

// --- CONFIGURAÇÕES DE REDE E HARDWARE ---
const char* ssid = "Estacao_Agua_Teresina";
const char* password = "p&d#2025";
const int pinoSCK = 14, pinoMISO = 32, pinoMOSI = 13, pinoCS = 27;
const char* logFileName = "/dados_estacao.csv";

// --- OBJETOS GLOBAIS DO SISTEMA ---
AsyncWebServer server(80);
SPIClass spi = SPIClass(HSPI);
SdFat sd;
bool sdCardOk = false; // Status geral e único para o SD Card
enum RecordingState { STOPPED = 0, RECORDING = 1, PAUSED = 2 };
volatile RecordingState currentRecState = STOPPED;

// --- VARIÁVEIS DO RTC (DECLARADAS EXTERNAMENTE - estão no rtc_ds3231.ino) ---
// NÃO redeclarar aqui! Elas já existem no rtc_ds3231.ino
extern String rtcData;
extern String rtcHorario;
extern float rtcTemperatura;

// --- DECLARAÇÃO EXTERNA DAS VARIÁVEIS DOS SENSORES ---
extern float temperatura;
extern float ph;
extern float turbidez;
extern float tds;

// --- Histórico para gráficos ---
const int numReadings = 10;
float tempHistory[numReadings], phHistory[numReadings], turbidezHistory[numReadings], tdsHistory[numReadings];
int readingIndex = 0;
unsigned long previousDataGenMillis = 0;
unsigned long previousRecMillis = 0;

// --- SISTEMA DE LOG E TAREFAS ---
const int DEBUG_LOG_COUNT = 10;
String debugLogs[DEBUG_LOG_COUNT];
int debugLogIndex = 0;
struct LogData { char line[TAMANHO_LINHA_LOG]; };
QueueHandle_t sdQueue;
SemaphoreHandle_t sdMutex;

// --- Protótipos das Funções ---
void updateTemperature();
void updatePh();
void updateTurbidity();
void updateTds();
// Funções do RTC estão declaradas no rtc_ds3231.ino
void setupRtc();
void updateRtc();
void addLog(String message);
void getSensorReadings();
void sdWriteTask(void *pvParameters);
void handleRoot(AsyncWebServerRequest *request);
void handleLogs(AsyncWebServerRequest *request);
void handleData(AsyncWebServerRequest *request);
void handleDownload(AsyncWebServerRequest *request);
void handleListFiles(AsyncWebServerRequest *request);
void handleDeleteAll(AsyncWebServerRequest *request);
void setupRoutes();

// --- PÁGINA WEB (HTML/CSS/JS ATUALIZADA COM RTC) ---
const char index_html[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="pt-br">
<head>
    <meta charset="UTF-8"><meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>Dashboard - Estação de Monitoramento</title>
    <style>
    body { font-family: 'Segoe UI', Tahoma, Geneva, Verdana, sans-serif; background-color: #f0f2f5; color: #333; margin: 0; padding: 20px; }
    .header { text-align: center; margin-bottom: 20px; }
    .header h1 { margin: 0; color: #1a237e; }
    .header h2 { margin: 0; color: #555; font-weight: normal; }
    .rtc-info { text-align: center; margin-bottom: 15px; padding: 10px; background-color: #e3f2fd; border-radius: 8px; }
    .rtc-info p { margin: 2px 0; font-size: 0.9em; }
    .container, .card { background-color: #ffff; border: 1px solid #ddd; border-radius: 12px; padding: 20px; margin-bottom: 20px; box-shadow: 0 4px 12px rgba(0,0,0,0.08); }
    .container h2 { text-align: center; }
    .grid-container { display: grid; grid-template-columns: repeat(auto-fit, minmax(300px, 1fr)); gap: 20px; }
    .card { text-align: center; }
    .card .value { font-size: 2.8em; font-weight: 600; color: #1a237e; margin: 10px 0; }
    .chart-container { position: relative; width: 100%; height: 150px; margin-top: 20px; }
    .button-group { display: flex; flex-wrap: wrap; gap: 10px; justify-content: center; }
    .btn { background-color: #3949ab; color: white; border: 3px solid transparent; padding: 10px 15px; border-radius: 8px; cursor: pointer; text-decoration: none; font-size: 1em; transition: background-color 0.2s, border-color 0.2s; }
    .btn:hover { opacity: 0.85; }
    .btn-start { background-color: #98FB98; border-color: #98FB98; color: #333; }
    .btn-pause { background-color: #FFFFE0; border-color: #FFFFE0; color: #333; }
    .btn-stop { background-color: #F08080; border-color: #F08080; color: #333; }
    .btn-delete { background-color: #C62828; border-color: #C62828; color: white; }
    .btn-delete:hover { background-color: #8E0000; }
    .btn-active { border: 3px solid #000080; box-shadow: 0 0 10px rgba(0, 0, 128, 0.7); }
    #sd-status-container { margin-bottom: 20px; text-align: center; }
    #sd-status-container p { margin: 4px 0; font-size: 0.9em; }
    .status-ok { color: #28a745; font-weight: bold; }
    .status-fail { color: #dc3545; font-weight: bold; }
    #debug-log { background-color: #f9f9f9; border: 1px solid #ddd; padding: 10px; height: 200px; overflow-y: scroll; font-size: 0.9em; white-space: pre; font-family: monospace; }
    .log-info { color: #00529B; } .log-warn { color: #9F6000; } .log-error { color: #D8000C; }
    .file-list { max-height: 150px; overflow-y: auto; margin-top: 15px; }
    </style>
</head>
<body>
    <div class="header"><h1>Estação de Monitoramento</h1><h2>Dashboard</h2></div>

    <!-- Informações do RTC -->
    <div class="rtc-info">
        <p><strong>Data:</strong> <span id="rtc-data">--/--/----</span> | <strong>Hora:</strong> <span id="rtc-hora">--:--:--</span></p>
        <p><strong>Temperatura do Sistema:</strong> <span id="rtc-temp">--</span>°C</p>
    </div>

    <div class="grid-container">
    <div class="card">
    <h2>Temperatura</h2>
    <p class="value"><span id="temp-value">--</span> &deg;C</p>
    <div class="chart-container"><canvas id="chartTemp"></canvas></div>
    </div>
    <div class="card">
    <h2>pH</h2>
    <p class="value"><span id="ph-value">--</span></p>
    <div class="chart-container"><canvas id="chartPh"></canvas></div>
    </div>
    <div class="card">
    <h2>Turbidez</h2>
    <p class="value"><span id="turb-value">--</span> NTU</p>
    <div class="chart-container"><canvas id="chartTurbidez"></canvas></div>
    </div>
    <div class="card">
    <h2>TDS</h2>
    <p class="value"><span id="tds-value">--</span> ppm</p>
    <div class="chart-container"><canvas id="chartTds"></canvas></div>
    </div>
    </div>
    <div class="container">
    <h2>Registros de dados</h2>
    <div id="sd-status-container">
    <p id="sd-module-status"></p>
    <p id="sd-card-status"></p>
    </div>
    <div class="button-group">
    <button class="btn btn-start" onclick="controlRecording('start')">Iniciar Gravação</button>
    <button class="btn btn-pause" onclick="controlRecording('pause')">Pausar Gravação</button>
    <button class="btn btn-stop" onclick="controlRecording('stop')">Parar Gravação</button>
    <a href="/download" class="btn" download="dados_estacao.csv">Baixar Dados</a>
    </div>
    </div>
    <div class="container">
    <h2>Gerenciamento de Arquivos</h2>
    <div class="button-group">
    <button id="btn-list-files" class="btn">Listar Arquivos</button>
    <button id="btn-delete-all" class="btn btn-delete">Apagar Tudo</button>
    </div>
    <div id="file-list" class="file-list"></div>
    </div>
    <div class="container">
    <h2>Histórico de Eventos do ESP32</h2>
    <div id="debug-log">Aguardando logs...</div>
    </div>
    <script>
    let chartTemp, chartPh, chartTurbidez, chartTds;
    let chartJsLoaded = false;
    let tempHistory = Array(10).fill(null);
    let phHistory = Array(10).fill(null);
    let turbidezHistory = Array(10).fill(null);
    let tdsHistory = Array(10).fill(null);

    function updateStatus(data) {
    const sdModuleStatus = document.getElementById('sd-module-status');
    const sdCardStatus = document.getElementById('sd-card-status');
    if (data.sdCardOk) {
    sdModuleStatus.textContent = 'Módulo SD Card: Iniciado com sucesso';
    sdModuleStatus.className = 'status-ok';
    sdCardStatus.textContent = 'Cartão SD: Inserido e pronto';
    sdCardStatus.className = 'status-ok';
    } else {
    sdModuleStatus.textContent = 'Módulo SD Card: Falhou na inicialização';
    sdModuleStatus.className = 'status-fail';
    sdCardStatus.textContent = 'Cartão SD: Não identificado ou ausente';
    sdCardStatus.className = 'status-fail';
    }

    // Atualizar informações do RTC
    document.getElementById('rtc-data').textContent = data.rtcData || '--/--/----';
    document.getElementById('rtc-hora').textContent = data.rtcHorario || '--:--:--';
    document.getElementById('rtc-temp').textContent = data.rtcTemperatura ? data.rtcTemperatura.toFixed(1) : '--';
    }

    function updateButtonState(state) {
    const startBtn = document.querySelector('.btn-start');
    const pauseBtn = document.querySelector('.btn-pause');
    const stopBtn = document.querySelector('.btn-stop');

    startBtn.classList.remove('btn-active');
    pauseBtn.classList.remove('btn-active');
    stopBtn.classList.remove('btn-active');

    if (state === 1) { // RECORDING
    startBtn.classList.add('btn-active');
    } else if (state === 2) { // PAUSED
    pauseBtn.classList.add('btn-active');
    } else { // STOPPED (state === 0)
    stopBtn.classList.add('btn-active');
    }
    }

    async function updateData() {
    try {
    const response = await fetch('/data?t=' + Date.now());
    const data = await response.json();
    document.getElementById('temp-value').innerText = data.temperatura.toFixed(2);
    document.getElementById('ph-value').innerText = data.ph.toFixed(2);
    document.getElementById('turb-value').innerText = data.turbidez.toFixed(2);
    document.getElementById('tds-value').innerText = data.tds.toFixed(2);

    updateStatus(data);
    updateButtonState(data.recState);

    if (chartJsLoaded) {
    updateCharts(data);
    }
    } catch (error) {
    console.error('[JS] Falha ao buscar /data:', error);
    }
    }

    async function updateLogs() {
    try {
    const response = await fetch('/logs?t=' + Date.now());
    const data = await response.json();
    const logDiv = document.getElementById('debug-log');
    logDiv.innerHTML = data.logs.map(log => {
    let className = 'log-info';
    if (log.startsWith('WARN')) className = 'log-warn';
    if (log.startsWith('ERR')) className = 'log-error';
    return `<span class="${className}">${log}</span>`;
    }).join('<br>');
    logDiv.scrollTop = logDiv.scrollHeight;
    } catch (error) {
    console.error('[JS] Falha ao buscar /logs:', error);
    }
    }

    function controlRecording(action) {
    fetch('/' + action + '-rec', { method: 'POST' });
    }

    document.getElementById('btn-list-files').addEventListener('click', async () => {
    try {
    const res = await fetch('/list-files');
    const data = await res.json();
    const fileListDiv = document.getElementById('file-list');
    if (data.error) {
    fileListDiv.innerHTML = `<p style="color: red;">${data.error}</p>`;
    } else if (data.files && data.files.length > 0) {
    fileListDiv.innerHTML = '<ul>' + data.files.map(f => `<li>${f}</li>`).join('') + '</ul>';
    } else {
    fileListDiv.innerHTML = '<p>Nenhum arquivo encontrado.</p>';
    }
    } catch (e) {
    document.getElementById('file-list').innerHTML = '<p style="color: red;">Erro ao comunicar com o servidor.</p>';
    }
    });

    document.getElementById('btn-delete-all').addEventListener('click', () => {
    if (!confirm('Tem certeza que deseja apagar TODOS os arquivos do SD Card?')) return;
    fetch('/delete-all', { method: 'POST' })
    .then(res => res.json())
    .then(data => {
    alert(data.message || data.error);
    document.getElementById('btn-list-files').click();
    })
    .catch(e => alert('Erro ao apagar arquivos.'));
    });

    function createChart(ctx, label, data, borderColor, bgColor) {
    return new Chart(ctx, {
    type: 'line',
    data: {
    labels: Array.from({length: 10}, (_, i) => i + 1),
    datasets: [{
    label: label,
    data: data,
    borderColor: borderColor,
    backgroundColor: bgColor,
    fill: true,
    tension: 0.4
    }]
    },
    options: {
    responsive: true,
    maintainAspectRatio: false,
    plugins: { legend: { display: false } },
    scales: { y: { beginAtZero: false } }
    }
    });
    }

    function initCharts() {
    const ctxTemp = document.getElementById('chartTemp').getContext('2d');
    chartTemp = createChart(ctxTemp, 'Temperatura (°C)', tempHistory, 'red', 'rgba(255, 99, 132, 0.2)');

    const ctxPh = document.getElementById('chartPh').getContext('2d');
    chartPh = createChart(ctxPh, 'pH', phHistory, 'blue', 'rgba(54, 162, 235, 0.2)');

    const ctxTurb = document.getElementById('chartTurbidez').getContext('2d');
    chartTurbidez = createChart(ctxTurb, 'Turbidez (NTU)', turbidezHistory, 'purple', 'rgba(153, 102, 255, 0.2)');

    const ctxTds = document.getElementById('chartTds').getContext('2d');
    chartTds = createChart(ctxTds, 'TDS (ppm)', tdsHistory, 'green', 'rgba(75, 192, 192, 0.2)');

    chartJsLoaded = true;
    }

    function updateCharts(data) {
    tempHistory.shift(); tempHistory.push(data.temperatura);
    phHistory.shift(); phHistory.push(data.ph);
    turbidezHistory.shift(); turbidezHistory.push(data.turbidez);
    tdsHistory.shift(); tdsHistory.push(data.tds);

    if (chartTemp) { chartTemp.data.datasets[0].data = [...tempHistory]; chartTemp.update('none'); }
    if (chartPh) { chartPh.data.datasets[0].data = [...phHistory]; chartPh.update('none'); }
    if (chartTurbidez) { chartTurbidez.data.datasets[0].data = [...turbidezHistory]; chartTurbidez.update('none'); }
    if (chartTds) { chartTds.data.datasets[0].data = [...tdsHistory]; chartTds.update('none'); }
    }

    function loadChartJs() {
    const script = document.createElement('script');
    script.src = 'https://cdn.jsdelivr.net/npm/chart.js';
    script.onload = initCharts;
    script.onerror = () => { console.error('[DEBUG] Falha ao carregar Chart.js.'); };
    document.head.appendChild(script);
    }

    window.onload = () => {
    setInterval(updateData, 2000);
    setInterval(updateLogs, 2500);
    updateData();
    updateLogs();
    loadChartJs();
    };
    </script>
</body>
</html>
)rawliteral";

// --- SETUP ---
void setup() {
  Serial.begin(115200);
  delay(1000);
  addLog("\n--- INICIANDO ESTAÇÃO (v2.4_RTC_Fixed) ---");

  // Inicializar RTC primeiro (função está no rtc_ds3231.ino)
  setupRtc();

  sdMutex = xSemaphoreCreateMutex();
  sdQueue = xQueueCreate(TAMANHO_FILA_SD, sizeof(LogData));

  // --- LÓGICA DE INICIALIZAÇÃO DO SD CARD ---
  spi.begin(pinoSCK, pinoMISO, pinoMOSI, pinoCS);

  if (!sd.begin(SdSpiConfig(pinoCS, DEDICATED_SPI, SD_SCK_MHZ(4), &spi))) {
    sdCardOk = false;
    addLog("ERR: Falha ao iniciar SD Card!");
  } else {
    sdCardOk = true;
    addLog("INFO: SD Card iniciado com sucesso.");

    // Criar cabeçalho do arquivo se necessário
    if (xSemaphoreTake(sdMutex, portMAX_DELAY) == pdTRUE) {
      FsFile file = sd.open(logFileName, O_READ);
      if (!file || file.size() == 0) {
        if (file) file.close();
        file = sd.open(logFileName, O_WRITE | O_CREAT);
        if (file) {
          file.println("Data,Hora,Temperatura_C,pH,Turbidez_NTU,TDS_ppm");
          file.close();
          addLog("INFO: Cabeçalho do log criado com RTC.");
        }
      } else {
        file.close();
      }
      xSemaphoreGive(sdMutex);
    }
  }

  WiFi.softAP(ssid, password);
  WiFi.setSleep(false);
  addLog("INFO: IP do Servidor: " + WiFi.softAPIP().toString());

  setupRoutes();
  server.begin();
  addLog("INFO: Servidor Web (Async) pronto.");

  getSensorReadings();

  xTaskCreatePinnedToCore(sdWriteTask, "SDWriterTask", STACK_TAREFA_SD, NULL, 1, NULL, 0);
}

// --- LOOP PRINCIPAL ---
void loop() {
  unsigned long currentMillis = millis();

  // Atualizar RTC (função está no rtc_ds3231.ino)
  updateRtc();

  if (currentMillis - previousDataGenMillis >= INTERVALO_LEITURA_MS) {
    previousDataGenMillis = currentMillis;
    getSensorReadings();
  }

  if (currentRecState == RECORDING && sdCardOk) {
    if (currentMillis - previousRecMillis >= INTERVALO_GRAVACAO_MS) {
      previousRecMillis = currentMillis;
      LogData dataToSend;

      // Usar timestamp do RTC em vez de millis()
      snprintf(dataToSend.line, TAMANHO_LINHA_LOG, "%s,%s,%.2f,%.2f,%.2f,%.2f\n",  
         rtcData.c_str(), rtcHorario.c_str(), temperatura, ph, turbidez, tds);

      if (xQueueSend(sdQueue, &dataToSend, 0) != pdTRUE) {
        addLog("WARN: Fila de gravação cheia! Dado descartado.");
      } else {
        addLog("[LOOP] Dado enfileirado para gravação com RTC.");
      }
    }
  }
}

// --- FUNÇÕES DO SISTEMA ---
void addLog(String message) {
  Serial.println(message);
  debugLogs[debugLogIndex] = message;
  debugLogIndex = (debugLogIndex + 1) % DEBUG_LOG_COUNT;
}

void getSensorReadings() {
  updateTemperature();
  updatePh();
  updateTurbidity();
  updateTds();

  tempHistory[readingIndex] = temperatura;
  phHistory[readingIndex] = ph;
  turbidezHistory[readingIndex] = turbidez;
  tdsHistory[readingIndex] = tds;
  readingIndex = (readingIndex + 1) % numReadings;
}

void sdWriteTask(void *pvParameters) {
  LogData dataToLog;
  FsFile logFile;

  for (;;) {
    if (xQueueReceive(sdQueue, &dataToLog, portMAX_DELAY) == pdTRUE) {
      if (xSemaphoreTake(sdMutex, portMAX_DELAY) == pdTRUE) {
        if (sdCardOk) {
          if (logFile.open(logFileName, O_WRITE | O_CREAT | O_APPEND)) {
            logFile.print(dataToLog.line);
            logFile.close();
          } else {
            addLog("ERR: [TASK] Falha ao abrir arquivo!");
            currentRecState = PAUSED;
          }
        }
        xSemaphoreGive(sdMutex);
      }
    }
  }
}

// --- FUNÇÕES DOS HANDLERS DO SERVIDOR ---
void setupRoutes() {
    server.on("/", HTTP_GET, handleRoot);
    server.on("/logs", HTTP_GET, handleLogs);
    server.on("/data", HTTP_GET, handleData);
    server.on("/start-rec", HTTP_POST, [](AsyncWebServerRequest *request){
        if(sdCardOk) currentRecState = RECORDING;
        addLog("INFO: [HTTP] Gravação iniciada.");
        request->send(200);
    });
    server.on("/pause-rec", HTTP_POST, [](AsyncWebServerRequest *request){
        if(sdCardOk) currentRecState = PAUSED;
        addLog("INFO: [HTTP] Gravação pausada.");
        request->send(200);
    });
    server.on("/stop-rec", HTTP_POST, [](AsyncWebServerRequest *request){
        if(sdCardOk) currentRecState = STOPPED;
        addLog("INFO: [HTTP] Gravação parada.");
        request->send(200);
    });
    server.on("/download", HTTP_GET, handleDownload);
    server.on("/list-files", HTTP_GET, handleListFiles);
    server.on("/delete-all", HTTP_POST, handleDeleteAll);
}

void handleRoot(AsyncWebServerRequest *request) {
    request->send_P(200, "text/html", index_html);
}

void handleLogs(AsyncWebServerRequest *request) {
    String json = "{\"logs\":[";
    for(int i = 0; i < DEBUG_LOG_COUNT; i++) {
        int currentIndex = (debugLogIndex + i) % DEBUG_LOG_COUNT;
        if (debugLogs[currentIndex] != "") {
            json += "\"" + debugLogs[currentIndex] + "\"";
            if (i < DEBUG_LOG_COUNT - 1 && debugLogs[(currentIndex + 1) % DEBUG_LOG_COUNT] != "") json += ",";
        }
    }
    json += "]}";
    request->send(200, "application/json", json);
}

void handleData(AsyncWebServerRequest *request) {
    StaticJsonDocument<1024> doc;
    doc["temperatura"] = temperatura;
    doc["ph"] = ph;
    doc["turbidez"] = turbidez;
    doc["tds"] = tds;
    doc["sdCardOk"] = sdCardOk;
    doc["recState"] = (int)currentRecState;

    // Adicionar dados do RTC
    doc["rtcData"] = rtcData;
    doc["rtcHorario"] = rtcHorario;
    doc["rtcTemperatura"] = rtcTemperatura;

    String output;
    serializeJson(doc, output);
    request->send(200, "application/json", output);
}

void handleDownload(AsyncWebServerRequest *request) {
    if(!sdCardOk) return request->send(503, "text/plain", "SD Card nao esta pronto.");

    if (xSemaphoreTake(sdMutex, portMAX_DELAY) == pdTRUE) {
        FsFile file = sd.open(logFileName, O_RDONLY);
        if (!file) {
            xSemaphoreGive(sdMutex);
            return request->send(404, "text/plain", "Arquivo nao encontrado");
        }

        AsyncResponseStream *response = request->beginResponseStream("text/csv", file.size());
        response->addHeader("Content-Disposition", "attachment; filename=dados_estacao.csv");
        uint8_t buffer[TAMANHO_BUFFER_DOWNLOAD];

        while (file.available()) {
            size_t bytesLidos = file.read(buffer, sizeof(buffer));
            response->write(buffer, bytesLidos);
        }
        file.close();
        request->send(response);
        xSemaphoreGive(sdMutex);
    } else {
        request->send(503, "text/plain", "Servico ocupado, tente novamente");
    }
}

void handleListFiles(AsyncWebServerRequest *request) {
    if(!sdCardOk) return request->send(503, "application/json", "{\"error\":\"SD Card nao esta pronto.\"}");

    if (xSemaphoreTake(sdMutex, portMAX_DELAY) == pdTRUE) {
        FsFile root = sd.open("/");
        if (!root) {
            xSemaphoreGive(sdMutex);
            request->send(500, "application/json", "{\"error\":\"Falha ao acessar o SD Card\"}");
            return;
        }

        root.rewindDirectory();
        String json = "{\"files\":[";
        bool first = true;
        FsFile file;
        char fileNameBuffer[100];

        while(file.openNext(&root, O_RDONLY)){
            if(!file.isDirectory()){
                file.getName(fileNameBuffer, sizeof(fileNameBuffer));
                if(!first){ json += ","; }
                json += "\"" + String(fileNameBuffer) + "\"";
                first = false;
            }
            file.close();
        }
        root.close();
        json += "]}";
        request->send(200, "application/json", json);
        xSemaphoreGive(sdMutex);
    } else {
        request->send(503, "application/json", "{\"error\":\"SD Card ocupado\"}");
    }
}

void handleDeleteAll(AsyncWebServerRequest *request) {
    if(!sdCardOk) return request->send(503, "application/json", "{\"message\":\"SD Card nao esta pronto.\"}");

    if (xSemaphoreTake(sdMutex, portMAX_DELAY) == pdTRUE) {
        FsFile root = sd.open("/");
        FsFile file;
        char fileNameBuffer[100];

        while (file.openNext(&root, O_RDONLY)) {
            if (!file.isDirectory()) {
                file.getName(fileNameBuffer, sizeof(fileNameBuffer));
                sd.remove(fileNameBuffer);
            }
            file.close();
        }
        root.close();

        addLog("INFO: Todos os arquivos foram apagados.");
        request->send(200, "application/json", "{\"message\":\"Todos os arquivos foram apagados.\"}");
        xSemaphoreGive(sdMutex);
    } else {
        request->send(503, "application/json", "{\"message\":\"SD Card ocupado\"}");
    }
}