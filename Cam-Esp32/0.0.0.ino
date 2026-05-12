/*
 * ESP32-CAM - Modo Punto de Acceso (Access Point)
 * Conéctate a la red WiFi creada por el ESP32-CAM y visualiza el video en:
 * http://192.168.4.1
 */

#include "esp_camera.h"
#include <WebServer.h>
#include <WiFi.h>

// ==================== SELECCIONA TU MODELO DE CÁMARA ====================
// Descomenta SOLO la línea que corresponde a tu placa

//#define CAMERA_MODEL_WROVER_KIT
//#define CAMERA_MODEL_ESP_EYE
//#define CAMERA_MODEL_ESP32S3_EYE
//#define CAMERA_MODEL_M5STACK_PSRAM
//#define CAMERA_MODEL_M5STACK_V2_PSRAM
//#define CAMERA_MODEL_M5STACK_WIDE
//#define CAMERA_MODEL_M5STACK_ESP32CAM
//#define CAMERA_MODEL_M5STACK_UNITCAM
#define CAMERA_MODEL_AI_THINKER   // <--- La más común (AI-Thinker)
// ========================================================================

// ==================== CONFIGURACIÓN DEL PUNTO DE ACCESO ====================
const char* ap_ssid = "ESP32-CAM-Live";     // Nombre de tu red WiFi
const char* ap_password = "12345678";       // Contraseña (mínimo 8 caracteres)
// ===========================================================================

// Puerto del servidor web
WebServer server(80);

// Variable para almacenar el frame actual
static const char* _STREAM_CONTENT_TYPE = "multipart/x-mixed-replace; boundary=123456789000000000000987654321";
static const char* _STREAM_BOUNDARY = "\r\n--123456789000000000000987654321\r\n";
static const char* _STREAM_PART = "Content-Type: image/jpeg\r\nContent-Length: %u\r\n\r\n";

// ==================== CONFIGURACIÓN DE PINES PARA AI-THINKER ====================
#ifdef CAMERA_MODEL_AI_THINKER
#define PWDN_GPIO_NUM     32
#define RESET_GPIO_NUM    -1
#define XCLK_GPIO_NUM      0
#define SIOD_GPIO_NUM     26
#define SIOC_GPIO_NUM     27
#define Y9_GPIO_NUM       35
#define Y8_GPIO_NUM       34
#define Y7_GPIO_NUM       39
#define Y6_GPIO_NUM       36
#define Y5_GPIO_NUM       21
#define Y4_GPIO_NUM       19
#define Y3_GPIO_NUM       18
#define Y2_GPIO_NUM        5
#define VSYNC_GPIO_NUM    25
#define HREF_GPIO_NUM     23
#define PCLK_GPIO_NUM     22
#endif

// ==================== INICIALIZACIÓN DE LA CÁMARA ====================
bool initCamera() {
  camera_config_t config;
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer = LEDC_TIMER_0;
  config.pin_d0 = Y2_GPIO_NUM;
  config.pin_d1 = Y3_GPIO_NUM;
  config.pin_d2 = Y4_GPIO_NUM;
  config.pin_d3 = Y5_GPIO_NUM;
  config.pin_d4 = Y6_GPIO_NUM;
  config.pin_d5 = Y7_GPIO_NUM;
  config.pin_d6 = Y8_GPIO_NUM;
  config.pin_d7 = Y9_GPIO_NUM;
  config.pin_xclk = XCLK_GPIO_NUM;
  config.pin_pclk = PCLK_GPIO_NUM;
  config.pin_vsync = VSYNC_GPIO_NUM;
  config.pin_href = HREF_GPIO_NUM;
  config.pin_sscb_sda = SIOD_GPIO_NUM;
  config.pin_sscb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn = PWDN_GPIO_NUM;
  config.pin_reset = RESET_GPIO_NUM;
  config.xclk_freq_hz = 20000000;
  config.pixel_format = PIXFORMAT_JPEG;
  
  // Configuración de resolución (puedes cambiarla aquí)
  config.frame_size = FRAMESIZE_VGA;    // 640x480 - buena calidad/velocidad
  config.jpeg_quality = 12;              // 0-63, menor número = mejor calidad
  config.fb_count = 2;                   // 2 frames para mejor rendimiento
  
  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.printf("Error al inicializar la cámara: 0x%x", err);
    return false;
  }
  return true;
}

// ==================== PÁGINA WEB PRINCIPAL ====================
void handleRoot() {
  String html = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0, user-scalable=no">
    <title>ESP32-CAM en Vivo</title>
    <style>
        body {
            font-family: Arial, sans-serif;
            text-align: center;
            background: #1a1a2e;
            color: white;
            margin: 0;
            padding: 20px;
        }
        .container {
            max-width: 800px;
            margin: 0 auto;
        }
        h1 {
            font-size: 1.5em;
            margin-bottom: 10px;
        }
        .status {
            background: #16213e;
            padding: 10px;
            border-radius: 5px;
            margin: 10px auto;
            font-size: 0.9em;
        }
        .video-container {
            background: #000;
            border-radius: 10px;
            overflow: hidden;
            margin: 20px auto;
            box-shadow: 0 4px 15px rgba(0,0,0,0.3);
        }
        img {
            width: 100%;
            height: auto;
            display: block;
        }
        .controls {
            margin: 20px 0;
            padding: 15px;
            background: #16213e;
            border-radius: 10px;
        }
        button {
            background: #e94560;
            color: white;
            border: none;
            padding: 10px 20px;
            margin: 5px;
            border-radius: 5px;
            cursor: pointer;
            font-size: 1em;
            transition: background 0.3s;
        }
        button:hover {
            background: #ff6b8a;
        }
        .info {
            font-size: 0.8em;
            color: #aaa;
            margin-top: 20px;
        }
        select {
            padding: 8px;
            margin: 5px;
            border-radius: 5px;
            background: #0f3460;
            color: white;
            border: none;
        }
        @media (min-width: 768px) {
            h1 { font-size: 2em; }
            .video-container { max-width: 100%; }
        }
    </style>
</head>
<body>
    <div class="container">
        <h1>📷 ESP32-CAM en Vivo</h1>
        <div class="status">
            ✅ Conectado a la red <strong>)" + String(ap_ssid) + R"rawliteral(</strong><br>
            📡 Streaming activo
        </div>
        
        <div class="video-container">
            <img src="/stream" id="stream" alt="Video en vivo">
        </div>
        
        <div class="controls">
            <h3>🎮 Controles</h3>
            <button onclick="capturePhoto()">📸 Tomar Foto</button>
            <button onclick="refreshStream()">🔄 Recargar Video</button>
            <br>
            <label>🔧 Resolución:</label>
            <select id="resolution" onchange="changeResolution()">
                <option value="240x240">240x240</option>
                <option value="320x240">320x240 (QVGA)</option>
                <option value="352x288">352x288 (CIF)</option>
                <option value="640x480" selected>640x480 (VGA)</option>
                <option value="800x600">800x600 (SVGA)</option>
                <option value="1024x768">1024x768 (XGA)</option>
                <option value="1280x720">1280x720 (HD)</option>
            </select>
        </div>
        <div class="info">
            💡 IP de la cámara: 192.168.4.1<br>
            📶 Red WiFi: )" + String(ap_ssid) + R"rawliteral( | Contraseña: )" + String(ap_password) + R"rawliteral(
        </div>
    </div>
    
    <script>
        // Auto-reconectar si la imagen se rompe
        let streamImg = document.getElementById('stream');
        let reconnectAttempts = 0;
        
        function refreshStream() {
            streamImg.src = '/stream?' + new Date().getTime();
            reconnectAttempts = 0;
        }
        
        function capturePhoto() {
            window.open('/capture', '_blank');
        }
        
        function changeResolution() {
            let resolution = document.getElementById('resolution').value;
            fetch('/resolution?set=' + resolution)
                .then(response => response.text())
                .then(data => {
                    console.log('Resolución cambiada:', data);
                    setTimeout(refreshStream, 500);
                });
        }
        
        // Manejar errores de carga de imagen
        streamImg.onerror = function() {
            reconnectAttempts++;
            if(reconnectAttempts < 5) {
                setTimeout(refreshStream, 2000);
            }
        };
        
        // Refrescar automáticamente cada 30 segundos por si acaso
        setInterval(refreshStream, 30000);
    </script>
</body>
</html>
)rawliteral";
  server.send(200, "text/html", html);
}

// ==================== STREAM DE VIDEO ====================
void handleStream() {
  WiFiClient client = server.client();
  
  // Enviar headers
  client.write("HTTP/1.1 200 OK\r\n");
  client.write("Content-Type: multipart/x-mixed-replace; boundary=123456789000000000000987654321\r\n");
  client.write("Cache-Control: no-cache\r\n");
  client.write("Connection: close\r\n");
  client.write("\r\n");
  
  // Enviar frames continuamente
  while (client.connected()) {
    camera_fb_t * fb = esp_camera_fb_get();
    if (!fb) {
      Serial.println("Error al capturar frame");
      break;
    }
    
    // Enviar el frame como parte del stream MJPEG
    client.write(_STREAM_BOUNDARY, strlen(_STREAM_BOUNDARY));
    char header[64];
    int headerLen = snprintf(header, sizeof(header), _STREAM_PART, fb->len);
    client.write(header, headerLen);
    client.write(fb->buf, fb->len);
    
    esp_camera_fb_return(fb);
    
    // Pequeña pausa para no saturar
    delay(10);
    
    if (!client.connected()) break;
  }
}

// ==================== CAPTURAR UNA FOTO ====================
void handleCapture() {
  camera_fb_t * fb = esp_camera_fb_get();
  if (!fb) {
    server.send(500, "text/plain", "Error al capturar foto");
    return;
  }
  
  server.sendHeader("Content-Type", "image/jpeg");
  server.sendHeader("Content-Disposition", "inline; filename=capture.jpg");
  server.send_P(200, "image/jpeg", (const char*)fb->buf, fb->len);
  esp_camera_fb_return(fb);
}

// ==================== CAMBIAR RESOLUCIÓN ====================
void handleResolution() {
  if (server.hasArg("set")) {
    String res = server.arg("set");
    
    framesize_t frameSize;
    if (res == "240x240") frameSize = FRAMESIZE_240X240;
    else if (res == "320x240") frameSize = FRAMESIZE_QVGA;
    else if (res == "352x288") frameSize = FRAMESIZE_CIF;
    else if (res == "640x480") frameSize = FRAMESIZE_VGA;
    else if (res == "800x600") frameSize = FRAMESIZE_SVGA;
    else if (res == "1024x768") frameSize = FRAMESIZE_XGA;
    else if (res == "1280x720") frameSize = FRAMESIZE_HD;
    else frameSize = FRAMESIZE_VGA;
    
    sensor_t * s = esp_camera_sensor_get();
    s->set_framesize(s, frameSize);
    server.send(200, "text/plain", "OK");
  } else {
    server.send(400, "text/plain", "Bad Request");
  }
}

// ==================== RUTAS DEL SERVIDOR ====================
void setupRoutes() {
  server.on("/", handleRoot);
  server.on("/stream", HTTP_GET, handleStream);
  server.on("/capture", HTTP_GET, handleCapture);
  server.on("/resolution", HTTP_GET, handleResolution);
}

// ==================== SETUP PRINCIPAL ====================
void setup() {
  Serial.begin(115200);
  Serial.println("\n\n=== INICIANDO ESP32-CAM EN MODO AP ===");
  
  // Inicializar cámara
  if (!initCamera()) {
    Serial.println("ERROR: No se pudo inicializar la cámara");
    while (1) {
      delay(1000);
      Serial.println("Revisa las conexiones de la cámara");
    }
  }
  Serial.println("✅ Cámara inicializada correctamente");
  
  // Configurar el LED flash (GPIO4 en AI-Thinker)
  pinMode(4, OUTPUT);
  digitalWrite(4, LOW);
  
  // Crear punto de acceso
  WiFi.mode(WIFI_AP);
  WiFi.softAP(ap_ssid, ap_password);
  
  Serial.println("\n📡 PUNTO DE ACCESO CREADO");
  Serial.print("   Nombre de red: ");
  Serial.println(ap_ssid);
  Serial.print("   Contraseña: ");
  Serial.println(ap_password);
  Serial.print("   IP de la cámara: ");
  Serial.println(WiFi.softAPIP());
  Serial.println("\n🔗 Conéctate a esta red WiFi desde tu PC o móvil");
  Serial.println("🌐 Abre tu navegador y ve a: http://192.168.4.1");
  Serial.println("\n=== ESP32-CAM LISTA ===\n");
  
  // Configurar servidor web
  setupRoutes();
  server.begin();
}

// ==================== LOOP PRINCIPAL ====================
void loop() {
  server.handleClient();
  delay(1);
}
