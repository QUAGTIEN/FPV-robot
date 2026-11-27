#include <WiFi.h>
#include <WebServer.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// ==========================================
// 1. CẤU HÌNH MẠNG WIFI & IP TĨNH
// ==========================================
const char* ssid = "KHUONG";
const char* password = "0966183739";

IPAddress local_IP(192, 168, 1, 201);
IPAddress gateway(192, 168, 1, 1);
IPAddress subnet(255, 255, 255, 0);
IPAddress primaryDNS(8, 8, 8, 8);

// ==========================================
// 2. SƠ ĐỒ CHÂN PHẦN CỨNG 
// ==========================================
const int ENA = 25, IN1 = 26, IN2 = 27; 
const int IN3 = 14, IN4 = 19, ENB = 13; 

const int TRIG = 33, ECHO = 32;          
const int L_FAR = 4, L_NEAR = 0, L_CEN = 15, R_NEAR = 5, R_FAR = 18; 

LiquidCrystal_I2C lcd(0x27, 16, 2);
WebServer server(80);

// ==========================================
// 3. BIẾN TRẠNG THÁI HỆ THỐNG
// ==========================================
// ĐÃ SỬA: Thêm tiền tố MODE_ để tránh xung đột từ khóa hệ thống
enum DriveMode { MODE_MANUAL, MODE_AUTO };
DriveMode currentMode = MODE_MANUAL;

int currentSpeed = 180;
float distance = 400;
char lastCommand = 'S';

unsigned long lastLcdUpdate = 0; 
unsigned long lastSonarTime = 0; 

// ==========================================
// 4. GIAO DIỆN MOBILE APP
// ==========================================
const char index_html[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="vi">
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0, maximum-scale=1.0, user-scalable=no">
    <title>FPV Car Control</title>
    <style>
        * { -webkit-tap-highlight-color: transparent; user-select: none; touch-action: manipulation; box-sizing: border-box; }
        body { margin: 0; background: #121212; color: #ffffff; font-family: -apple-system, sans-serif; display: flex; flex-direction: column; height: 100vh; overflow: hidden; }
        .stream { flex: 45; background: #000; display: flex; justify-content: center; align-items: center; border-bottom: 2px solid #333; }
        .stream img { width: 100%; height: 100%; object-fit: contain; }
        .telemetry { flex: 10; display: flex; justify-content: space-around; align-items: center; background: #1e1e1e; font-size: 1rem; font-weight: bold; color: #00e676; }
        .stat-box { display: flex; flex-direction: column; align-items: center; }
        .stat-label { font-size: 0.7rem; color: #888; margin-bottom: 3px; }
        .controls { flex: 45; display: flex; flex-direction: row; padding: 10px; justify-content: space-between; align-items: center; }
        .left-panel { display: flex; flex-direction: column; gap: 15px; width: 25%; }
        .mode-btn { padding: 12px 5px; border-radius: 8px; font-weight: bold; font-size: 0.8rem; background: #333; color: #aaa; border: none; transition: 0.2s; }
        .mode-btn.active { background: #2962ff; color: #fff; box-shadow: 0 0 10px rgba(41,98,255,0.5); }
        .center-panel { display: flex; justify-content: center; width: 50%; }
        .dpad { display: grid; grid-template-columns: repeat(3, 60px); grid-template-rows: repeat(3, 60px); gap: 8px; }
        .btn { background: #333; border: none; border-radius: 12px; color: white; font-size: 1.5rem; display: flex; align-items: center; justify-content: center; box-shadow: 0 4px #111; }
        .btn:active { background: #555; box-shadow: 0 1px #111; transform: translateY(3px); }
        .btn-stop { background: #d50000; font-size: 1rem; font-weight: bold; }
        .btn-stop:active { background: #ff1744; }
        .right-panel { display: flex; flex-direction: column; gap: 15px; width: 25%; }
        .speed-btn { padding: 15px 5px; border-radius: 8px; font-weight: bold; font-size: 0.9rem; background: #ff9800; color: white; border: none; text-align: center; }
        .speed-btn:active { background: #e68a00; transform: translateY(3px); }
        .btn-brake { background: #607d8b; }
        .btn-brake:active { background: #455a64; }
    </style>
</head>
<body>
    <div class="stream"><img src="http://192.168.1.200:81/stream" onerror="this.style.display='none'"></div>
    
    <div class="telemetry">
        <div class="stat-box"><span class="stat-label">VẬT CẢN</span><span id="v-dist">0 cm</span></div>
        <div class="stat-box"><span class="stat-label">TỐC ĐỘ</span><span id="v-spd">180</span></div>
    </div>
    
    <div class="controls">
        <div class="left-panel">
            <button class="mode-btn active" id="m-man" onclick="setMode('manual')">🕹️ MANUAL</button>
            <button class="mode-btn" id="m-auto" onclick="setMode('auto')">🛣️ AUTO</button>
        </div>
        
        <div class="center-panel">
            <div class="dpad">
                <button style="grid-column:2; grid-row:1" class="btn" ontouchstart="send('F')" ontouchend="send('S')" onmousedown="send('F')" onmouseup="send('S')">▲</button>
                <button style="grid-column:1; grid-row:2" class="btn" ontouchstart="send('L')" ontouchend="send('S')" onmousedown="send('L')" onmouseup="send('S')">◀</button>
                <button style="grid-column:2; grid-row:2" class="btn btn-stop" onclick="send('S')">STOP</button>
                <button style="grid-column:3; grid-row:2" class="btn" ontouchstart="send('R')" ontouchend="send('S')" onmousedown="send('R')" onmouseup="send('S')">▶</button>
                <button style="grid-column:2; grid-row:3" class="btn" ontouchstart="send('B')" ontouchend="send('S')" onmousedown="send('B')" onmouseup="send('S')">▼</button>
            </div>
        </div>

        <div class="right-panel">
            <button class="speed-btn" onclick="changeSpeed('up')">➕ GA</button>
            <button class="speed-btn btn-brake" onclick="changeSpeed('down')">➖ THẮNG</button>
        </div>
    </div>
    
    <script>
        function send(c) { fetch('/action?go=' + c); }
        function setMode(m) { 
            fetch('/setmode?m=' + m);
            document.getElementById('m-man').classList.toggle('active', m=='manual');
            document.getElementById('m-auto').classList.toggle('active', m=='auto');
        }
        function changeSpeed(dir) { fetch('/speed?dir=' + dir); }
        setInterval(() => {
            fetch('/status').then(r => r.json()).then(d => {
                document.getElementById('v-dist').innerText = d.dist + " cm";
                document.getElementById('v-spd').innerText = d.spd;
            }).catch(e => {});
        }, 500);
    </script>
</body>
</html>
)rawliteral";

// ==========================================
// 5. HÀM ĐIỀU KHIỂN ĐỘNG CƠ 
// ==========================================
void move(int speedL, int speedR) {
    if (speedL > 0) { digitalWrite(IN1, HIGH); digitalWrite(IN2, LOW); } 
    else if (speedL < 0) { digitalWrite(IN1, LOW); digitalWrite(IN2, HIGH); } 
    else { digitalWrite(IN1, LOW); digitalWrite(IN2, LOW); }
    analogWrite(ENA, abs(speedL));

    if (speedR > 0) { digitalWrite(IN3, HIGH); digitalWrite(IN4, LOW); } 
    else if (speedR < 0) { digitalWrite(IN3, LOW); digitalWrite(IN4, HIGH); } 
    else { digitalWrite(IN3, LOW); digitalWrite(IN4, LOW); }
    analogWrite(ENB, abs(speedR));
}

// ==========================================
// 6. KHỞI TẠO (SETUP)
// ==========================================
void setup() {
    Serial.begin(115200);
    
    Wire.begin(21, 22); 
    lcd.init(); 
    lcd.backlight();
    
    pinMode(ENA, OUTPUT); pinMode(IN1, OUTPUT); pinMode(IN2, OUTPUT);
    pinMode(IN3, OUTPUT); pinMode(IN4, OUTPUT); pinMode(ENB, OUTPUT);
    move(0, 0);
    
    pinMode(TRIG, OUTPUT); pinMode(ECHO, INPUT);
    pinMode(L_FAR, INPUT); pinMode(L_NEAR, INPUT); pinMode(L_CEN, INPUT);
    pinMode(R_NEAR, INPUT); pinMode(R_FAR, INPUT);

    WiFi.mode(WIFI_STA);
    WiFi.disconnect(true);
    delay(1000);
    
    if (!WiFi.config(local_IP, gateway, subnet, primaryDNS)) {
        Serial.println("Loi config IP Tinh");
    }
    
    WiFi.begin(ssid, password);
    lcd.setCursor(0,0); lcd.print("WiFi Connecting");
    
    int attempts = 0;
    while (WiFi.status() != WL_CONNECTED && attempts < 60) {
        delay(500); 
        Serial.print("."); 
        attempts++;
    }

    if(WiFi.status() != WL_CONNECTED) {
        lcd.clear(); lcd.print("WiFi Failed!"); 
        delay(2000); 
        ESP.restart(); 
    }
    
    lcd.clear(); lcd.print("App IP:"); lcd.setCursor(0,1); lcd.print(WiFi.localIP());
    Serial.println("\n[OK] KET NOI THANH CONG!");

    server.on("/", []() { server.send(200, "text/html", index_html); });
    server.on("/action", []() {
        String cmd = server.arg("go");
        if (currentMode == MODE_MANUAL) {
            if (cmd == "F" && distance < 20) lastCommand = 'S';
            else if (cmd == "B" || cmd == "L" || cmd == "R" || cmd == "F") lastCommand = cmd[0];
            else lastCommand = 'S';
        }
        server.send(200, "text/plain", "OK");
    });
    server.on("/speed", []() {
        String dir = server.arg("dir");
        if (dir == "up") currentSpeed += 20;
        else if (dir == "down") currentSpeed -= 20;
        if (currentSpeed > 255) currentSpeed = 255;
        if (currentSpeed < 0) currentSpeed = 0;
        server.send(200, "text/plain", "OK");
    });
    server.on("/status", []() {
        String json = "{\"dist\":" + String((int)distance) + ",\"spd\":" + String(currentSpeed) + "}";
        server.send(200, "application/json", json);
    });
    server.on("/setmode", []() { 
        currentMode = (server.arg("m") == "auto") ? MODE_AUTO : MODE_MANUAL; 
        lastCommand = 'S'; move(0,0); 
        server.send(200, "text/plain", "OK"); 
    });
    server.begin();
}

// ==========================================
// 7. VÒNG LẶP CHÍNH (LOOP)
// ==========================================
void loop() {
    server.handleClient();
    unsigned long currentMillis = millis();

    if (currentMillis - lastSonarTime >= 50) {
        lastSonarTime = currentMillis;
        digitalWrite(TRIG, LOW); delayMicroseconds(2); 
        digitalWrite(TRIG, HIGH); delayMicroseconds(10); 
        digitalWrite(TRIG, LOW);
        distance = pulseIn(ECHO, HIGH, 25000) * 0.034 / 2;
        if (distance <= 0 || distance > 400) distance = 400;
    }

    if (currentMillis - lastLcdUpdate >= 500) {
        lastLcdUpdate = currentMillis;
        lcd.setCursor(0,0);
        lcd.print(currentMode == MODE_AUTO ? "MOD:AUTO " : "MOD:MANU ");
        lcd.print("D:"); 
        if(distance < 100) lcd.print("0"); 
        if(distance < 10) lcd.print("0"); 
        lcd.print((int)distance);

        lcd.setCursor(0,1);
        lcd.print("SPD:"); 
        if(currentSpeed < 100) lcd.print("0");
        if(currentSpeed < 10) lcd.print("0");
        lcd.print(currentSpeed);
        lcd.print("            ");
    }

    if (currentMode == MODE_AUTO) {
        int l2 = digitalRead(L_FAR), l1 = digitalRead(L_NEAR), c = digitalRead(L_CEN), r1 = digitalRead(R_NEAR), r2 = digitalRead(R_FAR);
        
        if (l2 == 0 && l1 == 0 && c == 0 && r1 == 0 && r2 == 0) { 
            move(0, 0); 
        } 
        else if (c == 1) { 
            move(currentSpeed, currentSpeed); 
        }          
        // ĐÃ SỬA: Ép kiểu (int) tường minh để tránh lỗi Narrowing Conversion của C++
        else if (l1 == 1 || l2 == 1) { 
            move((int)(-currentSpeed * 0.5), currentSpeed); 
        }       
        else if (r1 == 1 || r2 == 1) { 
            move(currentSpeed, (int)(-currentSpeed * 0.5)); 
        }       
        else { 
            move(0, 0); 
        }
    } else {
        if (distance < 20 && lastCommand == 'F') {
            lastCommand = 'S';
            move(0, 0);
        }
        
        if(lastCommand == 'F') move(currentSpeed, currentSpeed);           
        else if(lastCommand == 'B') move(-currentSpeed, -currentSpeed);    
        else if(lastCommand == 'L') move(-currentSpeed, currentSpeed); 
        else if(lastCommand == 'R') move(currentSpeed, -currentSpeed);    
        else move(0, 0);                                                   
    }
}