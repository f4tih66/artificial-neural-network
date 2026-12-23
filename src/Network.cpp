// Network.cpp - İleri yayılım, eğitim (delta kuralı / geri yayılım), momentum
#include "Network.h"
#include "Process.h"
#include <cmath>
#include <cstdlib>

// Aktivasyon fonksiyonu
float f_net(float netDegeri, int tur) {
    if (tur == BIPOLAR) {
        return 2.0f / (1.0f + exp(-netDegeri)) - 1.0f;
    }
    if (tur == UNIPOLAR) {
        return 1.0f / (1.0f + exp(-netDegeri));
    }
    return netDegeri;   // LINEAR
}

// Aktivasyon fonksiyonunun türevi (nöron çıkışı cinsinden)
float f_net_der(float cikisDegeri, int tur) {
    if (tur == BIPOLAR) {
        return 0.5f * (1.0f - cikisDegeri * cikisDegeri);   // f' = 1/2 (1 - o^2)
    }
    if (tur == UNIPOLAR) {
        return cikisDegeri * (1.0f - cikisDegeri);          // f' = o (1 - o)
    }
    return 1.0f;                                            // LINEAR: f' = 1
}

void Create_Network(Network& ag, int girisBoyutu, int* gizli, int gizliKatmanSayisi, int cikisSayisi,
                    int gizliAktivasyon, int cikisAktivasyon) {
    Delete_Network(ag);
    ag.katmanSayisi = gizliKatmanSayisi + 1;
    ag.gizliAktivasyon = gizliAktivasyon;
    ag.cikisAktivasyon = cikisAktivasyon;

    ag.katmanBoyutu = new int[ag.katmanSayisi + 1];
    ag.katmanBoyutu[0] = girisBoyutu;
    for (int i = 0; i < gizliKatmanSayisi; i++) {
        ag.katmanBoyutu[i + 1] = gizli[i];
    }
    ag.katmanBoyutu[ag.katmanSayisi] = cikisSayisi;

    ag.agirlik = new float*[ag.katmanSayisi];
    ag.bias = new float*[ag.katmanSayisi];
    ag.oncekiDegisimW = new float*[ag.katmanSayisi];
    ag.oncekiDegisimB = new float*[ag.katmanSayisi];
    ag.delta = new float*[ag.katmanSayisi];
    ag.cikis = new float*[ag.katmanSayisi + 1];
    ag.cikis[0] = new float[girisBoyutu];

    for (int l = 0; l < ag.katmanSayisi; l++) {
        int girisSayisi = ag.katmanBoyutu[l];
        int noronSayisi = ag.katmanBoyutu[l + 1];
        ag.agirlik[l] = init_array_random(noronSayisi * girisSayisi);
        ag.bias[l] = init_array_random(noronSayisi);
        ag.oncekiDegisimW[l] = new float[noronSayisi * girisSayisi];
        ag.oncekiDegisimB[l] = new float[noronSayisi];
        ag.delta[l] = new float[noronSayisi];
        ag.cikis[l + 1] = new float[noronSayisi];
    }
    Reset_Momentum(ag);
}

void Delete_Network(Network& ag) {
    if (ag.katmanSayisi == 0) {
        return;
    }
    for (int l = 0; l < ag.katmanSayisi; l++) {
        delete[] ag.agirlik[l];
        delete[] ag.bias[l];
        delete[] ag.oncekiDegisimW[l];
        delete[] ag.oncekiDegisimB[l];
        delete[] ag.delta[l];
    }
    for (int l = 0; l <= ag.katmanSayisi; l++) {
        delete[] ag.cikis[l];
    }
    delete[] ag.agirlik;
    delete[] ag.bias;
    delete[] ag.oncekiDegisimW;
    delete[] ag.oncekiDegisimB;
    delete[] ag.delta;
    delete[] ag.cikis;
    delete[] ag.katmanBoyutu;
    ag = Network();   // tüm işaretçiler nullptr, katmanSayisi = 0
}

void Reset_Momentum(Network& ag) {
    for (int l = 0; l < ag.katmanSayisi; l++) {
        int girisSayisi = ag.katmanBoyutu[l];
        int noronSayisi = ag.katmanBoyutu[l + 1];
        for (int i = 0; i < noronSayisi * girisSayisi; i++) {
            ag.oncekiDegisimW[l][i] = 0.0f;
        }
        for (int k = 0; k < noronSayisi; k++) {
            ag.oncekiDegisimB[l][k] = 0.0f;
        }
    }
}

// İleri yayılım. Her katman için:  net_k = sum_j( w_kj * x_j ) + b_k ,   o_k = f(net_k)
float* Forward(Network& ag, float* x) {
    for (int j = 0; j < ag.katmanBoyutu[0]; j++) {
        ag.cikis[0][j] = x[j];
    }

    for (int l = 0; l < ag.katmanSayisi; l++) {
        int girisBoyutu = ag.katmanBoyutu[l];
        int noronSayisi = ag.katmanBoyutu[l + 1];
        int aktivasyon = (l == ag.katmanSayisi - 1) ? ag.cikisAktivasyon : ag.gizliAktivasyon;
        for (int k = 0; k < noronSayisi; k++) {
            float netDegeri = 0.0f;
            for (int j = 0; j < girisBoyutu; j++) {
                netDegeri += ag.agirlik[l][k * girisBoyutu + j] * ag.cikis[l][j];
            }
            netDegeri += ag.bias[l][k];
            ag.cikis[l + 1][k] = f_net(netDegeri, aktivasyon);
        }
    }
    return ag.cikis[ag.katmanSayisi];
}

int Test_Forward(Network& ag, float* x) {
    float* cikislar = Forward(ag, x);
    int cikisSayisi = ag.katmanBoyutu[ag.katmanSayisi];
    if (cikisSayisi == 1) {
        // tek çıkış: bipolarda eşik 0, unipolarda 0.5
        float esik = (ag.cikisAktivasyon == UNIPOLAR) ? 0.5f : 0.0f;
        if (cikislar[0] > esik) {
            return 0;
        } else {
            return 1;
        }
    }
    // birden fazla çıkış: en büyük çıkışı veren nöronun sınıfı
    int enBuyukIndis = 0;
    for (int k = 1; k < cikisSayisi; k++) {
        if (cikislar[k] > cikislar[enBuyukIndis]) {
            enBuyukIndis = k;
        }
    }
    return enBuyukIndis;
}

float Desired(float hedef, int k, int cikisSayisi, int aktivasyon, bool regresyon) {
    if (regresyon) {
        return hedef;
    }
    float yuksek = 1.0f;
    float dusuk = (aktivasyon == UNIPOLAR) ? 0.0f : -1.0f;
    if (cikisSayisi == 1) {   // 2 sınıf, tek nöron
        return (hedef == 0) ? yuksek : dusuk;
    }
    return ((int)hedef == k) ? yuksek : dusuk;
}

// Tek katmanlı ağın eğitimi - delta öğrenme kuralı:
//   delta_k = (d_k - o_k) * f'(net_k)
//   w_kj    = w_kj + ogrenme_katsayisi * delta_k * x_j  + momentum * dw_kj(önceki)
//   b_k     = b_k  + ogrenme_katsayisi * delta_k        + momentum * db_k(önceki)
float Train_Single_Layer(Network& ag, float* ornekler, float* hedefler, int ornekSayisi,
                         bool regresyon, float ogrenme_katsayisi, float momentum) {
    int girisBoyutu = ag.katmanBoyutu[0];
    int sinifSayisi = ag.katmanBoyutu[1];
    int aktivasyon = ag.cikisAktivasyon;
    float* agirlik = ag.agirlik[0];
    float* bias = ag.bias[0];
    float* oncekiDegisimW = ag.oncekiDegisimW[0];
    float* oncekiDegisimB = ag.oncekiDegisimB[0];

    float* netDegeri = new float[sinifSayisi];
    float* cikis = new float[sinifSayisi];
    float* turev = new float[sinifSayisi];
    int* sira = new int[ornekSayisi];
    for (int i = 0; i < ornekSayisi; i++) {
        sira[i] = i;
    }
    Shuffle(sira, ornekSayisi);

    float toplam_hata = 0.0f;
    for (int s = 0; s < ornekSayisi; s++) {
        int ornekNo = sira[s];

        // ileri yayılım
        for (int k = 0; k < sinifSayisi; k++) {
            netDegeri[k] = 0.0f;
            for (int j = 0; j < girisBoyutu; j++) {
                netDegeri[k] += agirlik[k * girisBoyutu + j] * ornekler[ornekNo * girisBoyutu + j];
            }
            netDegeri[k] += bias[k];
            cikis[k] = f_net(netDegeri[k], aktivasyon);
            turev[k] = f_net_der(cikis[k], aktivasyon);
        }

        // ağırlık güncelleme
        for (int k = 0; k < sinifSayisi; k++) {
            float d = Desired(hedefler[ornekNo], k, sinifSayisi, aktivasyon, regresyon);
            float hata = d - cikis[k];
            float delta = hata * turev[k];
            for (int j = 0; j < girisBoyutu; j++) {
                float degisimW = ogrenme_katsayisi * delta * ornekler[ornekNo * girisBoyutu + j]
                               + momentum * oncekiDegisimW[k * girisBoyutu + j];
                agirlik[k * girisBoyutu + j] += degisimW;
                oncekiDegisimW[k * girisBoyutu + j] = degisimW;
            }
            float degisimB = ogrenme_katsayisi * delta + momentum * oncekiDegisimB[k];
            bias[k] += degisimB;
            oncekiDegisimB[k] = degisimB;
            toplam_hata += 0.5f * hata * hata;
        }
    }
    toplam_hata /= ornekSayisi;

    delete[] netDegeri;
    delete[] cikis;
    delete[] turev;
    delete[] sira;
    return toplam_hata;
}

// Çok katmanlı ağın eğitimi - geri yayılım (backpropagation):
//   çıkış katmanı : delta_k = (d_k - o_k) * f'(net_k)
//   gizli katman  : delta_j = f'(net_j) * sum_k( delta_k * w_kj )   (hata geriye yayılır)
//   güncelleme    : w_kj = w_kj + ogrenme_katsayisi * delta_k * o_j + momentum * dw_kj(önceki)
float Train_Multi_Layer(Network& ag, float* ornekler, float* hedefler, int ornekSayisi,
                        bool regresyon, float ogrenme_katsayisi, float momentum) {
    int L = ag.katmanSayisi;
    int girisBoyutu = ag.katmanBoyutu[0];
    int cikisSayisi = ag.katmanBoyutu[L];

    int* sira = new int[ornekSayisi];
    for (int i = 0; i < ornekSayisi; i++) {
        sira[i] = i;
    }
    Shuffle(sira, ornekSayisi);

    float toplam_hata = 0.0f;
    for (int s = 0; s < ornekSayisi; s++) {
        int ornekNo = sira[s];

        // ileri yayılım
        float* o = Forward(ag, &ornekler[ornekNo * girisBoyutu]);

        // çıkış katmanının hata terimi
        for (int k = 0; k < cikisSayisi; k++) {
            float d = Desired(hedefler[ornekNo], k, cikisSayisi, ag.cikisAktivasyon, regresyon);
            float hata = d - o[k];
            ag.delta[L - 1][k] = hata * f_net_der(o[k], ag.cikisAktivasyon);
            toplam_hata += 0.5f * hata * hata;
        }

        // hata terimini gizli katmanlara geriye doğru yay (ağırlıklar değişmeden önce)
        for (int l = L - 1; l > 0; l--) {
            int girisSayisi = ag.katmanBoyutu[l];        // bu gizli katmandaki nöron sayısı
            int sonrakiSayisi = ag.katmanBoyutu[l + 1];  // bir sonraki katmanın nöron sayısı
            for (int j = 0; j < girisSayisi; j++) {
                float toplam = 0.0f;
                for (int k = 0; k < sonrakiSayisi; k++) {
                    toplam += ag.delta[l][k] * ag.agirlik[l][k * girisSayisi + j];
                }
                ag.delta[l - 1][j] = toplam * f_net_der(ag.cikis[l][j], ag.gizliAktivasyon);
            }
        }

        // tüm katmanlarda ağırlık ve bias güncelleme (momentum ile)
        for (int l = 0; l < L; l++) {
            int girisSayisi = ag.katmanBoyutu[l];
            int noronSayisi = ag.katmanBoyutu[l + 1];
            for (int k = 0; k < noronSayisi; k++) {
                for (int j = 0; j < girisSayisi; j++) {
                    float degisimW = ogrenme_katsayisi * ag.delta[l][k] * ag.cikis[l][j]
                                   + momentum * ag.oncekiDegisimW[l][k * girisSayisi + j];
                    ag.agirlik[l][k * girisSayisi + j] += degisimW;
                    ag.oncekiDegisimW[l][k * girisSayisi + j] = degisimW;
                }
                float degisimB = ogrenme_katsayisi * ag.delta[l][k] + momentum * ag.oncekiDegisimB[l][k];
                ag.bias[l][k] += degisimB;
                ag.oncekiDegisimB[l][k] = degisimB;
            }
        }
    }
    toplam_hata /= ornekSayisi;
    delete[] sira;
    return toplam_hata;
}

float Train_Epoch(Network& ag, float* ornekler, float* hedefler, int ornekSayisi,
                  bool regresyon, float ogrenme_katsayisi, float momentum) {
    if (ag.katmanSayisi == 1) {
        return Train_Single_Layer(ag, ornekler, hedefler, ornekSayisi, regresyon, ogrenme_katsayisi, momentum);
    }
    return Train_Multi_Layer(ag, ornekler, hedefler, ornekSayisi, regresyon, ogrenme_katsayisi, momentum);
}

// Hata hedefin altına inene veya maks_epok'a ulaşılana kadar eğit
float* train_fcn(Network& ag, float* ornekler, float* hedefler, int ornekSayisi, bool regresyon,
                 float ogrenme_katsayisi, float momentum, float min_hata, int maks_epok, int& epok) {
    float* hataDizisi = new float[maks_epok];
    float toplam_hata;
    epok = 0;
    do {
        toplam_hata = Train_Epoch(ag, ornekler, hedefler, ornekSayisi, regresyon, ogrenme_katsayisi, momentum);
        hataDizisi[epok] = toplam_hata;
        epok++;
        if (!std::isfinite(toplam_hata)) {
            break;   // ıraksadı (öğrenme oranı çok büyük)
        }
    } while (toplam_hata > min_hata && epok < maks_epok);
    return hataDizisi;
}
