# Virtual Camera 0.4.0 untuk Sunbird Android

Prototipe untuk Android 11+ dengan proses Discord ARM64. Dibuat terhadap API Sunbird 0.9.0. Plugin terpisah dari Voice BGM. Tidak ada audio MP4, akses jaringan untuk lagu, atau pengunggahan video oleh plugin. Saat kamera dinyalakan, Discord menangani pengiriman gambar ke panggilan.

**Tutup lensa depan dan belakang sebelum tes.** Perangkat kamera fisik tetap aktif. Jika jalur kamera berbeda, plugin tidak dimuat, terjadi error, atau plugin dimatikan, Discord bisa langsung menampilkan kamera asli. Gunakan VC privat, beri tahu teman bahwa gambarnya rekaman dan cek dari sisi penerima. Jangan gunakan sebagai pengaman privasi. Penggantian bisa memengaruhi kamera lain di dalam aplikasi Discord selama fitur aktif.

## Instalasi

1. Salin link ini ke Settings → Sunbird → Plugins dan instal.

   https://raw.githubusercontent.com/darvinct/sunbird-voice-bgm/main/virtual-camera/virtual-camera.js

2. Tinjau izin Native dan pemilih file. Native berarti modul berjalan dalam proses Discord. Izinkan hanya jika sumbernya kamu percaya.
3. Link langsung libvcam-v04.so dan hash SHA-256 sudah terisi di JS. Jika muncul permintaan izin tambahan, tinjau lalu tekan Pilih video lagi setelah plugin dimuat. Jangan unggah MP4 ke repo ini.

## Uji pertama

1. Pastikan kamera Discord mati. Pilih video MP4 lokal maksimal 16 MiB. Mulai dengan klip pendek H.264 720p. Batas ukuran frame 1920 × 1080 atau 1080 × 1920, dimensi genap.
2. Setelah video siap, aktifkan Virtual Camera. Loop aktif secara default. Fit menjaga gambar utuh dengan ruang hitam, Fill memotong bagian luar, Mirror membalik horizontal. Ubah pengaturan sebelum tes bila perlu.
3. Tutup lensa, masuk VC privat dan nyalakan kamera Discord. Tekan Cek status kamera. Status video siap hanya berarti frame awal terbaca. Status YUV lengkap dibaca lokal menunjukkan jalur YUV plugin dipakai, tetapi tidak membuktikan hasil di penerima.
4. Jika hanya kamera asli yang terlihat atau status kamera NDK belum terdeteksi, matikan kamera. Coba satu kali dengan plugin aktif sebelum masuk VC. Jalur Camera2 Java, tekstur GPU, buffer privat, dan kamera yang tidak membaca plane YUV lewat NDK belum didukung. Perangkat tertentu tidak mendukung decoder dengan output YUV ini.
5. Matikan kamera Discord lebih dulu sebelum mematikan Virtual Camera, mengganti plugin, atau memuat ulang. Lalu tekan Lepas video dari memori bila perlu. Video harus dipilih ulang setelah restart. Bila tidak stabil, nonaktifkan plugin dan mulai ulang Discord.

## Rotasi video

Otomatis • HP tegak mengimbangi orientasi sensor kamera saat Discord membuka kamera dan membaca metadata rotasi video. Jika sudut sensor tidak tersedia, buffer mendatar dikoreksi 90° ke kanan dan buffer tegak dibiarkan. Pengaturan ini mengasumsikan HP dalam posisi tegak normal. Perubahan rotasi layar atau gerakan HP saat siaran tidak dilacak.

Jika tampilan penerima masih miring, pilih 0°, 90° ke kanan, 180° atau 90° ke kiri di Rotasi video. Pilihan tetap ini menggantikan koreksi sensor. Rotasi file tetap diterapkan. Perubahan berlaku mulai frame baru. Fit menjaga seluruh video dan Fill memangkas tepi.

## Diagnostik v0.3

Modul mencoba memuat lebih awal ketika akses Native tersedia. Mulai ulang Discord setelah memperbarui. Kamera harus mati saat memilih video. Aktifkan sakelar setelah MP4 siap, sebelum kamera Discord dinyalakan. Bila foto asli muncul segera matikan kamera, walau indikator lokal tampak baik.

- C01 — tidak terlihat jalur kamera NDK aktif. Camera2 Java atau jalur lain dapat melewati plugin.
- C02 — output kamera terdaftar, belum ada frame aktif.
- C03 — pembuatan target NDK tanpa pembaca yang dikenali ditolak.
- C04 — akses buffer GPU pada frame terdaftar ditolak.
- C05 — antrean penuh, frame terdaftar berikutnya dibuang.
- C06 / C07 — aplikasi belum membaca seluruh data YUV. Jangan mengandalkan penggantian video.
- YUV lengkap hanya menunjukkan permintaan ketiga bidang satu frame di perangkat, tanpa verifikasi di penerima.

## Batas pengujian dan pengembangan

Kode hanya menargetkan AImageReader dengan output sesi biasa, shared, physical atau ACameraOutputTarget_create dan akses AImage_getPlaneData untuk YUV_420_888. Video berjalan saat frame kamera masuk, menganggur setelah sekitar 1,2 detik tanpa frame. Frame pertama disimpan di RAM dan frame kedua disiapkan sebelum kamera aktif bila tersedia. Saat pembaca kamera baru terdeteksi, plugin langsung memakai frame awal. Loop mencoba menggunakan ulang decoder lewat seek dan flush. Jika gagal, decoder dibuka ulang dan mungkin ada jeda. Waktu buka kamera fisik dan koneksi Discord tetap bergantung pada HP dan jaringan. Tanpa loop, frame terakhir dipertahankan. Kombinasi rotasi dan mirror diuji simulasi. Penggunaan bersama Voice BGM belum diverifikasi pada perangkat. Tidak ada pengujian perangkat Android, decoder perangkat, atau panggilan Discord asli.

Biner ARM64 dibuat dengan Zig cc 0.13 menggunakan stub penautan libc dan libdl. Untuk build ulang dengan Android NDK, perbarui SHA-256 di virtual-camera.js bila biner berubah.

    aarch64-linux-android30-clang -O2 -shared -fPIC -fvisibility=hidden -Wl,--version-script=exports.map -Wl,-z,max-page-size=16384 camera.c -ldl -o libvcam-v04.so
    sha256sum libvcam-v04.so

Uji Linux dengan mock Phoenix dan mock NDK, tanpa kamera fisik.

    node test.js
    clang -O2 test.c -ldl -pthread -o test && ./test
    clang -O2 test-loop.c -ldl -pthread -o test-loop && ./test-loop

    clang -O2 test-routing.c -ldl -pthread -o test-routing && ./test-routing

    clang -O2 test-rotation.c -ldl -pthread -o test-rotation && ./test-rotation

    clang -O2 test-start.c -ldl -pthread -o test-start && ./test-start
