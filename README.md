# Rumah Gadang Pintar

Sistem automasi dan manajemen beban energi rumah pintar (Proyek PBO).
Backend C++17, tampilan web HTML.

## Struktur
    main.cpp         kelas-kelas dan web server
    web/index.html   tampilan web
    jalankan.bat     compile dan jalankan (Windows)

## Cara menjalankan
Windows (butuh g++ / MinGW): dobel klik `jalankan.bat`

Linux / macOS:

    g++ -std=c++17 -O2 -o rumahgadang main.cpp
    ./rumahgadang

Lalu buka http://127.0.0.1:8080

## Debugging
Terminal menampilkan `[SUKSES] 1` atau `[GAGAL]  0` untuk tiap proses.

## Fitur
- Tambah, ubah, hapus ruangan dan perangkat
- Atur suhu AC (16-30 C), kecerahan lampu, intensitas surya
- Load shedding manual atau otomatis
- Estimasi tagihan PLN

## Konsep PBO
- Abstraksi: `BebanListrik`
- Pewarisan: `LampuCerdas`, `AirConditioner`, `WaterHeater`, `InverterSurya`, `PerangkatUmum`
- Polimorfisme: `hitungDaya()`
- Komposisi: `Ruangan` memiliki `PanelSirkuitRuang`
- Agregasi: `Ruangan` menyimpan `BebanListrik*`, `SmartHomeManager` menyimpan `Ruangan*`
- Asosiasi: `SmartHomeManager` memakai `TarifListrikPLN`
