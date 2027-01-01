# Voice BGM untuk Valenced • 0.2.0

Versi uji coba Android ARM64, Android 9+ dengan AAudio Voice Communication. Plugin ini mengadaptasi mixer Voice BGM 0.6.0 dari commit a2e6ddf. UI Android dan adapter JNI dibuat khusus untuk Valenced. Sunbird tidak diperlukan.

## Pasang

1. Unduh [Voice-BGM-Valenced-v0.2.0.zip](https://raw.githubusercontent.com/darvinct/sunbird-voice-bgm/main/valenced/Voice-BGM-Valenced-v0.2.0.zip) dan biarkan tetap berbentuk ZIP.
2. Di Discord, buka Settings → Valenced → Plugins → Advanced → Install from file. Pilih ZIP, tinjau lalu aktifkan. Plugin native menjalankan kode di dalam proses Discord. Hanya pasang paket yang kamu percaya.
3. Tutup penuh Discord dan buka lagi sebelum masuk VC. Jika plugin lain juga mengubah jalur mic, nonaktifkan dulu.
4. Ketuk tombol ♫ BGM. Geser tombol untuk memindahkan posisinya. Tekan + MP3 dan pilih satu MP3 lokal hingga 16 MiB, maksimal 8 menit. Tunggu sampai judul muncul.
5. Masuk VC privat, cek status input di panel lalu tekan Putar. Jika input belum terdeteksi, coba sambungkan ulang VC. Gunakan headset untuk Dengar di HP. Minta teman memeriksa hasilnya.
6. Tekan Stop sebelum pindah panggilan atau keluar VC. Menutup panel tidak menghentikan lagu. Setelah menonaktifkan atau memperbarui plugin, tutup penuh dan buka lagi Discord.

## Transisi dan pemutar 0.2.0

- Ketuk Crossfade untuk memilih durasi 1, 2, 3 detik atau mati. Setelan awal 2 detik. Saat lagu berjalan, tekan Next, Prev atau pilih lagu tersimpan. Lagu lama tetap diputar selama lagu baru dimuat. Saat lagu siap, volume kedua lagu berubah bertahap, termasuk saat mendengar di HP. Jika impor gagal, lagu lama tetap tersedia.
- Lanjut otomatis mati saat pertama dipasang. Aktifkan untuk melanjutkan sesuai urutan alfabet di Daftar lagu hingga lagu terakhir. Ulangi lagu ini mendapat prioritas. Panel boleh ditutup. Untuk menghentikan BGM, tekan Stop.
- Menyiapkan lagu otomatis dimulai menjelang akhir lagu. Transisi memendek jika sisa waktunya kurang atau klip berikutnya pendek. Lagu sangat singkat, pemuatan lambat atau aplikasi yang dibatasi Android bisa menyebabkan transisi terlewat. Dua lagu 8 menit pada 48 kHz dapat memakai sekitar 88 MiB RAM untuk sampel PCM, di luar data MP3 dan memori Discord.
- Panel gelap muncul dari bawah, judul dibatasi dua baris, dan posisi lagu diperbarui mengikuti animasi layar. Tombol Putar berubah menjadi Jeda selama pemutaran. Geser posisi untuk melompat dan melepas transisi aktif.
- Pasang ZIP di atas versi sebelumnya untuk mempertahankan koleksi, lalu tutup penuh dan buka ulang Discord. Dukungan jalur mic sama seperti 0.1.3.

## Kontrol

- Volume ke VC 0–100% dan volume HP 0–80% bisa diubah saat lagu berjalan. Mulai dari volume kecil agar mic tetap jelas. Dengar di HP awalnya mati.
- Geser posisi, Jeda, Stop, Ulangi lagu, Prev dan Next. Memilih lagu lain saat pemutaran aktif akan melanjutkan pemutaran jika input yang sama masih aktif.
- Daftar lagu → judul → Hapus salinan hanya menghapus file dalam penyimpanan plugin. MP3 asli tetap ada. Koleksi Sunbird tidak ikut dipindahkan.
- Salinan MP3 dan pengaturan ada di penyimpanan lokal plugin pada instalasi Discord tersebut. Akun lain di instalasi yang sama bisa mengaksesnya. Menghapus data aplikasi atau mencopot plugin dapat menghapus koleksi. Plugin tidak mengunggah file atau menyimpan rekaman mic. Discord menangani pengiriman suara campuran.
- Status input mengikuti stream AAudio atau AudioRecord komunikasi di proses Discord, tidak mengetahui status mute, channel, atau penerima. Pemrosesan suara Discord bisa meredam musik. Jalur audio selain AAudio dan AudioRecord Java PCM16/float mono atau stereo dengan preset komunikasi belum didukung.

## Jalur mic di 0.1.3

Pasang sebagai pembaruan, pertahankan data lama, lalu tutup penuh dan buka ulang Valenced sebelum masuk VC. Tekan Cek jalur mic saat sudah di VC dan mic aktif. Status Mixer siap berarti modul telah dimuat. Lagu hanya bisa diputar jika ada frame mic komunikasi yang cocok. Dengar di HP mengikuti pemutaran VC.

- A01 berarti belum ada input yang terdeteksi. Cek izin mic, unmute dan sambungkan ulang VC. A02 menunjukkan sumber AAudio lain. A03 menunjukkan dukungan AAudio parsial.
- R01 berarti AudioRecord tidak terpasang. R02 menunjukkan sumber selain komunikasi. R03 berarti format tidak didukung dan R04 berarti ada kegagalan pemrosesan.
- Mode Android dan mute sistem hanya petunjuk. Status VC Discord bisa berbeda. Kirim screenshot panel diagnostik jika input tetap tidak terdeteksi.
- Jalur cadangan memproses hasil AudioRecord.read di proses Discord untuk sumber VOICE_COMMUNICATION. Tidak membuka atau merekam mic baru. AAudio mendapat prioritas. Pergantian jalur atau sesi menjeda lagu. Tekan Putar setelah input stabil.
- Simulasi JNI menguji buffer langsung, byte, short dan float. Simulasi C menguji prioritas dan pergantian sesi. Penggunaan AudioRecord di Valenced pada HP belum terverifikasi.

## Implementasi dan verifikasi

Target API [Valenced c9c5fcdd](https://github.com/Valenced/valenced/tree/c9c5fcdd0e0a788b4568d086a79ffae6430d6be8). Valenced memuat plugin.jar melalui dist.android. Player.java menggunakan PluginBuilder dan PluginScope serta pemilih dokumen Android. Callback pemilih diperiksa berdasarkan activity dan kode permintaan, lalu dilepas. bridge.c menghubungkan adapter dengan libbgm-val.so dan ShadowHook 2.0.1 dari com.bytedance.android:shadowhook (lisensi MIT di NOTICE.txt dalam ZIP). Tidak ada unduhan kode saat plugin berjalan.

Kompilasi Java menggunakan deklarasi subset API Valenced sesuai tanda tangan Kotlin, Kotlin stdlib 2.2.0, Xposed API 82 dan API Android 28 (android-all). D8 8.5.35 menghasilkan DEX min-api 28. Hanya kelas id.darvinct.bgm yang dikemas. Modul JNI dikompilasi silang dengan Zig cc 0.13 untuk aarch64-linux-android menggunakan stub link libc dan libdl. Untuk build ulang gunakan NDK, sertakan plugin.jar berisi classes.dex, manifest.json, libvbgm.so, libbgm-val.so dari mixer.c di folder ini, audio.jar berisi DEX khusus NativeAudio, libshadowhook.so dan libshadowhook_nothing.so dari jni/arm64-v8a AAR serta pemberitahuan lisensi di root ZIP.

Ambil minimp3.h dari [lieff/minimp3](https://github.com/lieff/minimp3/tree/928adbca79502dbeb4cd6dc8194c31c36228e221) sebelum build mixer dan tes C.

    clang -O2 test-fade.c -ldl -o test-fade && ./test-fade
    clang -O2 test-input.c -ldl -o test-input && ./test-input
    aarch64-linux-android28-clang -shared -fPIC -O2 -fvisibility=hidden -Wl,--version-script=mixer.map -Wl,-z,max-page-size=16384 mixer.c -ldl -o libbgm-val.so
    aarch64-linux-android28-clang -shared -fPIC -O2 -fvisibility=hidden -Wl,--version-script=exports.map -Wl,-z,max-page-size=16384 bridge.c -ldl -o libvbgm.so
    python3 verify.py

Tes host Linux mencakup mixer, penyimpanan dan pemanggilan JNI dengan simbol audio simulasi. Belum diuji di perangkat fisik, loader Valenced yang terpasang, atau VC sungguhan. Kompatibilitas versi Valenced dan perangkat perlu dikonfirmasi.

## Perbaikan 0.1.2

ZIP sebelumnya melewatkan libshadowhook_nothing.so yang diminta ShadowHook saat inisialisasi. Versi ini menyertakan kedua pustaka ARM64 dari AAR 2.0.1. NativeAudio.java dikompilasi terpisah dalam audio.jar, hanya sekali. Player.java memuatnya dengan DexClassLoader yang mencari pustaka di direktori plugin. Helper harus tersedia saat inisialisasi dan tidak dimuat lebih dulu.

Pasang pembaruan langsung di atas v0.1.1, lalu setelah keluar dari panggilan tutup penuh Discord dan buka lagi sebelum masuk VC. Tidak perlu menghapus data atau koleksi. Kode M12 lama tidak membuktikan ada konflik. M16–M19 menandai masalah paket atau lokasi file, M20–M21 menandai API atau mode, dan M100 ditambah nomor kesalahan asli menandai kegagalan inisialisasi ShadowHook. Contohnya M112 berarti inisialisasi linker gagal. Proses perlu dimulai ulang setelah memperbarui modul.

Tes JVM dengan pustaka simulasi memeriksa jalur pemuatan, kegagalan tanpa berkas pendamping, percobaan ulang, M112 dan M21. Verifikasi ZIP memeriksa hash kedua pustaka dan pemisahan DEX. Belum diuji di Android fisik.

## Perbaikan 0.1.1

Pasang ZIP sebagai pembaruan tanpa mencopot versi lama agar koleksi tetap ada. Mulai ulang Discord setelah memperbarui. Tombol BGM diperiksa ulang ketika Discord melanjutkan aktivitas atau mengganti tampilan. Posisi tombol yang keluar dari batas layar dikoreksi.

- BGM … berarti modul sedang dimuat. Ketuk BGM ! untuk melihat kesalahan terakhir. Keluar dari VC dan tekan Coba lagi jika gagal. Percobaan ulang hanya untuk kegagalan inisialisasi.
- M01 menunjukkan kegagalan memuat atau menyiapkan modul. M2–M4 menunjukkan masalah AAudio. M11–M12 terkait ShadowHook dan M13–M14 terkait pustaka mixer.
- Jika panel menyebut Mixer siap tetapi input belum terdeteksi, pastikan mic aktif dan masuk ulang VC. Input selain AAudio komunikasi belum didukung.
- Jeda dan Stop tetap menerima perintah selama ganti lagu. Mulai versi 0.2.0 pemutaran lama dapat terus berjalan selama impor.

Tes simulasi host mencakup percobaan ulang, pemulihan tombol, perubahan batas layar, pembatalan pemutaran dan impor gagal. Tes ini memakai pengganti komponen Android. Belum ada verifikasi di HP.
