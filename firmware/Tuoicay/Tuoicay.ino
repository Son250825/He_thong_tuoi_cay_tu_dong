#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>

const int SOIL = 36, RELAY = 26;
const int DRY = 3030, WET = 1500;               // mốc khô / ướt (sửa theo số đo)
const unsigned long MAXCONT = 120000;           // bơm liên tục tối đa 120 giây
unsigned long PULSE = 1000, COOL = 30000;       // tự động: mỗi nhịp, thời gian nghỉ (ms), chỉnh trên web
int MAXP = 10;                                  // tự động: tối đa số nhịp mỗi đợt, chỉnh trên web

WebServer server(80);
Preferences prefs;
int thOn = 70, thOff = 90, raw, pct, pulses, done, total;
bool autoMode = true, pumpOn, watering, ok = true, phaseOn, job;
unsigned long onMs, offMs, t0, lastEnd, lastRead;

const char PAGE[] PROGMEM = R"rawliteral(
<!doctype html><html lang="vi"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Tưới cây</title>
<style>
:root{--bg:#f3f5f4;--card:#fff;--tx:#1b2a24;--sub:#6b7a73;--ln:#dfe6e2;--ok:#2e7d32;--warn:#e08a00;--bad:#c62828;--pri:#1b7f5c}
@media(prefers-color-scheme:dark){:root{--bg:#121816;--card:#1c2622;--tx:#e8f0ec;--sub:#93a39b;--ln:#2b3833;--ok:#66bb6a;--warn:#ffb74d;--bad:#ef5350;--pri:#2fb98a}}
*{box-sizing:border-box}
body{margin:0;background:var(--bg);color:var(--tx);font-family:system-ui,sans-serif}
.w{max-width:440px;margin:auto;padding:14px 14px 70px}
h1{font-size:20px;margin:6px 0 12px}
.c{background:var(--card);border:1px solid var(--ln);border-radius:14px;padding:14px;margin-bottom:12px}
.c h2{font-size:13px;margin:0 0 10px;color:var(--sub);text-transform:uppercase;letter-spacing:.05em}
.row{display:flex;align-items:center;justify-content:space-between;gap:8px;flex-wrap:wrap}
.big{font-size:64px;font-weight:700;line-height:1}
.b{display:inline-block;padding:4px 10px;border-radius:99px;font-size:13px;background:var(--ln);margin-left:4px}
.b.on{background:var(--pri);color:#fff}
.bar{position:relative;height:16px;background:var(--ln);border-radius:99px;margin:14px 0 8px}
.bar i{position:absolute;left:0;top:0;bottom:0;border-radius:99px;width:0;transition:width .5s}
.bar u{position:absolute;top:-4px;bottom:-4px;width:2px;background:var(--tx);opacity:.55}
.sub{font-size:13px;color:var(--sub)}
.warn{color:var(--bad);font-weight:600;margin-top:6px}
.seg{flex:1;padding:12px;font-size:16px;border:1px solid var(--ln);background:var(--card);color:var(--tx);border-radius:10px}
.seg.act{background:var(--pri);color:#fff;border-color:var(--pri);font-weight:600}
.stop{width:100%;padding:16px;font-size:18px;font-weight:700;border:0;border-radius:12px;background:var(--bad);color:#fff;margin-top:10px}
.f{display:flex;align-items:center;justify-content:space-between;gap:8px;margin:8px 0;font-size:15px}
input{width:76px;padding:8px;font-size:16px;border:1px solid var(--ln);border-radius:8px;background:var(--bg);color:var(--tx);text-align:center}
.go{padding:10px 16px;font-size:15px;border:0;border-radius:10px;background:var(--pri);color:#fff;font-weight:600}
.sep{border-top:1px solid var(--ln);margin:12px 0}
.dis{opacity:.4;pointer-events:none}
#t{position:fixed;left:50%;bottom:18px;transform:translateX(-50%);background:#222;color:#fff;padding:10px 16px;border-radius:10px;font-size:14px;opacity:0;transition:opacity .3s;max-width:90%;text-align:center}
#t.on{opacity:1}
</style></head><body><div class="w">
<h1>🌱 Hệ thống tưới cây</h1>

<div class="c">
 <div class="row"><div id="pct" class="big">--%</div>
  <div><span id="bp" class="b">Bơm: --</span><span id="bm" class="b">--</span></div></div>
 <div class="bar"><i id="fill"></i><u id="mOn"></u><u id="mOff"></u></div>
 <div class="sub">Vạch đen: ngưỡng bật / tắt · raw <span id="raw">--</span><span id="job"></span></div>
 <div id="warn" class="warn"></div>
</div>

<div class="row" style="margin-bottom:6px">
 <button id="sa" class="seg" onclick="r('mode?m=A')">Tự động</button>
 <button id="sm" class="seg" onclick="r('mode?m=M')">Thủ công</button>
</div>
<button class="stop" onclick="r('stop')">⏹ DỪNG BƠM</button>

<div class="c" style="margin-top:12px"><h2>Cài đặt tự động</h2>
 <div class="f">Bật khi độ ẩm dưới (%)<input id="e" type="number"></div>
 <div class="f">Tắt khi độ ẩm đạt (%)<input id="f" type="number"></div>
 <div class="row" style="justify-content:flex-end"><button class="go" onclick="r('th?on='+v('e')+'&off='+v('f'))">Lưu ngưỡng</button></div>
 <div class="sep"></div>
 <div class="f">Mỗi nhịp bơm (giây)<input id="g" type="number" step="0.5"></div>
 <div class="f">Nghỉ giữa các nhịp (giây)<input id="h" type="number"></div>
 <div class="f">Tối đa số nhịp mỗi đợt<input id="k" type="number"></div>
 <div class="row" style="justify-content:flex-end"><button class="go" onclick="r('auto?on='+v('g')+'&off='+v('h')+'&n='+v('k'))">Lưu thông số</button></div>
</div>

<div id="man" class="c"><h2>Tưới thủ công</h2>
 <div class="f">Bơm định lượng (giây)<span><input id="a" type="number" value="3"> <button class="go" onclick="r('run?on='+v('a')+'&off=0&n=1')">Bơm</button></span></div>
 <div class="sep"></div>
 <div class="f">Bơm liên tục (tối đa 120 giây)<button class="go" onclick="if(confirm('Bơm liên tục, không nghỉ. Chắc chắn?'))r('run?on=0&off=0&n=1')">Bơm</button></div>
 <div class="sep"></div>
 <div class="f">Bơm (giây)<input id="b" type="number" value="2"></div>
 <div class="f">Nghỉ (giây)<input id="c" type="number" value="10"></div>
 <div class="f">Lặp (lần)<input id="d" type="number" value="5"></div>
 <div class="row" style="justify-content:flex-end"><button class="go" onclick="r('run?on='+v('b')+'&off='+v('c')+'&n='+v('d'))">Chạy chu kỳ</button></div>
</div>
</div><div id="t"></div>
<script>
const $=x=>document.getElementById(x),v=x=>$(x).value;let f1=1,tm;
function toast(s){const e=$('t');e.textContent=s;e.classList.add('on');clearTimeout(tm);tm=setTimeout(()=>e.classList.remove('on'),2500)}
function r(u){fetch('/api/'+u).then(x=>x.text()).then(s=>{toast(s);u2()}).catch(()=>toast('Mất kết nối'))}
function u2(){fetch('/api/s').then(x=>x.json()).then(s=>{
 const col=s.pct<s.on?'var(--bad)':(s.pct>=s.off?'var(--ok)':'var(--warn)');
 $('pct').textContent=s.pct+'%';$('pct').style.color=col;
 $('fill').style.width=s.pct+'%';$('fill').style.background=col;
 $('mOn').style.left=s.on+'%';$('mOff').style.left=s.off+'%';
 $('raw').textContent=s.raw;
 $('bp').textContent='Bơm: '+(s.pump?'BẬT':'TẮT');$('bp').className='b'+(s.pump?' on':'');
 $('bm').textContent=s.auto?'Tự động':'Thủ công';
 $('job').textContent=s.job?' · Đang chạy '+s.done+'/'+s.total:'';
 $('warn').textContent=s.ok?'':'⚠ Cảm biến lỗi, bơm tự động bị khóa';
 $('sa').className='seg'+(s.auto?' act':'');$('sm').className='seg'+(s.auto?'':' act');
 $('man').className='c'+(s.auto?' dis':'');
 if(f1){$('e').value=s.on;$('f').value=s.off;$('g').value=s.au;$('h').value=s.ac;$('k').value=s.am;f1=0}
}).catch(()=>{})}
setInterval(u2,2000);u2();
</script></body></html>
)rawliteral";

void pump(bool on) { pumpOn = on; digitalWrite(RELAY, on ? HIGH : LOW); }
void stopAll() { pump(false); job = false; lastEnd = millis(); }
void say(const char* s) { server.send(200, "text/plain; charset=utf-8", s); }

void setup() {
  Serial.begin(115200);
  analogReadResolution(12);
  pinMode(RELAY, OUTPUT);
  pump(false);                                  // khởi động thì bơm tắt

  prefs.begin("tuoi", false);
  thOn  = prefs.getInt("on", 70);
  thOff = prefs.getInt("off", 90);
  PULSE = prefs.getInt("pu", 1000);
  COOL  = prefs.getInt("co", 30) * 1000UL;
  MAXP  = prefs.getInt("mp", 10);

  WiFi.softAP("TuoiCay", "12345678");           // tên WiFi và mật khẩu (tối thiểu 8 ký tự)
  Serial.print("WiFi: TuoiCay | Mo trinh duyet: http://");
  Serial.println(WiFi.softAPIP());

  server.on("/", []() { server.send_P(200, "text/html; charset=utf-8", PAGE); });

  server.on("/api/s", []() {
    char b[260];
    snprintf(b, sizeof(b),
      "{\"raw\":%d,\"pct\":%d,\"pump\":%d,\"auto\":%d,\"job\":%d,\"done\":%d,\"total\":%d,\"ok\":%d,"
      "\"on\":%d,\"off\":%d,\"au\":%.1f,\"ac\":%lu,\"am\":%d}",
      raw, pct, pumpOn, autoMode, job, done, total, ok,
      thOn, thOff, PULSE / 1000.0, COOL / 1000, MAXP);
    server.send(200, "application/json", b);
  });

  server.on("/api/mode", []() {
    autoMode = server.arg("m") == "A";
    watering = false; pulses = 0; stopAll();    // đổi chế độ thì dừng mọi thứ
    say(autoMode ? "Chế độ: tự động" : "Chế độ: thủ công");
  });

  server.on("/api/stop", []() { stopAll(); say("Đã dừng bơm"); });

  server.on("/api/run", []() {
    int on = server.arg("on").toInt(), off = server.arg("off").toInt(), n = server.arg("n").toInt();
    if (autoMode) return say("Đang ở chế độ tự động, hãy chuyển sang Thủ công");
    if (job) return say("Bơm đang chạy, bấm DỪNG BƠM trước");
    if (lastEnd && millis() - lastEnd < 2000) return say("Chờ vài giây rồi bấm lại");
    if (on < 0 || on > 60 || off < 0 || off > 600 || n < 1 || n > 100 || (n > 1 && off < 1))
      return say("Không hợp lệ (bơm 0-60 giây, nghỉ 1-600 giây, lặp 1-100 lần)");
    onMs = on ? on * 1000UL : MAXCONT;          // on = 0 nghĩa là bơm liên tục
    offMs = off * 1000UL; total = n; done = 0;
    job = true; phaseOn = true; t0 = millis(); pump(true);
    say("Đang tưới");
  });

  server.on("/api/th", []() {
    int a = server.arg("on").toInt(), b = server.arg("off").toInt();
    if (a < 0 || b > 100 || a >= b) return say("Ngưỡng không hợp lệ (0 <= bật < tắt <= 100)");
    thOn = a; thOff = b;
    prefs.putInt("on", a); prefs.putInt("off", b);
    say("Đã lưu ngưỡng");
  });

  server.on("/api/auto", []() {
    float a = server.arg("on").toFloat();
    int c = server.arg("off").toInt(), n = server.arg("n").toInt();
    if (a < 0.5 || a > 60 || c < 5 || c > 3600 || n < 1 || n > 50)
      return say("Không hợp lệ (bơm 0.5-60 giây, nghỉ 5-3600 giây, tối đa 1-50 nhịp)");
    PULSE = (unsigned long)(a * 1000); COOL = c * 1000UL; MAXP = n; pulses = 0;
    prefs.putInt("pu", (int)PULSE); prefs.putInt("co", c); prefs.putInt("mp", n);
    say("Đã lưu thông số tự động");
  });

  server.begin();
}

void loop() {
  server.handleClient();
  unsigned long now = millis();

  if (now - lastRead >= 500) {                  // đọc cảm biến 0,5 giây một lần
    lastRead = now;
    long s = 0;
    for (int i = 0; i < 16; i++) { s += analogRead(SOIL); delay(2); }
    raw = s / 16;
    pct = constrain(map(raw, DRY, WET, 0, 100), 0, 100);
    ok = raw > 500 && raw < 3900;               // ngoài khoảng này coi là cảm biến lỗi
    Serial.printf("raw=%d | do am=%d%% | bom=%d | %s | nhip=%d\n",
                  raw, pct, pumpOn, autoMode ? "TU DONG" : "THU CONG", pulses);
  }

  if (autoMode) {                               // tự động: tưới từng nhịp theo độ ẩm
    if (pumpOn && now - t0 >= PULSE) { pump(false); lastEnd = now; pulses++; }
    if (!pumpOn) {
      if (!ok) watering = false;                // cảm biến lỗi thì không bơm tự động
      else {
        if (pct < thOn) watering = true;
        if (pct >= thOff) { watering = false; pulses = 0; }
        if (watering && pulses < MAXP && (!lastEnd || now - lastEnd >= COOL)) { pump(true); t0 = now; }
      }
    }
  } else if (job) {                             // thủ công: bơm X giây, nghỉ Y giây, lặp N lần
    if (phaseOn && now - t0 >= onMs) {
      pump(false); phaseOn = false; t0 = now;
      if (++done >= total) stopAll();
    } else if (!phaseOn && now - t0 >= offMs) {
      pump(true); phaseOn = true; t0 = now;
    }
  }
}