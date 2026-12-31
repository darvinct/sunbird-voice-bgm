# Voice BGM 0.6.0 • uji coba Android ARM64

Dibuat untuk API Sunbird 0.9.0 (sunbird-tools/sunbird b0b1c56), Android 9+ dengan proses Discord ARM64. Belum diuji pada HP atau VC asli. Ini bukan APK. Tidak perlu bot. Plugin menyimpan koleksi MP3 secara lokal dan memutar satu lagu pada satu waktu, tanpa fitur upload lagu atau rekaman mic. Dengar BGM di HP aktif secara default. Volume awal di HP 25% dan ke VC 15%. Slider VC sekarang 0–100%. Nilai 100% meneruskan amplitudo asli MP3 sebelum dicampur dengan mic. Naikkan bertahap agar suara kamu tetap jelas dan hasil campuran tidak pecah. Output lokal mengikuti jalur panggilan Android dan hanya berisi musik. Gunakan headset untuk mencegah kebocoran dari speaker ke mic. Ada sedikit latensi. Jika headset dilepas, matikan lalu nyalakan lagi Dengar BGM di HP. Fitur ini memerlukan input VC yang kompatibel dan izin Native. Tidak ada pemutaran mandiri di luar VC.

## Koleksi lagu di HP

- Tekan + MP3 pada pemutar atau Tambah MP3 di pengaturan. Pilih satu file MP3 lokal, maksimal 16 MiB dan 8 menit. Tunggu pesan Tersimpan. Lagu lama dari versi 0.5 harus dipilih sekali lagi karena versi itu hanya menyimpannya di memori.
- Buka Daftar atau Lagu tersimpan. Ketuk judul, atau gunakan Prev dan Next untuk beralih tanpa memilih file lagi. Saat BGM berjalan dan input mic yang sama masih aktif, pemutaran berlanjut dari awal lagu yang dipilih setelah proses decoding. Saat dijeda atau baru dibuka, tekan Putar. Tidak ada siaran otomatis setelah restart.
- File yang isinya sama disimpan sekali. Dua lagu berbeda dengan nama yang sama tetap dapat disimpan. Periksa besar koleksi di atas daftar. Hapus lalu Hapus salinan menghilangkan salinan lokal saja. Jika lagu itu sedang diputar, pemutaran berhenti.
- Salinan MP3 berada di folder voice-bgm-tracks di dalam direktori Sunbird. Nama, durasi, ukuran, ID dan pilihan terakhir disimpan di penyimpanan plugin. Koleksi mengikuti instalasi, sehingga akun lain pada instalasi yang sama bisa mengaksesnya. Penghapusan data aplikasi dapat menghilangkan koleksi. Hapus salinan dari daftar sebelum mencopot plugin jika tidak ingin menyimpannya lagi. Plugin tidak mengunggah MP3 ke GitHub atau server lain.
- Bila ruang HP habis atau folder tidak dapat ditulis, lagu mungkin masih bisa diputar untuk sesi itu. Tambah lagi setelah ada ruang.

## Pemutar saat VC

Setelah mixer aktif dan input AAudio komunikasi terdeteksi, tombol ♪ BGM muncul di kanan atas aplikasi. Ini mengikuti aktivitas input mic, jadi tombol bisa muncul di luar layar VC atau menghilang saat mic berhenti. Matikan tombol ini di pengaturan bila menutupi tampilan. Alternatifnya, tekan ikon headphone di header chat atau Buka pemutar BGM di pengaturan plugin.

- Pilih MP3, tunggu sampai siap lalu buka panel lagi dan tekan Putar. Menutup panel tidak menghentikan musik.
- Pilih Durasi dan geser ke waktu yang diinginkan. Tombol −10 dtk dan +10 dtk tetap tersedia jika perangkat tidak mengirim gerakan slider. Posisi bisa diubah saat dijeda.
- Pilih VC atau HP untuk mengganti fungsi slider. Gunakan tombol −5% dan +5% untuk langkah kecil. Rentang VC 0–100%, HP 0–80%.
- Mute BGM VC mematikan campuran lagu ke VC sampai dibuka kembali. Mic dan monitor lokal tetap berjalan. Gunakan headset agar speaker tidak tertangkap mic.
- Loop mengulang lagu. Stop kembali ke awal. Tombol + MP3 menambah lagu ke koleksi.

## Pasang sekali

1. Salin link berikut ke Settings → Sunbird → Plugins dan instal.

   https://raw.githubusercontent.com/darvinct/sunbird-voice-bgm/main/voice-bgm.js

2. Tinjau izin Native. Modul ini menjalankan kode dalam proses Discord. Hanya gunakan salinan yang kamu percaya. Hash SHA-256 modul sudah ada di JS.
3. Link libbgm-v06.so sudah terisi. Sebelum masuk voice, tekan Aktifkan mixer. Jika muncul konfirmasi modul, setujui setelah meninjau lalu tekan lagi jika diperlukan. Siapkan mixer otomatis aktif secara default saat plugin dimuat dengan izin Native. Jika sudah di VC ketika memperbarui plugin, keluar dan masuk lagi setelah mixer siap.

## Pakai di VC

1. Masuk VC uji dengan teman. Ketuk Cek input & lagu. Jika input belum terdeteksi, keluar dan masuk lagi setelah mixer aktif. Jika tetap tidak terdeteksi, jalur audio build ini kemungkinan tidak cocok. Pemutar tidak akan mulai tanpa input yang cocok.
2. Pilih MP3 lokal (maksimal 16 MiB, durasi di bawah 8 menit, sample rate tetap). Tunggu pesan Siap. Mulai dari 10–15%, tekan Putar. Minta teman mengecek sambil kamu bicara dan saat kamu diam. Gunakan headphone. Pengaturan peredam noise, sensitivitas dan push-to-talk dapat memotong musik. Indikator hanya membuktikan pencampuran lokal.
3. Jeda untuk melanjutkan nanti, Stop untuk kembali ke awal. Hentikan sebelum pindah VC atau merekam pesan suara. Tombol mute Discord tetap mengatur transmisi. Posisi lagu bisa tetap berjalan saat mute. File harus dipilih lagi setelah plugin dimuat ulang.
4. Hanya AAudio read atau data callback dengan preset VOICE_COMMUNICATION, PCM 16-bit/float mono atau stereo. Jalur Java AudioRecord dan OpenSL ES tidak tercakup. Modul mengenali jenis input, tidak dapat membedakan VC dari pemakai input komunikasi lain dalam proses yang sama. Putar menunggu input hingga 4 detik. Jeda di bawah 3 detik pada aliran mic yang sama bisa pulih otomatis. Setelah jeda lebih lama atau pergantian aliran mic, tekan Putar lagi. Cek input & lagu membedakan input yang belum masuk, terhenti, atau terdeteksi dengan preset atau format yang tidak didukung. Jika tidak stabil, matikan plugin dan mulai ulang Discord.

## Pengembang

mixer.c memakai API native Sunbird v1. minimp3.h dari lieff/minimp3 commit 928adbca79502dbeb4cd6dc8194c31c36228e221 (lihat [sumber dan lisensi asli](https://github.com/lieff/minimp3/tree/928adbca79502dbeb4cd6dc8194c31c36228e221)). Ambil minimp3.h dari commit itu sebelum kompilasi. Build ulang dengan Clang NDK, lalu sesuaikan digest pada JS jika biner berubah.

    aarch64-linux-android28-clang -shared -fPIC -O2 -fvisibility=hidden -Wl,--version-script=exports.map -Wl,-z,max-page-size=16384 mixer.c -ldl -o libbgm-v06.so
    sha256sum libbgm-v06.so
    node test.js
    node test-player.js
    node test-library.js
    ffmpeg -f lavfi -i sine=frequency=380:duration=0.4 -ac 2 -ar 44100 test.mp3
    clang -O2 test.c -ldl -o test && ./test test.mp3
    clang -O2 test-library.c -ldl -o test-library && ./test-library "$(mktemp -d)" test.mp3

Biner paket dikompilasi silang dengan Zig cc 0.13 untuk aarch64-linux-android, menggunakan stub link libc/libdl. Tes C dijalankan pada host Linux dengan input simulasi. Tes JS menggunakan mock Phoenix. Belum ada verifikasi pemuatan biner atau callback pada perangkat.

Tes pemutar dijalankan dengan simulasi Sunbird. Dukungan gesture, posisi tombol dan hasil audio pada HP asli belum diverifikasi.
