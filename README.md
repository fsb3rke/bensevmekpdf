# BenSevmekPDF

**BenSevmekPDF**, tamamen çevrimdışı çalışan, hafif ve çapraz platform (macOS & Windows) destekli bir masaüstü PDF araç kutusudur. Dosyalarınızı herhangi bir sunucuya yüklemeden yerel makinenizde birleştirmenizi, bölmenizi, döndürmenizi, izin kısıtlamalarını kaldırmanızı ve metadata bilgilerini düzenlemenizi sağlar.

## Özellikler

- **PDF Birleştirme (Merge):** Birden fazla PDF dosyasını sürükle-bırak veya yerel dosya seçici ile kuyruğa ekleme, sıralamayı değiştirme ve tek dosya olarak birleştirme.
- **Sayfa Ayıklama ve Döndürme (Split & Rotate):** `1-3, 5, 8-10` formatında sayfa aralıkları belirterek belirli sayfaları yeni PDF olarak dışarı aktarma veya sayfaları 90° sağa, 90° sola ya da 180° döndürme.
- **İzin Denetimi ve Kilit Kaldırma (Permissions & Unlock):** Yazdırma, içerik düzenleme, üzerine çizim/yorum ekleme (annotate), metin kopyalama ve sayfa birleştirme izinlerini tablo halinde görüntüleme ve kısıtlamasız kopya üretme.
- **Metadata Düzenleyici:** PDF `/Info` sözlüğündeki standart (`Title`, `Author`, `Subject`, `Keywords`, `Creator`, `Producer`) ve özel metadata alanlarını tablo üzerinden düzenleme, yeni alan ekleme ve kaydetme.
- **Çoklu Dil Desteği (TR / EN):** Arayüz üzerinden anlık Türkçe ve İngilizce dil geçişi.
- **Yerel İşletim Sistemi Entegrasyonu:** Hem sürükle-bırak hem de macOS Finder / Windows Explorer yerel Dosya Aç ve Farklı Kaydet pencereleri.

## Mimari Yapı

Proje, iş mantığını grafik arayüz ve işletim sistemi bağımlılıklarından tamamen izole edecek şekilde katmanlandırılmıştır:

```text
bensevmekpdf/
├── CMakeLists.txt
├── vcpkg.json
└── src/
    ├── core/
    │   ├── pdf_engine.hpp   # Arayüzden bağımsız çekirdek PDF API'si
    │   └── pdf_engine.cpp   # qpdf tabanlı PDF manipülasyon motoru
    ├── i18n/
    │   ├── locale.hpp       # Derleme zamanı denetimli çeviri anahtarları
    │   └── locale.cpp       # TR / EN yerelleştirme tablosu
    ├── ui/
    │   ├── app.hpp          # Uygulama durumu ve pencere yönetimi
    │   └── app.cpp          # Dear ImGui arayüzü ve yerel diyalog entegrasyonu
    └── main.cpp
```

## Kullanılan Teknolojiler

- **Dil:** C++17
- **PDF Motoru:** [qpdf](https://github.com/qpdf/qpdf)
- **Arayüz & Pencere Yönetimi:** [Dear ImGui](https://github.com/ocornut/imgui) + [GLFW](https://github.com/glfw/glfw) (OpenGL 3.2 Core)
- **Yerel Dosya Diyalogları:** [portable-file-dialogs](https://github.com/samhocevar/portable-file-dialogs)
- **Derleme & Paket Yönetimi:** CMake + Ninja + [vcpkg](https://github.com/microsoft/vcpkg)

## Kurulum ve Derleme

### Gereksinimler
- C++17 destekli bir derleyici (Apple Clang, MSVC veya GCC)
- [CMake](https://cmake.org/) (>= 3.21) ve [Ninja](https://ninja-build.org/)
- [vcpkg](https://github.com/microsoft/vcpkg) (`VCPKG_ROOT` ortam değişkeni tanımlı olmalıdır)

### macOS / Linux Derleme Adımları

```bash
git clone [https://github.com/fsb3rke/bensevmekpdf.git](https://github.com/fsb3rke/bensevmekpdf.git)
cd bensevmekpdf

cmake -B build -G Ninja -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
cmake --build build

./build/bensevmekpdf
```

### Windows (PowerShell) Derleme Adımları

```powershell
git clone [https://github.com/fsb3rke/bensevmekpdf.git](https://github.com/fsb3rke/bensevmekpdf.git)
cd bensevmekpdf

cmake -B build -G Ninja -DCMAKE_TOOLCHAIN_FILE="$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
cmake --build build --config Release

.\build\bensevmekpdf.exe
```

## Yol Haritası

- [x] PDF birleştirme ve sıralama
- [x] Sayfa aralığı ayrıştırma, bölme ve döndürme
- [x] PDF izin analizi ve kısıtlama kaldırma
- [x] Metadata görüntüleme ve düzenleme
- [x] Türkçe / İngilizce dil desteği ve yerel dosya pencereleri
- [ ] GitHub Actions ile otomatik macOS ve Windows Release paketleme
- [ ] Uzun süren PDF işlemleri için asenkron iş parçacığı (worker thread) desteği
