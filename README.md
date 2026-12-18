# BÁO CÁO ĐỒ ÁN THIẾT KẾ 1
**Đề tài:** Thiết kế hệ thống tưới cây tự động dùng ESP32  
**Đơn vị:** Đại học Bách khoa Hà Nội  
**Thời gian thực hiện:** Khoảng 1 tháng  

## Tóm tắt đề tài
Hệ thống tưới cây tự động sử dụng ESP32 phát WiFi Access Point kèm Web Server cục bộ, cho phép giám sát độ ẩm đất (ADC1, lọc trung bình 16 mẫu) và điều khiển bơm qua relay cách ly có tách nguồn và diode chống xung ngược. Firmware hỗ trợ chế độ tự động theo nhịp (lưu cấu hình bằng `Preferences`), chế độ thủ công và các cơ chế an toàn (khóa khi lỗi cảm biến, giới hạn nhịp, dừng khẩn cấp). Quá trình thử nghiệm ghi nhận và xử lý các vấn đề thực tế như treo do nhiễu/sụt áp, hiệu ứng siphon và hạn chế của Bluetooth Classic; các số liệu thủy lực như lưu lượng nhịp và thời gian thấm `[cần điền]`.

---

## 1. Tổng quan và lựa chọn kiến trúc
Hệ thống tưới cây tự động sử dụng vi điều khiển ESP32 nhằm tự động hóa quá trình giám sát độ ẩm đất và điều khiển bơm nước theo ngưỡng cài đặt. Người dùng có thể giám sát và điều khiển trực tiếp qua giao diện web trên trình duyệt điện thoại mà không cần kết nối Internet.

- **Yêu cầu chính:** Đọc cảm biến độ ẩm đất, điều khiển bơm qua relay (tự động và thủ công), tích hợp lịch/chu kỳ tưới, giao diện web responsive.
- **Lựa chọn kết nối:** Ban đầu đề xuất Bluetooth, tuy nhiên do hạn chế thiết bị (không dùng được Bluetooth Classic trên iOS) và yêu cầu điều khiển qua trình duyệt, nhóm chuyển sang sử dụng **WiFi Access Point kết hợp Web Server** để tương thích trên mọi thiết bị.
- **OTA:** Đã nghiên cứu nguyên lý nhưng tạm lược bỏ khỏi bản code cuối để đảm bảo tính ổn định.

---

## 2. Nội dung đã nghiên cứu và thiết kế

### 2.1. Phần cứng và an toàn điện
- **Vi điều khiển:** ESP32 DevKit V1 (30 chân, chip ESP32-WROOM-32, chip nạp CP2102, cổng Type-C).
- **GPIO và ADC:** Sử dụng cảm biến độ ẩm đất điện dung v1.2 (cấp nguồn 3.3V) kết nối chân `GPIO36 (VP)` thuộc bộ **ADC1**. Việc chọn ADC1 nhằm tránh xung đột phần cứng khi ESP32 bật WiFi. Dữ liệu đọc về được lấy trung bình **16 lần** để lọc nhiễu.
- **Điều khiển relay và cách ly:** Module relay 1 kênh 5V có opto cách ly (kích mức cao), chân `IN` nối `GPIO26` (không phải chân strapping, tránh lỗi khởi động), nguồn nuôi relay lấy từ chân `VIN` (5V).
- **Nguồn và bảo vệ mạch:** Bơm chìm mini (3–6V) dùng adapter 5V riêng qua tiếp điểm `COM/NO` của relay, tách biệt hoàn toàn với nguồn nuôi ESP32 (củ sạc 5V 3A hoặc USB) để tránh sụt áp gây reset vi điều khiển. Mắc song song diode `1N4007` (vạch trắng hướng về cực dương bơm) để dập xung điện ngược khi ngắt tải cảm.
- **Mặt bằng lắp ráp:** Dùng 2 breadboard 830 lỗ ghép nối do board 30 chân chiếm gần hết diện tích và thiếu chỗ cắm `3V3`.

| Linh kiện | Chân kết nối | ESP32 / Nguồn | Ghi chú kỹ thuật |
| :--- | :--- | :--- | :--- |
| Cảm biến độ ẩm v1.2 | VCC / GND | `3V3` / `GND` | Nguồn ổn định từ ESP32 |
| Cảm biến độ ẩm v1.2 | AOUT | `GPIO36 (VP)` | Thuộc ADC1, không xung đột WiFi |
| Module Relay 1 kênh | VCC / GND | `VIN (5V)` / `GND` | Nuôi cuộn hút relay |
| Module Relay 1 kênh | IN | `GPIO26` | Kích mức cao, không phải strapping pin |
| Bơm chìm mini + Diode | `+` / `-` | `COM/NO` + Adapter 5V | Nguồn riêng; diode `1N4007` chống xung ngược |

### 2.2. Phần mềm (Firmware và Web Server)
- **Môi trường:** Viết trên một file `.ino`, biên dịch bằng Arduino IDE (board `ESP32 Dev Module`).
- **Mạng và giao diện:** ESP32 phát WiFi Access Point tên `TuoiCay` (mật khẩu `12345678`), truy cập tại `http://192.168.4.1`. Giao diện web responsive tiếng Việt (hỗ trợ chế độ tối) hiển thị độ ẩm, trạng thái bơm, chế độ hoạt động, nút chuyển `Tự động/Thủ công` và nút `DỪNG BƠM` khẩn cấp.
- **Chế độ tự động:** Khi độ ẩm dưới ngưỡng bật (mặc định `70%`), hệ thống bắt đầu đợt tưới theo từng nhịp (bơm `1 giây`, nghỉ `30 giây` để nước thấm rồi đo lại). Dừng khi đạt ngưỡng tắt (mặc định `90%`) hoặc đạt giới hạn tối đa `10 nhịp/đợt`. Mọi thông số được lưu vào bộ nhớ không bay hơi bằng thư viện `Preferences` (giữ nguyên sau khi mất điện).
- **Chế độ thủ công:** Hỗ trợ bơm định lượng (`N` giây), bơm liên tục (tự ngắt an toàn sau `120 giây`), và bơm theo chu kỳ (bơm `X` giây, nghỉ `Y` giây, lặp `N` lần).
- **Cơ chế an toàn:** Tắt relay ngay đầu hàm `setup()`; khóa bơm tự động nếu giá trị ADC ngoài khoảng `500–3900` (cảm biến lỗi/đứt dây); kiểm tra hợp lệ toàn bộ dữ liệu nhập từ web; giới hạn số nhịp tối đa mỗi đợt tránh ngập úng khi hỏng cảm biến.

### 2.3. Số liệu đo đạc và hiệu chuẩn
- Cảm biến ngoài không khí: giá trị raw khoảng `3220 – 3308`.
- Cảm biến nhúng nước tới vạch: giá trị raw khoảng `1241 – 1734` (phụ thuộc độ sâu).
- Đất khô: raw khoảng `3030`; đất ướt: raw khoảng `1400 – 2050`.
- Tham số hiệu chuẩn trong code: `DRY = 3030`, `WET = 1500`.
- Lượng nước mỗi nhịp (`1 giây`): `[cần điền]` ml.
- Thời gian nước thấm từ bề mặt tới vị trí cảm biến: `[cần điền]` giây.

---

## 3. Các vấn đề gặp phải và cách xử lý
1. **Thiếu diện tích breadboard:** Board ESP32 30 chân chiếm gần hết breadboard 830 lỗ, khó cắm thêm dây vào chân `3V3`.
   - *Xử lý:* Ghép nối thêm breadboard thứ hai để mở rộng không gian đấu dây.
2. **Ngập nước cảm biến:** Cảm biến bị nhúng ngập quá vạch trắng bảo vệ trong quá trình thử nghiệm.
   - *Xử lý:* Lau và sấy khô hoàn toàn, kiểm tra lại vẫn hoạt động bình thường; cố định cảm biến để chỉ ngập tới vạch quy định.
3. **Treo vi điều khiển sau nhịp bơm đầu tiên:** Relay ngừng đóng ngắt, phải nhấn nút `EN` để khởi động lại (nghi ngờ do nhiễu ngược hoặc sụt áp khi bơm đề-pa).
   - *Xử lý:* Tách riêng nguồn cấp cho bơm và ESP32, bổ sung diode `1N4007` dập xung ngược và đảm bảo đủ mực nước tải cho bơm.
4. **Hiệu ứng siphon (xi-phông):** Nước tiếp tục tự chảy qua ống ngay cả khi đã ngắt điện bơm, dẫn đến thừa nước.
   - *Xử lý:* Nâng đầu ống xả cao hơn mực nước trong bình chứa; đồng thời giảm thời gian bơm mỗi nhịp và tăng thời gian nghỉ.
5. **Nguy cơ bơm chạy khô:** Mực nước thấp làm bơm dễ quá nhiệt hoặc hỏng.
   - *Xử lý:* Duy trì mực nước ngập thân bơm khi demo và đặt giới hạn thời gian/số nhịp bơm trong code.
6. **Sai số đọc độ ẩm đất:** Đất ẩm nhưng cảm biến vẫn trả về giá trị cao do cắm nông hoặc có khe hở không khí.
   - *Xử lý:* Cắm cảm biến ngập tới vạch trắng, nén chặt đất xung quanh đầu dò và hiệu chuẩn lại tại vị trí cố định.
7. **Lỗi cấu hình môi trường nạp:** Chọn nhầm board `ESP32S3` và baudrate `9600` gây ký tự rác trên Serial Monitor; lỗi khóa thư mục build và xung đột cổng COM.
   - *Xử lý:* Chọn đúng board `ESP32 Dev Module`, baudrate phù hợp, đóng Serial Monitor trước khi nạp code.
8. **Hạn chế của Bluetooth Classic:** Tiêu tốn nhiều bộ nhớ và không tương thích với iPhone/iOS.
   - *Xử lý:* Chuyển sang giải pháp WiFi Access Point + Web Server, chạy trực tiếp trên trình duyệt của mọi thiết bị.

---

## 4. Hướng cải thiện trong tương lai
- Bổ sung **cảm biến mực nước (phao)** để tự động khóa bơm khi bình chứa cạn nước.
- Tích hợp **lịch tưới theo thời gian thực** bằng module RTC hoặc đồng bộ NTP khi có Internet.
- Chế độ **WiFi Station kết hợp bot Telegram** để theo dõi và gửi cảnh báo từ xa.
- Hoàn thiện lại tính năng **OTA** và bổ sung **Bluetooth Low Energy (BLE)** để cấu hình WiFi ban đầu tiện lợi hơn.
- Mở rộng điều khiển **nhiều khu vực tưới** (nhiều relay và cảm biến), bổ sung tính năng **ghi log dữ liệu** độ ẩm theo thời gian.
- Thiết kế **mạch in (PCB)** thay thế cho breadboard nhằm tăng độ bền, chống nhiễu và tính thẩm mỹ.

---

## 5. Tài liệu nộp và kịch bản demo 5 phút

### Danh mục tài liệu cần nộp
- [ ] Báo cáo ngắn (`.pdf` / `.docx`) đã điền đầy đủ phần `[cần điền]`.
- [ ] Kho lưu trữ GitHub có `README.md`, `.gitignore`, firmware `TuoiCay.ino`.
- [ ] Sơ đồ khối, sơ đồ đấu dây kèm bảng chân kết nối (`pinout.md`).
- [ ] Bảng số liệu đo (`measurements.csv`), ảnh giao diện sáng/tối và GIF/video demo dự phòng.

### Cấu trúc thư mục Git đề xuất
```text
esp32-tuoi-cay/
├── README.md
├── .gitignore
├── firmware/
│   └── TuoiCay/
│       └── TuoiCay.ino
├── hardware/
│   ├── block-diagram.png
│   ├── wiring-diagram.png
│   └── pinout.md
├── docs/
│   ├── bao-cao-thiet-ke-1.pdf
│   └── measurements.csv
└── media/
    ├── ui-light.png
    ├── ui-dark.png
    └── demo-5min.gif