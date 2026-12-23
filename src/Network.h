// Network.h - Tam bağlantılı (fully connected) yapay sinir ağı
// BIL3027 Yapay Sinir Ağları - Proje
//
// Tek katmanlı ağ : gizli katman yok, girişler doğrudan çıkış nöronlarına bağlı
// Çok katmanlı ağ : giriş -> gizli katman(lar) -> çıkış
// Eğitim          : danışmanlı, her örnekten sonra ağırlık güncellenir (online),
//                   delta öğrenme kuralı / geri yayılım (backpropagation) + momentum
#pragma once

// Aktivasyon fonksiyonu türleri
#define BIPOLAR  0   // f(net) = 2 / (1 + e^-net) - 1      çıkış (-1, 1)
#define UNIPOLAR 1   // f(net) = 1 / (1 + e^-net)          çıkış ( 0, 1)
#define LINEAR   2   // f(net) = net                       (regresyon çıkışı)

float f_net(float netDegeri, int tur);
float f_net_der(float cikisDegeri, int tur);   // türev, nöron çıkışı (fnet) cinsinden

struct Network {
    int katmanSayisi = 0;           // ağırlık katmanı sayısı (gizli katman sayısı + 1). 0 = ağ kurulmadı
    int* katmanBoyutu = nullptr;    // katmanSayisi+1 eleman: [0] = giriş boyutu, [katmanSayisi] = çıkış sayısı
    int gizliAktivasyon = BIPOLAR;  // gizli katman aktivasyonu
    int cikisAktivasyon = BIPOLAR;  // çıkış katmanı aktivasyonu

    // l. ağırlık katmanı (l = 0 .. katmanSayisi-1), katmanBoyutu[l] girişten katmanBoyutu[l+1] nörona:
    //   agirlik[l][k * katmanBoyutu[l] + j] : l. katmanın k. nöronunun j. girişinin ağırlığı
    //   bias[l][k]                          : k. nöronun bias değeri
    float** agirlik = nullptr;
    float** bias = nullptr;
    float** oncekiDegisimW = nullptr;  // momentum için bir önceki ağırlık değişimi
    float** oncekiDegisimB = nullptr;
    float** cikis = nullptr;           // cikis[0] = giriş, cikis[l+1] = l. ağırlık katmanının nöron çıkışları
    float** delta = nullptr;           // delta[l][k] = l. ağırlık katmanındaki k. nöronun hata terimi
};

// Ağı kurar, ağırlıklara rastgele ilk değer verir (srand ile tohum dışarıda verilir)
// gizli: her gizli katmandaki nöron sayısı (gizliKatmanSayisi = 0 ise tek katmanlı ağ)
void Create_Network(Network& ag, int girisBoyutu, int* gizli, int gizliKatmanSayisi, int cikisSayisi,
                    int gizliAktivasyon, int cikisAktivasyon);
void Delete_Network(Network& ag);
void Reset_Momentum(Network& ag);

// İleri yayılım: x girişi için çıkış katmanının değerlerini döndürür
float* Forward(Network& ag, float* x);

// Sınıflandırma kararı: hangi sınıf? (tek çıkışta: çıkış > orta değer ise 0. sınıf)
int Test_Forward(Network& ag, float* x);

// İstenen çıkış (d):
//   regresyon     : hedef değerin kendisi
//   sınıflandırma : doğru sınıfın nöronu için +1, diğerleri için -1 (unipolarda 0)
float Desired(float hedef, int k, int cikisSayisi, int aktivasyon, bool regresyon);

// Tek bir epok eğitim (tüm örnekler bir kez, karışık sırada).
// ornekler : ornekSayisi * girisBoyutu, hedefler : sınıflandırmada etiket (0,1,2..), regresyonda hedef değer
// Geri dönüş: epok boyunca ortalama hata  E = 1/N * toplam( 1/2 * (d - o)^2 )
float Train_Single_Layer(Network& ag, float* ornekler, float* hedefler, int ornekSayisi,
                         bool regresyon, float ogrenme_katsayisi, float momentum);
float Train_Multi_Layer(Network& ag, float* ornekler, float* hedefler, int ornekSayisi,
                        bool regresyon, float ogrenme_katsayisi, float momentum);
float Train_Epoch(Network& ag, float* ornekler, float* hedefler, int ornekSayisi,
                  bool regresyon, float ogrenme_katsayisi, float momentum);

// Hata hedefin altına inene veya maks_epok'a ulaşılana kadar eğitir.
// Her epok'un hatasını tutan dizi döner (delete[] ile silinmeli), epok sayısı epok'a yazılır.
float* train_fcn(Network& ag, float* ornekler, float* hedefler, int ornekSayisi, bool regresyon,
                 float ogrenme_katsayisi, float momentum, float min_hata, int maks_epok, int& epok);
