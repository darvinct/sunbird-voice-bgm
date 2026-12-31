# Virtual Camera 0.1.0 untuk Sunbird Android

Prototipe untuk Android 11+ dengan proses Discord ARM64. Dibuat terhadap API Sunbird 0.9.0. Plugin terpisah dari Voice BGM. Tidak ada audio MP4, akses jaringan untuk lagu, atau pengunggahan video oleh plugin. Saat kamera dinyalakan, Discord menangani pengiriman gambar ke panggilan.

**Tutup lensa depan dan belakang sebelum tes.** Perangkat kamera fisik tetap aktif. Jika jalur kamera berbeda, plugin tidak dimuat, terjadi error, atau plugin dimatikan, Discord bisa langsung menampilkan kamera asli. Gunakan VC privat, beri tahu teman bahwa gambarnya rekaman dan cek dari sisi penerima. Jangan gunakan sebagai pengaman privasi. Penggantian bisa memengaruhi kamera lain di dalam aplikasi Discord selama fitur aktif.

## Instalasi

1. Salin link ini ke Settings → Sunbird → Plugins dan instal.

   https://raw.githubusercontent.com/darvinct/sunbird-voice-bgm/main/virtual-camera/virtual-camera.js

2. Tinjau izin Native dan pemilih file. Native berarti modul berjalan dalam proses Discord. Izinkan hanya jika sumbernya kamu percaya.
3. Link langsung libvcam-v01.so dan hash SHA-256 sudah terisi di JS. Jika muncul permintaan izin tambahan, tinjau lalu tekan Pilih video lagi setelah plugin dimuat. Jangan unggah MP4 ke repo ini.

## Uji pertama

1. Pastikan kamera Discord mati. Pilih video MP4 lokal maksimal 16 MiB. Mulai dengan klip pendek H.264 720p yang orientasinya sudah benar tanpa metadata rotasi. Batas ukuran frame 1920 × 1080 atau 1080 × 1920, dimensi genap.
2. Setelah video siap, aktifkan Virtual Camera. Loop aktif secara default. Fit menjaga gambar utuh dengan ruang hitam, Fill memotong bagian luar, Mirror membalik horizontal. Ubah pengaturan sebelum tes bila perlu.
3. Tutup lensa, masuk VC privat dan nyalakan kamera Discord. Tekan Cek status kamera. Status video siap hanya berarti frame awal terbaca. Status frame diganti lokal menunjukkan jalur YUV plugin dipakai, tetapi tidak membuktikan hasil di penerima.
4. Jika hanya kamera asli yang terlihat atau status kamera NDK belum terdeteksi, matikan kamera. Coba satu kali dengan plugin aktif sebelum masuk VC. Jalur Camera2 Java, tekstur GPU, buffer privat, dan kamera yang tidak membaca plane YUV lewat NDK belum didukung. Perangkat tertentu tidak mendukung decoder dengan output YUV ini.
5. Matikan kamera Discord lebih dulu sebelum mematikan Virtual Camera, mengganti plugin, atau memuat ulang. Lalu tekan Lepas video dari memori bila perlu. Video harus dipilih ulang setelah restart. Bila tidak stabil, nonaktifkan plugin dan mulai ulang Discord.

## Batas pengujian dan pengembangan

Kode hanya menargetkan AImageReader dengan output ACaptureSessionOutput_create dan akses AImage_getPlaneData untuk YUV_420_888. Video berjalan saat frame kamera masuk, menganggur setelah sekitar 1,2 detik tanpa frame. Loop membuka ulang decoder sehingga bisa ada jeda singkat. Tanpa loop, frame terakhir dipertahankan. Rotasi metadata, orientasi kamera dan penggunaan bersama Voice BGM belum diverifikasi. Tidak ada pengujian perangkat Android, decoder perangkat, atau panggilan Discord asli.

Biner ARM64 dibuat dengan Zig cc 0.13 menggunakan stub penautan libc dan libdl. Untuk build ulang dengan Android NDK, perbarui SHA-256 di virtual-camera.js bila biner berubah.

    aarch64-linux-android30-clang -O2 -shared -fPIC -fvisibility=hidden -Wl,--version-script=exports.map -Wl,-z,max-page-size=16384 camera.c -ldl -o libvcam-v01.so
    sha256sum libvcam-v01.so

Uji Linux dengan mock Phoenix dan mock NDK, tanpa kamera fisik.

    node test.js
    clang -O2 test.c -ldl -pthread -o test && ./test
    clang -O2 test-loop.c -ldl -pthread -o test-loop && ./test-loop
