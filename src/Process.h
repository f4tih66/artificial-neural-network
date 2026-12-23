// Process.h - Yardımcı fonksiyonlar (hocanın örnek projesindeki Process.h ile aynı mantık)
#pragma once

// [-0.5, 0.5] aralığında rastgele değerlerle dizi oluşturur (ağırlıkların ilk değeri)
float* init_array_random(int uzunluk);

// z-score normalizasyon parametreleri: her boyut için ortalama (mean) ve standart sapma (std)
// x : Size * dim boyutunda örnek dizisi
void Z_Score_Parameters(float* x, int adet, int boyut, float* ortalama, float* sapma);

// Örneklerin eğitime giriş sırasını karıştırır (sira dizisi 0..n-1 sayılarını tutar)
void Shuffle(int* sira, int n);
