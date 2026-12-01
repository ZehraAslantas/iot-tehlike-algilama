# IoT Tabanlı Akıllı İç Mekân Çoklu Tehlike Algılama ve Otonom Müdahale Sistemi

ESP32 tabanlı bu sistem iç mekânda **gaz kaçağı, su sızıntısı, su taşkını, yüksek sıcaklık ve yüksek nem** durumlarını algılar. Tehlike anında internet bağlantısına ihtiyaç duymadan kendiliğinden müdahale eder: alarm çalar, pencereyi açar, fanı ve pompayı çalıştırır. Tüm veriler şifreli MQTT bağlantısıyla bir web paneline aktarılır ve cihazlar bu panelden uzaktan kontrol edilebilir.

## Ekip

| Ad Soyad | Öğrenci No |
|---|---|
| Zehra Aslantaş | 2024123007 |
| Zeynep Rumeysa Geylani | 2024123017 |
| Ahsen Aslı Duran | 2024123022 |
| Sudenas Baygın | 2024123337 |

## Özellikler

- **5 farklı tehlike algılama:** gaz, su sızıntısı, su taşkını, sıcaklık, nem
- **Otonom müdahale:** internet olmasa da alarm ve müdahale çalışır
  - Gaz kaçağı → pencere açılır, fan çalışır; gaz bittikten 7 sn sonra kapanır
  - Yüksek sıcaklık → fan çalışır
  - Su taşkını → pompa suyu tahliye eder (kuru çalışma koruması: en fazla 20 sn çalışır, 10 sn dinlenir)
  - Her tehlikede buzzer ve uyarı LED'i
- **Web dashboard:** canlı sensör değerleri, alarm durumu, cihaz çevrimiçi/çevrimdışı bilgisi
- **Uzaktan kontrol:** fan, pompa, pencere ve LED web panelinden açılıp kapatılabilir
- **Güvenlik:** TLS şifreli bağlantı, cihaz başına ayrı kullanıcı adı/şifre, şifreler repoda yer almaz
- **Kararlılık:** Wi-Fi veya sunucu bağlantısı koparsa sistem çalışmaya devam eder ve otomatik yeniden bağlanır; cihaz kapanırsa panelde *OFFLINE* görünür (MQTT Last Will)

## Sistem Mimarisi

```mermaid
flowchart LR
    S["Sensörler<br/>DHT11 · MQ-2<br/>Su seviye · Zemin"] --> E["ESP32"]
    E --> A["Aktüatörler<br/>Servo · Fan · Pompa<br/>Buzzer · LED"]
    E <-->|"MQTT over TLS<br/>port 8883"| B[("EMQX Serverless<br/>MQTT Broker")]
    B <-->|"MQTT over WSS<br/>port 8084"| W["Web Dashboard<br/>(tarayıcı)"]
```

## Donanım

| Parça | Görev |
|---|---|
| ESP32 DevKit (30 pin) | Ana kontrolcü, Wi-Fi |
| DHT11 | Sıcaklık ve nem |
| MQ-2 (FC-22) | Gaz / duman |
| Su seviye sensörü (HW-038) | Su sızıntısı |
| Zemin nem probu | Su taşkını |
| SG90 servo | Pencere |
| 5V fan + röle | Havalandırma |
| Mini dalgıç pompa + röle | Su tahliyesi |
| Pasif buzzer | Sesli alarm |
| LED + 330Ω direnç | Görsel uyarı |
| 3 × 10kΩ direnç | MQ-2 gerilim bölücü |
| HW-131 güç modülü + 9V adaptör | Fan ve pompa için 5V besleme |

## Devre Şeması

![Devre şeması](docs/devre-semasi.svg)

## Pin Bağlantıları

| Parça | ESP32 Pini | Not |
|---|---|---|
| DHT11 | D4 | |
| Su sızıntısı sensörü | D34 | Analog |
| MQ-2 AO | D35 | 3×10kΩ bölücü üzerinden (5V → ~3.3V) |
| Zemin (taşkın) sensörü | D32 | Analog, 3.3V ile beslenir |
| LED | D13 | 330Ω ile GND'ye |
| Buzzer | D14 | Pasif buzzer, LEDC kanal 6 |
| Servo | D18 | 5V (VIN) ile beslenir |
| Fan rölesi IN | D26 | Röle VCC → 3V3 |
| Pompa rölesi IN | D27 | Röle VCC → 3V3 |

**Notlar**

- Wi-Fi açıkken ADC2 pinleri analog okuma yapamadığı için tüm analog sensörler ADC1 pinlerine (32–39) bağlanmıştır.
- MQ-2 modülü 5V çıkış verir; ESP32 pinleri en fazla 3.3V kabul ettiği için çıkış üç adet 10kΩ dirençle 2/3 oranında bölünür.
- Röle modülleri LOW sinyalle çeker. 5V ile beslendiklerinde ESP32'nin 3.3V'luk HIGH sinyali röleyi bırakmaya yetmediği için röleler **3V3** ile beslenir.
- Fan ve pompa, ESP32'yi yormamak için güç modülünden beslenir. Röleler yalnızca bu hattı açıp kapatır (COM → güç modülü +, NO → motor +).

## MQTT Konuları

Tüm konular `iotekip-zehra/` önekini kullanır.

| Konu | Yön | İçerik |
|---|---|---|
| `sicaklik` | ESP32 → panel | °C |
| `nem` | ESP32 → panel | % |
| `gaz` | ESP32 → panel | % |
| `su` | ESP32 → panel | Sızıntı sensörü % |
| `sutaban` | ESP32 → panel | Taşkın sensörü % |
| `alarm` | ESP32 → panel | `Normal` veya tehlike listesi |
| `pencere` | ESP32 → panel | `ACIK` / `KAPALI` |
| `fan` | ESP32 → panel | `CALISIYOR` / `KAPALI` |
| `pompa` | ESP32 → panel | `CALISIYOR` / `KAPALI` / `SURE DOLDU` |
| `durum` | ESP32 → panel | `ONLINE` / `OFFLINE` (retained, Last Will) |
| `komut/fan` | panel → ESP32 | `1` / `0` |
| `komut/pompa` | panel → ESP32 | `1` / `0` |
| `komut/pencere` | panel → ESP32 | `1` / `0` |
| `komut/led` | panel → ESP32 | `1` / `0` |

## Alarm Eşikleri

| Tehlike | Koşul |
|---|---|
| Gaz kaçağı | MQ-2 ham değeri > 2800 (açılıştan 60 sn sonra, sensör ısındıktan sonra) |
| Su sızıntısı | Su sensörü ham değeri > 500 |
| Su taşkını | Zemin sensörü ham değeri < 3000 |
| Yüksek sıcaklık | > 40 °C |
| Yüksek nem | > %80 |

## Kurulum

### 1. Arduino IDE

1. **ESP32 by Espressif Systems** kart paketini (3.x) kurun.
2. Şu kütüphaneleri kurun:
   - PubSubClient (Nick O'Leary)
   - DHT sensor library (Adafruit) ve Adafruit Unified Sensor
   - ESP32Servo (Kevin Harrington)
3. Kart olarak **ESP32 Dev Module** seçin.

### 2. Şifre dosyası

`ana_sistem/secrets_example.h` dosyasını aynı klasöre `secrets.h` adıyla kopyalayın ve kendi bilgilerinizi yazın:

```cpp
#pragma once

#define WIFI_ADI       "WIFI_ADINIZ"
#define WIFI_SIFRE     "WIFI_SIFRENIZ"

#define MQTT_SUNUCU    "CLUSTER_ADRESINIZ.emqxsl.com"
#define MQTT_PORT      8883
#define MQTT_KULLANICI "KULLANICI_ADINIZ"
#define MQTT_SIFRE     "SIFRENIZ"
```

`secrets.h` dosyası `.gitignore` ile repodan hariç tutulur.

### 3. MQTT sunucusu

1. [EMQX Cloud](https://www.emqx.com/en/cloud) üzerinde ücretsiz **Serverless** deployment oluşturun.
2. **Access Control → Client Authentication** bölümünden ESP32 ve dashboard için ayrı birer kullanıcı tanımlayın.

### 4. Yükleme

`ana_sistem/ana_sistem.ino` dosyasını açıp karta yükleyin. Yükleme sırasında güç modülünü kapalı tutun. Serial Monitor (115200 baud) üzerinde `MQTT baglaniyor... Baglandi!` mesajı görülmelidir.

### 5. Web dashboard

`docs/index.html` dosyası tarayıcıda açılır. Dashboard kullanıcı adı ve şifresiyle bağlanılır; şifre hiçbir yerde saklanmaz. Dashboard GitHub Pages üzerinden de yayınlanabilir (**Settings → Pages → main → /docs**).
**Canlı dashboard:** https://KULLANICI_ADINIZ.github.io/iot-tehlike-algilama/
**Proje videosu:** (video bağlantısı)

## Test Yöntemi

Her bileşen önce `testler/` klasöründeki ayrı kodlarla tek başına doğrulanmış, ardından ana sistemde şu senaryolarla test edilmiştir:

| Senaryo | Yapılan | Beklenen sonuç |
|---|---|---|
| Gaz kaçağı | Açılıştan 60 sn sonra MQ-2'ye çakmak gazı tutulur | Alarm, buzzer, LED; pencere açılır, fan çalışır; gaz bitince ~7 sn sonra kapanır |
| Su sızıntısı | Su seviye sensörü suya batırılır | `SU SIZINTISI` alarmı |
| Su taşkını | Zemin probu ve pompa ucu su kabına konur | `SU TASKINI` alarmı, pompa çalışır, en fazla 20 sn sonra durur |
| Uzaktan kontrol | Dashboard'dan fan, pompa, pencere, LED açılıp kapatılır | İlgili cihaz tepki verir, durum panele geri bildirilir |
| Bağlantı kesintisi | Hotspot kapatılır | Alarm ve otonom müdahale çalışmaya devam eder, bağlantı gelince otomatik yeniden bağlanır |
| Cihaz kapanması | ESP32'nin USB'si çekilir | Dashboard birkaç saniye içinde `CİHAZ: OFFLINE` gösterir |
| Hatalı giriş | Dashboard'a yanlış şifre girilir | Bağlantı reddedilir, hata mesajı gösterilir |

## Klasör Yapısı

```
iot-tehlike-algilama/
├── ana_sistem/
│   ├── ana_sistem.ino
│   └── secrets_example.h
├── docs/
│   └── index.html
├── testler/
├── .gitignore
└── README.md
```

`testler/` klasörü her sensör ve aktüatörün ayrı ayrı test edildiği adım adım çalışmaları içerir.

## Güvenlik

- ESP32 sunucuya **MQTT over TLS (8883)**, web paneli **WebSocket Secure (8084)** ile bağlanır; trafik şifrelidir.
- Her istemcinin ayrı kullanıcı adı ve şifresi vardır.
- Wi-Fi ve MQTT şifreleri `secrets.h` içindedir ve repoya gönderilmez.
- Komutlarda yalnızca `1` değeri cihazı açar; bunun dışındaki her içerik güvenli tarafta kalarak "kapat" olarak yorumlanır.
- Kod sunucu sertifikasını doğrulamaz (`setInsecure`). Kök sertifikanın koda eklenmesi geliştirilebilir bir adımdır.
