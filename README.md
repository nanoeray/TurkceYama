# TurkceYama — GTA VI Türkçe Yama (ScriptHookVI modu)

GTA VI'nın menülerini, altyazılarını ve oyun içi metinlerini Türkçe gösteren bir **ScriptHookVI** modudur.
Oyun dosyalarına dokunmaz: oyun bir metni ekrana getirmek için aradığında araya girer, o metnin çevirisi
varsa Türkçesini, yoksa oyunun kendi metnini verir. Modu silince oyun eski hâline döner.

> **Bu mod tek başına çalışmaz, ScriptHookVI gerektirir.** Önce ScriptHookVI kurulu olmalı.

## ScriptHookVI neden gerekli?

ScriptHookVI, GTA V'teki ScriptHookV'nin karşılığıdır: oyuna modları yükleyen çekirdektir.

- Oyun açılırken `mods\` klasöründeki her modu (`.asi`) kendisi yükler. ScriptHookVI yoksa
  `TurkceYama.asi` hiç yüklenmez; oyun İngilizce açılır.
- Moda, oyunun bellekte nereye yüklendiğini o bildirir. TurkceYama metin arama çağrısını bu bilgiyle bulur.
- Oyun klasörüne yalnızca ScriptHookVI'nın iki dosyası konur; modların hepsi `mods\` altında, her biri
  kendi klasöründe durur. Böylece yama oyunun kendi dosyalarının arasına karışmaz, başka modlarla
  (ör. trainer) yan yana çalışır ve tek klasörü silerek kaldırılır.

ScriptHookVI'yı buradan indirin: **https://github.com/nanoeray/ScriptHookVI** ([son sürüm](https://github.com/nanoeray/ScriptHookVI/releases/latest))

## Kurulum

1. ScriptHookVI'yı kurun (`xinput1_4.dll` ve `ScriptHookVI.dll` oyun klasöründe, `darner.exe`'nin yanında olmalı).
2. Bu deponun [Releases](../../releases) sayfasından `TurkceYama.zip` dosyasını indirin.
3. Zip'in içindeki `mods` klasörünü oyun klasörüne çıkarın. Sonuç şöyle görünmeli:

```
Game\
├─ darner.exe
├─ xinput1_4.dll              (ScriptHookVI)
├─ ScriptHookVI.dll           (ScriptHookVI)
└─ mods\
   ├─ ScriptHookVI\
   └─ TurkceYama\
      ├─ TurkceYama.asi
      ├─ 01_ui_prompts.tsv    (çeviri dosyaları)
      └─ ...
```

4. Oyunu başlatın. Menüler Türkçe geliyorsa yama çalışıyordur.

`TurkceYama.asi` mutlaka `mods\TurkceYama\` klasörünün içinde olmalı; ScriptHookVI, `mods\` içine
doğrudan atılmış `.asi` dosyalarını bilerek yüklemez.

### Eski `winmm.dll` yamasını kullanıyorsanız

Aynı işi yapan eski `winmm.dll` yaması oyun klasöründe duruyorsa önce onu kaldırın (silin ya da başka
bir yere taşıyın). İkisi aynı anda kurulursa TurkceYama bunu fark eder, hiçbir şeyi değiştirmez ve
log dosyasına yazar.

## Kaldırma

`mods\TurkceYama` klasörünü silin. Geçici olarak kapatmak için klasörün adını `_TurkceYama` yapın
ya da ini dosyasında `enabled=0` yazın.

## Ayarlar — `mods\TurkceYama\TurkceYama.ini`

Dosya ilk çalıştırmada kendiliğinden oluşur. Değişiklikler oyunu yeniden başlatınca geçerli olur.

| Ayar | Varsayılan | Anlamı |
|---|---|---|
| `enabled` | `1` | `1` = Türkçe, `0` = yama kapalı (özgün İngilizce) |
| `safe_font` | `1` | `1` = oyun fontunda bulunmayan harfler değiştirilir: ğ→g, ş→s, ı→i, İ→I (ç, ö, ü korunur). `0` = metin olduğu gibi verilir |
| `dump_en` | `0` | Çevirmenler için: `1` olursa oyunun istediği, çevirisi olmayan her metin `dump_en.tsv` dosyasına yazılır |
| `log` | `1` | `TurkceYama.log` dosyasını yazar |

## Sorun giderme

Önce `mods\TurkceYama\TurkceYama.log` dosyasına bakın.

| Log'da yazan | Anlamı |
|---|---|
| `hook installed` | Yama devrede. |
| `first translation served` | En az bir Türkçe metin oyuna verildi. |
| `text lookup call not recognised` | Oyun sürümünüz desteklenmiyor; hiçbir şey değiştirilmedi. |
| `already redirected by something else` | Eski `winmm.dll` yaması hâlâ kurulu; onu kaldırın. |
| `no translations found beside the mod` | `.tsv` dosyaları `mods\TurkceYama\` içinde değil. |

Log dosyası hiç oluşmuyorsa mod yüklenmiyordur: ScriptHookVI kurulu mu, `.asi` doğru klasörde mi
diye bakın (`mods\ScriptHookVI\ScriptHookVI.log` içinde `mod TurkceYama: loaded` satırı olmalı).

Desteklenen oyun sürümü: Xbox başlık derlemesi **930.048.020** (darner ile çalışan sürüm).

## Çeviri dosyaları

> **Çeviri makine çevirisidir.** Yaklaşık 572 bin satırın tamamı yapay zekâ ile çevrildi ve elle gözden
> geçirilmedi; hatalar var (örneğin bazı yer adları da çevrilmiş). Düzeltmelere açığız: `ceviri\`
> klasöründeki ilgili satırı düzeltip pull request gönderebilir ya da issue açabilirsiniz.

Depodaki çeviri dosyaları `ceviri\` klasöründedir; sürüm paketinde `mods\TurkceYama\` içine konur.

Çeviriler `mods\TurkceYama\` içindeki `.tsv` dosyalarından okunur. İstediğiniz kadar dosya koyabilirsiniz;
dosyalar ada göre sırayla yüklenir, aynı hash iki kez geçerse sonra yüklenen geçerli olur.

Biçim: UTF-8, satır başına bir metin, sütunlar TAB ile ayrılır.

```
# yorum satırı
HASH_HEX <TAB> TÜRKÇE METİN
HASH_HEX <TAB> İNGİLİZCE METİN <TAB> TÜRKÇE METİN
```

- Üç sütunlu satırda üçüncü sütun boşsa satır atlanır. `dump_en=1` ile üretilen `dump_en.tsv` bu
  biçimdedir: kopyalayıp üçüncü sütunu doldurarak çeviri yapabilirsiniz.
- Kaçış dizileri: `\n` (yeni satır), `\t` (sekme), `\\` (ters eğik çizgi).
- Oyunun etiketlerini (`~r~`, `~s~`, `~n~`, `~sl:...~` vb.) olduğu gibi bırakın.
- `dump_en.tsv` adlı dosya hiçbir zaman çeviri olarak yüklenmez.

## Kaynaktan derleme

Visual Studio 2022 (ya da Build Tools, C++ x64) gerekir.

```
build.bat
out\turkce_yama_test.exe test 1234abcd
```

`out\TurkceYama.asi` oluşur. İkinci komut modun kendi testidir; `RESULT: PASS` yazmalıdır.
Depo kendi kendine yeter: `sdk\` klasöründe ScriptHookVI'nın `main.h` başlığı ve içe aktarma
kitaplığını üreten `.def` dosyası bulunur. Mod, oyun klasöründeki Xbox çalışma zamanı DLL'lerine
bağlanmasın diye statik CRT (`/MT`) ile derlenir.

## Uyarı

Resmî olmayan, hayran yapımı bir moddur. Oyun kodu ya da oyun dosyası içermez. Rockstar Games ve
Take-Two Interactive ile bir bağlantısı yoktur. Kullanım sorumluluğu size aittir.

## Lisans

Mod kodu [MIT](LICENSE) lisanslıdır.
