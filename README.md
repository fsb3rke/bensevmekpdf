# BenSevmekPDF

**BenSevmekPDF**, tamamen çevrimdışı (offline) çalışan, hafif, çapraz platform (macOS & Windows) destekli modern bir C++ masaüstü PDF araç kutusudur. Dosyalarınızı hiçbir sunucuya yüklemeden yerel donanımınızda hızlı ve güvenli şekilde düzenlemenizi sağlar.

---

## Özellikler

- **PDF Birleştirme (Merge):** Birden fazla PDF dosyasını sürükle-bırak veya dosya seçici ile sıraya ekleyin, sıralamayı değiştirin ve tek bir PDF olarak birleştirin.
- **Sayfa Ayıklama ve Döndürme (Split & Rotate):** Belirlediğiniz sayfa aralıklarını (ör. `1-3, 5`) yeni bir belge olarak ayıklayın veya seçili/tüm sayfaları saat yönünde (`90°`), saat yönü tersine (`-90°`) ya da `180°` döndürün.
- **İzin Denetimi ve Kilit Açma (Permissions & Unlock):** PDF üzerindeki yazdırma, düzenleme, metin kopyalama ve sayfa birleştirme kısıtlamalarını inceleyin ve sahip/kullanıcı kısıtlamalarını kaldırarak yeni bir dosya kaydedin.
- **Metadata Görüntüleme ve Düzenleme:** Belge başlığı, yazar, konu, anahtar kelimeler ve özel metadata alanlarını görüntüleyin, düzenleyin, ekleyin veya silin.
- **Asenkron İşlem Motoru (Non-Blocking UI):** Büyük PDF işlemleri arka plan iş parçacığında (`std::async`) yürütülür; işlem sırasında arayüz donmaz ve alt durum çubuğunda ilerleme göstergesi görünür.
- **Sürükle-Bırak Vurgusu ve Klavye Kısayolları:** Pencere üzerine dosya sürüklenirken görsel bırakma alanı vurgusu gösterilir; Türkçe/İngilizce anlık dil değiştirme (`TR | EN`) ve tam UTF-8 dosya yolu desteği sunulur.

---

## İndirme ve Kurulum (GitHub Releases)

Derleme yapmadan doğrudan kullanmak için **[GitHub Releases](https://github.com/fsb3rke/bensevmekpdf/releases)** sayfasından işletim sisteminize uygun paketi indirebilirsiniz:

### Windows (x64)
1. [Releases](https://github.com/fsb3rke/bensevmekpdf/releases) sayfasından **`bensevmekpdf-windows-x64.zip`** arşivini indirin ve bir klasöre çıkarın.
2. Klasör içerisindeki **`bensevmekpdf.exe`** dosyasını çalıştırın (gerekli tüm `.dll` bağımlılıkları paket içerisinde yer alır).

### macOS (Apple Silicon - arm64)
1. [Releases](https://github.com/fsb3rke/bensevmekpdf/releases) sayfasından **`bensevmekpdf-macos-arm64.zip`** arşivini indirin ve açın.
2. Uygulama Apple geliştirici sertifikasıyla imzalanmadığı için ilk çalıştırmada Terminal üzerinden karantina işaretini kaldırıp başlatın:
   ```bash
   chmod +x bensevmekpdf
   xattr -dr com.apple.quarantine bensevmekpdf
   ./bensevmekpdf
   ```

---

## Klavye Kısayolları

| Kısayol | İşlev |
| :--- | :--- |
| `Cmd / Ctrl + O` | Aktif sekme için dosya seçme penceresini açar |
| `Cmd / Ctrl + S` | Aktif sekmedeki birleştirme, kilit açma veya metadata kaydetme işlemini başlatır |
| `Cmd / Ctrl + 1..4` | Sekmeler arasında hızlı geçiş sağlar (`1`: Birleştir, `2`: Böl & Döndür, `3`: İzinler, `4`: Metadata) |

---

## Kaynak Koddan Derleme

### Gereksinimler
- **C++17** uyumlu derleyici (Apple Clang, MSVC veya GCC)
- **CMake** (3.20+) ve **Ninja**
- **vcpkg** paket yöneticisi (`qpdf`, `glfw3`, `imgui`, `portable-file-dialogs`)

### Derleme Adımları
```bash
git clone [https://github.com/fsb3rke/bensevmekpdf.git](https://github.com/fsb3rke/bensevmekpdf.git)
cd bensevmekpdf

cmake -B build -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE="$HOME/vcpkg/scripts/buildsystems/vcpkg.cmake"

cmake --build build
./build/bensevmekpdf
```

---

## Teknoloji Yığını

- **Dil & Derleme:** C++17, CMake, vcpkg (Manifest Mode)
- **PDF Motoru:** [qpdf](https://github.com/qpdf/qpdf)
- **Arayüz & Pencere Yönetimi:** [Dear ImGui](https://github.com/ocornut/imgui), GLFW, OpenGL 3.2
- **Yerel Dosya Diyalogları:** [portable-file-dialogs](https://github.com/samhocevar/portable-file-dialogs)

---

## Yol Haritası (Roadmap)

- [x] PDF birleştirme, sayfa ayıklama ve döndürme çekirdeği (`qpdf`)
- [x] PDF izin denetimi, kısıtlama kaldırma ve metadata düzenleyici
- [x] Türkçe / İngilizce (TR / EN) çoklu dil desteği
- [x] Yerel işletim sistemi dosya açma/kaydetme pencereleri ve Windows UTF-8 yol desteği
- [x] Büyük PDF dosyaları için `std::async` / `std::future` tabanlı asenkron iş parçacığı yönetimi ve ilerleme göstergesi
- [x] Sürükle-bırak görsel bırakma alanı vurgusu ve klavye kısayolları (`Cmd/Ctrl + O/S/1-4`)
- [x] GitHub Actions üzerinden otomatik çapraz platform (macOS & Windows) derleme ve GitHub Releases dağıtımı
- [ ] Sayfa küçük resmi (thumbnail) önizleme ve görsel sayfa sıralama
- [ ] PDF sıkıştırma ve görüntü optimizasyonu seçenekleri
- [ ] Görüntü dosyalarını (PNG/JPG) PDF'e dönüştürme aracı

---

## Lisans

Bu proje açık kaynak olarak geliştirilmektedir. Ayrıntılar için depo içerisindeki lisans dosyasına göz atabilirsiniz.
