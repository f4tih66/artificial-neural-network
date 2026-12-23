// Process.cpp - Yardımcı fonksiyonlar
#include "Process.h"
#include <cstdlib>
#include <cmath>

float* init_array_random(int uzunluk) {
    float* dizi = new float[uzunluk];
    for (int i = 0; i < uzunluk; i++) {
        dizi[i] = ((float)rand() / RAND_MAX) - 0.5f;
    }
    return dizi;
}//init_array_random

void Z_Score_Parameters(float* x, int adet, int boyut, float* ortalama, float* sapma) {
    float* toplam = new float[boyut];
    int i, j;
    for (i = 0; i < boyut; i++) {
        ortalama[i] = 0.0;
        sapma[i] = 0.0;
        toplam[i] = 0.0;
    }
    for (i = 0; i < adet; i++) {
        for (j = 0; j < boyut; j++) {
            toplam[j] += x[i * boyut + j];
        }
    }
    for (i = 0; i < boyut; i++) {
        ortalama[i] = toplam[i] / float(adet);
    }

    for (i = 0; i < adet; i++) {
        for (j = 0; j < boyut; j++) {
            sapma[j] += ((x[i * boyut + j] - ortalama[j]) * (x[i * boyut + j] - ortalama[j]));
        }
    }

    for (j = 0; j < boyut; j++) {
        sapma[j] = sqrt(sapma[j] / float(adet));
        if (sapma[j] < 0.001f) {
            sapma[j] = 1.0f;   // tüm örnekler aynıysa sıfıra bölmeyi önle
        }
    }
    delete[] toplam;
}//Z_Score_Parameters

void Shuffle(int* sira, int n) {
    // Her epokta örnekler farklı sırada verilir. Böylece eğitim, noktaların
    // elle girilme sırasına (ör. önce hep 1. sınıf) bağlı kalmaz.
    for (int i = n - 1; i > 0; i--) {
        int j = rand() % (i + 1);
        int gecici = sira[i];
        sira[i] = sira[j];
        sira[j] = gecici;
    }
}//Shuffle
