# Voice Echo 0.1.0

Plugin Sunbird Android ARM64 untuk menambahkan pantulan suara ke input mic komunikasi AAudio. Versi uji coba untuk Sunbird 0.9.0 dan Android 9+. Tidak perlu lagu. Efek tidak diputar melalui speaker sendiri.

1. Keluar VC, nonaktifkan plugin Voice BGM, lalu tutup penuh dan buka lagi Discord. Kedua plugin memakai fungsi AAudio yang sama. Menjeda lagu saja tidak melepas fungsi itu.
2. Buka Sunbird → Plugins dan pasang https://raw.githubusercontent.com/darvinct/sunbird-voice-bgm/main/voice-echo/voice-echo.js
3. Tinjau izin Native dan Hooks. Modul native berjalan di proses Discord. Pilih Karaoke sebelum masuk VC. Setelah izin diberikan, tekan Siapkan ulang bila perlu.
4. Masuk VC privat, tekan Cek mic lalu minta teman mendengarkan. Status hanya memastikan aliran input terdeteksi. Pemrosesan suara Discord dapat mengurangi pantulan.
5. Ubah pengaturan selama VC. Ringan, Karaoke dan Gua langsung mengaktifkan efek. Volume mengatur pantulan pertama. Jeda mengatur jarak antarulang. Sisa volume menentukan seberapa cepat pantulan mengecil.
6. Matikan Aktifkan gema untuk suara normal. Pilihan disimpan dan berlaku saat plugin dimuat lagi. Untuk kembali ke Voice BGM, nonaktifkan seluruh plugin Voice Echo dan mulai ulang Discord.

Plugin memproses input AAudio dengan preset Voice Communication dalam proses aplikasi, termasuk sesi lain yang memakai preset itu. Tidak mendeteksi status mute Discord. Matikan efek sebelum berpindah sesi untuk menghapus sisa gema. Buffer ada di RAM, tanpa menyimpan atau mengunggah rekaman mic. Hanya mendukung mono atau stereo PCM16 dan float 8–192 kHz. Jika mic tidak terdeteksi setelah masuk ulang, perangkat mungkin memakai jalur lain.

## Pengujian dan build

Jalankan dari folder ini. Tes memakai input simulasi dan mock Sunbird. Belum diuji pada HP atau panggilan langsung.

    cc -std=c11 -O2 test.c -ldl -o test && ./test
    node test.js

Biner distribusi dibuat dengan Zig cc 0.13.0 untuk aarch64-linux-android dan stub link libc/libdl. Untuk membangun ulang dengan Android NDK gunakan perintah berikut dan perbarui digest SHA-256 di JS sebelum pengujian.

    aarch64-linux-android28-clang -std=c11 -O2 -shared -fPIC -fvisibility=hidden -Wl,--version-script=exports.map -Wl,-z,max-page-size=16384 echo.c -ldl -o libecho-v01.so
    sha256sum libecho-v01.so
