# Artificial Neural Network (Yapay Sinir Ağı)

Hazır bir yapay zekâ kütüphanesi kullanmadan, sıfırdan C++ ile yazılmış tam bağlantılı yapay sinir ağı ve Windows arayüzü.
Fareyle düzleme nokta eklenir, ağ eğitilir, karar bölgeleri ve hata grafiği ekranda görülür.

BIL3027 Yapay Sinir Ağları dersi dönem projesidir.

![Çok katmanlı ağ ile 4 sınıflı sınıflandırma](ekran_goruntuleri/cok_katman_siniflandirma.png)

## Özellikler

- **Tek katmanlı ağ:** delta öğrenme kuralı ile sınıflandırma ve regresyon
- **Çok katmanlı ağ:** istenen sayıda gizli katman, geri yayılım (backpropagation)
- **Momentum:** aynı başlangıç ağırlıklarıyla momentumlu / momentumsuz eğitim karşılaştırması
- Bipolar ve unipolar sigmoid aktivasyon, regresyonda doğrusal çıkış
- z-score normalizasyonu, her epokta karıştırılan örnek sırası
- Eğitimi canlı izleme, veriyi dosyaya kaydetme / yükleme, hata değerlerini CSV olarak kaydetme

## Derleme ve çalıştırma

Windows ile Visual Studio (Desktop development with C++) veya MinGW-w64 gerekir.

```bat
run.bat
```

Yalnızca derlemek için `build.bat` kullanılır; program `build\YSA.exe` olarak oluşur.
Visual Studio'da klasörü açıp `CMakeLists.txt` ile, VS Code'da `F5` ile de çalıştırılabilir.

## Kullanım

1. **Veri Yükle** ile `ornek_veriler` klasöründen bir dosya seçin veya sol tıkla nokta ekleyin (sağ tık siler).
2. Problem türünü ve gizli katmanları seçin. Nöron sayıları boşluk veya virgülle ayrılır: `10 10` iki gizli katmandır, boş bırakılırsa ağ tek katmanlı olur.
3. **Ağı Kur**, ardından **Eğit** düğmesine basın.

Eğitim sürerken noktalar ve ağ seçimleri kilitlidir; değiştirmek için önce **Durdur** düğmesine basın.

## Örnek sonuçlar

| Deney | Veri dosyası | Ağ | η | α | Sonuç |
|---|---|---|---|---|---|
| Tek katman, 4 sınıf | `4sinif_dogrusal.txt` | 2-4 | 0.1 | 0 | 164 epok, eğitim doğruluğu %100 |
| Çok katman, 4 sınıf | `4sinif_dogrusal_olmayan.txt` | 2-10-10-4 | 0.1 | 0 | 1875 epok, eğitim doğruluğu %100 |
| XOR, tek katman | `2_1_xor_2sinif.txt` | 2-1 | 0.1 | 0 | Öğrenemez (%42.5), doğrusal ayrılamaz |
| XOR, çok katman | `2_1_xor_2sinif.txt` | 2-10-10-1 | 0.1 | 0 | 123 epok, eğitim doğruluğu %100 |
| Sinüs regresyonu | `2_2_sinus_regresyon.txt` | 1-12-12-1 | 0.02 | 0 | 3000 epok, hata 0.0051 |
| Momentum | `2_1_xor_2sinif.txt` | 2-10-10-1 | 0.02 | 0 → 0.8 | 473 → 106 epok (4.46 kat hızlı) |

Başlangıç ağırlıkları rastgele olduğu için epok sayıları her çalıştırmada değişir. Çok katmanlı 4 sınıf deneyi bazı başlangıçlarda hedef hataya ulaşamayabilir. Doğruluklar eğitim verisi üzerindedir; ayrı bir test kümesi kullanılmamıştır.

![Çok katmanlı ağ ile regresyon](ekran_goruntuleri/cok_katman_regresyon.png)

![Momentum karşılaştırması](ekran_goruntuleri/momentum_karsilastirma.png)

## Dosyalar

| Dosya | İçerik |
|---|---|
| `src/Network.cpp`, `src/Network.h` | Ağın kurulması, ileri yayılım, delta kuralı, geri yayılım, momentum |
| `src/Process.cpp`, `src/Process.h` | Rastgele ağırlık, z-score normalizasyonu, karıştırma |
| `src/main.cpp` | Win32 arayüzü ve çizimler |
| `ornek_veriler/` | Hazır veri kümeleri |
