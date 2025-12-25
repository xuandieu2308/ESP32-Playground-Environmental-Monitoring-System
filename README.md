| Supported Targets | ESP32 | ESP32-C2 | ESP32-C3 | ESP32-C5 | ESP32-C6 | ESP32-C61 | ESP32-H2 | ESP32-H21 | ESP32-H4 | ESP32-P4 | ESP32-S2 | ESP32-S3 | Linux |
| ----------------- | ----- | -------- | -------- | -------- | -------- | --------- | -------- | --------- | -------- | -------- | -------- | -------- | ----- |

# ESP32 DHT22 Temperature & Humidity Sensor

Dự án này minh họa cách đọc dữ liệu nhiệt độ và độ ẩm từ cảm biến DHT22 (AM2302) sử dụng ESP32.

## Tính năng

- Đọc nhiệt độ và độ ẩm từ cảm biến DHT22
- Hiển thị dữ liệu qua Serial Monitor
- Xử lý lỗi và kiểm tra checksum
- Giao tiếp sử dụng giao thức One-Wire

## Kết nối phần cứng

```
DHT22        ESP32
VCC    <-->  3.3V
GND    <-->  GND
DATA   <-->  GPIO4 (có thể thay đổi trong code)
```

**Lưu ý:** Nên sử dụng điện trở pull-up 10kΩ giữa chân DATA và VCC để đảm bảo tín hiệu ổn định.

## Cách sử dụng

### 1. Cấu hình môi trường
Đảm bảo ESP-IDF đã được cài đặt và cấu hình đúng.

### 2. Build dự án
```bash
idf.py build
```

### 3. Flash vào ESP32
```bash
idf.py -p [PORT] flash
```

### 4. Monitor output
```bash
idf.py -p [PORT] monitor
```

## Thông số kỹ thuật DHT22

- **Dải đo nhiệt độ:** -40°C đến +80°C
- **Độ chính xác nhiệt độ:** ±0.5°C
- **Dải đo độ ẩm:** 0-100% RH
- **Độ chính xác độ ẩm:** ±2-5% RH
- **Thời gian phản hồi:** <2s
- **Điện áp hoạt động:** 3.3-6V
- **Dòng điện:** 1-1.5mA

## Giao thức giao tiếp

DHT22 sử dụng giao thức One-Wire:

1. **Start Signal:** MCU kéo DATA xuống LOW trong 1-10ms, sau đó thả lên HIGH trong 20-40μs
2. **Response Signal:** DHT22 kéo DATA xuống LOW trong 80μs, sau đó lên HIGH trong 80μs
3. **Data Transmission:** 40 bit dữ liệu được truyền
   - Mỗi bit bắt đầu với 50μs LOW
   - Bit '0': 26-28μs HIGH
   - Bit '1': 70μs HIGH

## Cấu trúc dữ liệu

40 bit dữ liệu được chia thành 5 byte:
```
Byte 1: Phần nguyên độ ẩm
Byte 2: Phần thập phân độ ẩm  
Byte 3: Phần nguyên nhiệt độ
Byte 4: Phần thập phân nhiệt độ
Byte 5: Checksum (tổng 4 byte trước)
```

## Troubleshooting

1. **"DHT22 không phản hồi"**
   - Kiểm tra kết nối dây
   - Đảm bảo có điện trở pull-up
   - Kiểm tra nguồn cấp điện

2. **"Checksum không đúng"**
   - Có thể do nhiễu điện
   - Thử cải thiện kết nối hoặc thêm tụ lọc

3. **Dữ liệu không ổn định**
   - Đảm bảo không đọc quá nhanh (ít nhất 2s giữa các lần đọc)
   - Kiểm tra tín hiệu timing

## Tùy chỉnh

- Thay đổi chân GPIO: Sửa `DHT22_PIN` trong file `DHT22.c`
- Thay đổi tần suất đọc: Sửa delay trong vòng lặp chính
- Thêm tính năng: Lưu dữ liệu, gửi qua WiFi, v.v.
