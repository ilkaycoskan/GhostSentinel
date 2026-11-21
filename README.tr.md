# Ghost Sentinel Lite

**STM32L4 üzerinde ultra düşük güçlü, olay tetiklemeli nöbetçi düğüm**
µA seviyesinde uyur; ses (alkış / motor) ya da LoRa uyandırma paketiyle uyanır, MOSFET üzerinden ana sistemin gücünü açar, bir uyku komutu gelene kadar açık tutar ve bu süre boyunca kendisi uyumaya devam eder.

🇬🇧 [English README](README.md)

---

## Genel bakış

Bu repo, bitirme projemin (*Ghost Sentinel*) **Nöbetçi Kontrolcü** kısmının masaüstü prototipidir. Fikir bir **heterojen güç mimarisi**:

- Küçük bir MCU (**STM32L476**) sürekli nöbette ve zamanının neredeyse tamamını **Stop 2**'de geçiriyor.
- Yüksek güçlü sistem (tam tasarımda bir **STM32H7 uçuş kontrolcüsü**, burada bir LED yük) gerçek bir olay olana kadar **enerjisiz** kalıyor.

```
 Ses sensörü ──DO──► EXTI0 ─┐
 (elektret + LM393)  AO ─► ADC1+DMA (8 kHz) ─► Goertzel + zarf ─► karar ağacı
                            │
 LoRa HAT (WOR) ──UART──► LPUART1 (LSE, Stop 2'de çalışır)
                            │
 FreeRTOS tickless idle ◄───┘── LPTIM1 (LSE) Stop 2'de zamanı tutar
                            │
                            └──► PA8 ─► IRLZ44N ─► yük ("ana güç")
```

## Özellikler

| Özellik | Uygulama |
|---|---|
| **FreeRTOS tickless idle** | Kendi yazdığım `vPortSuppressTicksAndSleep()` (`configUSE_TICKLESS_IDLE = 2`): LSE ile beslenen **LPTIM1** (2048 Hz), **Stop 2** |
| **Sesle uyanma** | Komparatör çıkışı **EXTI0**'a, titreşim kilidi, ardından akustik doğrulama |
| **Ses sınıflandırma** | TIM6 → ADC1 → DMA, 8 kHz'te 1024 örnek; zarf tepe/ortalama oranı + **Goertzel** taraması (100–3000 Hz); karar ağacı: `ALKIŞ / VURMA / MOTOR / DİĞER` |
| **LoRa ile uyanma** | SX1262 HAT (Ebyte E22) **Wake-On-Radio** modunda; **LSE ile beslenen LPUART1** start bitinde MCU'yu Stop 2'den uyandırır |
| **Ana güç anahtarlama** | PA8 → IRLZ44N alçak taraf anahtar; GPIO durumu Stop 2'de korunur |
| **Güç tutma + geri dönüş** | Uyanma olayı ana gücü **açar ve açık tutar**; güç bir geri dönüş olayıyla kapanır: LoRa `sleep`/`uyu` komutu ya da B1 butonu. 10 dakikalık güvenlik zaman aşımı gücün sonsuza kadar açık kalmasını önler |
| **Olay tabanlı tasarım** | Kesmeler sadece kuyruğa olay atar; tek bir görev durum makinesini işletir |

## Sistem mimarisi

```
 Sound module ── DO ─► EXTI0 ─┐
 (electret + LM393) ─ AO ─► ADC1 + DMA (8 kHz)
                              ▼
 LoRa E22 (WOR RX) ─ UART ─► STM32L476RG ── PA8 ─► IRLZ44N ─► main system
                     (LPUART1, wakes       (Stop 2, FreeRTOS
                      from Stop 2)          tickless + LPTIM1)
 Button B1 ─► EXTI13 ─────────┘
```

### Neden SPI, DIO1 ya da BUSY hattı yok?
SX1262, kendi işlemcisi olan bir Ebyte E22-900T22S modülünün içinde. STM32 modülle sadece UART üzerinden konuşuyor. Frekans (868.125 MHz, kanal 18), hava hızı ve Wake-On-Radio ayarları modülün register'larında duruyor ve bir kez USB üzerinden yapılıyor. Bu yüzden STM32 tarafında SPI veri yolu, DIO1 kesmesi ya da BUSY pini gerekmiyor.

## Donanım

- NUCLEO-L476RG
- 2× Waveshare SX1262 868M LoRa HAT (Ebyte E22-900T22S): biri düğümde, biri PC'de
- Ses sensörü modülü (elektret mikrofon + LM393, AO/DO çıkışları)
- IRLZ44N, LED + 330 Ω, 220 Ω, 100 kΩ

### Bağlantılar

| Sinyal | Nucleo pini | Başlık |
|---|---|---|
| Ses AO | PA0 (ADC1_IN5) | A0 |
| Ses DO | PB0 (EXTI0) | A3 |
| Ses VCC / GND | 3V3 / GND | CN6 |
| LoRa HAT "RX" (modülün çıkışı) | PC0 (LPUART1_RX) | A5 |
| LoRa HAT "TX" (modülün girişi) | PC1 (LPUART1_TX) | A4 |
| LoRa HAT 5V / GND | 5V / GND | CN6 |
| MOSFET kapısı (220 Ω seri, 100 kΩ GND'ye) | PA8 | D7 |
| Log | USART2 → ST-LINK VCP, 115200 8N1 | USB |

LPUART1: **4800 baud**, saat kaynağı **LSE**, start bitinde uyanma.

LoRa HAT (düğüm): UART jumper **B**, **M0 açık, M1 takılı** (WOR alıcı, REG3 = `0x03`), **UART 4800 baud** (REG0 = `0x42`, hava hızı 2.4k).
LoRa HAT (PC): UART jumper **A**, M0 açık, M1 takılı (WOR verici, REG3 = `0x0B`), 9600 baud'da `wake`/`uyan` ya da `sleep`/`uyu` gönder.

> Not: HAT'in Raspberry Pi başlığındaki RX/TX etiketleri **Pi'nin** bakış açısına göre yazılmış.

### Ana güç kontrolü

| Olay | Ana güç |
|---|---|
| Ses `CLAP` (alkış) ya da `MOTOR` olarak sınıflandırıldı | **AÇIK** |
| LoRa `wake` / `uyan` | **AÇIK** |
| LoRa `sleep` / `uyu` | **KAPALI** (uzaktan geri dönüş) |
| B1 butonu | aç/kapa (yerel geri dönüş) |
| Geri dönüş gelmeden 10 dk açık kaldı | **KAPALI** (güvenlik zaman aşımı) |

Güç bu olaylar arasında açık kalır; nöbetçi MCU bu sırada Stop 2'de uyumaya devam eder (PA8 durumunu korur). Tekrarlanan komut sadece `main power already ON` yazar; her kapanma logu gücün ne kadar süre açık kaldığını gösterir. Nabız (heartbeat) satırında `power=ON/OFF` görünür.

## Sonuçlar

### Akım (sadece MCU, JP6 üzerinden)

| Mod | Ölçülen |
|---|---|
| Stop 2, bare-metal | **1–2 µA** |
| FreeRTOS, tickless kapalı | ~1 mA |
| FreeRTOS + tickless + LPTIM | **20–30 µA** (~40 kat düşük) |
| Ana güç AÇIK (LED yük ~9 mA) | MCU hâlâ Stop 2'de uyuyor |
| MCU uyanık (4 MHz) | ~1.2 mA |
| IWDG açıkken, uykuda | değişmedi (multimetrede 2–30 µA) |
| Kart üzerindeki durum LED'i LD2 | ~2.5 mA → saha sürümünde kapalı |

### Görev döngüsü
- Olaysız 120 s: **0.3 s uyanık → %0.27**
- ~25 ses olayıyla 1040 s: **%0.75**

### LoRa ile uyanma
- WOR periyodu 2000 ms → uyanma gecikmesi **1–2 s**

| Yapılandırma | Sonuç | UART hatası | Stop 2 uyanması / mesaj |
|---|---|---|---|
| LPUART1 LSE, 9600 baud | mesajların çoğu bozuk | 88 / 172 bayt | – |
| LSE, 4800 baud | 7–8 / 10 uyandırdı, mesaj ortasında harf kaybı | ~5 / 73 bayt | ~14 |
| LSE, 4800 baud + 200 ms alış penceresi | **10 komut eksiksiz alındı, hepsi ana gücü açtı** | **0 / 88 bayt** | **2** |

### Ses sınıflandırma (ana güç kararı)

| Veri seti | Sonuç |
|---|---|
| Eğitim verisi | eşikler 32 örnekle ayarlandı |
| **Test verisi (yeni örnekler)** | **13/15 = %87** doğru güç kararı (1 kaçırılan alkış, 1 yanlış alarm) |

Analiz süresi: ~1.43 M çevrim ≈ 4 MHz'te 358 ms (`-O0`).

Ham verilerle tüm ölçüm kayıtları: [docs/OLCUMLER.md](docs/OLCUMLER.md)

## Güvenilirlik

- Tüm ayarlanabilir değerler (zamanlamalar, eşikler, LoRa komutları) [`Core/Inc/ghost_config.h`](Core/Inc/ghost_config.h) dosyasında; pinler `.ioc` dosyasındaki etiketlerden geliyor.
- Uygulama kodundaki her HAL çağrısı kontrol ediliyor. Kurtarılabilir hatalar sayılıp nabız satırında raporlanıyor (`err uart_rearm / rx_recover / evt_drop / snd`); ölümcül hatalarda ana güç kapatılıp MCU resetleniyor.
- IWDG (~25 s) her nabızda uygulama görevinin içinden besleniyor; görev takılırsa kart resetleniyor. Açılışta reset sebebi yazdırılıyor.
- IWDG açıkken uyku akımı önceki aralıkta kalıyor.
- Kart üzerindeki durum LED'i (LD2) ~2.5 mA çekiyor, yani uyku akımının ~100 katı. Bu yüzden saha sürümünde kapalı (`STATUS_LED_ENABLE 0`). LED kapalıyken nöbetçi, ana güç açıkken bile µA seviyesinde kalıyor.

### Hata enjeksiyonu testleri

| Test | Enjekte edilen hata | Sonuç |
|---|---|---|
| LoRa alımının kendini onarması | Alım bilerek durduruldu (`HAL_UART_AbortReceive_IT`) | Sonraki nabız (≤ 10 s) bunu fark edip alımı yeniden başlattı (`rx_recover=1`); sonraki komut kabul edildi |
| Görev kilitlenmesi | Uygulama görevinin içinde `while (1)` | Nabız gelmedi → ~25 s sonra IWDG reseti; açılışta `Reset cause: IWDG` yazdı; ana güç KAPALI olarak geri geldi |

## Öğrenilenler

1. **Aynı RF çipi ≠ uyumlu telsizler.** Waveshare USB-TO-LoRa (DTU firmware'i) ile E22 tabanlı HAT, 8 farklı hava hızında hiç haberleşmedi.
2. **LPUART saat kaynağı önemli.** PCLK1 ile LPUART Stop 2'de durur; almak ve uyandırmak için **LSE**'den beslenmeli.
3. **LSE ile 9600 baud'da bit başına sadece ~3.4 saat darbesi** düşer, gürültü/çerçeve hataları sıklaşır. Düğüm HAT ↔ MCU UART hızını **4800 baud**'a (~6.8 darbe/bit) düşürmek durumu iyileştirdi; LoRa hava hızı değişmedi. Ayrıca gürültü bayrağı geldiğinde satır tamponu atılmamalı.
4. **Baytlar arasında Stop 2'ye girmek bayt kaybettirir.** MCU her bayttan sonra Stop 2'ye dönüyordu (mesaj başına ~14 uyanma) ve mesajın ortasından harf kaybediyordu. Test için Stop 2 kapatılınca hatalar tamamen kayboldu; sorunun saat olmadığı böylece kanıtlandı. Çözüm: LPUART uyanma geri çağrısıyla başlayan ve her baytla uzayan **200 ms alış penceresi**; bu sürede boşta Stop 2 yerine sadece WFI kullanılır.
5. **WFI öncesi SysTick yarışı** sebepsiz uyanışlara yol açıyordu. SysTick durdurulduktan sonra `PENDSTSET` kontrol edilerek çözüldü.
6. **CubeMX, ADC için geçersiz bir PLLSAI1 ayarı üretti** → `Error_Handler()`. ADC saati SYSCLK'a alındı.
7. **Aşırı uyum (overfitting):** sınıflandırıcı ayarlandığı veride 22/22, yeni veride 13/15 başarı gösterdi.

## Derleme

1. Projeyi **STM32CubeIDE**'de aç (File → Import → Existing Projects into Workspace).
2. `Debug` olarak derle ve NUCLEO-L476RG'ye yükle.
3. ST-LINK sanal COM portunu 115200 baud'da aç.

| Araç | Sürüm |
|---|---|
| STM32CubeIDE | 1.19.0 |
| STM32CubeMX (IDE içinde) | 6.15.0 |
| STM32Cube FW_L4 | V1.18.2 |
| Derleyici | GNU Tools for STM32 13.3.rel1 (arm-none-eabi-gcc 13.3.1) |
| RTOS | CMSIS-RTOS2 üzerinden FreeRTOS (FW_L4 paketinden) |
| Kart | NUCLEO-L476RG |

Önemli dosyalar:
- [`Core/Inc/ghost_config.h`](Core/Inc/ghost_config.h): tüm ayarlanabilir parametreler tek yerde
- [`Core/Src/tickless_lptim.c`](Core/Src/tickless_lptim.c): LPTIM1 + Stop 2 ile tickless idle
- [`Core/Src/main.c`](Core/Src/main.c): olay işleme, ses sınıflandırma, LoRa, güç anahtarlama
- [`GhostSentinel.ioc`](GhostSentinel.ioc): CubeMX ayarlarının tamamı

## Yol haritası

- [ ] Uçuş kontrolcüsü için yüksek taraf anahtarlama (P-MOSFET + N-MOSFET sürücü + RC yumuşak başlatma)
- [ ] LoRa modülü akımı ↔ WOR periyodu ↔ gecikme
- [ ] LoRa güvenliği: testte aynı kanaldaki yabancı bir paket alındı → ağ kimliği, E22 şifreleme anahtarı, doğrulamalı komutlar
- [ ] `-O2` ile analiz süresi, daha az Goertzel frekansı / FFT karşılaştırması
- [ ] MAVLink üzerinden PX4 uçuş kontrolcüsü entegrasyonu

## Lisans

MIT
