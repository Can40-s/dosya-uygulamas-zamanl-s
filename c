#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <time.h>   

#define BLOK_BOYUTU 512
#define BLOK_SAYISI 1024
#define MAKS_DOSYA 64
#define DOSYA_ADI_UZUNLUK 16
#define FAT_BOS 0
#define FAT_SONU -1

typedef struct {
    char ad[DOSYA_ADI_UZUNLUK];
    int32_t baslangic_blok;
    int32_t boyut;
    bool kullaniliyor;
} DizinGirdisi;

int32_t FAT_tablosu[BLOK_SAYISI];
DizinGirdisi dizin[MAKS_DOSYA];
FILE *disk_dosyasi;

void performans_raporu(clock_t basla, clock_t bitis, const char* islem) {
    double sure_ms = ((double)(bitis - basla) / CLOCKS_PER_SEC) * 1000.0;
    printf(">>> %s islemi %.15f ms sürdü.\n", islem, sure_ms);
}

void dosya_sistemini_baslat() {
    int i;
    for (i = 0; i < BLOK_SAYISI; i++) FAT_tablosu[i] = FAT_BOS;
    for (i = 0; i < MAKS_DOSYA; i++) dizin[i].kullaniliyor = false;

    disk_dosyasi = fopen("disk.img", "rb+");
    if (!disk_dosyasi) {
        disk_dosyasi = fopen("disk.img", "wb+");
        if (!disk_dosyasi) exit(1);
        char sifir[BLOK_BOYUTU] = {0};
        for (i = 0; i < BLOK_SAYISI; i++) fwrite(sifir, 1, BLOK_BOYUTU, disk_dosyasi);
    }
}

int bos_blok_bul() {
    int i;
    for (i = 0; i < BLOK_SAYISI; i++) if (FAT_tablosu[i] == FAT_BOS) return i;
    return -1;
}

int bos_dizin_bul() {
    int i;
    for (i = 0; i < MAKS_DOSYA; i++) if (!dizin[i].kullaniliyor) return i;
    return -1;
}

void dosya_olustur(const char *ad) {
    clock_t basla = clock();

    int yer = bos_dizin_bul();
    if (yer < 0) { printf("Dizin dolu!\n"); return; }
    int blok = bos_blok_bul();
    if (blok < 0) { printf("Disk dolu!\n"); return; }

    strcpy(dizin[yer].ad, ad);
    dizin[yer].baslangic_blok = blok;
    dizin[yer].boyut = 0;
    dizin[yer].kullaniliyor = true;
    FAT_tablosu[blok] = FAT_SONU;

    clock_t bitis = clock();
    printf("Dosya '%s' olusturuldu.\n", ad);
    performans_raporu(basla, bitis, "Dosya olusturma");
}

void dosyaya_yaz(const char *ad, const char *veri) {
    clock_t basla = clock();

    int i;
    for (i = 0; i < MAKS_DOSYA; i++) {
        if (dizin[i].kullaniliyor && strcmp(dizin[i].ad, ad) == 0) {
            int mevcut = dizin[i].baslangic_blok;
            int veri_uzunluk = strlen(veri);
            dizin[i].boyut = veri_uzunluk;

            int offset = 0;
            while (offset < veri_uzunluk) {
                fseek(disk_dosyasi, mevcut * BLOK_BOYUTU, SEEK_SET);
                int yazilacak = (veri_uzunluk - offset > BLOK_BOYUTU)
                                ? BLOK_BOYUTU
                                : veri_uzunluk - offset;

                fwrite(veri + offset, 1, yazilacak, disk_dosyasi);
                offset += BLOK_BOYUTU;

                if (offset < veri_uzunluk) {
                    int sonraki = bos_blok_bul();
                    if (sonraki == -1) { printf("Disk dolu!\n"); return; }
                    FAT_tablosu[mevcut] = sonraki;
                    mevcut = sonraki;
                    FAT_tablosu[mevcut] = FAT_SONU;
                }
            }

            clock_t bitis = clock();
            printf("Dosyaya yazildi: %s\n", ad);
            performans_raporu(basla, bitis, "Dosya yazma");
            return;
        }
    }

    printf("Dosya bulunamadi: %s\n", ad);
}

void dosya_oku(const char *ad) {
    clock_t basla = clock();

    int i;
    for (i = 0; i < MAKS_DOSYA; i++) {
        if (dizin[i].kullaniliyor && strcmp(dizin[i].ad, ad) == 0) {
            int mevcut = dizin[i].baslangic_blok;
            int kalan = dizin[i].boyut;
            char buffer[BLOK_BOYUTU+1];
            int okunacak;

            printf("Icerik: ");
            while (mevcut != FAT_SONU && kalan > 0) {
                okunacak = (kalan > BLOK_BOYUTU ? BLOK_BOYUTU : kalan);
                fseek(disk_dosyasi, mevcut * BLOK_BOYUTU, SEEK_SET);
                fread(buffer, 1, okunacak, disk_dosyasi);
                buffer[okunacak] = '\0';
                printf("%s", buffer);
                kalan -= okunacak;
                mevcut = FAT_tablosu[mevcut];
            }
            printf("\n");

            clock_t bitis = clock();
            performans_raporu(basla, bitis, "Dosya okuma");
            return;
        }
    }

    printf("Dosya bulunamadi: %s\n", ad);
}

void dosya_sil(const char *ad) {
    clock_t basla = clock();

    int i;
    for (i = 0; i < MAKS_DOSYA; i++) {
        if (dizin[i].kullaniliyor && strcmp(dizin[i].ad, ad) == 0) {
            int mevcut = dizin[i].baslangic_blok;
            int sonraki;
            while (mevcut != FAT_SONU) {
                sonraki = FAT_tablosu[mevcut];
                FAT_tablosu[mevcut] = FAT_BOS;
                mevcut = sonraki;
            }
            dizin[i].kullaniliyor = false;

            clock_t bitis = clock();
            printf("Dosya silindi: %s\n", ad);
            performans_raporu(basla, bitis, "Dosya silme");
            return;
        }
    }

    printf("Dosya bulunamadi: %s\n", ad);
}

void dosyalari_listele() {
    clock_t basla = clock();

    int i;
    printf("Dosyalar:\n");
    for (i = 0; i < MAKS_DOSYA; i++) {
        if (dizin[i].kullaniliyor)
            printf("%s (%d bytes)\n", dizin[i].ad, dizin[i].boyut);
    }

    clock_t bitis = clock();
    performans_raporu(basla, bitis, "Dosya listeleme");
}

int main() {
    dosya_sistemini_baslat();

    int secim;
    char dosya_adi[DOSYA_ADI_UZUNLUK];
    char veri[1024];

    while (1) {
        printf("\n--- Basit FAT Dosya Sistemi ---\n");
        printf("1. Dosya olustur\n");
        printf("2. Dosyaya yaz\n");
        printf("3. Dosya oku\n");
        printf("4. Dosya sil\n");
        printf("5. Dosyalari listele\n");
        printf("6. Cikis\n");
        printf("Seciminiz: ");
        scanf("%d", &secim);
        getchar();

        switch(secim) {
            case 1:
                printf("Dosya adi: ");
                scanf("%15s", dosya_adi);
                getchar();
                dosya_olustur(dosya_adi);
                break;

            case 2:
                printf("Dosya adi: ");
                scanf("%15s", dosya_adi);
                getchar();
                printf("Yazilacak veri: ");
                fgets(veri, sizeof(veri), stdin);
                veri[strcspn(veri, "\n")] = '\0';
                dosyaya_yaz(dosya_adi, veri);
                break;

            case 3:
                printf("Dosya adi: ");
                scanf("%15s", dosya_adi);
                getchar();
                dosya_oku(dosya_adi);
                break;

            case 4:
                printf("Dosya adi: ");
                scanf("%15s", dosya_adi);
                getchar();
                dosya_sil(dosya_adi);
                break;

            case 5:
                dosyalari_listele();
                break;

            case 6:
                printf("Cikis yapiliyor...\n");
                fclose(disk_dosyasi);
                return 0;

            default:
                printf("Gecersiz secim!\n");
        }
    }
}
