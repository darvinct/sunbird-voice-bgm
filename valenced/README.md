# Voice BGM untuk Valenced • 0.3.7

Versi uji coba Android ARM64, Android 9+ dengan AAudio Voice Communication. Plugin ini mengadaptasi mixer Voice BGM 0.6.0 dari commit a2e6ddf. UI Android dan adapter JNI dibuat khusus untuk Valenced. Sunbird tidak diperlukan.

## Pasang dan putar manual

1. Unduh [Voice-BGM-Valenced-v0.3.7.zip](https://raw.githubusercontent.com/darvinct/sunbird-voice-bgm/main/valenced/Voice-BGM-Valenced-v0.3.7.zip) dan biarkan tetap berbentuk ZIP.
2. Di Discord, buka Settings → Valenced → Plugins → Advanced → Install from file. Pilih ZIP, tinjau lalu aktifkan. Plugin native menjalankan kode di dalam proses Discord. Hanya pasang paket yang kamu percaya.
3. Tutup penuh Discord dan buka lagi sebelum masuk VC. Jika plugin lain juga mengubah jalur mic, nonaktifkan dulu.
4. Ketuk tombol ♫ BGM. Geser tombol untuk memindahkan posisinya. Tekan + MP3 dan pilih satu MP3 lokal hingga 16 MiB, maksimal 8 menit. Tunggu sampai judul muncul.
5. Masuk VC privat, cek status input di panel lalu tekan Putar. Jika input belum terdeteksi, coba sambungkan ulang VC. Gunakan headset untuk Dengar di HP. Minta teman memeriksa hasilnya.
6. Tekan Stop sebelum pindah panggilan atau keluar VC. Menutup panel tidak menghentikan lagu. Setelah menonaktifkan atau memperbarui plugin, tutup penuh dan buka lagi Discord.

## Mic tidak terbaca • 0.3.7

Jika versi lama menampilkan **A01** dan **R02** saat sudah di VC, AudioRecord mungkin memakai sumber mic lain. Kedua kode itu saja belum mengidentifikasi jenis inputnya.

1. Perbarui ZIP tanpa menghapus data. Tutup penuh Discord, buka lagi, tunggu mixer siap. Masuk VC privat dan unmute.
2. Buka **♫ BGM → Cek jalur mic**. Saat **AudioRecord** atau **AAudio** aktif, tekan **Putar** dan minta teman mengecek suara. Setelah berganti sesi mic, lagu bisa dijeda otomatis. Tekan **Putar** lagi setelah input stabil.
3. Jika gagal, periksa nama dan nomor sumber yang tampil. R02 menandai input yang dilewati. R05 berarti jalur mic belum terverifikasi, coba mic bawaan HP. R06 berarti Android belum berada dalam mode komunikasi. R07 berarti Android membisukan input tersebut.

AAudio tetap diprioritaskan, disusul AudioRecord VOICE_COMMUNICATION. Untuk AudioRecord DEFAULT, MIC, VOICE_RECOGNITION, UNPROCESSED dan VOICE_PERFORMANCE, plugin memeriksa mode komunikasi, status mute sistem dan jalur mic internal, headset kabel, Bluetooth atau USB. Pemeriksaan berkala berjalan di luar callback audio. Saat informasi perangkat tidak tersedia, plugin juga mencoba konfigurasi perekaman aktif pada Android 10 ke atas. Input tambahan yang tidak terverifikasi dan REMOTE_SUBMIX dilewati. Audio layar dapat muncul bersama mic di panel.

Plugin memakai input yang sudah dibuka proses Discord. Status input lokal tidak menjamin teman mendengar musik. Plugin tidak mengetahui status mute di Discord atau tujuan setiap jalur audio. Tekan Stop sebelum pindah panggilan atau merekam pesan suara. Pengujian memakai simulasi Android dan mixer lokal. Hasil di HP fisik belum diverifikasi.

Untuk menguji pemilihan sumber dari folder ini, jalankan `javac -d /tmp/voice-mic MicPolicy.java TestMicPolicy.java && java -ea -cp /tmp/voice-mic id.darvinct.bgm.TestMicPolicy`. Saat mengompilasi plugin, sertakan MicPolicy.java bersama Player.java dan CameraRoute.java. TestMicPolicy.java hanya untuk pengujian.

## Video kecil di tengah layar teman • 0.3.6

**Mode desktop** ditujukan untuk MP4 mendatar yang terlihat kecil dengan ruang hitam di keempat sisi. Mode ini meminta orientasi mendatar melalui Camera2 saat kamera virtual aktif. Rasio asli dan rotasi 0° dipakai sementara. Koreksi lonjong dinonaktifkan. Pengaturan biasa kembali saat Mode desktop dimatikan. Pengaturan BGM dan mirror tetap sama.

1. Matikan kamera Discord. Perbarui plugin dan tutup penuh Discord. Buka kembali aplikasi.
2. Saat HP tegak, buka **♫ BGM → Kamera → Pilih MP4**. Nyalakan **Mode desktop** sebelum **Aktifkan kamera virtual**. Jika tombol terkunci, matikan kamera Discord, lalu nonaktifkan kamera virtual untuk mengubah mode.
3. Uji di VC privat dengan lensa tertutup. Minta teman memeriksa ukuran dan arah. Matikan kamera Discord segera jika kamera fisik terlihat.
4. Cek **Isi**. Untuk MP4 854×480 dan kamera 1280×720, simulasi menghasilkan 1280×719 piksel lokal, dibandingkan dengan 1280×228 pada Koreksi lonjong 9:16. MP4 1280×720 mengisi 1280×720. Angka ini diukur sebelum kompresi Discord.
5. **Orientasi Camera2 dibaca** menandai pembacaan informasi kamera di proses Discord. Aplikasi bisa memakai orientasi tersimpan atau jalur lain. Jika gambar tetap kecil atau memanjang, matikan kamera Discord lalu nonaktifkan kamera virtual dan Mode desktop. Gunakan **Rasio asli** dan **Rotasi 0°**, lalu coba aktifkan kembali dalam posisi mendatar.

Mode desktop bersifat eksperimental. Plugin tidak mengatur ukuran kotak di perangkat penerima. Pengujian lokal memakai simulasi pembacaan Camera2 dan perender asli. Panggilan Android ke desktop belum diuji secara langsung.

## Koreksi lonjong di 0.3.5

Jika video mendatar terlihat memanjang ke bawah saat HP tegak, periksa dulu tampilan teman di VC privat dengan kedua lensa tertutup. Matikan kamera Discord jika kamera asli terlihat. **Koreksi lonjong** mengubah gambar yang dikirim ke semua penonton. Biarkan **Mati** jika hanya pratinjau sendiri yang lonjong.

Jika teman juga melihat video mendatar 16:9 ditarik menjadi tegak, buka **♫ BGM → Kamera**, pilih **Rasio asli** dan **Rotasi 0°**. Ketuk **Koreksi lonjong** sekali untuk **9:16**. Jika tepi kiri dan kanan terpotong di layar panjang, ketuk lagi untuk **9:20**. Ketukan ketiga mengembalikan pengaturan bingkai sebelumnya.

Koreksi menyisakan bidang hitam di atas dan bawah dan mengurangi detail vertikal. Jika video terlihat gepeng, matikan koreksi. Koreksi dilewati saat bingkai kamera sudah tegak dan dinonaktifkan saat kamera virtual dinonaktifkan. File MP4 tidak berubah.

Simulasi lokal mencakup bentuk gambar, ruang tepi dan rotasi. Jalankan `clang -O2 test-portrait.c -ldl -pthread -o /tmp/test-portrait && /tmp/test-portrait` di Linux. Tampilan pada perangkat Android dan panggilan Discord belum diverifikasi.

## Kiri dan kanan terbalik di layar teman

Pasang v0.3.7 sebagai pembaruan, lalu tutup penuh dan buka kembali Discord. Pengaturan Mirror sebelumnya tetap tersimpan. Jika gambar di sisi penerima terbalik, buka **♫ BGM → Kamera** dan ketuk **Balik kiri ↔ kanan** sekali untuk mengubahnya. Perubahan berlaku saat video berjalan. Setelan rotasi, rasio dan BGM tetap sama.

1. Tes di VC privat dengan kedua lensa tertutup. Pastikan teman sudah melihat MP4. Jika kamera asli muncul, segera matikan kamera Discord.
2. Ketuk **Tes arah 5 dtk**. Selama tes, semua penonton di VC bisa melihat tanda di atas video. Tombol **Hentikan tes** menghapus tanda lebih awal. MP4 asli tidak berubah.
3. Minta teman memastikan ada **satu titik di kiri dan dua di kanan**. Jika dua titik terlihat di kiri, ketuk **Balik kiri ↔ kanan** sekali dan uji lagi. Gunakan tampilan teman sebagai acuan. Jika hanya MP4 itu sendiri yang sudah terbalik dari galeri, gunakan teks atau objek di video sebagai acuan.
4. Jika perubahan justru membalik atas dan bawah, aktifkan **Balik kiri ↔ kanan** lalu ketuk **Sumbu · Auto** untuk memilih **Sumbu · Alternatif**. Pilihan sumbu hanya berpengaruh ketika pembalikan aktif. Jika video miring, sesuaikan Rotasi terlebih dahulu.

Versi 0.3.4 memperhitungkan posisi sensor dan rotasi layar saat menentukan arah cermin di jalur NDK dan Camera2. Plugin tidak dapat membaca tampilan penerima. Tes lokal mencakup rotasi layar, sensor, rotasi berkas, pengaturan manual dan penghentian tanda. Untuk tes di Linux, jalankan `clang -O2 test-mirror.c -ldl -pthread -o /tmp/test-mirror && /tmp/test-mirror`. Hasil pada HP dan panggilan Discord nyata belum diverifikasi.

## Memeriksa gambar buram di 0.3.3

Pasang sebagai pembaruan dan tutup penuh Discord sebelum membukanya lagi. Di **♫ BGM → Kamera**, pilih **Rasio asli** dan **Detail · Auto**. Setelan bingkai lama tetap tersimpan. Tombol **Pakai rasio asli** muncul jika mode lain sedang aktif. Uji di VC privat dengan kedua lensa tertutup dan minta teman memastikan video yang terlihat.

- **MP4** menunjukkan ukuran sumber setelah rotasi file. **Kamera** adalah ukuran bingkai lokal sesuai koreksi rotasi. **Isi** menunjukkan area gambar di dalam bingkai tersebut. Ketiganya diukur sebelum proses pengiriman Discord.
- Jika Aman desktop atau Aman kotak mengurangi ruang gambar, panel memberi perkiraan ukuran yang bisa diperoleh dengan Rasio asli. Contoh simulasi dengan video vertikal 1080×1920 dan kamera 480×640 menghasilkan isi 152×270 pada Aman desktop dan 360×640 pada Rasio asli. Gunakan mode aman hanya saat tepi terpotong di sisi penerima.
- Detail Auto aktif secara bawaan. Saat gambar diperkecil cukup banyak, plugin meningkatkan kontras tepi secara terbatas pada komponen terang-gelap, tanpa mengubah warna dasar atau memperbesar resolusi kamera. Tekan tombol Detail untuk membandingkan hasil pada bagian video yang sama. Jika muncul garis atau tekstur kasar, gunakan Detail Mati.
- Jika area Isi kecil, penajaman tidak dapat mengembalikan seluruh detail MP4. Jika tampilan lokal sudah jelas tetapi tampilan teman pecah, bandingkan pada ukuran tampilan yang sama. Plugin tidak mengukur kualitas koneksi, kompresi atau resolusi yang diterima teman.

Pengujian lokal meliputi ukuran gambar aktif, batas koreksi, gambar 1:1, warna dan baris dengan ruang tambahan. Jalankan `clang -O2 test-detail.c -ldl -pthread -o /tmp/test-detail && /tmp/test-detail` di Linux. Kompatibilitas perangkat dan kualitas panggilan nyata perlu diuji di HP dan sisi penerima.

## Gambar utuh di 0.3.2

Perbarui ZIP tanpa menghapus plugin lama, tutup penuh Discord dan buka lagi. Di **♫ BGM → Kamera**, pilih MP4 dan mulai dengan **Rasio asli** serta **Rotasi · Auto**. Pada pembaruan ini, pilihan Fill lama diabaikan agar klip pertama ditampilkan utuh. Ketuk tombol rasio untuk berganti mode saat video berjalan.

| Mode | Kapan dipakai |
| --- | --- |
| Rasio asli | Menampilkan seluruh MP4 dengan ruang gambar terbesar yang muat di bingkai kamera. Tepi hitam muncul bila rasionya berbeda. |
| Aman desktop | Jika teman melihat tepi video terpotong pada kotak 16:9, gambar ditempatkan utuh di area tengah 16:9. |
| Aman kotak | Untuk tampilan yang memotong bagian tengah menjadi persegi. |
| Fill (potong) | Memenuhi bingkai kamera dengan mengorbankan sebagian tepi. |

**Aman desktop** dan **Aman kotak** bisa membuat gambar lebih kecil. Gunakan hanya jika tampilan penerima memang terpotong. Plugin tidak mengetahui bentuk kotak video di layar teman. Orientasi dan rasio konten MP4 tetap dipertahankan di ketiga mode utuh, termasuk video vertikal.

Panel memperlihatkan ukuran MP4 setelah rotasi berkas, bingkai kamera lokal, dan area isi video dalam piksel. Misalnya, MP4 1920×1080 dapat mengisi 640×360 di bingkai 640×480. Untuk memperkecil gambar, plugin merata-ratakan area piksel sumber. Saat memperbesar, plugin menginterpolasi piksel terdekat. Plugin juga membaca area gambar aktif dari decoder dan rasio piksel sumber jika tersedia. Kualitas akhir di sisi teman masih bergantung pada ukuran yang diminta aplikasi, kompresi, jaringan, dan cara Discord menampilkan gambar.

Uji pertama di VC privat dengan kedua lensa tertutup dan periksa hasil dari sisi teman. Hentikan kamera jika gambar asli muncul. Uji lokal mencakup 256 kombinasi rasio, rotasi dan mode bingkai, area decoder, rasio piksel nonpersegi serta perubahan pengaturan. Untuk mengulang tes di Linux, jalankan `clang -O2 test-fit.c -ldl -pthread -o /tmp/test-fit && /tmp/test-fit`. Hasil di perangkat Android dan klien desktop belum diuji langsung.

## Perbaikan C01 di 0.3.1

Jika kamera fisik terlihat, matikan kamera Discord terlebih dahulu. Perbarui ZIP di atas plugin lama, tutup penuh Discord dan buka lagi. Cek angka **0.3.7** di panel Kamera sebelum menguji. Aktifkan kamera virtual sebelum menyalakan kamera Discord dan tutup kedua lensa saat uji privat. Pastikan teman melihat klip yang dipilih.

- 0.3.0 hanya mendukung pembaca YUV kamera NDK. 0.3.1 juga mencoba sesi Camera2 Java biasa dengan satu output. Tujuan kamera dialihkan ke pembaca terpisah. Plugin membuang gambar fisiknya tanpa membaca piksel dan menulis MP4 ke tujuan semula dalam format YUV atau melalui Canvas. BGM otomatis menunggu konfirmasi penulisan lokal.
- Sesi Camera2 yang terdeteksi dengan beberapa output, mode khusus dan jalur Camera1 lama yang terdeteksi ditolak selama kamera virtual aktif. Pengaman ini hanya berlaku jika jalur terkait berhasil dipantau. Kamera tetap bisa tampil pada jalur lain. Jangan gunakan sebagai pelindung privasi.
- Tombol **Cek jalur kamera** menampilkan status. C01 saat belum on cam itu normal. C01 saat on cam berarti aliran gambar belum terdeteksi. C08 berarti kamera NDK dibuka tanpa aliran YUV yang cocok. C09–C11 menandai jalur yang ditolak. C12 berarti pengiriman ke permukaan Camera2 gagal. C13–C14 berarti sesi atau gambar belum lengkap. C15 berarti Android melaporkan kamera tidak tersedia sementara plugin belum melihat MP4. Aplikasi lain juga bisa membuat kamera tidak tersedia.
- Jika ada peringatan atau teman melihat kamera asli, segera matikan kamera. Catat kode beserta versi Discord dan Valenced. Konfirmasi lokal tidak menjamin gambar yang diterima teman. Pengujian 0.3.1 mencakup simulasi pengalihan tujuan, keluaran YUV dan RGBA, verifikasi batas memori, serta kontrol BGM. Perangkat fisik dan penerima Discord belum diuji.

## Kamera dan BGM

Satu paket dengan ID Voice BGM yang sama. Pasang ZIP sebagai pembaruan tanpa mencopot versi lama. Tutup penuh Discord, lalu buka lagi. Kamera memerlukan Android 11+ ARM64 dan jalur NDK YUV atau Camera2 yang cocok. Modul kamera dimuat saat memilih video pertama kali. Versi Sunbird tidak perlu dipasang.

**Kamera fisik tetap menyala saat on cam. Kamera asli bisa terlihat** jika Discord menggunakan jalur lain atau plugin gagal. Tutup lensa depan dan belakang selama uji di VC privat. Beri tahu teman bahwa videonya rekaman dan minta mereka memastikan hasilnya. Penggantian juga bisa memengaruhi tampilan kamera lain di Discord. Matikan kamera Discord sebelum mematikan plugin, mengganti MP4, atau keluar VC.

1. Saat kamera Discord mati, buka **♫ BGM**. Pilih MP3 dari koleksi atau tekan **+ MP3**. Untuk mode otomatis, biarkan lagu dijeda.
2. Masuk ke **Kamera → Pilih MP4**. Gunakan video lokal maksimal 16 MiB dengan dimensi genap hingga 1920 × 1080 atau 1080 × 1920. Coba H.264 720p dulu. Tunggu **Video siap**, lalu ketuk **Aktifkan kamera virtual**.
3. Loop aktif sejak awal. Pilih Balik kiri ↔ kanan, Rasio asli untuk gambar utuh, Fill untuk memenuhi layar, atau ketuk Rotasi untuk beralih dari Auto ke 0°, 90°, 180°, 270°.
4. Aktifkan **BGM otomatis** jika diinginkan. Kembali ke VC, aktifkan mic dan nyalakan kamera Discord. Panel boleh ditutup. Masuk lagi ke Kamera untuk membaca status. **Cek jalur kamera** menampilkan detail.
5. Matikan kamera Discord. Lagu yang dimulai otomatis dijeda saat aliran kamera berhenti terdeteksi, biasanya dalam 1–2 detik. Lagu yang diputar manual tetap berjalan. Gunakan **Stop** untuk memutus mode otomatis dan menghentikan lagu sebelum pindah panggilan. Setelah kamera Discord mati, nonaktifkan kamera virtual dan tekan **Lepas video** jika sudah selesai.

Mode otomatis mengikuti video pengganti yang terbaca lengkap di perangkat dan menunggu input mic hingga sekitar 3 detik. Jika terlewat, cek jalur mic dan tekan Putar. Mode ini tidak membaca identitas VC atau menjamin penerima melihat video. MP3 diputar dari posisi saat ini, tanpa sinkronisasi waktu dengan video. Audio bawaan MP4 diabaikan. MP4 hanya disiapkan untuk sesi berjalan. Pilihan rotasi, loop, mirror dan ukuran disimpan. Setelah aplikasi dimulai ulang, kamera virtual dan BGM otomatis kembali mati.

- **C01** wajar sebelum kamera dinyalakan. Jika tetap muncul saat on cam, matikan kamera. Jalur Discord mungkin tidak didukung.
- **C02–C07** menandai masalah aliran gambar, GPU atau format. Matikan kamera Discord. Jika masalahnya pada decoder, coba MP4 H.264 720p lain. **K** diikuti angka berarti modul kamera gagal dimuat atau dipasang. BGM masih bisa dipakai terpisah.
- Status YUV lengkap hanya memverifikasi penggantian lokal. Jalur GPU tertentu dan sesi khusus masih belum didukung. Jangan mengandalkan plugin sebagai pelindung privasi.

Tes host mencakup batas input video, frame pertama, loop, rotasi, penggantian YUV, kegagalan modul, pemutaran manual dan otomatis, serta jeda ketika kamera berhenti. Integrasi Android, codec HP dan hasil di sisi penerima masih perlu diuji di perangkat fisik. Jalankan `python verify.py` untuk memeriksa paket dan `clang -O2 test-camera.c -ldl -pthread -o /tmp/test-camera && /tmp/test-camera` untuk tes dasar kamera di Linux.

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
- Status input mengikuti stream AAudio atau AudioRecord komunikasi di proses Discord, tidak mengetahui status mute, channel, atau penerima. Pemrosesan suara Discord bisa meredam musik. Format yang didukung adalah PCM16 dan float mono atau stereo. Lihat ketentuan sumber AudioRecord di 0.3.7.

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
